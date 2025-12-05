#include "worker_struct.h"

// Helper para obtener query_id de forma segura (protección contra race conditions)
// Usa volatile para evitar optimizaciones del compilador
// ???
int get_current_query_id() {
    volatile t_worker_query_execution* snapshot = query_actual;
    if (snapshot == NULL) {
        return -1;
    }
    // Doble validación: verificar que el puntero sigue siendo válido
    if (snapshot != query_actual) {
        return -1;
    }
    return snapshot->query_id;
}

// Variables globales del módulo
void* espacio_usuario = NULL;
t_list* filesTags_memoria = NULL;

// Contador global para LRU (incrementa en cada acceso a memoria)
static uint64_t contador_accesos_lru = 0;
static pthread_mutex_t mutex_contador_lru = PTHREAD_MUTEX_INITIALIZER;
t_list* lista_marcos_fisicos_control = NULL;
t_bitarray* bitmap_frames;
size_t cantidad_frames = 0;
int puntero_clock = 0; // Puntero para algoritmo CLOCK-M

// Mutex para proteger estructuras compartidas
pthread_mutex_t mutex_fileTags_memoria = PTHREAD_MUTEX_INITIALIZER;      // Protege filesTags_memoria
pthread_mutex_t mutex_bitmap_frames = PTHREAD_MUTEX_INITIALIZER;         // Protege bitmap_frames
pthread_mutex_t mutex_marcos_control = PTHREAD_MUTEX_INITIALIZER;        // Protege lista_marcos_fisicos_control
pthread_mutex_t mutex_espacio_usuario = PTHREAD_MUTEX_INITIALIZER;       // Protege espacio_usuario

void inicializar_memoria(){
    filesTags_memoria = list_create();
    lista_marcos_fisicos_control = list_create();
    inicializar_bitmap_frames();
    for(int i = 0; i < cantidad_frames; i++) {
        marco_fisico_control_t* marco_control = malloc(sizeof(marco_fisico_control_t));
        marco_control->file = NULL;
        marco_control->tag = NULL;
        marco_control->entrada_asociada = NULL;
        list_add(lista_marcos_fisicos_control, marco_control);
    }
    espacio_usuario = malloc(worker_config->tam_memoria);
    memset(espacio_usuario, 0, worker_config->tam_memoria);
}

void finalizar_memoria(){
    // Sincronizar todas las páginas modificadas antes de finalizar
    log_debug(logger, "Sincronizando páginas modificadas antes de finalizar Worker");
    sincronizar_todas_las_paginas_modificadas();

    list_destroy_and_destroy_elements(filesTags_memoria, free);
    list_destroy_and_destroy_elements(lista_marcos_fisicos_control, free);
    free(espacio_usuario);
    bitarray_destroy(bitmap_frames);
}

filesTag_memoria_t* buscar_fileTag(char* file, char* tag) {
    pthread_mutex_lock(&mutex_fileTags_memoria);
    filesTag_memoria_t* resultado = NULL;

    for (int i = 0; i < list_size(filesTags_memoria); i++) {
        filesTag_memoria_t* fileTag = list_get(filesTags_memoria, i);
        if (fileTag && strcmp(fileTag->file, file) == 0 && strcmp(fileTag->tag, tag) == 0) {
            resultado = fileTag;
            break;
        }
    }

    pthread_mutex_unlock(&mutex_fileTags_memoria);
    return resultado;
}

void inicializar_bitmap_frames() {
    cantidad_frames = worker_config->tam_memoria / storage_block_size;
    size_t bytes_bitmap = (cantidad_frames + 7) / 8;
    bitmap_frames = bitarray_create_with_mode(calloc(bytes_bitmap, 1), bytes_bitmap, LSB_FIRST);
}

int contar_frames_libres() {
    pthread_mutex_lock(&mutex_bitmap_frames);
    int libres = 0;
    for(int i = 0; i < cantidad_frames; i++)
        if(!bitarray_test_bit(bitmap_frames, i)) libres++;
    pthread_mutex_unlock(&mutex_bitmap_frames);
    return libres;
}

int* reservar_frames_libres(int cantidad) {
    pthread_mutex_lock(&mutex_bitmap_frames);

    int* frames = malloc(sizeof(int) * cantidad);
    int encontrados = 0;
    for(int i = 0; i < cantidad_frames && encontrados < cantidad; i++) {
        if (!bitarray_test_bit(bitmap_frames, i)) {
            bitarray_set_bit(bitmap_frames, i);
            frames[encontrados++] = i;
        }
    }

    if(encontrados < cantidad) {
        for(int j = 0; j < encontrados; ++j) {
            bitarray_clean_bit(bitmap_frames, frames[j]);
        }
        free (frames);
        pthread_mutex_unlock(&mutex_bitmap_frames);
        return NULL;
    }

    pthread_mutex_unlock(&mutex_bitmap_frames);
    return frames;
}

void liberar_frames_reservados(int* frames_a_liberar, size_t cantidad) {

    if (frames_a_liberar == NULL || cantidad == 0)
        return;

    pthread_mutex_lock(&mutex_bitmap_frames);
    for (size_t i = 0; i < cantidad; i++) {
        int indice_frame = frames_a_liberar[i];

        bitarray_clean_bit(bitmap_frames, indice_frame);
    }
    pthread_mutex_unlock(&mutex_bitmap_frames);

}

filesTag_memoria_t* inicializar_filetag(char* file, char* tag, size_t tamanio_filetag_bytes) {
    log_debug(logger, "[INICIALIZAR FILETAG] Inicializando FileTag: %s:%s de tamaño %zu bytes", file, tag, tamanio_filetag_bytes);

    filesTag_memoria_t* fileTag = malloc(sizeof(filesTag_memoria_t));
    if(fileTag == NULL){
        return NULL;
    }

    fileTag->file = string_duplicate(file);
    fileTag->tag = string_duplicate(tag);
    fileTag->tamanio = tamanio_filetag_bytes;

    size_t cant_Pag = ceil((double)tamanio_filetag_bytes / storage_block_size);

    fileTag->tabla_de_paginas = malloc(cant_Pag * sizeof(tabla_pagina_t));
    if (fileTag->tabla_de_paginas == NULL) {
        log_error(logger, "[INICIALIZAR FILETAG] Error al asignar Tabla de Pagina para %s:%s", file, tag);
        free(fileTag->file);
        free(fileTag->tag);
        free(fileTag);
        return NULL;
    }

    for (size_t i = 0; i < cant_Pag; i++) {
        tabla_pagina_t* entrada = &fileTag->tabla_de_paginas[i];

        entrada->frame = -1;                    // No asignado
        entrada->bit_de_Presencia = false;      // AUSENTE
        entrada->bit_de_Modificacion = false;   // Limpio
        entrada->bit_de_Uso = false;            // No usado
        entrada->ultima_referencia = 0;         // Nunca accedida
        entrada->numero_de_pagina_virtual = i;  // El índice 'i' es el nro de página/bloque lógico
    }

    log_debug(logger, "[INICIALIZAR FILETAG] %s:%s inicializado con %zu páginas.", file, tag, cant_Pag);

    if (filesTags_memoria == NULL) {
        log_error(logger, "[INICIALIZAR FILETAG] ERROR: filesTags_memoria es NULL!");
        free(fileTag->file);
        free(fileTag->tag);
        if (fileTag->tabla_de_paginas) free(fileTag->tabla_de_paginas);
        free(fileTag);
        return NULL;
    }

    pthread_mutex_lock(&mutex_fileTags_memoria);
    list_add(filesTags_memoria, fileTag);
    pthread_mutex_unlock(&mutex_fileTags_memoria);

    return fileTag;
}

/**
 * @brief Redimensiona un FileTag existente en memoria (para TRUNCATE)
 * @param fileTag FileTag a redimensionar
 * @param nuevo_tamanio Nuevo tamaño en bytes
 * @return true si fue exitoso, false en caso contrario
 */
bool redimensionar_filetag(filesTag_memoria_t* fileTag, size_t nuevo_tamanio) {
    if (fileTag == NULL) {
        log_error(logger, "[REDIMENSIONAR FILETAG] FileTag NULL");
        return false;
    }

    log_debug(logger, "[REDIMENSIONAR FILETAG] Redimensionando %s:%s de %zu a %zu bytes",
              fileTag->file, fileTag->tag, fileTag->tamanio, nuevo_tamanio);

    size_t cant_pag_anterior = ceil((double)fileTag->tamanio / storage_block_size);
    size_t cant_pag_nueva = ceil((double)nuevo_tamanio / storage_block_size);

    // Redimensionar tabla de páginas (no necesita mutex porque es local al fileTag)
    fileTag->tabla_de_paginas = realloc(fileTag->tabla_de_paginas, cant_pag_nueva * sizeof(tabla_pagina_t));
    if (fileTag->tabla_de_paginas == NULL && cant_pag_nueva > 0) {
        log_error(logger, "[REDIMENSIONAR FILETAG] Error al redimensionar tabla de páginas para %s:%s",
                  fileTag->file, fileTag->tag);
        return false;
    }

    // Si se aumentó el tamaño, inicializar nuevas páginas
    if (cant_pag_nueva > cant_pag_anterior) {
        for (size_t i = cant_pag_anterior; i < cant_pag_nueva; i++) {
            tabla_pagina_t* entrada = &fileTag->tabla_de_paginas[i];
            entrada->frame = -1;
            entrada->bit_de_Presencia = false;
            entrada->bit_de_Modificacion = false;
            entrada->bit_de_Uso = false;
            entrada->ultima_referencia = 0;
            entrada->numero_de_pagina_virtual = i;
        }
    }
    // Si se redujo el tamaño, liberar frames de páginas que ya no se usan
    else if (cant_pag_nueva < cant_pag_anterior) {
        // CRÍTICO: Proteger acceso a bitmap_frames y lista_marcos_fisicos_control
        pthread_mutex_lock(&mutex_bitmap_frames);
        pthread_mutex_lock(&mutex_marcos_control);

        for (size_t i = cant_pag_nueva; i < cant_pag_anterior; i++) {
            tabla_pagina_t* entrada = &fileTag->tabla_de_paginas[i];
            if (entrada->bit_de_Presencia && entrada->frame >= 0) {
                // Liberar el frame
                bitarray_clean_bit(bitmap_frames, entrada->frame);

                // Limpiar el control del marco físico
                marco_fisico_control_t* marco_control = list_get(lista_marcos_fisicos_control, entrada->frame);
                if (marco_control != NULL) {
                    marco_control->file = NULL;
                    marco_control->tag = NULL;
                    marco_control->entrada_asociada = NULL;
                }

                log_debug(logger, "[REDIMENSIONAR FILETAG] Frame %d liberado para página %zu", entrada->frame, i);
            }
        }

        pthread_mutex_unlock(&mutex_marcos_control);
        pthread_mutex_unlock(&mutex_bitmap_frames);
    }

    fileTag->tamanio = nuevo_tamanio;

    log_debug(logger, "[REDIMENSIONAR FILETAG] %s:%s redimensionado a %zu páginas",
              fileTag->file, fileTag->tag, cant_pag_nueva);

    return true;
}

direccion_fisica_t* traducir_direccion(filesTag_memoria_t* fileTag, int direccion_logica) {
    log_debug(logger, "[TRADUCIR DIRECCION] Traduciendo dirección lógica %d para %s:%s",
              direccion_logica, fileTag->file, fileTag->tag);
    direccion_fisica_t* resultado = malloc(sizeof(direccion_fisica_t));

    if (worker_config) usleep(worker_config->retardo_memoria * 1000);

    // 1. Calcular Número de Página Virtual (Vp) y Desplazamiento
    int nro_pagina_virtual = direccion_logica / storage_block_size;
    int desplazamiento = direccion_logica % storage_block_size;

    // 2. Validar Acceso
    if (nro_pagina_virtual >= fileTag->tamanio / storage_block_size) {
        log_error(logger, "[TRADUCIR DIRECCION] Acceso fuera de rango para %s:%s. Dirección lógica %d. Nro. Pagina: %d",
                  fileTag->file, fileTag->tag, direccion_logica, nro_pagina_virtual);
        resultado->nro_frame = -1;
        resultado->entrada_pagina = NULL;
        return resultado;
    }

    // 3. Obtener la entrada de página y preparar el resultado
    tabla_pagina_t* entrada = &fileTag->tabla_de_paginas[nro_pagina_virtual];
    resultado->entrada_pagina = entrada;
    resultado->desplazamiento = desplazamiento;

    // 4. Verificar Presencia
    if (!entrada->bit_de_Presencia) {
        // LOG OBLIGATORIO: Bloque faltante en Memoria (Memoria Miss)
        int query_id = get_current_query_id();
        if (query_id >= 0) {
            log_info(logger, "Query %d: - Memoria Miss - File: %s - Tag: %s - Pagina: %d",
                    query_id, fileTag->file, fileTag->tag, nro_pagina_virtual);
        }

        log_debug(logger, "[TRADUCIR DIRECCION] Page Fault detectado para %s:%s, Página %d",
                    fileTag->file, fileTag->tag, nro_pagina_virtual);

        // Llama al manejador para resolver el fallo.
        int frame_asignado = manejar_page_fault(fileTag, entrada);

        // El manejador se encarga de que la página ya esté en memoria.
        resultado->nro_frame = frame_asignado;

        // El resto de los bits ya fueron actualizados por manejar_page_fault
        return resultado;
    }

    // 5. Traducción Final y Actualización de Bits
    resultado->nro_frame = entrada->frame;

    // LOG OBLIGATORIO: Bloque encontrado en Memoria (Memoria Hit)
    int query_id = get_current_query_id();
    if (query_id >= 0) {
        log_info(logger, "Query %d: - Memoria Hit - File: %s - Tag: %s - Pagina: %d",
                query_id, fileTag->file, fileTag->tag, nro_pagina_virtual);
    }

    // Actualizar Bit de Uso y el contador LRU para CLOCK-M/LRU
    entrada->bit_de_Uso = true;
    pthread_mutex_lock(&mutex_contador_lru);
    entrada->ultima_referencia = ++contador_accesos_lru;
    pthread_mutex_unlock(&mutex_contador_lru);

    return resultado;
}

marco_fisico_control_t* elegir_victima_lru() {
    pthread_mutex_lock(&mutex_marcos_control);

    marco_fisico_control_t* victima_candidata = NULL;
    uint64_t contador_mas_antiguo = UINT64_MAX; // Inicializamos en el valor mas grande

    // LOG DEBUG: Mostrar contadores antes de elegir víctima
    log_debug(logger, "[LRU] === Analizando contadores para elegir víctima ===");
    for (int i = 0; i < cantidad_frames; i++) {
        marco_fisico_control_t* marco = list_get(lista_marcos_fisicos_control, i);
        if (marco->entrada_asociada != NULL) {
            log_debug(logger, "[LRU] Marco %d: %s:%s/Pág:%d | contador=%lu",
                     i, marco->file, marco->tag,
                     marco->entrada_asociada->numero_de_pagina_virtual,
                     (unsigned long)marco->entrada_asociada->ultima_referencia);
        }
    }

    // Iteramos sobre todos los marcos físicos (índices 0 a cantidad_frames - 1)
    for (int i = 0; i < cantidad_frames; i++) {
        // Obtenemos el marco de control.
        marco_fisico_control_t* marco_control = list_get(lista_marcos_fisicos_control, i);

        // Verificamos si el marco está ocupado (asumimos que si entrada_asociada no es NULL, está ocupado)
        if (marco_control->entrada_asociada != NULL) {
            tabla_pagina_t* entrada = marco_control->entrada_asociada;

            // Comparamos el contador de última referencia (menor = más antiguo)
            if (entrada->ultima_referencia < contador_mas_antiguo) {
                contador_mas_antiguo = entrada->ultima_referencia;
                victima_candidata = marco_control;
            }
        }
    }

    if (victima_candidata) {
        log_debug(logger, "[LRU] Víctima seleccionada: %s:%s/Pág:%d (contador=%lu)",
                 victima_candidata->file, victima_candidata->tag,
                 victima_candidata->entrada_asociada->numero_de_pagina_virtual,
                 (unsigned long)victima_candidata->entrada_asociada->ultima_referencia);
    }

    pthread_mutex_unlock(&mutex_marcos_control);

    // Si la memoria está llena, siempre debe retornar una víctima válida.
    return victima_candidata;
}

marco_fisico_control_t* elegir_victima_clock_m() {
    pthread_mutex_lock(&mutex_marcos_control);

    if (cantidad_frames == 0) {
        pthread_mutex_unlock(&mutex_marcos_control);
        return NULL;
    }

    // MOSTRAR ESTADO ANTES DE EJECUTAR CLOCK-M
    log_debug(logger, "=== ESTADO DE PÁGINAS ANTES DE CLOCK-M ===");
    log_debug(logger, "Puntero CLOCK actual: %d", puntero_clock);
    for (int i = 0; i < cantidad_frames; i++) {
        marco_fisico_control_t* marco = list_get(lista_marcos_fisicos_control, i);
        if (marco->entrada_asociada != NULL) {
            tabla_pagina_t* entrada = marco->entrada_asociada;
            log_debug(logger, "Marco %d: %s:%s/Pág:%d | U=%d M=%d | %s",
                     i,
                     marco->file ? marco->file : "NULL",
                     marco->tag ? marco->tag : "NULL",
                     entrada->numero_de_pagina_virtual,
                     entrada->bit_de_Uso ? 1 : 0,
                     entrada->bit_de_Modificacion ? 1 : 0,
                     (i == puntero_clock) ? "<-- PUNTERO" : "");
        } else {
            log_debug(logger, "Marco %d: LIBRE | %s", i, (i == puntero_clock) ? "<-- PUNTERO" : "");
        }
    }
    log_debug(logger, "==========================================");

    int vueltas_completas = 0;
    int posicion_inicial = puntero_clock;

    // PASO 1: Primera vuelta buscando (R=0, M=0) SIN modificar bits
    while (vueltas_completas == 0) {
        marco_fisico_control_t* marco_control = list_get(lista_marcos_fisicos_control, puntero_clock);

        if (marco_control->entrada_asociada != NULL) {
            tabla_pagina_t* entrada = marco_control->entrada_asociada;

            // Buscar R=0, M=0 (sin modificar bits en primera vuelta)
            if (!entrada->bit_de_Uso && !entrada->bit_de_Modificacion) {
                log_debug(logger, "[CLOCK-M] Víctima elegida: marco %d (R=0, M=0) - Primera vuelta", puntero_clock);

                // MOSTRAR ESTADO DESPUÉS DE EJECUTAR CLOCK-M
                log_debug(logger, "=== ESTADO DE PÁGINAS DESPUÉS DE CLOCK-M ===");
                log_debug(logger, "Víctima seleccionada: Marco %d (R=0, M=0)", puntero_clock);
                int nuevo_puntero = (puntero_clock + 1) % cantidad_frames;
                for (int i = 0; i < cantidad_frames; i++) {
                    marco_fisico_control_t* m = list_get(lista_marcos_fisicos_control, i);
                    if (m->entrada_asociada != NULL) {
                        tabla_pagina_t* e = m->entrada_asociada;
                        log_info(logger, "Marco %d: %s:%s/Pág:%d | U=%d M=%d | %s%s",
                                 i,
                                 m->file ? m->file : "NULL",
                                 m->tag ? m->tag : "NULL",
                                 e->numero_de_pagina_virtual,
                                 e->bit_de_Uso ? 1 : 0,
                                 e->bit_de_Modificacion ? 1 : 0,
                                 (i == puntero_clock) ? "<-- VÍCTIMA " : "",
                                 (i == nuevo_puntero) ? "<-- NUEVO PUNTERO" : "");
                    } else {
                        log_debug(logger, "Marco %d: LIBRE | %s%s",
                                 i,
                                 (i == puntero_clock) ? "<-- VÍCTIMA " : "",
                                 (i == nuevo_puntero) ? "<-- NUEVO PUNTERO" : "");
                    }
                }
                log_debug(logger, "============================================");

                puntero_clock = (puntero_clock + 1) % cantidad_frames;
                pthread_mutex_unlock(&mutex_marcos_control);
                return marco_control;
            }
        }

        // Avanzar puntero SIN modificar bits
        puntero_clock = (puntero_clock + 1) % cantidad_frames;

        // Verificar si completamos primera vuelta
        if (puntero_clock == posicion_inicial) {
            vueltas_completas = 1;
            log_debug(logger, "[CLOCK-M] Primera vuelta completa, iniciando Paso 2: buscar R=0,M=1 reseteando bits R");
        }
    }

    // PASO 2: Segunda vuelta buscando (R=0, M=1) MIENTRAS resetea bits R
    while (vueltas_completas == 1) {
        marco_fisico_control_t* marco_control = list_get(lista_marcos_fisicos_control, puntero_clock);

        if (marco_control->entrada_asociada != NULL) {
            tabla_pagina_t* entrada = marco_control->entrada_asociada;

            // Buscar R=0, M=1 (ya existente antes de resetear)
            if (!entrada->bit_de_Uso && entrada->bit_de_Modificacion) {
                log_debug(logger, "[CLOCK-M] Víctima elegida: marco %d (R=0, M=1) - Segunda vuelta", puntero_clock);

                // MOSTRAR ESTADO DESPUÉS DE EJECUTAR CLOCK-M
                log_debug(logger, "=== ESTADO DE PÁGINAS DESPUÉS DE CLOCK-M ===");
                log_debug(logger, "Víctima seleccionada: Marco %d (R=0, M=1)", puntero_clock);
                int nuevo_puntero = (puntero_clock + 1) % cantidad_frames;
                for (int i = 0; i < cantidad_frames; i++) {
                    marco_fisico_control_t* m = list_get(lista_marcos_fisicos_control, i);
                    if (m->entrada_asociada != NULL) {
                        tabla_pagina_t* e = m->entrada_asociada;
                        log_debug(logger, "Marco %d: %s:%s/Pág:%d | U=%d M=%d | %s%s",
                                 i,
                                 m->file ? m->file : "NULL",
                                 m->tag ? m->tag : "NULL",
                                 e->numero_de_pagina_virtual,
                                 e->bit_de_Uso ? 1 : 0,
                                 e->bit_de_Modificacion ? 1 : 0,
                                 (i == puntero_clock) ? "<-- VÍCTIMA " : "",
                                 (i == nuevo_puntero) ? "<-- NUEVO PUNTERO" : "");
                    } else {
                        log_debug(logger, "Marco %d: LIBRE | %s%s",
                                 i,
                                 (i == puntero_clock) ? "<-- VÍCTIMA " : "",
                                 (i == nuevo_puntero) ? "<-- NUEVO PUNTERO" : "");
                    }
                }
                log_debug(logger, "============================================");

                puntero_clock = (puntero_clock + 1) % cantidad_frames;
                pthread_mutex_unlock(&mutex_marcos_control);
                return marco_control;
            }

            // Resetear bit R si está en 1
            if (entrada->bit_de_Uso) {
                entrada->bit_de_Uso = false;
                log_debug(logger, "[CLOCK-M] Reseteando bit de uso del marco %d (Paso 2)", puntero_clock);
            }
        }

        // Avanzar puntero
        puntero_clock = (puntero_clock + 1) % cantidad_frames;

        // Verificar si completamos segunda vuelta
        if (puntero_clock == posicion_inicial) {
            vueltas_completas = 2;
            log_debug(logger, "[CLOCK-M] Segunda vuelta completa, volviendo al Paso 1");
        }
    }

    // PASO 3: Volver al Paso 1 - Buscar (R=0, M=0) nuevamente (ahora todos tienen R=0)
    while (vueltas_completas == 2) {
        marco_fisico_control_t* marco_control = list_get(lista_marcos_fisicos_control, puntero_clock);

        if (marco_control->entrada_asociada != NULL) {
            tabla_pagina_t* entrada = marco_control->entrada_asociada;

            // Buscar R=0, M=0 (debe encontrar porque reseteamos todos los R)
            if (!entrada->bit_de_Uso && !entrada->bit_de_Modificacion) {
                log_debug(logger, "[CLOCK-M] Víctima elegida: marco %d (R=0, M=0) - Tercera vuelta", puntero_clock);

                // MOSTRAR ESTADO DESPUÉS DE EJECUTAR CLOCK-M
                log_debug(logger, "=== ESTADO DE PÁGINAS DESPUÉS DE CLOCK-M ===");
                log_debug(logger, "Víctima seleccionada: Marco %d (R=0, M=0)", puntero_clock);
                int nuevo_puntero = (puntero_clock + 1) % cantidad_frames;
                for (int i = 0; i < cantidad_frames; i++) {
                    marco_fisico_control_t* m = list_get(lista_marcos_fisicos_control, i);
                    if (m->entrada_asociada != NULL) {
                        tabla_pagina_t* e = m->entrada_asociada;
                        log_info(logger, "Marco %d: %s:%s/Pág:%d | U=%d M=%d | %s%s",
                                 i,
                                 m->file ? m->file : "NULL",
                                 m->tag ? m->tag : "NULL",
                                 e->numero_de_pagina_virtual,
                                 e->bit_de_Uso ? 1 : 0,
                                 e->bit_de_Modificacion ? 1 : 0,
                                 (i == puntero_clock) ? "<-- VÍCTIMA " : "",
                                 (i == nuevo_puntero) ? "<-- NUEVO PUNTERO" : "");
                    } else {
                        log_debug(logger, "Marco %d: LIBRE | %s%s",
                                 i,
                                 (i == puntero_clock) ? "<-- VÍCTIMA " : "",
                                 (i == nuevo_puntero) ? "<-- NUEVO PUNTERO" : "");
                    }
                }
                log_debug(logger, "============================================");

                puntero_clock = (puntero_clock + 1) % cantidad_frames;
                pthread_mutex_unlock(&mutex_marcos_control);
                return marco_control;
            }
        }

        // Avanzar puntero
        puntero_clock = (puntero_clock + 1) % cantidad_frames;

        // Verificar si completamos tercera vuelta (no debería pasar)
        if (puntero_clock == posicion_inicial) {
            vueltas_completas = 3;
        }
    }

    // Si llegamos aca, elegir cualquier página como último recurso
    log_debug(logger, "[CLOCK-M] Usando marco %d como último recurso", puntero_clock);

    // MOSTRAR ESTADO DESPUÉS DE EJECUTAR CLOCK-M (último recurso)
    log_debug(logger, "=== ESTADO DE PÁGINAS DESPUÉS DE CLOCK-M ===");
    log_debug(logger, "Víctima seleccionada: Marco %d (ÚLTIMO RECURSO)", puntero_clock);
    int nuevo_puntero = (puntero_clock + 1) % cantidad_frames;
    for (int i = 0; i < cantidad_frames; i++) {
        marco_fisico_control_t* m = list_get(lista_marcos_fisicos_control, i);
        if (m->entrada_asociada != NULL) {
            tabla_pagina_t* e = m->entrada_asociada;
            log_debug(logger, "Marco %d: %s:%s/Pág:%d | U=%d M=%d | %s%s",
                     i,
                     m->file ? m->file : "NULL",
                     m->tag ? m->tag : "NULL",
                     e->numero_de_pagina_virtual,
                     e->bit_de_Uso ? 1 : 0,
                     e->bit_de_Modificacion ? 1 : 0,
                     (i == puntero_clock) ? "<-- VÍCTIMA " : "",
                     (i == nuevo_puntero) ? "<-- NUEVO PUNTERO" : "");
        } else {
            log_debug(logger, "Marco %d: LIBRE | %s%s",
                     i,
                     (i == puntero_clock) ? "<-- VÍCTIMA " : "",
                     (i == nuevo_puntero) ? "<-- NUEVO PUNTERO" : "");
        }
    }
    log_debug(logger, "============================================");

    marco_fisico_control_t* marco_control = list_get(lista_marcos_fisicos_control, puntero_clock);
    puntero_clock = (puntero_clock + 1) % cantidad_frames;
    pthread_mutex_unlock(&mutex_marcos_control);
    return marco_control;
}

bool escribir_pagina_modificada_storage(marco_fisico_control_t* marco_victima) {
    extern int socketStorage;

    if (!marco_victima || !marco_victima->entrada_asociada) {
        log_error(logger, "[ESCRIBIR PAGINA] Marco víctima inválido");
        return false;
    }

    if (!query_actual) {
        log_error(logger, "[ESCRIBIR PAGINA] No hay query actual en ejecución");
        return false;
    }

    tabla_pagina_t* entrada = marco_victima->entrada_asociada;

    log_debug(logger, "[ESCRIBIR PAGINA] Escribiendo página modificada %d de %s:%s desde marco %d",
              entrada->numero_de_pagina_virtual, marco_victima->file, marco_victima->tag, entrada->frame);

    // Crear estructura para enviar datos al Storage
    t_storage_write write_request;
    write_request.query_id = query_actual->query_id;
    write_request.archivo = marco_victima->file;
    write_request.tag = marco_victima->tag;
    write_request.numero_bloque = entrada->numero_de_pagina_virtual;

    // Copiar los datos del frame al payload
    char* datos_pagina = malloc(storage_block_size);

    pthread_mutex_lock(&mutex_espacio_usuario);
    // Simular retardo por acceso a memoria (ms)
    if (worker_config) usleep(worker_config->retardo_memoria * 1000);
    void* direccion_frame = espacio_usuario + entrada->frame * storage_block_size;
    memcpy(datos_pagina, direccion_frame, storage_block_size);
    pthread_mutex_unlock(&mutex_espacio_usuario);

    write_request.datos = datos_pagina;

    // Serializar la solicitud
    char* payload;
    size_t payload_size;
    serialize_storage_write(&write_request, &payload, &payload_size);

    // Crear y enviar packet
    t_packet* packet = create_packet(STORAGE_WRITE, payload_size, payload, NULL);

    bool exito = false;
    if (send_packet(socketStorage, packet)) {
        // Esperar respuesta del Storage
        t_packet* respuesta = malloc(sizeof(t_packet));
        if (recv_packet(socketStorage, respuesta)) {
            if (respuesta->op_code == OK) {
                log_debug(logger, "[ESCRIBIR PAGINA] Página %d de %s:%s escrita exitosamente al Storage",
                         entrada->numero_de_pagina_virtual, marco_victima->file, marco_victima->tag);
                exito = true;
            } else {
                log_error(logger, "[ESCRIBIR PAGINA] Error en respuesta del Storage: op_code=%d",
                         respuesta->op_code);
            }
            if (respuesta->payload) free(respuesta->payload);
        } else {
            log_error(logger, "[ESCRIBIR PAGINA] Error al recibir respuesta del Storage");
        }
        free(respuesta);
    } else {
        log_error(logger, "[ESCRIBIR PAGINA] Error al enviar solicitud al Storage");
    }

    // Limpiar memoria
    free(datos_pagina);
    free(payload);
    destroy_packet(packet);

    return exito;
}

// Resuelve el Page Fault. Retorna el índice del marco asignado (>= 0).
int manejar_page_fault(filesTag_memoria_t* fileTag, tabla_pagina_t* entrada_fallida) {
    // Obtener query_id de forma segura al inicio
    int query_id = get_current_query_id();

    log_debug(logger, "[PAGE FAULT] Manejo de Page Fault para %s:%s, Página %d",
              fileTag->file, fileTag->tag, entrada_fallida->numero_de_pagina_virtual);

    int frame_asignado;

    // 1. OBTENER UN MARCO (Libre o Reemplazo)
    if (contar_frames_libres() > 0) {
        log_debug(logger, "[PAGE FAULT] Hay marcos libres. Asignando uno.");

        int* frame_libre_ptr = reservar_frames_libres(1);
        frame_asignado = frame_libre_ptr[0];
        free(frame_libre_ptr);

        // LOG OBLIGATORIO: Asignar Marco (cuando hay libre)
        if (query_id >= 0) {
            log_info(logger, "Query %d: Se asigna el Marco: %d a la Página: %d perteneciente al - File: %s - Tag: %s",
                    query_id, frame_asignado, entrada_fallida->numero_de_pagina_virtual,
                    fileTag->file, fileTag->tag);
        }

    } else {
        // Elegir algoritmo de reemplazo según configuración
        marco_fisico_control_t* marco_victima = NULL;

        if (strcmp(worker_config->algoritmo_reemplazo, "LRU") == 0) {
            log_debug(logger, "[PAGE FAULT] Memoria llena. Iniciando reemplazo LRU.");
            marco_victima = elegir_victima_lru();
        } else if (strcmp(worker_config->algoritmo_reemplazo, "CLOCK-M") == 0) {
            log_debug(logger, "[PAGE FAULT] Memoria llena. Iniciando reemplazo CLOCK-M.");
            marco_victima = elegir_victima_clock_m();
        } else {
            log_error(logger, "[PAGE FAULT] Algoritmo de reemplazo desconocido: %s", worker_config->algoritmo_reemplazo);
            return -1;
        }

        if (!marco_victima || !marco_victima->entrada_asociada) {
            log_error(logger, "[PAGE FAULT] Error: No se encontró víctima válida para reemplazo");
            return -1; // Error crítico
        }
        frame_asignado = marco_victima->entrada_asociada->frame; // El frame físico a reutilizar

        // LOG OBLIGATORIO: Reemplazo de Página (antes de desalojar)
        if (query_id >= 0) {
            log_info(logger, "## Query %d: Se reemplaza la página %s:%s/%d por la %s:%s/%d",
                    query_id,
                    marco_victima->file, marco_victima->tag, marco_victima->entrada_asociada->numero_de_pagina_virtual,
                    fileTag->file, fileTag->tag, entrada_fallida->numero_de_pagina_virtual);
        }

        // 1.1. IMPACTAR A STORAGE si la víctima estaba MODIFICADA (Dirty Bit = 1)
        tabla_pagina_t* entrada_victima = marco_victima->entrada_asociada;
        if (entrada_victima->bit_de_Modificacion) {
            log_debug(logger, "[PAGE FAULT] La página víctima estaba modificada. Escribiendo en Storage.");

            // Escribir la página modificada al Storage
            if (!escribir_pagina_modificada_storage(marco_victima)) {
                log_error(logger, "[PAGE FAULT] Error al escribir página modificada al Storage");
                return -1; // Error crítico
            }
        }

        // LOG OBLIGATORIO: Liberación de Marco (después de escribir a storage si era necesario)
        if (query_id >= 0) {
            log_info(logger, "Query %d: Se libera el Marco: %d perteneciente al - File: %s - Tag: %s",
                    query_id, frame_asignado, marco_victima->file, marco_victima->tag);
        }

        // 1.2. LIBERAR el marco en la tabla de la víctima (actualizar su tabla)
        entrada_victima->bit_de_Presencia = false;
        entrada_victima->frame = -1; // Desvinculamos el marco

        // 1.3. El bitmap_frames NO se toca, ya que el marco sigue OCUPADO (por la nueva página).
    }

    // 2. CARGAR LA NUEVA PÁGINA (desde Storage)
    cargar_pagina_desde_storage(fileTag, entrada_fallida, frame_asignado);
    log_debug(logger, "[PAGE FAULT] Cargando página desde Storage para %s:%s, Página %d en marco %d",
              fileTag->file, fileTag->tag, entrada_fallida->numero_de_pagina_virtual, frame_asignado);
    if(!cargar_pagina_desde_storage(fileTag, entrada_fallida, frame_asignado)){
        log_error(logger, "[PAGE FAULT] Error al cargar la página desde Storage para %s:%s, Página %d",
                  fileTag->file, fileTag->tag, entrada_fallida->numero_de_pagina_virtual);
        // Liberar el marco asignado previamente
        bitarray_clean_bit(bitmap_frames, frame_asignado);
        return -1; // Indicar error
    }

    // 3. ACTUALIZAR LAS ESTRUCTURAS DE CONTROL DE LA NUEVA PÁGINA
    log_debug(logger, "[PAGE FAULT] Actualizando estructuras de control para %s:%s, Página %d en marco %d",
              fileTag->file, fileTag->tag, entrada_fallida->numero_de_pagina_virtual, frame_asignado);
    // 3.1. Actualizar la ENTRADA DE TABLA de la nueva página (la que falló)
    entrada_fallida->frame = frame_asignado;
    entrada_fallida->bit_de_Presencia = true;
    entrada_fallida->bit_de_Uso = true;                   // Se acaba de usar
    entrada_fallida->bit_de_Modificacion = false;         // Se carga limpia
    pthread_mutex_lock(&mutex_contador_lru);
    entrada_fallida->ultima_referencia = ++contador_accesos_lru;    // Actualizar contador LRU
    pthread_mutex_unlock(&mutex_contador_lru);

    // LOG OBLIGATORIO: Asignar Marco (cuando fue por reemplazo, se logea después de cargar)
    if (query_id >= 0 && contar_frames_libres() == 0) {
        // Este log solo se ejecuta si fue por reemplazo (no hay frames libres)
        log_info(logger, "Query %d: Se asigna el Marco: %d a la Página: %d perteneciente al - File: %s - Tag: %s",
                query_id, frame_asignado, entrada_fallida->numero_de_pagina_virtual,
                fileTag->file, fileTag->tag);
    }

    // 3.2. Actualizar el control del MARCO FÍSICO
    pthread_mutex_lock(&mutex_marcos_control);
    marco_fisico_control_t* marco_control = list_get(lista_marcos_fisicos_control, frame_asignado);
    marco_control->file = fileTag->file;
    marco_control->tag = fileTag->tag;
    marco_control->entrada_asociada = entrada_fallida;
    marco_control->entrada_asociada->numero_de_pagina_virtual = entrada_fallida->numero_de_pagina_virtual;
    pthread_mutex_unlock(&mutex_marcos_control);

    // LOG OBLIGATORIO: Bloque cargado en Memoria (Memoria Add)
    if (query_id >= 0) {
        log_info(logger, "Query %d: - Memoria Add - File: %s - Tag: %s - Pagina: %d - Marco: %d",
                query_id, fileTag->file, fileTag->tag,
                entrada_fallida->numero_de_pagina_virtual, frame_asignado);
    }

    log_debug(logger, "[PAGE FAULT] Página %d de %s:%s cargada en marco %d",
          entrada_fallida->numero_de_pagina_virtual, fileTag->file, fileTag->tag, frame_asignado);

    // MOSTRAR ESTADO FINAL DE LA MEMORIA DESPUÉS DEL REEMPLAZO COMPLETO
    if (query_id >= 0 && contar_frames_libres() == 0) {
        // Solo si fue un reemplazo (no había frames libres)
        log_debug(logger, "=== ESTADO FINAL DE LA MEMORIA ===");
        for (int i = 0; i < cantidad_frames; i++) {
            marco_fisico_control_t* m = list_get(lista_marcos_fisicos_control, i);
            if (m->entrada_asociada != NULL) {
                tabla_pagina_t* e = m->entrada_asociada;
                log_debug(logger, "Marco %d: %s:%s/Pág:%d | U=%d M=%d%s",
                         i,
                         m->file ? m->file : "NULL",
                         m->tag ? m->tag : "NULL",
                         e->numero_de_pagina_virtual,
                         e->bit_de_Uso ? 1 : 0,
                         e->bit_de_Modificacion ? 1 : 0,
                         (i == frame_asignado) ? " | <-- NUEVA PÁGINA" : "");
            } else {
                log_debug(logger, "Marco %d: LIBRE", i);
            }
        }
        log_debug(logger, "==================================");
    }

    return frame_asignado;
}

bool cargar_pagina_desde_storage(filesTag_memoria_t* fileTag, tabla_pagina_t* entrada, int frame_asignado) {
    log_debug(logger, "[CARGAR PAGINA] Cargando página %d de %s:%s en marco %d",
              entrada->numero_de_pagina_virtual, fileTag->file, fileTag->tag, frame_asignado);

    // Solicitar datos de la página al Storage
    extern int socketStorage;

    if (!query_actual) {
        log_error(logger, "[CARGAR PAGINA] No hay query actual en ejecución");
        return false;
    }

    // Crear estructura para solicitar datos específicos de la página
    t_storage_read read_request;
    read_request.query_id = query_actual->query_id;
    read_request.archivo = fileTag->file;
    read_request.tag = fileTag->tag;
    read_request.numero_bloque = entrada->numero_de_pagina_virtual; // El número de página es el número de bloque

    // Serializar la solicitud
    char* payload;
    size_t payload_size;
    serialize_storage_read(&read_request, &payload, &payload_size);

    // Crear y enviar packet
    t_packet* packet = create_packet(STORAGE_READ, payload_size, payload, NULL);

    bool exito = false;
    if (send_packet(socketStorage, packet)) {
        // Esperar respuesta del Storage
        t_packet* respuesta = malloc(sizeof(t_packet));
        if (recv_packet(socketStorage, respuesta)) {
            if (respuesta->op_code == OK && respuesta->payload_size > 0) {
                // Copiar los datos recibidos al frame asignado en el espacio de usuario
                pthread_mutex_lock(&mutex_espacio_usuario);
                // Simular retardo por acceso a memoria (ms)
                if (worker_config) usleep(worker_config->retardo_memoria * 1000);
                void* direccion_frame = espacio_usuario + frame_asignado * storage_block_size;
                memcpy(direccion_frame, respuesta->payload,
                       (respuesta->payload_size > storage_block_size) ? storage_block_size : respuesta->payload_size);
                pthread_mutex_unlock(&mutex_espacio_usuario);

                log_debug(logger, "[CARGAR PAGINA] Página %d de %s:%s cargada exitosamente en marco %d (%zu bytes)",
                         entrada->numero_de_pagina_virtual, fileTag->file, fileTag->tag, frame_asignado, respuesta->payload_size);
                exito = true;
            } else {
                log_error(logger, "[CARGAR PAGINA] Error en respuesta del Storage: op_code=%d, size=%zu",
                         respuesta->op_code, respuesta->payload_size);
            }
            if (respuesta->payload) free(respuesta->payload);
        } else {
            log_error(logger, "[CARGAR PAGINA] Error al recibir respuesta del Storage");
        }
        free(respuesta);
    } else {
        log_error(logger, "[CARGAR PAGINA] Error al enviar solicitud al Storage");
    }

    // Limpiar memoria
    free(payload);
    destroy_packet(packet);

    return exito;
}

bool leer(filesTag_memoria_t* fileTag, int direccion_base, char* buffer, int bytes) {
    log_debug(logger, "[LEER] Leyendo: %d bytes de %s:%s desde dirección base %d",
              bytes, fileTag->file, fileTag->tag, direccion_base);

    int cantidad_paginas = ceil((double)(bytes + (direccion_base % storage_block_size)) / storage_block_size);
    int desplazamiento_inicial = direccion_base % storage_block_size;

    int bytes_restantes = bytes;
    for (int i = 0; i < cantidad_paginas; i++) {
        int pagina_virtual = (direccion_base + i * storage_block_size) / storage_block_size;
        log_debug(logger, "[LEER] Leyendo pagina %d de %s:%s",
                  pagina_virtual, fileTag->file, fileTag->tag);

        direccion_fisica_t* dir_fisica = traducir_direccion(fileTag, direccion_base + i * storage_block_size);
        if (dir_fisica == NULL || dir_fisica->nro_frame == -1) {
            log_error(logger, "[LEER] Error al traducir dirección para %s:%s en iteración %d - Acceso fuera de rango",
                      fileTag->file, fileTag->tag, i);
            if (dir_fisica != NULL) free(dir_fisica);
            return false;
        }

        // LOG OBLIGATORIO: Lectura de Memoria
        int direccion_fisica = dir_fisica->nro_frame * storage_block_size + dir_fisica->desplazamiento;
        int query_id = get_current_query_id();
        if (query_id >= 0) {
            log_info(logger, "Query %d: Acción: LEER - Dirección Física: %d - Valor: (Marco: %d, Offset: %d)",
                    query_id, direccion_fisica, dir_fisica->nro_frame, dir_fisica->desplazamiento);
        }

        int offset = (i == 0) ? desplazamiento_inicial : 0;
        int bytes_a_leer;
        if (i == 0) {
            bytes_a_leer = storage_block_size - desplazamiento_inicial;
            if (bytes_restantes < bytes_a_leer) bytes_a_leer = bytes_restantes;
        } else if (i == cantidad_paginas - 1) {
            bytes_a_leer = bytes_restantes;
        } else {
            bytes_a_leer = storage_block_size;
            if (bytes_restantes < bytes_a_leer) bytes_a_leer = bytes_restantes;
        }

        pthread_mutex_lock(&mutex_espacio_usuario);
        // Simular retardo por acceso a memoria (ms)
        if (worker_config) usleep(worker_config->retardo_memoria * 1000);
        memcpy(buffer + (bytes - bytes_restantes),
               espacio_usuario + dir_fisica->nro_frame * storage_block_size + offset,
               bytes_a_leer);
        pthread_mutex_unlock(&mutex_espacio_usuario);

        bytes_restantes -= bytes_a_leer;

        log_debug(logger, "[LEER] Leído %d bytes del marco %d con offset %d", bytes_a_leer, dir_fisica->nro_frame, offset);
    }
    log_debug(logger, "[LEER] Lectura completada de %s:%s, leido: %s", fileTag->file, fileTag->tag, buffer);
    return true;
}

bool escribir(filesTag_memoria_t* fileTag, int direccion_base, char* datos, int bytes) {
    log_debug(logger, "[ESCRIBIR] Escribiendo: %d bytes en %s:%s desde dirección base %d",
              bytes, fileTag->file, fileTag->tag, direccion_base);

    // MOSTRAR ESTADO ANTES DE ESCRIBIR
    log_debug(logger, "=== ESTADO DE PÁGINAS ANTES DE ESCRIBIR ===");
    pthread_mutex_lock(&mutex_marcos_control);
    for (int i = 0; i < cantidad_frames; i++) {
        marco_fisico_control_t* marco = list_get(lista_marcos_fisicos_control, i);
        if (marco->entrada_asociada != NULL) {
            tabla_pagina_t* entrada = marco->entrada_asociada;
            log_debug(logger, "Marco %d: %s:%s/Pág:%d | U=%d M=%d",
                     i,
                     marco->file ? marco->file : "NULL",
                     marco->tag ? marco->tag : "NULL",
                     entrada->numero_de_pagina_virtual,
                     entrada->bit_de_Uso ? 1 : 0,
                     entrada->bit_de_Modificacion ? 1 : 0);
        } else {
            log_debug(logger, "Marco %d: LIBRE", i);
        }
    }
    pthread_mutex_unlock(&mutex_marcos_control);
    log_debug(logger, "==========================================");
    int cantidad_paginas = ceil((double)(bytes + (direccion_base % storage_block_size)) / storage_block_size);
    int desplazamiento_inicial = direccion_base % storage_block_size;

    int bytes_restantes = bytes;
    for (int i = 0; i < cantidad_paginas; i++) {
        int pagina_virtual = (direccion_base + i * storage_block_size) / storage_block_size;
        log_debug(logger, "[ESCRIBIR] Escribiendo pagina %d de %s:%s",
                  pagina_virtual, fileTag->file, fileTag->tag);

        direccion_fisica_t* dir_fisica = traducir_direccion(fileTag, direccion_base + i * storage_block_size);
        if (dir_fisica == NULL || dir_fisica->nro_frame == -1) {
            log_error(logger, "[ESCRIBIR] Error al traducir dirección para %s:%s en iteración %d - Acceso fuera de rango",
                      fileTag->file, fileTag->tag, i);
            if (dir_fisica != NULL) free(dir_fisica);
            return false;
        }

        // LOG OBLIGATORIO: Escritura de Memoria
        int direccion_fisica = dir_fisica->nro_frame * storage_block_size + dir_fisica->desplazamiento;
        int query_id = get_current_query_id();
        if (query_id >= 0) {
            log_info(logger, "Query %d: Acción: ESCRIBIR - Dirección Física: %d - Valor: %.20s",
                    query_id, direccion_fisica, datos);
        }

        int offset = (i == 0) ? desplazamiento_inicial : 0;
        int bytes_a_escribir;
        if (i == 0) {
            bytes_a_escribir = storage_block_size - desplazamiento_inicial;
            if (bytes_restantes < bytes_a_escribir) bytes_a_escribir = bytes_restantes;
        } else if (i == cantidad_paginas - 1) {
            bytes_a_escribir = bytes_restantes;
        } else {
            bytes_a_escribir = storage_block_size;
            if (bytes_restantes < bytes_a_escribir) bytes_a_escribir = bytes_restantes;
        }

        pthread_mutex_lock(&mutex_espacio_usuario);
        // Simular retardo por acceso a memoria (ms)
        if (worker_config) usleep(worker_config->retardo_memoria * 1000);
        memcpy(espacio_usuario + dir_fisica->nro_frame * storage_block_size + offset,
               datos + (bytes - bytes_restantes), bytes_a_escribir);
        pthread_mutex_unlock(&mutex_espacio_usuario);

        bytes_restantes -= bytes_a_escribir;

        tabla_pagina_t* entrada = &fileTag->tabla_de_paginas[(direccion_base + i * storage_block_size) / storage_block_size];
        entrada->bit_de_Modificacion = true;

        log_debug(logger, "[ESCRIBIR] Escrito %d bytes en marco %d con offset %d", bytes_a_escribir, dir_fisica->nro_frame, offset);
    }


    log_debug(logger, "[ESCRIBIR] Escritura completada en %s:%s", fileTag->file, fileTag->tag);

    // MOSTRAR ESTADO DESPUÉS DE ESCRIBIR
    log_debug(logger, "=== ESTADO DE PÁGINAS DESPUÉS DE ESCRIBIR ===");
    pthread_mutex_lock(&mutex_marcos_control);
    for (int i = 0; i < cantidad_frames; i++) {
        marco_fisico_control_t* marco = list_get(lista_marcos_fisicos_control, i);
        if (marco->entrada_asociada != NULL) {
            tabla_pagina_t* entrada = marco->entrada_asociada;
            log_debug(logger, "Marco %d: %s:%s/Pág:%d | U=%d M=%d",
                     i,
                     marco->file ? marco->file : "NULL",
                     marco->tag ? marco->tag : "NULL",
                     entrada->numero_de_pagina_virtual,
                     entrada->bit_de_Uso ? 1 : 0,
                     entrada->bit_de_Modificacion ? 1 : 0);
        } else {
            log_debug(logger, "Marco %d: LIBRE", i);
        }
    }
    pthread_mutex_unlock(&mutex_marcos_control);
    log_debug(logger, "============================================");
    return true;
}

// ==================== FUNCIONES DE DIAGNÓSTICO ====================

void mostrar_filetags_en_memoria() {
    pthread_mutex_lock(&mutex_fileTags_memoria);
    log_debug(logger, "--- FileTags cargados en memoria ---");
    for (int i = 0; i < list_size(filesTags_memoria); i++) {
        filesTag_memoria_t* ft = list_get(filesTags_memoria, i);
    log_debug(logger, "File: %s | Tag: %s | Tamaño: %zu bytes | Páginas: %zu", ft->file, ft->tag, ft->tamanio, (size_t)ceil((double)ft->tamanio / storage_block_size));
    }
    log_debug(logger, "-----------------------------------");
    pthread_mutex_unlock(&mutex_fileTags_memoria);
}

void mostrar_tabla_paginas_filetag(filesTag_memoria_t* ft) {
    size_t cant_Pag = (size_t)ceil((double)ft->tamanio / storage_block_size);
    log_debug(logger, "Tabla de páginas para File: %s | Tag: %s", ft->file, ft->tag);
    log_debug(logger, "Idx | Frame | Presente | Modificado | Uso | UltimaRef | NroPagVirtual");
    for (size_t i = 0; i < cant_Pag; i++) {
        tabla_pagina_t* entrada = &ft->tabla_de_paginas[i];
    log_debug(logger, "%3zu | %5d | %8s | %10s | %3s | %10ld | %13d",
            i,
            entrada->frame,
            entrada->bit_de_Presencia ? "SI" : "NO",
            entrada->bit_de_Modificacion ? "SI" : "NO",
            entrada->bit_de_Uso ? "SI" : "NO",
            (long)entrada->ultima_referencia,
            entrada->numero_de_pagina_virtual
        );
    }
    log_debug(logger, "-----------------------------------");
}

void mostrar_estado_bitmap() {
    char bitmap_str[cantidad_frames + 1];
    for (size_t i = 0; i < cantidad_frames; i++) {
        bitmap_str[i] = bitarray_test_bit(bitmap_frames, i) ? '1' : '0';
    }
    bitmap_str[cantidad_frames] = '\0';
    log_debug(logger, "Bitmap de frames: %s", bitmap_str);
}

// ==================== FUNCIONES DE SINCRONIZACIÓN ====================

bool escribir_pagina_individual_storage(char* file, char* tag, int numero_pagina, int frame) {
    extern int socketStorage;

    if (!file || !tag) {
        log_error(logger, "[ESCRIBIR PAGINA INDIVIDUAL] Parámetros inválidos");
        return false;
    }

    if (!query_actual) {
        log_error(logger, "[ESCRIBIR PAGINA INDIVIDUAL] No hay query actual en ejecución");
        return false;
    }

    log_debug(logger, "[ESCRIBIR PAGINA INDIVIDUAL] Escribiendo página %d de %s:%s desde marco %d",
              numero_pagina, file, tag, frame);

    // Crear estructura para enviar datos al Storage
    t_storage_write write_request;
    write_request.query_id = query_actual->query_id;
    write_request.archivo = file;
    write_request.tag = tag;
    write_request.numero_bloque = numero_pagina;

    // Copiar los datos del frame al payload
    void* direccion_frame = espacio_usuario + frame * storage_block_size;
    char* datos_pagina = malloc(storage_block_size);
    memcpy(datos_pagina, direccion_frame, storage_block_size);
    write_request.datos = datos_pagina;

    // Serializar la solicitud
    char* payload;
    size_t payload_size;
    serialize_storage_write(&write_request, &payload, &payload_size);

    // Crear y enviar packet
    t_packet* packet = create_packet(STORAGE_WRITE, payload_size, payload, NULL);

    bool exito = false;

    if (send_packet(socketStorage, packet)) {
        // Esperar respuesta del Storage
        t_packet* respuesta = malloc(sizeof(t_packet));
        if (recv_packet(socketStorage, respuesta)) {
            if (respuesta->op_code == OK) {
                log_debug(logger, "[ESCRIBIR PAGINA INDIVIDUAL] Página %d de %s:%s escrita exitosamente",
                         numero_pagina, file, tag);
                exito = true;
            } else {
                log_error(logger, "[ESCRIBIR PAGINA INDIVIDUAL] Error en respuesta del Storage: %d", respuesta->op_code);
            }
            if (respuesta->payload) free(respuesta->payload);
            free(respuesta);
        } else {
            log_error(logger, "[ESCRIBIR PAGINA INDIVIDUAL] Error al recibir respuesta del Storage");
            free(respuesta);
        }
    } else {
        log_error(logger, "[ESCRIBIR PAGINA INDIVIDUAL] Error al enviar WRITE al Storage");
    }

    free(datos_pagina);
    free(payload);
    destroy_packet(packet);

    return exito;
}

void sincronizar_paginas_modificadas(char* file, char* tag) {
    if (!file || !tag) {
        log_error(logger, "Parámetros inválidos para sincronizar páginas modificadas");
        return;
    }

    log_debug(logger, "Sincronizando páginas modificadas para %s:%s", file, tag);

    // Buscar el FileTag en memoria
    filesTag_memoria_t* fileTag = buscar_fileTag(file, tag);
    if (!fileTag) {
        log_debug(logger, "FileTag %s:%s no está en memoria, no hay páginas que sincronizar", file, tag);
        return;
    }

    int paginas_sincronizadas = 0;
    int paginas_totales = (fileTag->tamanio + storage_block_size - 1) / storage_block_size;

    // Recorrer todas las páginas del FileTag
    for (int i = 0; i < paginas_totales; i++) {
        tabla_pagina_t* pagina = &(fileTag->tabla_de_paginas[i]);

        // Si la página está presente y modificada, escribirla a Storage
        if (pagina->bit_de_Presencia && pagina->bit_de_Modificacion) {
            log_debug(logger, "Sincronizando página %d modificada de %s:%s (frame %d)",
                     i, file, tag, pagina->frame);

            escribir_pagina_individual_storage(file, tag, i, pagina->frame);

            // Marcar como no modificada después de escribir
            pagina->bit_de_Modificacion = false;
            paginas_sincronizadas++;
        }
    }

    log_info(logger, "Sincronización completada para %s:%s - %d páginas escritas",
             file, tag, paginas_sincronizadas);
}

void sincronizar_todas_las_paginas_modificadas() {
    log_debug(logger, "Sincronizando todas las páginas modificadas en memoria");

    if (!filesTags_memoria || list_is_empty(filesTags_memoria)) {
        log_debug(logger, "No hay FileTags en memoria para sincronizar");
        return;
    }

    int filetags_sincronizados = 0;

    pthread_mutex_lock(&mutex_fileTags_memoria);

    // Recorrer todos los FileTags en memoria
    for (int i = 0; i < list_size(filesTags_memoria); i++) {
        filesTag_memoria_t* fileTag = list_get(filesTags_memoria, i);
        if (fileTag) {
            // Verificar si tiene páginas modificadas
            bool tiene_modificadas = false;
            int paginas_totales = (fileTag->tamanio + storage_block_size - 1) / storage_block_size;

            for (int j = 0; j < paginas_totales; j++) {
                tabla_pagina_t* pagina = &(fileTag->tabla_de_paginas[j]);
                if (pagina->bit_de_Presencia && pagina->bit_de_Modificacion) {
                    tiene_modificadas = true;
                    break;
                }
            }

            if (tiene_modificadas) {
                sincronizar_paginas_modificadas(fileTag->file, fileTag->tag);
                filetags_sincronizados++;
            }
        }
    }

    pthread_mutex_unlock(&mutex_fileTags_memoria);

    log_info(logger, "Sincronización global completada - %d FileTags sincronizados", filetags_sincronizados);
}
