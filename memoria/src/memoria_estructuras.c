#include "memoria_estructuras.h"
#include "memoria_swap.h"

t_bitarray* bitmap_frames;
size_t cantidad_frames = 0;

/**
 * Busca un proceso en la lista global de procesos en memoria por su PID.
 *
 * @param PID   PID del proceso a buscar.
 * @return      Puntero al proceso encontrado, o NULL si no está en memoria.
 */
proceso_memoria_t* buscar_proceso(int PID) {
    bool _proceso_mismo_PID(void * ptr) {
        proceso_memoria_t* proceso = (proceso_memoria_t*)ptr;
        return proceso->PID == PID;
    }
    pthread_mutex_lock(&mutex_procesos_en_memoria);
    proceso_memoria_t* resultado = (proceso_memoria_t*)list_find(procesos_en_memoria, _proceso_mismo_PID);
    pthread_mutex_unlock(&mutex_procesos_en_memoria);
    return resultado;
}

/**
 * Inicializa el bitmap de frames de memoria principal.
 * Calcula la cantidad de frames según el tamaño de memoria y de página,
 * y crea el bitmap con todos los frames libres.
 */
void inicializar_bitmap_frames() {
    cantidad_frames = memoria_config->tam_memoria / memoria_config->tam_pagina;
    size_t bytes_bitmap = (cantidad_frames + 7) / 8;
    bitmap_frames = bitarray_create_with_mode(calloc(bytes_bitmap, 1), bytes_bitmap, LSB_FIRST);
}

/**
 * Cuenta la cantidad de frames libres en el bitmap de frames.
 *
 * @return  Número de frames libres.
 */
int contar_frames_libres() {
    int libres = 0;
    for (int i = 0; i < cantidad_frames; i++)
        if (!bitarray_test_bit(bitmap_frames, i)) libres++;
    return libres;
}

/**
 * Busca y reserva una cantidad de frames libres en el bitmap.
 * Marca los frames como ocupados en el bitmap.
 *
 * @param cantidad   Cantidad de frames a reservar.
 * @return           Array de índices de frames reservados, o NULL si no hay suficientes.
 *                   El array debe ser liberado por el llamador.
 */
int* reservar_frames_libres(int cantidad) {
    int* frames = malloc(sizeof(int) * cantidad);
    int encontrados = 0;
    for (int i = 0; i < cantidad_frames && encontrados < cantidad; i++) {
        if (!bitarray_test_bit(bitmap_frames, i)) {
            bitarray_set_bit(bitmap_frames, i);
            frames[encontrados++] = i;
        }
    }
    if (encontrados < cantidad) {
        // No hay suficientes, liberar los reservados y devolver NULL
        for (int j = 0; j < encontrados; j++)
            bitarray_clean_bit(bitmap_frames, frames[j]);
        free(frames);
        return NULL;
    }
    return frames;
}

/**
 * Loggea la descomposición de una dirección virtual para debugging.
 */
void loggear_descomposicion_direccion(size_t direccion, int niveles, int entradas_por_tabla, int bits_desplazamiento) {
    direccion_virtual_t dv = descomponer_direccion(direccion, niveles, entradas_por_tabla, bits_desplazamiento);

    char indices_str[256] = {0};
    for (int i = 0; i < niveles; i++) {
        char temp[16];
        snprintf(temp, sizeof(temp), "%d ", dv.entradas[i]);
        strcat(indices_str, temp);
    }

    log_debug(logger, "Dirección virtual %zu descompuesta: [%s] + desplazamiento %d",
             direccion, indices_str, dv.desplazamiento);

    free(dv.entradas);
}

/**
 * Descompone una dirección virtual en los índices de cada nivel de la tabla de páginas
 * y el desplazamiento dentro de la página.
 *
 * @param direccion             Dirección virtual a descomponer (número decimal).
 * @param niveles               Cantidad de niveles de la tabla de páginas.
 * @param entradas_por_tabla    Cantidad de entradas por tabla en cada nivel.
 * @param bits_desplazamiento   Cantidad de bits usados para el desplazamiento dentro de la página.
 * @return                      Estructura direccion_virtual_t con el array de entradas por nivel y el desplazamiento.
 */
direccion_virtual_t descomponer_direccion(size_t direccion, int niveles, int entradas_por_tabla, int bits_desplazamiento) {
    direccion_virtual_t dv;
    dv.entradas = malloc(sizeof(int) * niveles);

    // Calcular el tamaño de página para el desplazamiento
    int tam_pagina = 1 << bits_desplazamiento;

    // El desplazamiento es el resto de dividir por el tamaño de página
    dv.desplazamiento = direccion % tam_pagina;

    // La dirección de página virtual es la dirección dividida por el tamaño de página
    size_t pagina_virtual = direccion / tam_pagina;

    // Descomponer la página virtual en índices de cada nivel
    for (int i = niveles - 1; i >= 0; i--) {
        dv.entradas[i] = pagina_virtual % entradas_por_tabla;
        pagina_virtual /= entradas_por_tabla;
    }

    return dv;
}

/**
 * Traduce una dirección virtual de un proceso a un frame físico y desplazamiento dentro del frame.
 * Navega la tabla de páginas multinivel usando los índices obtenidos por descomponer_direccion.
 *
 * @param proceso               Puntero al proceso al que pertenece la dirección virtual.
 * @param direccion_virtual     Dirección virtual a traducir.
 * @param frame                 Puntero de salida donde se guardará el número de frame físico.
 * @param desplazamiento        Puntero de salida donde se guardará el desplazamiento dentro del frame.
 * @return                      0 si la traducción fue exitosa, -1 si hubo error (por ejemplo, página no asignada).
 */
int traducir_direccion(proceso_memoria_t* proceso, size_t direccion_virtual, int* frame, int* desplazamiento) {
    // Log de entrada con el PID y la dirección virtual a traducir
    log_debug(logger, "[traducir_direccion] Entrada: PID=%d, direccion_virtual=%zu", proceso->PID, direccion_virtual);

    // Descomponer la dirección virtual en entradas de tabla y desplazamiento
    int bits_desplazamiento = (int)log2(memoria_config->tam_pagina);
    loggear_descomposicion_direccion(direccion_virtual, memoria_config->cantidad_niveles, memoria_config->entradas_por_tabla, bits_desplazamiento);
    direccion_virtual_t dv = descomponer_direccion(
        direccion_virtual,
        memoria_config->cantidad_niveles,
        memoria_config->entradas_por_tabla,
        bits_desplazamiento
    );

    // Navegar la tabla de páginas multinivel hasta llegar a la página correspondiente
    tabla_pagina_t* tabla = proceso->tabla_raiz;
    // log_info(logger, "[traducir_direccion] tabla_raiz=%p", (void*)tabla);

    for (int i = 0; i < memoria_config->cantidad_niveles - 1; i++) {
        proceso->metricas->accesos_tablas_paginas++;
        if (!tabla) {
            log_error(logger, "[traducir_direccion] Tabla de nivel %d es NULL para PID=%d", i, proceso->PID);
            free(dv.entradas);
            return -1;
        }
        // log_info(logger, "[traducir_direccion] Nivel=%d, idx=%d, tabla=%p", i, dv.entradas[i], (void*)tabla);
        if (tabla->entradas[dv.entradas[i]] == NULL) {
            log_error(logger, "[traducir_direccion] Entrada NULL en tabla nivel %d, idx=%d para PID=%d", i, dv.entradas[i], proceso->PID);
        }
        tabla = (tabla_pagina_t*)tabla->entradas[dv.entradas[i]];
    }

    proceso->metricas->accesos_tablas_paginas++;
    int idx_final = dv.entradas[memoria_config->cantidad_niveles - 1];
    if (!tabla) {
        log_error(logger, "[traducir_direccion] Tabla final es NULL para PID=%d", proceso->PID);
        free(dv.entradas);
        return -1;
    }
    if (tabla->entradas[idx_final] == NULL) {
        log_error(logger, "[traducir_direccion] Página no encontrada en tabla final, idx_final=%d para PID=%d, direccion_virtual=0x%zx", idx_final, proceso->PID, direccion_virtual);
    }
    pagina_t* pagina = (pagina_t*)tabla->entradas[idx_final];
    if (!pagina) {
        log_error(logger, "[traducir_direccion] Página no encontrada para PID=%d, direccion_virtual=0x%zx, idx_final=%d", proceso->PID, direccion_virtual, idx_final);
        free(dv.entradas);
        return -1;
    }

    // Guardar el frame físico y el desplazamiento calculado
    *frame = pagina->frame;
    *desplazamiento = dv.desplazamiento;

    // Log de salida mostrando el frame y desplazamiento resultantes
    //log_info(logger, "[traducir_direccion] Salida: frame=%d, desplazamiento=%d", *frame, *desplazamiento);

    free(dv.entradas);
    return 0;
}

/**
 * Inicializa las métricas de un proceso.
 *
 * @param PID   PID del proceso.
 * @return      Puntero a la estructura de métricas inicializada.
 */
metricas_proceso_t* inicializar_metricas(int PID) {
    metricas_proceso_t* metricas = malloc(sizeof(metricas_proceso_t));
    metricas->PID = PID;
    metricas->accesos_tablas_paginas = 0;
    metricas->instrucciones_solicitadas = 0;
    metricas->bajadas_a_swap = 0;
    metricas->subidas_a_memoria = 0;
    metricas->lecturas_memoria = 0;
    metricas->escrituras_memoria = 0;
    return metricas;
}

/**
 * Loggea las métricas de un proceso.
 *
 * @param metricas  Puntero a la estructura de métricas del proceso.
 */
void loggear_metricas(metricas_proceso_t* metricas) {
    log_debug(logger, "Métricas del proceso con PID %d:", metricas->PID);
    log_debug(logger, "Accesos a tablas de páginas: %d", metricas->accesos_tablas_paginas);
    log_debug(logger, "Instrucciones solicitadas: %d", metricas->instrucciones_solicitadas);
    log_debug(logger, "Bajadas a SWAP: %d", metricas->bajadas_a_swap);
    log_debug(logger, "Subidas a memoria principal: %d", metricas->subidas_a_memoria);
    log_debug(logger, "Lecturas de memoria: %d", metricas->lecturas_memoria);
    log_debug(logger, "Escrituras de memoria: %d", metricas->escrituras_memoria);
}

/**
 * Libera la estructura de métricas de un proceso.
 *
 * @param metricas  Puntero a la estructura de métricas a liberar.
 */
void liberar_metricas(metricas_proceso_t* metricas) {
    free(metricas);
}

// Inicializar un proceso en memoria
proceso_memoria_t* inicializar_proceso(int PID, size_t size) {

    // Obtener frames libres
    int paginas_necesarias = (size + memoria_config->tam_pagina - 1) / memoria_config->tam_pagina;
    int* frames = reservar_frames_libres(paginas_necesarias);
    if (!frames) {
        log_error(logger, "No hay suficientes frames libres para el proceso con PID %d", PID);
        return NULL;
    }

    proceso_memoria_t* proceso = malloc(sizeof(proceso_memoria_t));
    proceso->PID = PID;
    proceso->size = size;
    proceso->metricas = inicializar_metricas(PID);

    proceso->tabla_raiz = calloc(1, sizeof(tabla_pagina_t));
    proceso->tabla_raiz->entradas = calloc(memoria_config->entradas_por_tabla, sizeof(void*));

    for (int i = 0; i < paginas_necesarias; i++) {
        int bits_desplazamiento = (int)log2(memoria_config->tam_pagina);
        direccion_virtual_t dv = descomponer_direccion(
            i * memoria_config->tam_pagina,
            memoria_config->cantidad_niveles,
            memoria_config->entradas_por_tabla,
            bits_desplazamiento
        );
        tabla_pagina_t* tabla = proceso->tabla_raiz;
        for (int nivel = 0; nivel < memoria_config->cantidad_niveles - 1; nivel++) {
            int idx = dv.entradas[nivel];
            if (!tabla->entradas[idx]) {
                tabla->entradas[idx] = calloc(1, sizeof(tabla_pagina_t));
                ((tabla_pagina_t*)tabla->entradas[idx])->entradas = calloc(memoria_config->entradas_por_tabla, sizeof(void*));
            }
            tabla = (tabla_pagina_t*)tabla->entradas[idx];
        }
        int idx_final = dv.entradas[memoria_config->cantidad_niveles - 1];
        pagina_t* pagina = malloc(sizeof(pagina_t));
        pagina->frame = frames[i];
        tabla->entradas[idx_final] = pagina;
        free(dv.entradas);
    }

    free(frames);
    pthread_mutex_lock(&mutex_procesos_en_memoria);
    list_add(procesos_en_memoria, proceso); // AGREGAR a la lista global
    pthread_mutex_unlock(&mutex_procesos_en_memoria);
    log_debug(logger, "Proceso con PID %d inicializado con %d páginas", PID, paginas_necesarias);
    return proceso;
}

// Suspender un proceso
void suspender_proceso(proceso_memoria_t* proceso) {
    log_debug(logger, "Suspendiendo proceso con PID %d", proceso->PID);
    FILE* swap_file = fopen(memoria_config->path_swapfile, "rb+"); // Abrir para leer y escribir
    if (!swap_file) {
        log_error(logger, "Error al abrir el archivo SWAP para el proceso con PID %d", proceso->PID);
        return;
    }

    // Escribir todas las páginas del proceso en SWAP
    int paginas = (proceso->size + memoria_config->tam_pagina - 1) / memoria_config->tam_pagina;
    proceso->metricas->bajadas_a_swap++;
    agregar_proceso_swap(proceso->PID, proceso->size, proceso->metricas);
    for (int i = 0; i < paginas; i++) {
        int bits_desplazamiento = (int)log2(memoria_config->tam_pagina);
        direccion_virtual_t dv = descomponer_direccion(
            i * memoria_config->tam_pagina,
            memoria_config->cantidad_niveles,
            memoria_config->entradas_por_tabla,
            bits_desplazamiento
        );
        tabla_pagina_t* tabla = proceso->tabla_raiz;
        for (int nivel = 0; nivel < memoria_config->cantidad_niveles - 1; nivel++) {
            int idx = dv.entradas[nivel];
            if (!tabla) break;
            tabla = (tabla_pagina_t*)tabla->entradas[idx];
        }
        int idx_final = dv.entradas[memoria_config->cantidad_niveles - 1];
        pagina_t* pagina = (tabla) ? (pagina_t*)tabla->entradas[idx_final] : NULL;
        if (pagina) {
            void* ptr_pagina = (char*)espacio_usuario + pagina->frame * memoria_config->tam_pagina;
            escribir_pagina_swap(swap_file, proceso->PID, ptr_pagina, i);
            bitarray_clean_bit(bitmap_frames, pagina->frame);
        }
        free(dv.entradas);
    }
    fclose(swap_file);

    log_trace(logger, "Guardando backup de métricas en SWAP para el proceso con PID %d", proceso->PID);

    // Quitar de la lista de procesos en memoria
    pthread_mutex_lock(&mutex_procesos_en_memoria);
    list_remove_element(procesos_en_memoria, proceso);
    pthread_mutex_unlock(&mutex_procesos_en_memoria);
    log_debug(logger, "Proceso con PID %d suspendido y frames liberados", proceso->PID);
}

// Desuspender un proceso
void desuspender_proceso(proceso_memoria_t* proceso) {
    int paginas = (proceso->size + memoria_config->tam_pagina - 1) / memoria_config->tam_pagina;
    int* frames = reservar_frames_libres(paginas);
    if (!frames) {
        log_error(logger, "No hay suficientes frames libres para des-suspender el proceso con PID %d", proceso->PID);
        return;
    }

    FILE* swap_file = fopen(memoria_config->path_swapfile, "rb");
    if (!swap_file) {
        log_error(logger, "Error al abrir el archivo SWAP para el proceso con PID %d", proceso->PID);
        free(frames);
        return;
    }

    // Asignar frames a las páginas y leerlas desde SWAP
    for (int i = 0; i < paginas; i++) {
        int bits_desplazamiento = (int)log2(memoria_config->tam_pagina);
        direccion_virtual_t dv = descomponer_direccion(
            i * memoria_config->tam_pagina,
            memoria_config->cantidad_niveles,
            memoria_config->entradas_por_tabla,
            bits_desplazamiento
        );
        tabla_pagina_t* tabla = proceso->tabla_raiz;
        for (int nivel = 0; nivel < memoria_config->cantidad_niveles - 1; nivel++) {
            int idx = dv.entradas[nivel];
            if (!tabla) break;
            tabla = (tabla_pagina_t*)tabla->entradas[idx];
        }
        int idx_final = dv.entradas[memoria_config->cantidad_niveles - 1];
        pagina_t* pagina = (tabla) ? (pagina_t*)tabla->entradas[idx_final] : NULL;
        if (pagina) {
            pagina->frame = frames[i];
            void* buffer = (char*)espacio_usuario + pagina->frame * memoria_config->tam_pagina;
            leer_pagina_swap(swap_file, proceso->PID, buffer, i);
            bitarray_set_bit(bitmap_frames, pagina->frame);
        }
        free(dv.entradas);
    }
    fclose(swap_file);
    free(frames);

    // Agregar de nuevo a la lista de procesos en memoria si no está
    if (buscar_proceso(proceso->PID) == NULL) {
        list_add(procesos_en_memoria, proceso);
    }

    // Recuperar métricas del proceso desde swapfile
    metricas_proceso_t* metricas_restauradas = quitar_proceso_swap(proceso->PID);
    if (metricas_restauradas) {
        proceso->metricas->accesos_tablas_paginas = metricas_restauradas->accesos_tablas_paginas;
        proceso->metricas->instrucciones_solicitadas = metricas_restauradas->instrucciones_solicitadas;
        proceso->metricas->bajadas_a_swap = metricas_restauradas->bajadas_a_swap;
        proceso->metricas->subidas_a_memoria = metricas_restauradas->subidas_a_memoria;
        proceso->metricas->lecturas_memoria = metricas_restauradas->lecturas_memoria;
        proceso->metricas->escrituras_memoria = metricas_restauradas->escrituras_memoria;
        log_debug(logger, "[desuspender_proceso] Métricas restauradas: Acc.T.Pag=%d, Inst.Sol.=%d, SWAP=%d, Mem.Prin.=%d, Lec.Mem.=%d, Esc.Mem.=%d",
            proceso->metricas->accesos_tablas_paginas,
            proceso->metricas->instrucciones_solicitadas,
            proceso->metricas->bajadas_a_swap,
            proceso->metricas->subidas_a_memoria,
            proceso->metricas->lecturas_memoria,
            proceso->metricas->escrituras_memoria);
        free(metricas_restauradas);
    } else {
        log_warning(logger, "[desuspender_proceso] No se restauraron métricas para PID %d. Las métricas actuales son: Acc.T.Pag=%d, Inst.Sol.=%d, SWAP=%d, Mem.Prin.=%d, Lec.Mem.=%d, Esc.Mem.=%d",
            proceso->PID,
            proceso->metricas->accesos_tablas_paginas,
            proceso->metricas->instrucciones_solicitadas,
            proceso->metricas->bajadas_a_swap,
            proceso->metricas->subidas_a_memoria,
            proceso->metricas->lecturas_memoria,
            proceso->metricas->escrituras_memoria);
    }

    proceso->metricas->subidas_a_memoria++;
   loggear_metricas(proceso->metricas);
    log_debug(logger, "Proceso con PID %d des-suspendido y cargado en memoria", proceso->PID);
}

void finalizar_proceso(proceso_memoria_t* proceso) {
    list_remove_element(procesos_en_memoria, proceso);

    int paginas = (proceso->size + memoria_config->tam_pagina - 1) / memoria_config->tam_pagina;
    for (int i = 0; i < paginas; i++) {
        int pagina_virtual = i;
        tabla_pagina_t* tabla = proceso->tabla_raiz;
        for (int nivel = 0; nivel < memoria_config->cantidad_niveles - 1; nivel++) {
            int idx = (pagina_virtual / (int)pow(memoria_config->entradas_por_tabla, memoria_config->cantidad_niveles - nivel - 2)) % memoria_config->entradas_por_tabla;
            tabla = (tabla_pagina_t*)tabla->entradas[idx];
        }
        int idx_final = pagina_virtual % memoria_config->entradas_por_tabla;
        pagina_t* pagina = (pagina_t*)tabla->entradas[idx_final];
        if (pagina) {
            // log_info(logger, "[finalizar_proceso] Liberando PID=%d, página=%d, frame=%d, tabla=%p, pagina=%p",       proceso->PID, i, pagina->frame, (void*)tabla, (void*)pagina);
            bitarray_clean_bit(bitmap_frames, pagina->frame);
            free(pagina);
            tabla->entradas[idx_final] = NULL;
        }
    }

    // Loggear las métricas del proceso
    loggear_metricas(proceso->metricas);

    // Liberar las estructuras del proceso
    liberar_metricas(proceso->metricas);
    free(proceso->tabla_raiz);
    free(proceso->espacio_asignado);
    log_debug(logger, "Proceso con PID %d finalizado y recursos liberados", proceso->PID);
    free(proceso);
}

int acceder_tabla_paginas(proceso_memoria_t* proceso, size_t direccion_virtual) {
    if (!proceso) {
        log_error(logger, "Proceso no encontrado para acceder a tabla de páginas");
        return -1;
    }

    int bits_desplazamiento = (int)log2(memoria_config->tam_pagina);
    direccion_virtual_t dv = descomponer_direccion(
        direccion_virtual,
        memoria_config->cantidad_niveles,
        memoria_config->entradas_por_tabla,
        bits_desplazamiento
    );

    tabla_pagina_t* tabla = proceso->tabla_raiz;
    pagina_t* pagina = NULL;

    for (int nivel = 0; nivel < memoria_config->cantidad_niveles; nivel++) {
        proceso->metricas->accesos_tablas_paginas++;

        if (nivel < memoria_config->cantidad_niveles - 1) {
            tabla = (tabla_pagina_t*)tabla->entradas[dv.entradas[nivel]];
            if (!tabla) {
                log_error(logger, "Tabla de páginas de nivel %d no encontrada para PID %d", nivel, proceso->PID);
                free(dv.entradas);
                return -1;
            }
        } else {
            pagina = (pagina_t*)tabla->entradas[dv.entradas[nivel]];
            if (!pagina) {
                log_error(logger, "Página no presente para PID %d en dirección virtual 0x%zx", proceso->PID, direccion_virtual);
                free(dv.entradas);
                return -1;
            }
        }
    }

    int marco = pagina->frame;
    free(dv.entradas);
    log_debug(logger, "Acceso a tabla de páginas para PID %d, dirección 0x%zx, marco %d", proceso->PID, direccion_virtual, marco);
    return marco;
}

/**
 * Lee 'cantidad' bytes desde la dirección virtual 'direccion' del proceso y los copia a 'buffer'.
 * Permite leer bytes que crucen el límite de página, siempre que no se exceda el tamaño real del proceso.
 * Devuelve true si la operación fue exitosa, false si hubo error (por ejemplo, si se intenta leer fuera del rango válido).
 *
 * @param proceso   Puntero al proceso de donde se va a leer.
 * @param direccion Dirección virtual inicial desde donde se comienza a leer.
 * @param buffer    Puntero al buffer destino donde se copiarán los datos leídos.
 * @param cantidad  Cantidad de bytes a leer.
 * @return          true si la lectura fue exitosa, false si hubo error.
 */
bool leer_espacio_usuario(proceso_memoria_t* proceso, size_t direccion, void* buffer, size_t cantidad) {
    if (!proceso) {
        log_error(logger, "Error al leer espacio de usuario: proceso no encontrado");
        return false;
    }

    size_t bytes_leidos = 0;
    while (bytes_leidos < cantidad) {
        // Calcula la dirección virtual actual a leer (puede estar en una nueva página)
        size_t direccion_actual = direccion + bytes_leidos;
        int frame, desplazamiento;

        // Traduce la dirección virtual actual a frame físico y desplazamiento dentro del frame
        if (traducir_direccion(proceso, direccion_actual, &frame, &desplazamiento) != 0) {
            log_error(logger, "Error al traducir dirección virtual 0x%zx para PID %d", direccion_actual, proceso->PID);
            return false;
        }

        // Calcula la página virtual actual y la última página válida del proceso
        int pagina_virtual = direccion_actual / memoria_config->tam_pagina;
        int ultima_pagina = (proceso->size - 1) / memoria_config->tam_pagina;

        // Calcula cuántos bytes válidos hay en la última página del proceso
        size_t bytes_validos_ultima_pagina = proceso->size % memoria_config->tam_pagina;
        if (bytes_validos_ultima_pagina == 0) bytes_validos_ultima_pagina = memoria_config->tam_pagina;

        // Calcula cuántos bytes quedan en la página actual desde el desplazamiento
        size_t bytes_restantes_pagina = memoria_config->tam_pagina - desplazamiento;

        // Determina cuántos bytes leer en esta iteración (no más que los que quedan en la página ni que los que faltan leer)
        size_t bytes_a_leer = (cantidad - bytes_leidos < bytes_restantes_pagina) ? (cantidad - bytes_leidos) : bytes_restantes_pagina;

        // Si estamos en la última página, no se puede leer más allá del tamaño real del proceso
        if (pagina_virtual == ultima_pagina) {
            size_t offset_en_ultima = desplazamiento;
            if (offset_en_ultima + bytes_a_leer > bytes_validos_ultima_pagina) {
                log_error(logger, "Lectura fuera de rango en la última página: PID %d, dirección 0x%zx, cantidad %zu, bytes válidos en última página %zu",
                          proceso->PID, direccion_actual, bytes_a_leer, bytes_validos_ultima_pagina - offset_en_ultima);
                return false;
            }
        }

        // Calcula el puntero de origen en la memoria física de usuario
        void* origen = (char*)espacio_usuario + frame * memoria_config->tam_pagina + desplazamiento;

        // Copia los bytes leídos al buffer destino
        memcpy((char*)buffer + bytes_leidos, origen, bytes_a_leer);

        // Avanza la cantidad de bytes leídos
        bytes_leidos += bytes_a_leer;

        // --- PASAJE DE PÁGINA ---
        // Si bytes_a_leer < (cantidad - bytes_leidos), significa que se leyó hasta el final de la página actual,
        // y el bucle continuará en la siguiente página en la próxima iteración.
    }

    // Actualiza la métrica de lecturas de memoria del proceso
    proceso->metricas->lecturas_memoria++;

    log_debug(logger, "Lectura de %zu bytes en espacio de usuario para PID %d, dirección inicial 0x%zx", cantidad, proceso->PID, direccion);
    return true;
}

/**
 * Escribe 'cantidad' bytes desde 'buffer' en la dirección virtual 'direccion' del proceso.
 * Permite escrituras que crucen el límite de página, siempre que no se exceda el tamaño real del proceso.
 * Devuelve true si la operación fue exitosa, false si hubo error (por ejemplo, si se intenta escribir fuera del rango válido).
 *
 * @param proceso   Puntero al proceso donde se va a escribir.
 * @param direccion Dirección virtual inicial donde se comienza a escribir.
 * @param buffer    Puntero al buffer fuente con los datos a escribir.
 * @param cantidad  Cantidad de bytes a escribir.
 * @return          true si la escritura fue exitosa, false si hubo error.
 */
bool escribir_espacio_usuario(proceso_memoria_t* proceso, size_t direccion, const void* buffer, size_t cantidad) {
    if (!proceso) {
        log_error(logger, "Error al escribir en espacio de usuario: proceso no encontrado");
        return false;
    }

    size_t bytes_escritos = 0;
    while (bytes_escritos < cantidad) {
        size_t direccion_actual = direccion + bytes_escritos;
        int frame, desplazamiento;

        if (traducir_direccion(proceso, direccion_actual, &frame, &desplazamiento) != 0) {
            log_error(logger, "Error al traducir dirección virtual 0x%zx para PID %d", direccion_actual, proceso->PID);
            return false;
        }

        int pagina_virtual = direccion_actual / memoria_config->tam_pagina;
        int ultima_pagina = (proceso->size - 1) / memoria_config->tam_pagina;
        size_t bytes_validos_ultima_pagina = proceso->size % memoria_config->tam_pagina;
        if (bytes_validos_ultima_pagina == 0) bytes_validos_ultima_pagina = memoria_config->tam_pagina;

        size_t bytes_restantes_pagina = memoria_config->tam_pagina - desplazamiento;
        size_t bytes_a_escribir = (cantidad - bytes_escritos < bytes_restantes_pagina) ? (cantidad - bytes_escritos) : bytes_restantes_pagina;

        // Validar que no se escriba fuera del tamaño real del proceso en la última página
        if (pagina_virtual == ultima_pagina) {
            size_t offset_en_ultima = desplazamiento;
            if (offset_en_ultima + bytes_a_escribir > bytes_validos_ultima_pagina) {
                log_error(logger, "Escritura fuera de rango en la última página: PID %d, dirección 0x%zx, cantidad %zu, bytes válidos en última página %zu",
                          proceso->PID, direccion_actual, bytes_a_escribir, bytes_validos_ultima_pagina - offset_en_ultima);
                return false;
            }
        }

        void* destino = (char*)espacio_usuario + frame * memoria_config->tam_pagina + desplazamiento;
        memcpy(destino, (char*)buffer + bytes_escritos, bytes_a_escribir);

        bytes_escritos += bytes_a_escribir;
    }

    // Actualizar métricas
    proceso->metricas->escrituras_memoria++;

    log_debug(logger, "Escritura de %zu bytes en espacio de usuario para PID %d, dirección inicial 0x%zx", cantidad, proceso->PID, direccion);
    return true;
}

/**
 * Escribe 'cantidad' bytes desde 'buffer' en el frame físico especificado con el desplazamiento dado.
 * Esta función trabaja directamente con direcciones físicas (frame + desplazamiento) en lugar de
 * direcciones virtuales, evitando la traducción de direcciones.
 *
 * @param frame         Número de frame físico donde se va a escribir.
 * @param desplazamiento Desplazamiento dentro del frame donde comenzar la escritura.
 * @param buffer        Puntero al buffer fuente con los datos a escribir.
 * @param cantidad      Cantidad de bytes a escribir.
 * @return              true si la escritura fue exitosa, false si hubo error.
 */
bool write_espacio_usuario(int frame, size_t desplazamiento, const void* buffer, size_t cantidad) {
    // Validar que el frame esté dentro del rango válido
    if (frame < 0 || frame >= cantidad_frames) {
        log_error(logger, "Frame fuera de rango: %d (máximo: %zu)", frame, cantidad_frames - 1);
        return false;
    }

    // Validar que el desplazamiento esté dentro del tamaño de página
    if (desplazamiento >= memoria_config->tam_pagina) {
        log_error(logger, "Desplazamiento fuera de rango: %zu (máximo: %d)",
                 desplazamiento, memoria_config->tam_pagina - 1);
        return false;
    }

    // Validar que no se escriba más allá del límite de la página
    if (desplazamiento + cantidad > memoria_config->tam_pagina) {
        log_error(logger, "Escritura excede el límite de página: desplazamiento=%zu, cantidad=%zu, tam_pagina=%d",
                 desplazamiento, cantidad, memoria_config->tam_pagina);
        return false;
    }

    // Validar que el buffer no sea NULL
    if (!buffer) {
        log_error(logger, "Buffer de escritura es NULL");
        return false;
    }

    // Calcular la dirección física de destino
    void* destino = (char*)espacio_usuario + frame * memoria_config->tam_pagina + desplazamiento;

    // Realizar la escritura
    memcpy(destino, buffer, cantidad);

    log_debug(logger, "Escritura directa: frame=%d, desplazamiento=%zu, cantidad=%zu bytes",
             frame, desplazamiento, cantidad);

    return true;
}

/**
 * Lee 'cantidad' bytes desde el frame físico especificado con el desplazamiento dado.
 * Esta función trabaja directamente con direcciones físicas (frame + desplazamiento) en lugar de
 * direcciones virtuales, evitando la traducción de direcciones.
 *
 * @param frame         Número de frame físico donde se va a leer.
 * @param desplazamiento Desplazamiento dentro del frame donde comenzar la lectura.
 * @param buffer        Puntero al buffer destino donde se copiarán los datos leídos.
 * @param cantidad      Cantidad de bytes a leer.
 * @return              true si la lectura fue exitosa, false si hubo error.
 */
bool read_espacio_usuario(int frame, size_t desplazamiento, void* buffer, size_t cantidad) {
    // Validar que el frame esté dentro del rango válido
    if (frame < 0 || frame >= cantidad_frames) {
        log_error(logger, "Frame fuera de rango: %d (máximo: %zu)", frame, cantidad_frames - 1);
        return false;
    }

    // Validar que el desplazamiento esté dentro del tamaño de página
    if (desplazamiento >= memoria_config->tam_pagina) {
        log_error(logger, "Desplazamiento fuera de rango: %zu (máximo: %d)",
                 desplazamiento, memoria_config->tam_pagina - 1);
        return false;
    }

    // Validar que no se lea más allá del límite de la página
    if (desplazamiento + cantidad > memoria_config->tam_pagina) {
        log_error(logger, "Lectura excede el límite de página: desplazamiento=%zu, cantidad=%zu, tam_pagina=%d",
                 desplazamiento, cantidad, memoria_config->tam_pagina);
        return false;
    }

    // Validar que el buffer no sea NULL
    if (!buffer) {
        log_error(logger, "Buffer de lectura es NULL");
        return false;
    }

    // Validar que la cantidad sea válida
    if (cantidad == 0) {
        log_warning(logger, "Cantidad de bytes a leer es 0");
        return true; // No hay nada que leer, pero no es error
    }

    // Calcular la dirección física de origen
    void* origen = (char*)espacio_usuario + frame * memoria_config->tam_pagina + desplazamiento;

    // Realizar la lectura
    memcpy(buffer, origen, cantidad);

    log_debug(logger, "Lectura directa: frame=%d, desplazamiento=%zu, cantidad=%zu bytes",
             frame, desplazamiento, cantidad);

    return true;
}

void inicializar_memoria_usuario() {
    // Inicializar espacio de usuario con ceros
    espacio_usuario = calloc(1, memoria_config->tam_memoria);
    if (!espacio_usuario) {
        log_error(logger, "Error al inicializar el espacio de usuario de memoria");
        exit(EXIT_FAILURE);
    }
    log_debug(logger, "Espacio de usuario de memoria inicializado con tamaño %d bytes", memoria_config->tam_memoria);

    // Inicializar bitmap de frames
    cantidad_frames = memoria_config->tam_memoria / memoria_config->tam_pagina;
    size_t bytes_bitmap = (cantidad_frames + 7) / 8;
    bitmap_frames = bitarray_create_with_mode(calloc(bytes_bitmap, 1), bytes_bitmap, LSB_FIRST);
    log_debug(logger, "Bitmap de frames inicializado con %zu frames", cantidad_frames);

    // Crear el archivo SWAP vacío o truncado
    FILE* swap_file = fopen(memoria_config->path_swapfile, "wb");
    if (!swap_file) {
        log_error(logger, "Error al crear el archivo SWAP en %s", memoria_config->path_swapfile);
        exit(EXIT_FAILURE);
    }
    fclose(swap_file);
    log_debug(logger, "Archivo SWAP creado");

    // Inicializar estructura SWAP
    swapfile = inicializar_swapfile();
    log_debug(logger, "Estructura SWAP inicializada");

    // Inicializar lista de procesos en memoria
    procesos_en_memoria = list_create();
    log_debug(logger, "Lista de procesos en memoria inicializada");
}

// Loggea el estado de las tablas de páginas de todos los procesos en memoria
void loggear_tablas_paginas() {
    log_debug(logger, "----- Estado de las tablas de páginas -----");
    for (int i = 0; i < list_size(procesos_en_memoria); i++) {
        proceso_memoria_t* proceso = list_get(procesos_en_memoria, i);
        log_debug(logger, "PID %d:", proceso->PID);
        int paginas = (proceso->size + memoria_config->tam_pagina - 1) / memoria_config->tam_pagina;
        for (int j = 0; j < paginas; j++) {
            int bits_desplazamiento = (int)log2(memoria_config->tam_pagina);
            direccion_virtual_t dv = descomponer_direccion(
                j * memoria_config->tam_pagina,
                memoria_config->cantidad_niveles,
                memoria_config->entradas_por_tabla,
                bits_desplazamiento
            );
            tabla_pagina_t* tabla = proceso->tabla_raiz;
            for (int nivel = 0; nivel < memoria_config->cantidad_niveles - 1; nivel++) {
                if (!tabla) break;
                tabla = (tabla_pagina_t*)tabla->entradas[dv.entradas[nivel]];
            }
            int idx_final = dv.entradas[memoria_config->cantidad_niveles - 1];
            pagina_t* pagina = (tabla) ? (pagina_t*)tabla->entradas[idx_final] : NULL;
            if (pagina)
                log_debug(logger, "  Página %d -> Frame %d", j, pagina->frame);
            else
                log_debug(logger, "  Página %d -> (no asignada)", j);
            free(dv.entradas);
        }
    }
    log_debug(logger, "------------------------------------------");
}

void loggear_tabla_paginas_PID(int PID) {
    proceso_memoria_t* proceso = buscar_proceso(PID);
    if (!proceso) {
        log_warning(logger, "No se encontró el proceso con PID %d en memoria para loggear su tabla de páginas", PID);
        return;
    }

    int niveles = memoria_config->cantidad_niveles;
    int entradas = memoria_config->entradas_por_tabla;
    int paginas = (proceso->size + memoria_config->tam_pagina - 1) / memoria_config->tam_pagina;

    log_debug(logger, "----- Tabla de páginas de PID %d -----", proceso->PID);

    for (int pagina_virtual = 0; pagina_virtual < paginas; pagina_virtual++) {
        int indices[niveles];
        int resto = pagina_virtual;
        // Calcular los índices de cada nivel para esta página virtual
        for (int nivel = 0; nivel < niveles; nivel++) {
            int exp = niveles - nivel - 1;
            int divisor = (int)pow(entradas, exp);
            indices[nivel] = resto / divisor;
            resto = resto % divisor;
        }

        tabla_pagina_t* tabla = proceso->tabla_raiz;
        void* tabla_ptr = tabla;
        bool tabla_nula = false;
        for (int nivel = 0; nivel < niveles - 1; nivel++) {
            if (!tabla) {
                tabla_nula = true;
                break;
            }
            tabla_ptr = tabla;
            tabla = (tabla_pagina_t*)tabla->entradas[indices[nivel]];
        }
        pagina_t* pagina = NULL;
        if (!tabla_nula && tabla)
            pagina = (pagina_t*)tabla->entradas[indices[niveles - 1]];

        // Armar string de índices
        char indices_str[64] = {0};
        for (int n = 0; n < niveles; n++) {
            char temp[8];
            snprintf(temp, sizeof(temp), "%d ", indices[n]);
            strcat(indices_str, temp);
        }

        log_info(logger, "  Página virtual %d | índices [%s] | tabla=%p | pagina=%p%s",
                 pagina_virtual, indices_str, tabla_ptr, (void*)pagina, pagina ? "" : " (no asignada)");
    }
    log_info(logger, "--------------------------------------");
}

// Loggea el estado del bitmap de frames
void loggear_bitmap() {
    char estado[cantidad_frames + 1];
    for (size_t i = 0; i < cantidad_frames; i++) {
        estado[i] = bitarray_test_bit(bitmap_frames, i) ? '1' : '0';
    }
    estado[cantidad_frames] = '\0';
    log_info(logger, "Bitmap de frames: %s (1=ocupado, 0=libre)", estado);
}

// Loggea el estado del swapfile (lista de PIDs)
void loggear_swapfile() {
    log_info(logger, "----- Estado del swapfile (PIDs en SWAP) -----");
    for (int i = 0; i < list_size(swapfile); i++) {
        int* PID_ptr = list_get(swapfile, i);
        log_info(logger, "  Proceso suspendido: PID %d", *PID_ptr);
    }
    log_info(logger, "----------------------------------------------");
}

// Loggea los procesos en memoria
void loggear_procesos_en_memoria() {
    pthread_mutex_lock(&mutex_procesos_en_memoria);
    log_info(logger, "----- Procesos en memoria -----");
    for (int i = 0; i < list_size(procesos_en_memoria); i++) {
        proceso_memoria_t* proceso = list_get(procesos_en_memoria, i);
        log_info(logger, "  PID: %d", proceso->PID);
    }
    log_info(logger, "--------------------------------");
    pthread_mutex_unlock(&mutex_procesos_en_memoria);
}


// Finalizar un proceso por PID (en memoria o en swap)
void finalizar_proceso_por_PID(int PID) {
    proceso_memoria_t* proceso = buscar_proceso(PID);
    if (proceso) {
        list_remove_element(procesos_en_memoria, proceso);

        int paginas = (proceso->size + memoria_config->tam_pagina - 1) / memoria_config->tam_pagina;
        for (int i = 0; i < paginas; i++) {
            int bits_desplazamiento = (int)log2(memoria_config->tam_pagina);
            direccion_virtual_t dv = descomponer_direccion(
                i * memoria_config->tam_pagina,
                memoria_config->cantidad_niveles,
                memoria_config->entradas_por_tabla,
                bits_desplazamiento
            );
            tabla_pagina_t* tabla = proceso->tabla_raiz;
            for (int nivel = 0; nivel < memoria_config->cantidad_niveles - 1; nivel++) {
                int idx = dv.entradas[nivel];
                if (!tabla) break;
                tabla = (tabla_pagina_t*)tabla->entradas[idx];
            }
            int idx_final = dv.entradas[memoria_config->cantidad_niveles - 1];
            pagina_t* pagina = (tabla) ? (pagina_t*)tabla->entradas[idx_final] : NULL;
            if (pagina) {
                // log_info(logger, "[finalizar_proceso] Liberando PID=%d, página=%d, frame=%d, tabla=%p, pagina=%p", proceso->PID, i, pagina->frame, (void*)tabla, (void*)pagina);
                bitarray_clean_bit(bitmap_frames, pagina->frame);
                free(pagina);
                tabla->entradas[idx_final] = NULL;
            }
            free(dv.entradas);
        }

        // Log mínimo obligatorio: Destrucción de Proceso con métricas
        log_info(logger, "## PID: %d - Proceso Destruido - Métricas - Acc.T.Pag: %d; Inst.Sol.: %d; SWAP: %d; Mem.Prin.: %d; Lec.Mem.: %d; Esc.Mem.: %d",
                         proceso->PID,
                         proceso->metricas->accesos_tablas_paginas,
                         proceso->metricas->instrucciones_solicitadas,
                         proceso->metricas->bajadas_a_swap,
                         proceso->metricas->subidas_a_memoria,
                         proceso->metricas->lecturas_memoria,
                         proceso->metricas->escrituras_memoria);

        liberar_metricas(proceso->metricas);
        free(proceso->tabla_raiz);
        free(proceso->espacio_asignado);
        log_info(logger, "Proceso con PID %d finalizado y recursos liberados", proceso->PID);
        free(proceso);
        return;
    }

    // Si no está en memoria, buscar en swapfile global manualmente
    for (int i = 0; i < list_size(swapfile); i++) {
        void* entry_ptr = list_get(swapfile, i);
        // Asumir que swapfile contiene swap_proc_t* elements
        if (entry_ptr && *((int*)entry_ptr) == PID) {
            list_remove(swapfile, i);
            log_info(logger, "Proceso con PID %d eliminado de SWAP y recursos liberados", PID);
            free(entry_ptr);
            return;
        }
    }
    log_warning(logger, "No se encontró el proceso con PID %d ni en memoria ni en SWAP", PID);
}

/**
 * Lee el contenido completo de una página desde la memoria de usuario.
 *
 * @param frame             Número de frame físico donde está la página.
 * @param buffer_destino    Buffer destino donde se copiará el contenido de la página.
 *                          Debe tener al menos memoria_config->tam_pagina bytes.
 */
void leer_pagina_completa(int frame, void* buffer_destino) {
    void* origen = (char*)espacio_usuario + frame * memoria_config->tam_pagina;
    memcpy(buffer_destino, origen, memoria_config->tam_pagina);
}

/**
 * Escribe el contenido completo de una página en la memoria de usuario.
 *
 * @param frame             Número de frame físico donde está la página.
 * @param buffer_origen     Buffer origen con el contenido a escribir en la página.
 *                          Debe tener al menos memoria_config->tam_pagina bytes.
 */
void actualizar_pagina_completa(int frame, const void* buffer_origen) {
    void* destino = (char*)espacio_usuario + frame * memoria_config->tam_pagina;
    log_debug(logger, "Actualizando frame %d, destino: %p, tamaño: %u",
             frame, destino, memoria_config->tam_pagina);
    memcpy(destino, buffer_origen, memoria_config->tam_pagina);
}

/**
 * Realiza un memory dump del proceso indicado, volcando todo su contenido de memoria
 * a un archivo "<PID>-<TIMESTAMP>.dmp" en el path configurado.
 *
 * @param proceso   Puntero al proceso a dumpear.
 * @return          true si el dump fue exitoso, false si hubo error.
 */
bool memory_dump_proceso(proceso_memoria_t* proceso) {
    if (!proceso) {
        log_error(logger, "No se puede hacer memory dump: proceso NULL");
        return false;
    }

    // Obtener timestamp actual
    time_t now = time(NULL);
    struct tm* tm_info = localtime(&now);
    char timestamp[32];
    strftime(timestamp, sizeof(timestamp), "%Y%m%d%H%M%S", tm_info);

    // Construir path del archivo dump (manejar si dump_path ya tiene barra final)
    char path_dump[512];
    int len = strlen(memoria_config->dump_path);
    if (len > 0 && memoria_config->dump_path[len-1] == '/') {
        snprintf(path_dump, sizeof(path_dump), "%s%d-%s.dmp", memoria_config->dump_path, proceso->PID, timestamp);
    } else {
        snprintf(path_dump, sizeof(path_dump), "%s/%d-%s.dmp", memoria_config->dump_path, proceso->PID, timestamp);
    }

    FILE* f = fopen(path_dump, "wb");
    if (!f) {
        log_error(logger, "No se pudo crear el archivo de memory dump: %s", path_dump);
        return false;
    }

    int paginas = (proceso->size + memoria_config->tam_pagina - 1) / memoria_config->tam_pagina;
    char* buffer = malloc(memoria_config->tam_pagina);

    proceso->metricas->lecturas_memoria += paginas; 

    log_debug(logger, "[DUMP] PID %d - Iniciando dump de %d páginas", proceso->PID, paginas);

    for (int i = 0; i < paginas; i++) {
        int bits_desplazamiento = (int)log2(memoria_config->tam_pagina);
        direccion_virtual_t dv = descomponer_direccion(
            i * memoria_config->tam_pagina,
            memoria_config->cantidad_niveles,
            memoria_config->entradas_por_tabla,
            bits_desplazamiento
        );
        tabla_pagina_t* tabla = proceso->tabla_raiz;
        for (int nivel = 0; nivel < memoria_config->cantidad_niveles - 1; nivel++) {
            int idx = dv.entradas[nivel];
            if (!tabla) break;
            tabla = (tabla_pagina_t*)tabla->entradas[idx];
        }
        int idx_final = dv.entradas[memoria_config->cantidad_niveles - 1];
        pagina_t* pagina = (tabla) ? (pagina_t*)tabla->entradas[idx_final] : NULL;
        if (pagina) {
            leer_pagina_completa(pagina->frame, buffer);
            fwrite(buffer, 1, memoria_config->tam_pagina, f);
        } else {
            log_debug(logger, "[DUMP] PID %d - Página %d no asignada, escribiendo ceros", proceso->PID, i);

            // Si la página no está asignada, escribir ceros
            memset(buffer, 0, memoria_config->tam_pagina);
            fwrite(buffer, 1, memoria_config->tam_pagina, f);
        }
        free(dv.entradas);
    }

    free(buffer);
    fclose(f);

    log_info(logger, "Memory dump de PID %d realizado en %s (%zu bytes)", proceso->PID, path_dump, proceso->size);
    return true;
}

// Loggea el contenido del archivo swap en hexadecimal
void loggear_contenido_swapfile() {
    FILE* f = fopen(memoria_config->path_swapfile, "rb");
    if (!f) {
        log_error(logger, "No se pudo abrir el archivo SWAP para loggear su contenido");
        return;
    }
    fseek(f, 0, SEEK_END);
    long tam = ftell(f);
    rewind(f);

    unsigned char buffer[64];
    long leidos = 0;
    log_info(logger, "Contenido del archivo SWAP (%ld bytes):", tam);
    while (leidos < tam) {
        size_t n = fread(buffer, 1, sizeof(buffer), f);
        char linea[256] = {0};
        for (size_t i = 0; i < n; i++) {
            char byte[4];
            snprintf(byte, sizeof(byte), "%02X ", buffer[i]);
            strcat(linea, byte);
        }
        log_info(logger, "%s", linea);
        leidos += n;
    }
    fclose(f);
}

int obtener_cantidad_paginas(int PID) {
    // Buscar en memoria
    proceso_memoria_t* proceso = buscar_proceso(PID);
    if (proceso)
        return (proceso->size + memoria_config->tam_pagina - 1) / memoria_config->tam_pagina;

    // Buscar en swapfile
    for (int i = 0; i < list_size(swapfile); i++) {
        swap_proc_t* entry = list_get(swapfile, i);
        if (entry->PID == PID)
            return entry->paginas;
    }
    return 0;
}

void loggear_bytes_pagina(const void* pagina, int PID, int numero_pagina, const char* contexto) {
    char bytes_str[64] = {0};
    char ascii_str[32] = {0};
    const unsigned char* bytes = (const unsigned char*)pagina;
    for (int i = 0; i < 20; i++) {
        char byte[4];
        snprintf(byte, sizeof(byte), "%02X ", bytes[i]);
        strcat(bytes_str, byte);
        ascii_str[i] = (bytes[i] >= 32 && bytes[i] <= 126) ? bytes[i] : '.';
    }
    ascii_str[20] = '\0';
    log_info(logger, "[%s] PID=%d Pagina=%d Bytes[0-19]: %s | ASCII: %s", contexto, PID, numero_pagina, bytes_str, ascii_str);
}

bool suspender_proceso_por_PID(int PID) {
    proceso_memoria_t* proceso = buscar_proceso(PID);
    if (!proceso) {
        log_warning(logger, "No se encontró el proceso con PID %d en memoria para suspenderlo", PID);
        return false;
    }
    suspender_proceso(proceso);
    log_debug(logger, "Proceso con PID %d suspendido correctamente", PID);
    return true;
}

bool desuspender_proceso_por_PID(int PID) {
    proceso_memoria_t* proceso = buscar_proceso(PID);
    if (proceso) {
        log_warning(logger, "El proceso con PID %d ya está en memoria, no se puede des-suspender", PID);
        return false;
    }

    // Buscar en swapfile
    for (int i = 0; i < list_size(swapfile); i++) {
        swap_proc_t* entry = list_get(swapfile, i);
        if (entry->PID == PID) {
            proceso_memoria_t* nuevo_proceso = inicializar_proceso(PID, entry->size);
            if (nuevo_proceso) {
                log_trace(logger, "Restaurardo proceso PID %d desde SWAP", PID);
                desuspender_proceso(nuevo_proceso);
                return true;
            } else {
                log_warning(logger, "No se pudo inicializar proceso PID %d para des-suspender - memoria insuficiente", PID);
                return false;
            }
        }
    }
    log_warning(logger, "No se encontró el proceso con PID %d ni en memoria ni en SWAP para des-suspenderlo", PID);
    return false;
}

bool memory_dump_proceso_por_PID(int PID) {
    proceso_memoria_t* proceso = buscar_proceso(PID);
    if (!proceso) {
        log_warning(logger, "No se encontró el proceso con PID %d en memoria para hacer memory dump", PID);
        return false;
    }
    return memory_dump_proceso(proceso);
}
