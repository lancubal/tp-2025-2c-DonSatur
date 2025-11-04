#include "worker_struct.h"

//TODO: FILE:TAGS con tamaño variable (truncate)

char* espacio_usuario = NULL;
t_list* filesTags_memoria = NULL;
t_list* lista_marcos_fisicos_control = NULL;
t_bitarray* bitmap_frames;
size_t cantidad_frames = 0;
// TODO: Cambiar por el tamanio real de pagina recibido en el handshake con storage
int TAMANIO_PAGINA_MOCK = 10;
pthread_mutex_t mutex_fileTags_memoria = PTHREAD_MUTEX_INITIALIZER;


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
    list_destroy_and_destroy_elements(filesTags_memoria, free);
    list_destroy_and_destroy_elements(lista_marcos_fisicos_control, free);
    free(espacio_usuario);
    bitarray_destroy(bitmap_frames);
}

filesTag_memoria_t* buscar_fileTag(char* file, char* tag) {
    bool verificar_mismo_tag(void * ptr) {
        filesTag_memoria_t* fileTag = (filesTag_memoria_t*)ptr;
        return strcmp(fileTag->file, file) == 0 && strcmp(fileTag->tag, tag) == 0;
    }
    pthread_mutex_lock(&mutex_fileTags_memoria);
    filesTag_memoria_t* resultado = (filesTag_memoria_t*)list_find(filesTags_memoria, verificar_mismo_tag);
    pthread_mutex_unlock(&mutex_fileTags_memoria);
    return resultado;
}

void inicializar_bitmap_frames() {
    cantidad_frames = worker_config->tam_memoria / TAMANIO_PAGINA_MOCK;
    size_t bytes_bitmap = (cantidad_frames + 7) / 8;
    bitmap_frames = bitarray_create_with_mode(calloc(bytes_bitmap, 1), bytes_bitmap, LSB_FIRST);
}

int contar_frames_libres() {
    int libres = 0;
    for(int i = 0; i < cantidad_frames; i++)
        if(!bitarray_test_bit(bitmap_frames, i)) libres++;
    return libres;
}

int* reservar_frames_libres(int cantidad) {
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
        return NULL;
    }
    return frames;
}

void liberar_frames_reservados(int* frames_a_liberar, size_t cantidad) {

    if (frames_a_liberar == NULL || cantidad == 0)
        return;

    for (size_t i = 0; i < cantidad; i++) {
        int indice_frame = frames_a_liberar[i];

        bitarray_clean_bit(bitmap_frames, indice_frame);
    }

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

    size_t cant_Pag = ceil((double)tamanio_filetag_bytes / TAMANIO_PAGINA_MOCK);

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

    list_add(filesTags_memoria, fileTag);
    return fileTag;
}

direccion_fisica_t* traducir_direccion(filesTag_memoria_t* fileTag, int direccion_logica) {
    log_debug(logger, "[TRADUCIR DIRECCION] Traduciendo dirección lógica %d para %s:%s",
              direccion_logica, fileTag->file, fileTag->tag);
    direccion_fisica_t* resultado = malloc(sizeof(direccion_fisica_t));

    // 1. Calcular Número de Página Virtual (Vp) y Desplazamiento
    int nro_pagina_virtual = direccion_logica / TAMANIO_PAGINA_MOCK;
    int desplazamiento = direccion_logica % TAMANIO_PAGINA_MOCK;

    // 2. Validar Acceso
    if (nro_pagina_virtual >= fileTag->tamanio / TAMANIO_PAGINA_MOCK) {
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

    // Actualizar Bit de Uso y el timestamp para LRU/CLOCK-M
    entrada->bit_de_Uso = true;
    entrada->ultima_referencia = time(NULL);

    return resultado;
}

marco_fisico_control_t* elegir_victima_lru() {
    marco_fisico_control_t* victima_candidata = NULL;
    time_t tiempo_mas_antiguo = LONG_MAX; // Inicializamos en el valor mas grande

    // Iteramos sobre todos los marcos físicos (índices 0 a cantidad_frames - 1)
    for (int i = 0; i < cantidad_frames; i++) {
        // Obtenemos el marco de control.
        marco_fisico_control_t* marco_control = list_get(lista_marcos_fisicos_control, i);

        // Verificamos si el marco está ocupado (asumimos que si entrada_asociada no es NULL, está ocupado)
        if (marco_control->entrada_asociada != NULL) {
            tabla_pagina_t* entrada = marco_control->entrada_asociada;

            // Comparamos el tiempo de última referencia
            if (entrada->ultima_referencia < tiempo_mas_antiguo) { // siempre la primera va a ser mas chica
                tiempo_mas_antiguo = entrada->ultima_referencia;
                victima_candidata = marco_control;
            }
        }
    }

    // Si la memoria está llena, siempre debe retornar una víctima válida.
    return victima_candidata;
}

// Resuelve el Page Fault. Retorna el índice del marco asignado (>= 0).
int manejar_page_fault(filesTag_memoria_t* fileTag, tabla_pagina_t* entrada_fallida) {
    log_debug(logger, "[PAGE FAULT] Manejo de Page Fault para %s:%s, Página %d",
              fileTag->file, fileTag->tag, entrada_fallida->numero_de_pagina_virtual);

    int frame_asignado;

    // 1. OBTENER UN MARCO (Libre o Reemplazo)
    if (contar_frames_libres() > 0) {
        log_debug(logger, "[PAGE FAULT] Hay marcos libres. Asignando uno.");

        int* frame_libre_ptr = reservar_frames_libres(1);
        frame_asignado = frame_libre_ptr[0];
        free(frame_libre_ptr);

    } else {
        log_debug(logger, "[PAGE FAULT] Memoria llena. Iniciando reemplazo LRU.");

        marco_fisico_control_t* marco_victima = elegir_victima_lru();
        frame_asignado = marco_victima->entrada_asociada->frame; // El frame físico a reutilizar

        // 1.1. IMPACTAR A STORAGE si la víctima estaba MODIFICADA (Dirty Bit = 1)
        tabla_pagina_t* entrada_victima = marco_victima->entrada_asociada;
        if (entrada_victima->bit_de_Modificacion) {
            log_debug(logger, "[PAGE FAULT] La página víctima estaba modificada. Escribiendo en Storage.");
            // TODO: Implementar interacción con Storage para escribir la página modificada
        }

        // 1.2. LIBERAR el marco en la tabla de la víctima (actualizar su tabla)
        entrada_victima->bit_de_Presencia = false;
        entrada_victima->frame = -1; // Desvinculamos el marco

        // 1.3. El bitmap_frames NO se toca, ya que el marco sigue OCUPADO (por la nueva página).
    }

    // 2. CARGAR LA NUEVA PÁGINA (desde Storage)
    // TODO: Implementar la lógica real para solicitar la página al Storage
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
    entrada_fallida->ultima_referencia = time(NULL);    // Actualizar timestamp LRU
    // 3.2. Actualizar el control del MARCO FÍSICO
    marco_fisico_control_t* marco_control = list_get(lista_marcos_fisicos_control, frame_asignado);
    marco_control->file = fileTag->file;
    marco_control->tag = fileTag->tag;
    marco_control->entrada_asociada = entrada_fallida;
    marco_control->entrada_asociada->numero_de_pagina_virtual = entrada_fallida->numero_de_pagina_virtual;
    log_debug(logger, "[PAGE FAULT] Página %d de %s:%s cargada en marco %d",
          entrada_fallida->numero_de_pagina_virtual, fileTag->file, fileTag->tag, frame_asignado);

    return frame_asignado;
}

bool cargar_pagina_desde_storage(filesTag_memoria_t* fileTag, tabla_pagina_t* entrada, int frame_asignado) {
    log_debug(logger, "[CARGAR PAGINA] Cargando página %d de %s:%s en marco %d",
              entrada->numero_de_pagina_virtual, fileTag->file, fileTag->tag, frame_asignado);

    // TODO: Implementar la solicitud real al Storage para obtener los datos de la página
    // Simulación de carga de página desde Storage
    log_debug(logger, "[CARGAR PAGINA] Página %d de %s:%s cargada en marco %d",
              entrada->numero_de_pagina_virtual, fileTag->file, fileTag->tag, frame_asignado);

    return true;
}

bool leer(filesTag_memoria_t* fileTag, int direccion_base, char* buffer, int bytes) {
    log_debug(logger, "[LEER] Leyendo: %d bytes de %s:%s desde dirección base %d",
              bytes, fileTag->file, fileTag->tag, direccion_base);

    int cantidad_paginas = ceil((double)(bytes + (direccion_base % TAMANIO_PAGINA_MOCK)) / TAMANIO_PAGINA_MOCK);
    int desplazamiento_inicial = direccion_base % TAMANIO_PAGINA_MOCK;

    int bytes_restantes = bytes;
    for (int i = 0; i < cantidad_paginas; i++) {
        int pagina_virtual = (direccion_base + i * TAMANIO_PAGINA_MOCK) / TAMANIO_PAGINA_MOCK;
        log_debug(logger, "[LEER] Leyendo pagina %d de %s:%s",
                  pagina_virtual, fileTag->file, fileTag->tag);

        direccion_fisica_t* dir_fisica = traducir_direccion(fileTag, direccion_base + i * TAMANIO_PAGINA_MOCK);
        if (dir_fisica == NULL) {
            log_error(logger, "[LEER] Error al traducir dirección para %s:%s en iteración %d",
                      fileTag->file, fileTag->tag, i);
            return false;
        }
        int offset = (i == 0) ? desplazamiento_inicial : 0;
        int bytes_a_leer;
        if (i == 0) {
            bytes_a_leer = TAMANIO_PAGINA_MOCK - desplazamiento_inicial;
            if (bytes_restantes < bytes_a_leer) bytes_a_leer = bytes_restantes;
        } else if (i == cantidad_paginas - 1) {
            bytes_a_leer = bytes_restantes;
        } else {
            bytes_a_leer = TAMANIO_PAGINA_MOCK;
            if (bytes_restantes < bytes_a_leer) bytes_a_leer = bytes_restantes;
        }
        memcpy(buffer + (bytes - bytes_restantes),
               espacio_usuario + dir_fisica->nro_frame * TAMANIO_PAGINA_MOCK + offset,
               bytes_a_leer);
        bytes_restantes -= bytes_a_leer;

        log_debug(logger, "[LEER] Leído %d bytes del marco %d con offset %d", bytes_a_leer, dir_fisica->nro_frame, offset);
    }
    log_debug(logger, "[LEER] Lectura completada de %s:%s", fileTag->file, fileTag->tag);
    return true;
}

bool escribir(filesTag_memoria_t* fileTag, int direccion_base, char* datos, int bytes) {
    log_debug(logger, "[ESCRIBIR] Escribiendo: %d bytes en %s:%s desde dirección base %d",
              bytes, fileTag->file, fileTag->tag, direccion_base);

    int cantidad_paginas = ceil((double)(bytes + (direccion_base % TAMANIO_PAGINA_MOCK)) / TAMANIO_PAGINA_MOCK);
    int desplazamiento_inicial = direccion_base % TAMANIO_PAGINA_MOCK;

    int bytes_restantes = bytes;
    for (int i = 0; i < cantidad_paginas; i++) {
        int pagina_virtual = (direccion_base + i * TAMANIO_PAGINA_MOCK) / TAMANIO_PAGINA_MOCK;
        log_debug(logger, "[ESCRIBIR] Escribiendo pagina %d de %s:%s",
                  pagina_virtual, fileTag->file, fileTag->tag);

        direccion_fisica_t* dir_fisica = traducir_direccion(fileTag, direccion_base + i * TAMANIO_PAGINA_MOCK);
        if (dir_fisica == NULL) {
            log_error(logger, "[ESCRIBIR] Error al traducir dirección para %s:%s en iteración %d",
                      fileTag->file, fileTag->tag, i);
            return false;
        }
        int offset = (i == 0) ? desplazamiento_inicial : 0;
        int bytes_a_escribir;
        if (i == 0) {
            bytes_a_escribir = TAMANIO_PAGINA_MOCK - desplazamiento_inicial;
            if (bytes_restantes < bytes_a_escribir) bytes_a_escribir = bytes_restantes;
        } else if (i == cantidad_paginas - 1) {
            bytes_a_escribir = bytes_restantes;
        } else {
            bytes_a_escribir = TAMANIO_PAGINA_MOCK;
            if (bytes_restantes < bytes_a_escribir) bytes_a_escribir = bytes_restantes;
        }
        memcpy(espacio_usuario + dir_fisica->nro_frame * TAMANIO_PAGINA_MOCK + offset,
               datos + (bytes - bytes_restantes), bytes_a_escribir);
        bytes_restantes -= bytes_a_escribir;

        tabla_pagina_t* entrada = &fileTag->tabla_de_paginas[(direccion_base + i * TAMANIO_PAGINA_MOCK) / TAMANIO_PAGINA_MOCK];
        entrada->bit_de_Modificacion = true;

        log_debug(logger, "[ESCRIBIR] Escrito %d bytes en marco %d con offset %d", bytes_a_escribir, dir_fisica->nro_frame, offset);
    }


    log_debug(logger, "[ESCRIBIR] Escritura completada en %s:%s", fileTag->file, fileTag->tag);

    return true;
}

// ==================== FUNCIONES DE DIAGNÓSTICO ====================

void mostrar_filetags_en_memoria() {
    log_debug(logger, "--- FileTags cargados en memoria ---");
    for (int i = 0; i < list_size(filesTags_memoria); i++) {
        filesTag_memoria_t* ft = list_get(filesTags_memoria, i);
    log_debug(logger, "File: %s | Tag: %s | Tamaño: %zu bytes | Páginas: %zu", ft->file, ft->tag, ft->tamanio, (size_t)ceil((double)ft->tamanio / TAMANIO_PAGINA_MOCK));
    }
    log_debug(logger, "-----------------------------------");
}

void mostrar_tabla_paginas_filetag(filesTag_memoria_t* ft) {
    size_t cant_Pag = (size_t)ceil((double)ft->tamanio / TAMANIO_PAGINA_MOCK);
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
