/**
 * @file ciclo_de_instruccion.c
 * @brief Implementación del ciclo de instrucciones del Worker
 *
 * Este módulo se encarga de:
 * - Parsing y ejecución de instrucciones de queries
 * - Comunicación con Storage para operaciones de archivos
 * - Notificación al Master de resultados y finalización
 * - Manejo de desalojos durante la ejecución
 */
#include "ciclo_de_instruccion.h"

// Variables globales
bool desalojo_pendiente = false;

// ==================== PARSING DE INSTRUCCIONES ====================

/**
 * @brief Parsea una cadena en formato "archivo:tag" separando ambos componentes
 * @param archivo_tag Cadena en formato "archivo:tag"
 * @param archivo Puntero donde almacenar el nombre del archivo
 * @param tag Puntero donde almacenar el tag
 * @return true si el parsing fue exitoso, false en caso contrario
 */
bool parsear_archivo_tag(char* archivo_tag, char** archivo, char** tag) {
    char** partes = string_split(archivo_tag, ":");

    *archivo = (partes[0] != NULL) ? string_duplicate(partes[0]) : NULL;
    *tag = (partes[1] != NULL) ? string_duplicate(partes[1]) : NULL;

    string_array_destroy(partes);
    return (*archivo != NULL && *tag != NULL);
}

/**
 * @brief Parsea una línea de texto y crea una instrucción correspondiente
 * @param linea Línea de texto con la instrucción
 * @return Puntero a la instrucción creada, NULL si hubo error
 */
t_instruccion* parsear_instruccion(char* linea) {
    char** tokens = string_split(linea, " ");
    if (tokens[0] == NULL) {
        string_array_destroy(tokens);
        return NULL;
    }

    t_instruccion* instruccion = crear_instruccion();

    // Identificar tipo de instrucción
    if (string_equals_ignore_case(tokens[0], "WAIT")) {
        instruccion->tipo = WAIT;
        if (tokens[1] != NULL) {
            instruccion->retardo = atoi(tokens[1]);
        }
    } else if (string_equals_ignore_case(tokens[0], "CREATE")) {
        instruccion->tipo = CREATE;
        if (tokens[1] != NULL) {
            parsear_archivo_tag(tokens[1], &instruccion->archivo, &instruccion->tag);
        }
    } else if (string_equals_ignore_case(tokens[0], "TRUNCATE")) {
        instruccion->tipo = TRUNCATE;
        if (tokens[1] != NULL) {
            parsear_archivo_tag(tokens[1], &instruccion->archivo, &instruccion->tag);
        }
        if (tokens[2] != NULL) {
            instruccion->tamaño = atoi(tokens[2]);
        }
    } else if (string_equals_ignore_case(tokens[0], "WRITE")) {
        instruccion->tipo = WRITE;
        if (tokens[1] != NULL) {
            parsear_archivo_tag(tokens[1], &instruccion->archivo, &instruccion->tag);
        }
        if (tokens[2] != NULL) {
            instruccion->direccion_base = atoi(tokens[2]);
        }
        if (tokens[3] != NULL) {
            instruccion->datos = string_duplicate(tokens[3]);
        }
    } else if (string_equals_ignore_case(tokens[0], "READ")) {
        instruccion->tipo = READ_OP;
        if (tokens[1] != NULL) {
            parsear_archivo_tag(tokens[1], &instruccion->archivo, &instruccion->tag);
        }
        if (tokens[2] != NULL) {
            instruccion->direccion_base = atoi(tokens[2]);
        }
        if (tokens[3] != NULL) {
            instruccion->tamaño = atoi(tokens[3]);
        }
    } else if (string_equals_ignore_case(tokens[0], "TAG")) {
        instruccion->tipo = TAG;
        if (tokens[1] != NULL) {
            parsear_archivo_tag(tokens[1], &instruccion->archivo, &instruccion->tag);
        }
        if (tokens[2] != NULL) {
            parsear_archivo_tag(tokens[2], &instruccion->archivo_destino, &instruccion->tag_destino);
        }
    } else if (string_equals_ignore_case(tokens[0], "COMMIT")) {
        instruccion->tipo = COMMIT;
        if (tokens[1] != NULL) {
            parsear_archivo_tag(tokens[1], &instruccion->archivo, &instruccion->tag);
        }
    } else if (string_equals_ignore_case(tokens[0], "FLUSH")) {
        instruccion->tipo = FLUSH;
        if (tokens[1] != NULL) {
            parsear_archivo_tag(tokens[1], &instruccion->archivo, &instruccion->tag);
        }
    } else if (string_equals_ignore_case(tokens[0], "DELETE")) {
        instruccion->tipo = DELETE;
        if (tokens[1] != NULL) {
            parsear_archivo_tag(tokens[1], &instruccion->archivo, &instruccion->tag);
        }
    } else if (string_equals_ignore_case(tokens[0], "END")) {
        instruccion->tipo = END;
    } else {
        log_error(logger, "Tipo de instrucción desconocida: %s", tokens[0]);
        liberar_instruccion(instruccion);
        string_array_destroy(tokens);
        return NULL;
    }

    string_array_destroy(tokens);
    return instruccion;
}

/**
 * @brief Ejecuta una instrucción específica según su tipo
 * @param instruccion Instrucción a ejecutar
 * @return true si la ejecución fue exitosa, false en caso de error
 */
bool ejecutar_instruccion(t_instruccion* instruccion) {
    if (instruccion == NULL) {
        log_error(logger, "Instrucción NULL recibida");
        return false;
    }

    switch (instruccion->tipo) {
        case WAIT:
            return ejecutar_wait(instruccion);
        case CREATE:
            return ejecutar_create(instruccion);
        case TRUNCATE:
            return ejecutar_truncate(instruccion);
        case WRITE:
            return ejecutar_write(instruccion);
        case READ_OP:
            return ejecutar_read(instruccion);
        case TAG:
            return ejecutar_tag(instruccion);
        case COMMIT:
            return ejecutar_commit(instruccion);
        case FLUSH:
            return ejecutar_flush(instruccion);
        case DELETE:
            return ejecutar_delete(instruccion);
        case END:
            return ejecutar_end(instruccion);
        default:
            log_error(logger, "Tipo de instrucción no reconocido: %d", instruccion->tipo);
            return false;
    }
}

// ==================== IMPLEMENTACIÓN DE INSTRUCCIONES ====================

/**
 * @brief Ejecuta la instrucción WAIT, pausando la ejecución por el tiempo especificado
 * @param instruccion Instrucción WAIT con el retardo en milisegundos
 * @return Siempre retorna true
 */
bool ejecutar_wait(t_instruccion* instruccion) {
    int milisegundos = instruccion->retardo;

    log_debug(logger, "Ejecutando WAIT %d ms", milisegundos);

    usleep(milisegundos * 1000); // usleep usa microsegundos

    return true;
}

/**
 * @brief Ejecuta la instrucción WRITE, escribiendo datos en la dirección especificada
 * @param instruccion Instrucción WRITE con archivo, tag, dirección base y datos
 * @return true si la escritura fue exitosa, false en caso contrario
 */
bool ejecutar_write(t_instruccion* instruccion) {
    extern t_worker_query_execution* query_actual; // Query actual en ejecución

    log_debug(logger, "[EJECUTAR WRITE] Ejecutando WRITE %s:%s %d %s",
             instruccion->archivo, instruccion->tag,
             instruccion->direccion_base, instruccion->datos);

    if (!query_actual) {
        log_error(logger, "[EJECUTAR WRITE] No hay query actual en ejecución");
        return false;
    }

    // Escribir primero en memoria interna del worker
    filesTag_memoria_t* fileTag = buscar_fileTag(instruccion->archivo, instruccion->tag);
    if (fileTag == NULL) {
        log_error(logger, "[EJECUTAR WRITE] FileTag no encontrado en memoria: %s:%s",
                  instruccion->archivo, instruccion->tag);
        return false;
    }

    bool resultado = escribir(fileTag,
                            instruccion->direccion_base,
                            instruccion->datos,
                            strlen(instruccion->datos));

    if (!resultado) {
        log_error(logger, "[EJECUTAR WRITE] Error al escribir en memoria interna");
        return false;
    }

    // Convertir dirección base a número de bloque
    int block_size = obtener_block_size();
    int numero_bloque = direccion_a_bloque(instruccion->direccion_base, block_size);

    // Notificar la escritura al Storage
    if (!notificar_escritura_storage(instruccion->archivo, instruccion->tag,
                                   numero_bloque, query_actual->query_id)) {
        log_error(logger, "[EJECUTAR WRITE] Error al notificar escritura al Storage");
        return false;
    }

    log_debug(logger, "[EJECUTAR WRITE] Escritura completada de %s:%s (bloque %d)",
              instruccion->archivo, instruccion->tag, numero_bloque);
    log_debug(logger, "[EJECUTAR WRITE] Escritura completada de %s:%s (bloque %d)",
              instruccion->archivo, instruccion->tag, numero_bloque);
    return true;
}

/**
 * @brief Ejecuta la instrucción READ, leyendo datos de la dirección especificada
 * @param instruccion Instrucción read con archivo, tag, dirección base y tamaño
 * @return true si la lectura fue exitosa, false en caso contrario
 */
bool ejecutar_read(t_instruccion* instruccion) {
    extern t_worker_query_execution* query_actual; // Query actual en ejecución

    log_debug(logger, "[EJECUTAR READ] Ejecutando READ %s:%s dirección:%d tamaño:%d",
             instruccion->archivo, instruccion->tag,
             instruccion->direccion_base, instruccion->tamaño);

    if (!query_actual) {
        log_error(logger, "[EJECUTAR READ] No hay query actual en ejecución");
        return false;
    }

    // Convertir dirección base a número de página/bloque
    int block_size = obtener_block_size();
    int numero_bloque = direccion_a_bloque(instruccion->direccion_base, block_size);

    log_debug(logger, "[EJECUTAR READ] Convirtiendo dirección %d a bloque %d (block_size=%d)",
             instruccion->direccion_base, numero_bloque, block_size);

    // Primero intentar leer desde memoria interna del worker
    filesTag_memoria_t* fileTag = buscar_fileTag(instruccion->archivo, instruccion->tag);
    if (fileTag != NULL) {
        char* buffer = malloc(instruccion->tamaño + 1);
        if (leer(fileTag, instruccion->direccion_base, buffer, instruccion->tamaño)) {
            log_debug(logger, "[EJECUTAR READ] Datos leídos desde memoria interna");
            buffer[instruccion->tamaño] = '\0';
            bool resultado = enviar_datos_read_master(instruccion->archivo, instruccion->tag, buffer, instruccion->tamaño);
            free(buffer);
            return resultado;
        }
        free(buffer);
    }

    // Si no está en memoria o no se pudo leer, solicitar al Storage
    char* datos_storage = solicitar_datos_read_storage(instruccion->archivo, instruccion->tag,
                                                      numero_bloque, query_actual->query_id);

    log_debug(logger, "[READ CALLER 1] Retorno de solicitar_datos_read_storage: %p", datos_storage);

    if (datos_storage == NULL) {
        log_error(logger, "[EJECUTAR READ] Error al leer del Storage");
        return false;
    }

    log_debug(logger, "[READ CALLER 2] datos_storage válido, verificando contenido...");

    // Verificar que los datos sean válidos antes de usar strlen
    if (datos_storage[0] == '\0') {
        log_debug(logger, "[READ CALLER 3] datos_storage está vacío");
    } else {
        log_debug(logger, "[READ CALLER 4] Primeros caracteres de datos_storage: %.10s", datos_storage);
    }

    // Extraer solo el tamaño solicitado desde la posición correcta dentro del bloque
    log_debug(logger, "[READ CALLER 5] Calculando offset_en_bloque: %d %% %d", instruccion->direccion_base, block_size);
    int offset_en_bloque = instruccion->direccion_base % block_size;
    log_debug(logger, "[READ CALLER 6] offset_en_bloque = %d", offset_en_bloque);

    // Usar el tamaño del bloque completo en lugar de strlen
    // El Storage envía bloques completos de block_size bytes
    extern int obtener_block_size();
    int longitud_bloque = obtener_block_size();

    log_debug(logger, "[READ CALLER 7] Usando tamaño de bloque completo: %d bytes", longitud_bloque);
    log_debug(logger, "[READ CALLER 8] longitud_bloque = %d, offset_en_bloque = %d", longitud_bloque, offset_en_bloque);

    // Validar que el offset no exceda el tamaño del bloque
    if (offset_en_bloque >= longitud_bloque) {
        log_error(logger, "[READ CALLER ERROR] Offset %d excede el tamaño del bloque %d", offset_en_bloque, longitud_bloque);
        free(datos_storage);
        return false;
    }

    int bytes_disponibles = longitud_bloque - offset_en_bloque;
    log_debug(logger, "[READ CALLER 8B] bytes_disponibles = %d", bytes_disponibles);

    int bytes_a_leer = (instruccion->tamaño < bytes_disponibles) ? instruccion->tamaño : bytes_disponibles;

    // Validar que bytes_a_leer sea positivo
    if (bytes_a_leer <= 0) {
        log_error(logger, "[READ CALLER ERROR] bytes_a_leer = %d (no válido)", bytes_a_leer);
        free(datos_storage);
        return false;
    }

    log_debug(logger, "[READ CALLER 9] bytes_a_leer = %d", bytes_a_leer);

    log_debug(logger, "[READ CALLER 10] Malloc de %d bytes para datos_finales", bytes_a_leer + 1);
    char* datos_finales = malloc(bytes_a_leer + 1);
    log_debug(logger, "[READ CALLER 11] Malloc exitoso: %p", datos_finales);

    log_debug(logger, "[READ CALLER 12] Llamando memcpy desde %p + %d", datos_storage, offset_en_bloque);
    memcpy(datos_finales, datos_storage + offset_en_bloque, bytes_a_leer);
    log_debug(logger, "[READ CALLER 13] memcpy exitoso");

    datos_finales[bytes_a_leer] = '\0';
    log_debug(logger, "[READ CALLER 14] Asignación de null terminator exitosa");

    log_debug(logger, "[EJECUTAR READ] Leídos %d bytes del Storage (offset=%d en bloque %d)",
             bytes_a_leer, offset_en_bloque, numero_bloque);

    log_debug(logger, "[READ CALLER 15] Llamando enviar_datos_read_master...");

    // Enviar datos al Master
    bool resultado = enviar_datos_read_master(instruccion->archivo, instruccion->tag, datos_finales, bytes_a_leer);

    log_debug(logger, "[READ CALLER 16] enviar_datos_read_master retornó: %s", resultado ? "true" : "false");

    free(datos_storage);
    free(datos_finales);
    return resultado;
}

/**
 * @brief Ejecuta la instrucción CREATE, solicitando la creación de un archivo en Storage
 * @param instruccion Instrucción CREATE con archivo y tag
 * @return true si la creación fue exitosa, false en caso contrario
 */
bool ejecutar_create(t_instruccion* instruccion) {
    extern t_worker_query_execution* query_actual; // Query actual en ejecución

    log_debug(logger, "[EJECUTAR CREATE] Ejecutando CREATE %s:%s",
             instruccion->archivo, instruccion->tag);

    if (!query_actual) {
        log_error(logger, "[EJECUTAR CREATE] No hay query actual en ejecución");
        return false;
    }

    // Solicito la creacion del archivo y si es exitosa lo agrego a memoria
    if (!solicitar_crear_archivo(instruccion->archivo, instruccion->tag, query_actual->query_id)) {
        log_error(logger, "[EJECUTAR CREATE] Error al crear archivo en Storage");
        return false;
    }

    log_debug(logger, "[EJECUTAR CREATE] Archivo creado exitosamente en Storage: %s:%s",
              instruccion->archivo, instruccion->tag);

    // Inicializar filetag en memoria interna del worker
    inicializar_filetag(instruccion->archivo, instruccion->tag, 0);

    log_debug(logger, "[EJECUTAR CREATE] CREATE completado exitosamente para %s:%s",
              instruccion->archivo, instruccion->tag);
    return true;
}

/**
 * @brief Ejecuta la instrucción TRUNCATE, ajustando el tamaño de un archivo
 * @param instruccion Instrucción TRUNCATE con archivo, tag y nuevo tamaño
 * @return true si el truncate fue exitoso, false en caso contrario
 */
bool ejecutar_truncate(t_instruccion* instruccion) {
    fflush(stdout);  // Forzar flush para debugging
    fflush(stderr);

    log_debug(logger, "Ejecutando TRUNCATE %s:%s %d",
             instruccion->archivo, instruccion->tag, instruccion->tamaño);

    if (get_current_query_id() < 0) {
        log_error(logger, "[EJECUTAR TRUNCATE] No hay query actual en ejecución");
        return false;
    }

    // Primero solicitar el truncate al storage
    bool resultado = solicitar_truncate_archivo(instruccion->archivo, instruccion->tag, instruccion->tamaño, query_actual->query_id);

    if (resultado) {
        // CRÍTICO: Proteger toda la sección de búsqueda/creación/modificación de FileTag
        pthread_mutex_lock(&mutex_fileTags_memoria);

        // Si el truncate fue exitoso en storage, actualizar o crear el FileTag en memoria
        filesTag_memoria_t* fileTag = NULL;

        // Buscar sin liberar el mutex
        for (int i = 0; i < list_size(filesTags_memoria); i++) {
            filesTag_memoria_t* ft = list_get(filesTags_memoria, i);
            if (ft && strcmp(ft->file, instruccion->archivo) == 0 && strcmp(ft->tag, instruccion->tag) == 0) {
                fileTag = ft;
                break;
            }
        }

        if (fileTag != NULL) {
            // FileTag existe - redimensionarlo (ya tenemos el mutex)
            pthread_mutex_unlock(&mutex_fileTags_memoria);

            if (!redimensionar_filetag(fileTag, instruccion->tamaño)) {
                log_error(logger, "[EJECUTAR TRUNCATE] Error al redimensionar FileTag en memoria para %s:%s",
                         instruccion->archivo, instruccion->tag);
                return false;
            }
            log_debug(logger, "[EJECUTAR TRUNCATE] FileTag %s:%s redimensionado exitosamente en memoria a %d bytes",
                     instruccion->archivo, instruccion->tag, instruccion->tamaño);
        } else {
            // FileTag no existe - crearlo (ya tenemos el mutex, inicializar_filetag lo volverá a tomar)
            pthread_mutex_unlock(&mutex_fileTags_memoria);

            fileTag = inicializar_filetag(instruccion->archivo, instruccion->tag, instruccion->tamaño);
            if (fileTag == NULL) {
                log_error(logger, "[EJECUTAR TRUNCATE] Error al crear FileTag en memoria para %s:%s",
                         instruccion->archivo, instruccion->tag);
                return false;
            }
            log_debug(logger, "[EJECUTAR TRUNCATE] FileTag %s:%s creado exitosamente en memoria con %d bytes",
                     instruccion->archivo, instruccion->tag, instruccion->tamaño);
        }
    }

    return resultado;
}

/**
 * @brief Ejecuta la instrucción TAG, copiando un archivo a otro destino
 * @param instruccion Instrucción TAG con archivo origen, tag origen, archivo destino y tag destino
 * @return true si la operación TAG fue exitosa, false en caso contrario
 */
bool ejecutar_tag(t_instruccion* instruccion) {
    log_debug(logger, "Ejecutando TAG %s:%s %s:%s",
             instruccion->archivo, instruccion->tag,
             instruccion->archivo_destino, instruccion->tag_destino);

    // Primero notificar al Storage
    bool resultado = solicitar_tag_archivo(instruccion->archivo, instruccion->tag,
                                         instruccion->archivo_destino, instruccion->tag_destino);

    if (resultado) {
        // Si el TAG fue exitoso en Storage, copiar el FileTag en memoria del worker
        filesTag_memoria_t* fileTag_origen = buscar_fileTag(instruccion->archivo, instruccion->tag);
        int tamanio_a_usar = 0;

        if (fileTag_origen == NULL) {
            // LAZY LOADING: El FileTag origen no está en memoria pero existe en Storage
            // Esto ocurre después de reiniciar el Worker
            log_debug(logger, "[EJECUTAR TAG] FileTag origen %s:%s no está en memoria - creando ambos con tamaño 0 (se ajustará con TRUNCATE posterior)",
                    instruccion->archivo, instruccion->tag);

            // Intentar crear el FileTag origen con tamaño 0
            if (inicializar_filetag(instruccion->archivo, instruccion->tag, 0)) {
                log_debug(logger, "[EJECUTAR TAG] FileTag origen %s:%s creado en memoria con tamaño 0",
                        instruccion->archivo, instruccion->tag);
                fileTag_origen = buscar_fileTag(instruccion->archivo, instruccion->tag);
                tamanio_a_usar = 0;
            } else {
                log_warning(logger, "[EJECUTAR TAG] No se pudo crear FileTag origen %s:%s en memoria - continuando con tamaño 0",
                         instruccion->archivo, instruccion->tag);
                tamanio_a_usar = 0; // Usar tamaño 0 de todas formas
            }
        } else {
            // El origen existe en memoria, usar su tamaño
            tamanio_a_usar = fileTag_origen->tamanio;
        }

        // SIEMPRE crear el FileTag destino si el TAG en Storage fue exitoso
        // Esto es crítico para que las instrucciones posteriores (TRUNCATE, WRITE, etc.) funcionen
        if (inicializar_filetag(instruccion->archivo_destino, instruccion->tag_destino, tamanio_a_usar)) {
            log_debug(logger, "[EJECUTAR TAG] FileTag destino %s:%s creado en memoria (tamaño: %d bytes)",
                     instruccion->archivo_destino, instruccion->tag_destino, tamanio_a_usar);
        } else {
            log_error(logger, "[EJECUTAR TAG] Error CRÍTICO al crear FileTag destino %s:%s en memoria - operaciones posteriores fallarán",
                     instruccion->archivo_destino, instruccion->tag_destino);
        }
    }

    return resultado;
}

/**
 * @brief Ejecuta la instrucción COMMIT, confirmando cambios en Storage
 * @param instruccion Instrucción COMMIT con archivo y tag
 * @return true si el commit fue exitoso, false en caso contrario
 */
bool ejecutar_commit(t_instruccion* instruccion) {
    extern t_worker_query_execution* query_actual;

    log_debug(logger, "Ejecutando COMMIT %s:%s",
             instruccion->archivo, instruccion->tag);

    // Hacer FLUSH implícito antes del COMMIT
    if (!ejecutar_flush(instruccion)) {
        log_error(logger, "Error en FLUSH previo al COMMIT");
        return false;
    }

    bool resultado = solicitar_commit_archivo(instruccion->archivo, instruccion->tag);



    return resultado;
}/**
 * @brief Ejecuta la instrucción FLUSH, volcando cambios pendientes a Storage
 * @param instruccion Instrucción FLUSH con archivo y tag
 * @return true si el flush fue exitoso, false en caso contrario
 */
bool ejecutar_flush(t_instruccion* instruccion) {
    extern t_worker_query_execution* query_actual;

    log_debug(logger, "Ejecutando FLUSH %s:%s",
             instruccion->archivo, instruccion->tag);

    // Sincronizar páginas modificadas antes del FLUSH
    sincronizar_paginas_modificadas(instruccion->archivo, instruccion->tag);

    bool resultado = solicitar_flush_archivo(instruccion->archivo, instruccion->tag);



    return resultado;
}/**
 * @brief Ejecuta la instrucción DELETE, eliminando un archivo en Storage
 * @param instruccion Instrucción DELETE con archivo y tag
 * @return true si la eliminación fue exitosa, false en caso contrario
 */
bool ejecutar_delete(t_instruccion* instruccion) {
    log_debug(logger, "Ejecutando DELETE %s:%s",
             instruccion->archivo, instruccion->tag);

    return solicitar_delete_archivo(instruccion->archivo, instruccion->tag);
}

/**
 * @brief Ejecuta la instrucción END, finalizando la query actual
 * @param instruccion Instrucción END (sin parámetros adicionales)
 * @return true si la notificación de finalización fue exitosa, false en caso contrario
 */
bool ejecutar_end(t_instruccion* instruccion) {
    log_debug(logger, "Ejecutando END - Finalizando query");

    // Sincronizar todas las páginas modificadas antes de terminar
    sincronizar_todas_las_paginas_modificadas();

    // Notificar al Master que la query ha terminado
    bool resultado = notificar_end_query();

    return resultado;
}

/**
 * @brief Lee la siguiente instrucción a ejecutar según el program counter
 * @param query Contexto de ejecución con path del archivo y program counter
 * @return Instrucción parseada o NULL si no hay más instrucciones/error
 */
t_instruccion* leer_siguiente_instruccion(t_worker_query_execution* query) {
    log_debug(logger, "Leyendo instrucción en PC %d del archivo %s",
              query->program_counter, query->path_archivo);

    // Construir la ruta completa usando PATH_QUERIES de la configuración
    char* ruta_completa = malloc(512);
    snprintf(ruta_completa, 512, "%s/%s", worker_config->path_queries, query->path_archivo);

    log_debug(logger, "Intentando abrir archivo: %s", ruta_completa);

    FILE* archivo = fopen(ruta_completa, "r");
    if (archivo == NULL) {
        log_error(logger, "No se pudo abrir el archivo de query: %s", ruta_completa);
        free(ruta_completa);
        return NULL;
    }

    char* linea = NULL;
    size_t len = 0;
    ssize_t read;

    // Avanzar hasta la línea indicada por el PC en query
    for (int i = 0; i < query->program_counter; i++) {
        read = getline(&linea, &len, archivo);
        if (read == -1) {
            free(linea);
            fclose(archivo);
            free(ruta_completa);
            log_debug(logger, "Fin del archivo de query alcanzado antes de la línea PC");
            return NULL;
        }
    }

    // Leer la línea actual (PC)
    read = getline(&linea, &len, archivo);
    if (read == -1) {
        free(linea);
        fclose(archivo);
        free(ruta_completa);
        log_debug(logger, "Fin del archivo de query alcanzado en PC %d", query->program_counter);
        return NULL;
    }

    // Remover el salto de línea al final si existe
    if (read > 0 && linea[read-1] == '\n') {
        linea[read-1] = '\0';
    }

    log_debug(logger, "Línea leída: %s", linea);

    t_instruccion* instruccion = parsear_instruccion(linea);
    free(linea);
    fclose(archivo);
    free(ruta_completa);
    return instruccion;
}

// =================== CICLO DE INSTRUCCIÓN PRINCIPAL ====================

/**
 * @brief Ciclo principal de ejecución de instrucciones con soporte para desalojos
 * @param query Contexto de ejecución con query_id, program_counter y path del archivo
 */
void ciclo_de_instruccion(t_worker_query_execution* query){
    extern bool cancelacion_pendiente;
    extern bool desalojo_pendiente;
    extern pthread_mutex_t mutex_ejecucion;

    while(1){
        // Verificar cancelación ANTES de leer la siguiente instrucción
        pthread_mutex_lock(&mutex_ejecucion);
        bool debe_cancelar = cancelacion_pendiente;
        pthread_mutex_unlock(&mutex_ejecucion);

        if(debe_cancelar) {
            log_debug(logger, "Cancelación detectada ANTES de leer instrucción - terminando query ID %d", query->query_id);
            pthread_mutex_lock(&mutex_ejecucion);
            sincronizar_todas_las_paginas_modificadas();
            cancelacion_pendiente = false;
            pthread_mutex_unlock(&mutex_ejecucion);
            break;
        }

        // Obtener instruccion
        t_instruccion* instruccion = leer_siguiente_instruccion(query);
        if(instruccion == NULL){
            log_debug(logger, "Fin de la ejecución de la query ID %d", query->query_id);
            break;
        }

        // LOG OBLIGATORIO: FETCH - Program Counter e Instrucción
        char* instr_str = instruccion_to_string(instruccion);
        log_info(logger, "## Query %d: FETCH - Program Counter: %d - %s",
                query->query_id, query->program_counter, instr_str);
        free(instr_str);

        // Ejecutar instrucción
        log_debug(logger, "[CICLO] Ejecutando instrucción en PC %d", query->program_counter);
        if(!ejecutar_instruccion(instruccion)){
            log_error(logger, "Error al ejecutar instrucción en PC %d de la query ID %d",
                      query->program_counter, query->query_id);

            // Notificar al Master que la query terminó con error
            char error_msg[256];
            snprintf(error_msg, sizeof(error_msg), "Error al ejecutar instrucción en PC %d", query->program_counter);
            notificar_error_query(error_msg);

            // Marcar que hubo error (NO sincronizar después)
            query->error_ocurrido = true;

            liberar_instruccion(instruccion);
            break;
        }

        // LOG OBLIGATORIO: Instrucción realizada
        char* instr_realizada = instruccion_to_string(instruccion);
        log_info(logger, "## Query %d: - Instrucción realizada: %s", query->query_id, instr_realizada);
        free(instr_realizada);

        log_debug(logger, "[CICLO] Instrucción ejecutada exitosamente, incrementando PC de %d a %d",
                  query->program_counter, query->program_counter + 1);
        query->program_counter++;
        log_debug(logger, "[CICLO] Liberando instrucción");
        liberar_instruccion(instruccion);
        log_debug(logger, "[CICLO] Instrucción liberada, continuando ciclo");

        // Check cancelación pendiente
        pthread_mutex_lock(&mutex_ejecucion);
        if(cancelacion_pendiente){
            log_debug(logger, "Cancelación pendiente - terminando ejecución de la query ID %d", query->query_id);

            // Sincronizar páginas modificadas antes de cancelar
            sincronizar_todas_las_paginas_modificadas();

            cancelacion_pendiente = false;
            pthread_mutex_unlock(&mutex_ejecucion);
            break;
        }

        //Check desalojo pendiente
        if(desalojo_pendiente){
            log_debug(logger, "Desalojo pendiente - pausando ejecución de la query ID %d en PC %d",
                     query->query_id, query->program_counter);
            // Notificar al Master del desalojo con el PC actual
            if(!notificar_desalojo_query(query)){
                log_error(logger, "Error al notificar desalojo de la query ID %d", query->query_id);
            }
            desalojo_pendiente = false;
            pthread_mutex_unlock(&mutex_ejecucion);
            break;
        }
        pthread_mutex_unlock(&mutex_ejecucion);

    }

}

// ==================== FUNCIONES AUXILIARES ====================

/**
 * @brief Convierte una instrucción a string para logging
 * @param instruccion Instrucción a convertir
 * @return String con la representación de la instrucción (debe liberarse)
 */
char* instruccion_to_string(t_instruccion* instruccion) {
    char* buffer = malloc(256);
    switch(instruccion->tipo) {
        case WAIT:
            snprintf(buffer, 256, "WAIT %d", instruccion->retardo);
            break;
        case CREATE:
            snprintf(buffer, 256, "CREATE %s:%s",
                    instruccion->archivo, instruccion->tag);
            break;
        case READ_OP:
            snprintf(buffer, 256, "READ %s:%s %d %d",
                    instruccion->archivo, instruccion->tag,
                    instruccion->direccion_base, instruccion->tamaño);
            break;
        case WRITE:
            snprintf(buffer, 256, "WRITE %s:%s %d %s",
                    instruccion->archivo, instruccion->tag,
                    instruccion->direccion_base, instruccion->datos);
            break;
        case TRUNCATE:
            snprintf(buffer, 256, "TRUNCATE %s:%s %d",
                    instruccion->archivo, instruccion->tag, instruccion->tamaño);
            break;
        case TAG:
            snprintf(buffer, 256, "TAG %s:%s %s:%s",
                    instruccion->archivo, instruccion->tag,
                    instruccion->archivo_destino, instruccion->tag_destino);
            break;
        case COMMIT:
            snprintf(buffer, 256, "COMMIT %s:%s",
                    instruccion->archivo, instruccion->tag);
            break;
        case FLUSH:
            snprintf(buffer, 256, "FLUSH %s:%s",
                    instruccion->archivo, instruccion->tag);
            break;
        case DELETE:
            snprintf(buffer, 256, "DELETE %s:%s",
                    instruccion->archivo, instruccion->tag);
            break;
        case END:
            snprintf(buffer, 256, "END");
            break;
        default:
            snprintf(buffer, 256, "UNKNOWN");
    }
    return buffer;
}

/**
 * @brief Crea e inicializa una nueva estructura de instrucción
 * @return Puntero a la nueva instrucción inicializada
 */
t_instruccion* crear_instruccion() {
    t_instruccion* instruccion = malloc(sizeof(t_instruccion));
    instruccion->tipo = WAIT; // Valor por defecto
    instruccion->archivo = NULL;
    instruccion->tag = NULL;
    instruccion->archivo_destino = NULL;
    instruccion->tag_destino = NULL;
    instruccion->datos = NULL;
    instruccion->direccion_base = 0;
    instruccion->tamaño = 0;
    instruccion->retardo = 0;

    return instruccion;
}

/**
 * @brief Libera la memoria de una instrucción y todos sus campos dinámicos
 * @param instruccion Instrucción a liberar
 */
void liberar_instruccion(t_instruccion* instruccion) {
    if (instruccion == NULL) return;

    if (instruccion->archivo) free(instruccion->archivo);
    if (instruccion->tag) free(instruccion->tag);
    if (instruccion->archivo_destino) free(instruccion->archivo_destino);
    if (instruccion->tag_destino) free(instruccion->tag_destino);
    if (instruccion->datos) free(instruccion->datos);
    free(instruccion);
}

/**
 * @brief Obtiene el nombre string de un tipo de instrucción
 * @param tipo Tipo de instrucción
 * @return String con el nombre de la instrucción o "UNKNOWN" si no es reconocida
 */
char* obtener_nombre_instruccion(t_tipo_instruccion tipo) {
    switch (tipo) {
        case WAIT: return "WAIT";
        case CREATE: return "CREATE";
        case TRUNCATE: return "TRUNCATE";
        case WRITE: return "WRITE";
        case READ_OP: return "READ";
        case TAG: return "TAG";
        case COMMIT: return "COMMIT";
        case FLUSH: return "FLUSH";
        case DELETE: return "DELETE";
        case END: return "END";
        default: return "UNKNOWN";
    }
}

// ==================== FUNCIONES AUXILIARES PARA BLOQUES ====================

/**
 * @brief Convierte una dirección base a número de bloque
 * @param direccion_base Dirección base en bytes
 * @param block_size Tamaño de bloque (128 bytes)
 * @return Número de bloque correspondiente
 */
int direccion_a_bloque(int direccion_base, int block_size) {
    return direccion_base / block_size;
}

/**
 * @brief Convierte un número de bloque a dirección base
 * @param numero_bloque Número del bloque
 * @param block_size Tamaño de bloque (128 bytes)
 * @return Dirección base en bytes
 */
int bloque_a_direccion(int numero_bloque, int block_size) {
    return numero_bloque * block_size;
}

/**
 * @brief Obtiene el tamaño de bloque del storage recibido durante el handshake
 * @return Tamaño del bloque
 */
int obtener_block_size() {
    // Usar el block_size recibido del storage durante el handshake
    // Si no se ha establecido conexión aún, usar valor por defecto
    return storage_block_size > 0 ? storage_block_size : 128;
}

// ==================== COMUNICACIÓN CON STORAGE ====================

/**
 * @brief Solicita la creación de un archivo al Storage
 * @param archivo Nombre del archivo a crear
 * @param tag Tag del archivo
 * @param query_id ID de la query actual
 * @return true si la operación fue exitosa, false en caso contrario
 */
bool solicitar_crear_archivo(char* archivo, char* tag, int query_id) {
    log_debug(logger, "Enviando solicitud CREATE al Storage: %s:%s query_id:%d", archivo, tag, query_id);

    // Crear estructura y serializar
    t_storage_create create_op;
    create_op.query_id = query_id;
    create_op.archivo = archivo;
    create_op.tag = tag;

    char* payload;
    size_t payload_size;
    serialize_storage_create(&create_op, &payload, &payload_size);

    // Crear y enviar packet
    t_packet* packet = create_packet(STORAGE_CREATE, payload_size, payload, NULL);

    extern int socketStorage; // Socket definido en worker_conexion.c
    bool exito = false;

    if (send_packet(socketStorage, packet)) {
        // Esperar respuesta del Storage
        t_packet* respuesta = malloc(sizeof(t_packet));
        if (recv_packet(socketStorage, respuesta)) {
            if (respuesta->op_code == OK) {
                log_debug(logger, "CREATE exitoso en Storage: %s:%s", archivo, tag);
                exito = true;
            } else {
                log_error(logger, "Error en CREATE - Storage respondió: %d", respuesta->op_code);
            }
            free(respuesta->payload);
            free(respuesta);
        } else {
            log_error(logger, "Error al recibir respuesta de CREATE del Storage");
            free(respuesta);
        }
    } else {
        log_error(logger, "Error al enviar CREATE al Storage");
    }

    free(payload);
    destroy_packet(packet);
    return exito;
}

/**
 * @brief Solicita el truncado de un archivo al Storage
 * @param archivo Nombre del archivo a truncar
 * @param tag Tag del archivo
 * @param tamaño Nuevo tamaño del archivo
 * @param query_id ID de la query actual
 * @return true si la operación fue exitosa, false en caso contrario
 */
bool solicitar_truncate_archivo(char* archivo, char* tag, int tamaño, int query_id) {
    log_debug(logger, "Enviando solicitud TRUNCATE al Storage: %s:%s tamaño:%d query_id:%d",
              archivo, tag, tamaño, query_id);

    // Crear estructura y serializar
    t_storage_truncate truncate_op;
    truncate_op.query_id = query_id;
    truncate_op.archivo = archivo;
    truncate_op.tag = tag;
    truncate_op.tamaño = tamaño;

    char* payload;
    size_t payload_size;
    serialize_storage_truncate(&truncate_op, &payload, &payload_size);

    // Crear y enviar packet
    t_packet* packet = create_packet(STORAGE_TRUNCATE, payload_size, payload, NULL);

    extern int socketStorage;
    bool exito = false;

    if (send_packet(socketStorage, packet)) {
        // Esperar respuesta del Storage
        t_packet* respuesta = malloc(sizeof(t_packet));
        if (recv_packet(socketStorage, respuesta)) {
            if (respuesta->op_code == OK) {
                log_debug(logger, "TRUNCATE exitoso en Storage: %s:%s", archivo, tag);
                exito = true;
            } else {
                log_error(logger, "Error en TRUNCATE - Storage respondió: %d", respuesta->op_code);
            }
            free(respuesta->payload);
            free(respuesta);
        } else {
            log_error(logger, "Error al recibir respuesta de TRUNCATE del Storage");
            free(respuesta);
        }
    } else {
        log_error(logger, "Error al enviar TRUNCATE al Storage");
    }

    free(payload);
    destroy_packet(packet);
    return exito;
}

/**
 * @brief Solicita datos específicos del Storage (función de lectura)
 * @param archivo Nombre del archivo del cual leer
 * @param direccion_base Dirección base desde donde leer
 * @param tamaño Cantidad de bytes a leer
 * @return String con los datos leídos o NULL si hubo error
 */
char* solicitar_datos_storage(char* archivo, int direccion_base, int tamaño) {
    log_debug(logger, "Enviando solicitud READ al Storage: %s base:%d tamaño:%d", archivo, direccion_base, tamaño);

    // Crear estructura y serializar (función legacy - usar solicitar_datos_read_storage en su lugar)
    t_storage_read read_op;
    read_op.archivo = archivo;
    read_op.numero_bloque = direccion_a_bloque(direccion_base, obtener_block_size());
    read_op.tag = "default"; // Tag por defecto para compatibilidad
    read_op.query_id = 0; // Query ID por defecto para compatibilidad

    char* payload;
    size_t payload_size;
    serialize_storage_read(&read_op, &payload, &payload_size);

    // Crear y enviar packet
    t_packet* packet = create_packet(STORAGE_READ, payload_size, payload, NULL);

    extern int socketStorage;
    char* datos_resultado = NULL;

    if (send_packet(socketStorage, packet)) {
        // Esperar respuesta del Storage
        t_packet* respuesta = malloc(sizeof(t_packet));
        if (recv_packet(socketStorage, respuesta)) {
            if (respuesta->op_code == OK && respuesta->payload_size > 0) {
                // El Storage devuelve los datos directamente en el payload
                datos_resultado = malloc(respuesta->payload_size + 1);
                memcpy(datos_resultado, respuesta->payload, respuesta->payload_size);
                datos_resultado[respuesta->payload_size] = '\0';

                log_debug(logger, "READ exitoso en Storage - datos recibidos: %s", datos_resultado);
            } else {
                log_error(logger, "Error en READ - Storage respondió: %d", respuesta->op_code);
            }
            free(respuesta->payload);
            free(respuesta);
        } else {
            log_error(logger, "Error al recibir respuesta de READ del Storage");
            free(respuesta);
        }
    } else {
        log_error(logger, "Error al enviar READ al Storage");
    }

    free(payload);
    destroy_packet(packet);
    return datos_resultado;
}

/**
 * @brief Solicita datos específicos del Storage usando número de bloque (función de lectura)
 * @param archivo Nombre del archivo del cual leer
 * @param tag Tag del archivo
 * @param numero_bloque Número del bloque a leer
 * @param query_id ID de la query actual
 * @return String con los datos leídos o NULL si hubo error
 */
char* solicitar_datos_read_storage(char* archivo, char* tag, int numero_bloque, int query_id) {
    log_debug(logger, "Enviando solicitud READ al Storage: %s:%s bloque:%d query_id:%d",
              archivo, tag, numero_bloque, query_id);

    // Crear estructura y serializar para operación por bloques
    t_storage_read read_op;
    read_op.query_id = query_id;
    read_op.archivo = archivo;
    read_op.tag = tag;
    read_op.numero_bloque = numero_bloque;

    char* payload;
    size_t payload_size;
    serialize_storage_read(&read_op, &payload, &payload_size);

    // Crear y enviar packet
    t_packet* packet = create_packet(STORAGE_READ, payload_size, payload, NULL);

    extern int socketStorage;
    char* datos_resultado = NULL;

    if (send_packet(socketStorage, packet)) {
        // Esperar respuesta del Storage con manejo de notificaciones push
        t_packet* respuesta = malloc(sizeof(t_packet));
        bool respuesta_recibida = false;

        // Recibir respuesta del Storage
        log_debug(logger, "[READ DEBUG 1] Llamando recv_packet...");
        if (recv_packet(socketStorage, respuesta)) {
            log_debug(logger, "[READ DEBUG 2] recv_packet exitoso, op_code: %d, payload_size: %zu",
                     respuesta->op_code, respuesta->payload_size);
            if (false) { // STORAGE_LOCK_ACQUIRED removido
                // Notificación push inesperada - ignorar y continuar esperando
                log_warning(logger, "[PUSH FILTER] Ignorando notificación push STORAGE_LOCK_ACQUIRED durante READ");
                if (respuesta->payload) free(respuesta->payload);
                // Continue removido - recv_packet ya maneja esto
            } else if (respuesta->op_code == OK && respuesta->payload_size > 0) {
                // Respuesta correcta al READ
                datos_resultado = malloc(respuesta->payload_size + 1);
                memcpy(datos_resultado, respuesta->payload, respuesta->payload_size);
                datos_resultado[respuesta->payload_size] = '\0';

                log_debug(logger, "READ exitoso en Storage - bloque %d recibido (%zu bytes)",
                         numero_bloque, respuesta->payload_size);
                respuesta_recibida = true;
            } else {
                log_error(logger, "Error en READ - Storage respondió: %d", respuesta->op_code);
                respuesta_recibida = true;
            }

            log_debug(logger, "[READ DEBUG 7] Liberando payload: %p", respuesta->payload);
            if (respuesta->payload) free(respuesta->payload);
            log_debug(logger, "[READ DEBUG 8] Payload liberado");
        } else {
            log_error(logger, "[READ DEBUG ERROR] recv_packet falló");
        }

        if (!respuesta_recibida) {
            log_error(logger, "Error al recibir respuesta de read del Storage");
        }

        log_debug(logger, "[READ DEBUG 9] Liberando respuesta: %p", respuesta);
        free(respuesta);
        log_debug(logger, "[READ DEBUG 10] Respuesta liberada");
    } else {
        log_error(logger, "Error al enviar read al Storage");
    }

    log_debug(logger, "[READ DEBUG 11] Liberando payload y packet");
    free(payload);
    destroy_packet(packet);
    log_debug(logger, "[READ DEBUG 12] Función solicitar_datos_read_storage terminando, retornando: %p", datos_resultado);
    return datos_resultado;
}

/**
 * @brief Notifica una escritura al Storage (por bloques)
 * @param archivo Nombre del archivo donde escribir
 * @param tag Tag del archivo
 * @param numero_bloque Número del bloque donde escribir
 * @param query_id ID de la query actual
 * @return true si la operación fue exitosa, false en caso contrario
 */
bool notificar_escritura_storage(char* archivo, char* tag, int numero_bloque, int query_id) {
    log_debug(logger, "Enviando solicitud WRITE al Storage: %s:%s bloque:%d query_id:%d",
             archivo, tag, numero_bloque, query_id);

    // Obtener los datos reales de la página en memoria
    extern int storage_block_size;
    filesTag_memoria_t* fileTag = buscar_fileTag(archivo, tag);
    if (!fileTag) {
        log_error(logger, "[NOTIFICAR WRITE] FileTag no encontrado: %s:%s", archivo, tag);
        return false;
    }

    // Acceder directamente a la tabla de páginas (SIN llamar traducir_direccion para evitar doble log)
    if (numero_bloque >= fileTag->tamanio / storage_block_size) {
        log_error(logger, "[NOTIFICAR WRITE] Número de bloque %d fuera de rango para %s:%s",
                  numero_bloque, archivo, tag);
        return false;
    }

    usleep(worker_config->retardo_memoria); 
    tabla_pagina_t* entrada = &fileTag->tabla_de_paginas[numero_bloque];

    // Verificar que la página esté en memoria (ya debería estarlo después del WRITE)
    if (!entrada->bit_de_Presencia) {
        log_error(logger, "[NOTIFICAR WRITE] Error: Página %d no está en memoria para %s:%s",
                  numero_bloque, archivo, tag);
        return false;
    }

    int frame = entrada->frame;

    // Leer la página completa desde la memoria del Worker
    extern void* espacio_usuario;
    extern pthread_mutex_t mutex_espacio_usuario;

    char* datos_pagina = malloc(storage_block_size);

    pthread_mutex_lock(&mutex_espacio_usuario);
    void* direccion_frame = espacio_usuario + frame * storage_block_size;
    memcpy(datos_pagina, direccion_frame, storage_block_size);
    pthread_mutex_unlock(&mutex_espacio_usuario);

    // Crear estructura y serializar
    t_storage_write write_op;
    write_op.query_id = query_id;
    write_op.archivo = archivo;
    write_op.tag = tag;
    write_op.numero_bloque = numero_bloque;
    write_op.datos = datos_pagina;

    char* payload;
    size_t payload_size;
    serialize_storage_write(&write_op, &payload, &payload_size);

    // Crear y enviar packet
    t_packet* packet = create_packet(STORAGE_WRITE, payload_size, payload, NULL);

    extern int socketStorage;
    bool exito = false;

    if (send_packet(socketStorage, packet)) {
        // Esperar respuesta del Storage
        t_packet* respuesta = malloc(sizeof(t_packet));
        if (recv_packet(socketStorage, respuesta)) {
            if (respuesta->op_code == OK) {
                log_debug(logger, "WRITE exitoso en Storage: %s:%s", archivo, tag);
                exito = true;
            } else {
                log_error(logger, "Error en WRITE - Storage respondió: %d", respuesta->op_code);
            }
            free(respuesta->payload);
            free(respuesta);
        } else {
            log_error(logger, "Error al recibir respuesta de WRITE del Storage");
            free(respuesta);
        }
    } else {
        log_error(logger, "Error al enviar WRITE al Storage");
    }

    free(payload);
    destroy_packet(packet);
    free(datos_pagina);  // Liberar la memoria de los datos de la página
    return exito;
}

/**
 * @brief Solicita una operación TAG (copia de archivo) al Storage
 * @param archivo_origen Nombre del archivo origen
 * @param tag_origen Tag del archivo origen
 * @param archivo_destino Nombre del archivo destino
 * @param tag_destino Tag del archivo destino
 * @return true si la operación fue exitosa, false en caso contrario
 */
bool solicitar_tag_archivo(char* archivo_origen, char* tag_origen, char* archivo_destino, char* tag_destino) {
    extern t_worker_query_execution* query_actual; // Query actual en ejecución

    if (!query_actual) {
        log_error(logger, "[SOLICITAR TAG] No hay query actual en ejecución");
        return false;
    }

    int query_id = query_actual->query_id;
    log_debug(logger, "Enviando solicitud TAG al Storage: %s:%s -> %s:%s query_id:%d",
             archivo_origen, tag_origen, archivo_destino, tag_destino, query_id);

    // Crear estructura y serializar
    t_storage_tag tag_op;
    tag_op.query_id = query_id;
    tag_op.archivo_origen = archivo_origen;
    tag_op.tag_origen = tag_origen;
    tag_op.archivo_destino = archivo_destino;
    tag_op.tag_destino = tag_destino;

    char* payload;
    size_t payload_size;
    serialize_storage_tag(&tag_op, &payload, &payload_size);

    // Crear y enviar packet
    t_packet* packet = create_packet(STORAGE_TAG, payload_size, payload, NULL);

    extern int socketStorage;
    bool exito = false;

    if (send_packet(socketStorage, packet)) {
        // Esperar respuesta del Storage
        t_packet* respuesta = malloc(sizeof(t_packet));
        if (recv_packet(socketStorage, respuesta)) {
            if (respuesta->op_code == OK) {
                log_debug(logger, "TAG exitoso en Storage: %s:%s -> %s:%s",
                         archivo_origen, tag_origen, archivo_destino, tag_destino);
                exito = true;
            } else {
                log_error(logger, "Error en TAG - Storage respondió: %d", respuesta->op_code);
            }
            free(respuesta->payload);
            free(respuesta);
        } else {
            log_error(logger, "Error al recibir respuesta de TAG del Storage");
            free(respuesta);
        }
    } else {
        log_error(logger, "Error al enviar TAG al Storage");
    }

    free(payload);
    destroy_packet(packet);
    return exito;
}

/**
 * @brief Solicita un FLUSH de archivo al Storage
 * @param archivo Nombre del archivo
 * @param tag Tag del archivo
 * @return true si la operación fue exitosa, false en caso contrario
 */
bool solicitar_flush_archivo(char* archivo, char* tag) {
    extern t_worker_query_execution* query_actual; // Query actual en ejecución

    if (!query_actual) {
        log_error(logger, "[SOLICITAR FLUSH] No hay query actual en ejecución");
        return false;
    }

    int query_id = query_actual->query_id;
    log_debug(logger, "Enviando solicitud FLUSH al Storage: %s:%s query_id:%d", archivo, tag, query_id);

    // Crear estructura y serializar
    t_storage_file_op file_op;
    file_op.query_id = query_id;
    file_op.archivo = archivo;
    file_op.tag = tag;

    char* payload;
    size_t payload_size;
    serialize_storage_file_op(&file_op, &payload, &payload_size);

    // Crear y enviar packet
    t_packet* packet = create_packet(STORAGE_FLUSH, payload_size, payload, NULL);

    extern int socketStorage;
    bool exito = false;

    if (send_packet(socketStorage, packet)) {
        // Esperar respuesta del Storage
        t_packet* respuesta = malloc(sizeof(t_packet));
        if (recv_packet(socketStorage, respuesta)) {
            if (respuesta->op_code == OK) {
                log_debug(logger, "FLUSH exitoso en Storage: %s:%s", archivo, tag);
                exito = true;
            } else {
                log_error(logger, "Error en FLUSH - Storage respondió: %d", respuesta->op_code);
            }
            free(respuesta->payload);
            free(respuesta);
        } else {
            log_error(logger, "Error al recibir respuesta de FLUSH del Storage");
            free(respuesta);
        }
    } else {
        log_error(logger, "Error al enviar FLUSH al Storage");
    }

    free(payload);
    destroy_packet(packet);
    return exito;
}

/**
 * @brief Solicita un COMMIT de archivo al Storage
 * @param archivo Nombre del archivo
 * @param tag Tag del archivo
 * @return true si la operación fue exitosa, false en caso contrario
 */
bool solicitar_commit_archivo(char* archivo, char* tag) {
    extern t_worker_query_execution* query_actual; // Query actual en ejecución

    if (!query_actual) {
        log_error(logger, "[SOLICITAR COMMIT] No hay query actual en ejecución");
        return false;
    }

    int query_id = query_actual->query_id;
    log_debug(logger, "Enviando solicitud COMMIT al Storage: %s:%s query_id:%d", archivo, tag, query_id);

    // Crear estructura y serializar
    t_storage_file_op file_op;
    file_op.query_id = query_id;
    file_op.archivo = archivo;
    file_op.tag = tag;

    char* payload;
    size_t payload_size;
    serialize_storage_file_op(&file_op, &payload, &payload_size);

    // Crear y enviar packet
    t_packet* packet = create_packet(STORAGE_COMMIT, payload_size, payload, NULL);

    extern int socketStorage;
    bool exito = false;

    if (send_packet(socketStorage, packet)) {
        // Esperar respuesta del Storage
        t_packet* respuesta = malloc(sizeof(t_packet));
        if (recv_packet(socketStorage, respuesta)) {
            if (respuesta->op_code == OK) {
                log_debug(logger, "COMMIT exitoso en Storage: %s:%s", archivo, tag);
                exito = true;
            } else {
                log_error(logger, "Error en COMMIT - Storage respondió: %d", respuesta->op_code);
            }
            free(respuesta->payload);
            free(respuesta);
        } else {
            log_error(logger, "Error al recibir respuesta de COMMIT del Storage");
            free(respuesta);
        }
    } else {
        log_error(logger, "Error al enviar COMMIT al Storage");
    }

    free(payload);
    destroy_packet(packet);
    return exito;
}

/**
 * @brief Solicita la eliminación de un archivo al Storage
 * @param archivo Nombre del archivo a eliminar
 * @param tag Tag del archivo
 * @return true si la operación fue exitosa, false en caso contrario
 */
bool solicitar_delete_archivo(char* archivo, char* tag) {
    extern t_worker_query_execution* query_actual; // Query actual en ejecución

    if (!query_actual) {
        log_error(logger, "[SOLICITAR DELETE] No hay query actual en ejecución");
        return false;
    }

    int query_id = query_actual->query_id;
    log_debug(logger, "Enviando solicitud DELETE al Storage: %s:%s query_id:%d", archivo, tag, query_id);

    // Crear estructura y serializar
    t_storage_file_op file_op;
    file_op.query_id = query_id;
    file_op.archivo = archivo;
    file_op.tag = tag;

    char* payload;
    size_t payload_size;
    serialize_storage_file_op(&file_op, &payload, &payload_size);

    // Crear y enviar packet
    t_packet* packet = create_packet(STORAGE_DELETE, payload_size, payload, NULL);

    extern int socketStorage;
    bool exito = false;

    if (send_packet(socketStorage, packet)) {
        // Esperar respuesta del Storage
        t_packet* respuesta = malloc(sizeof(t_packet));
        if (recv_packet(socketStorage, respuesta)) {
            if (respuesta->op_code == OK) {
                log_debug(logger, "DELETE exitoso en Storage: %s:%s", archivo, tag);
                exito = true;
            } else {
                log_error(logger, "Error en DELETE - Storage respondió: %d", respuesta->op_code);
            }
            free(respuesta->payload);
            free(respuesta);
        } else {
            log_error(logger, "Error al recibir respuesta de DELETE del Storage");
            free(respuesta);
        }
    } else {
        log_error(logger, "Error al enviar DELETE al Storage");
    }

    free(payload);
    destroy_packet(packet);
    return exito;
}

/**
 * @brief Notifica al Master que la query ha terminado completamente
 * @return true si la notificación fue exitosa, false en caso contrario
 */
bool notificar_end_query() {
    log_debug(logger, "Instrucción END ejecutada - Notificando al Master que la query terminó");

    // Obtener el query_id actual desde la query en ejecución
    extern t_worker_query_execution* query_actual; // Definido en worker_conexion.c

    if (query_actual == NULL) {
        log_error(logger, "Error: No hay query actual para notificar END");
        return false;
    }

    // Crear resultado final indicando que la query terminó
    t_query_result resultado;
    resultado.file_name = string_duplicate("QUERY_COMPLETED");
    resultado.tag = string_duplicate("END");
    resultado.datos = string_duplicate("Query execution completed");

    // Serializar el resultado
    char* payload;
    size_t payload_size;
    serialize_query_result(&resultado, &payload, &payload_size);

    // Crear y enviar packet con WORKER_FINISHED
    t_packet* packet = create_packet(WORKER_FINISHED, payload_size, payload, NULL);

    bool exito = false;
    extern int socketMaster; // Socket definido en worker_conexion.c

    if (send_packet(socketMaster, packet)) {
        int query_id = get_current_query_id();
        log_debug(logger, "Worker notificó finalización de Query %d al Master", query_id >= 0 ? query_id : -1);
        exito = true;
    } else {
        int query_id = get_current_query_id();
        log_error(logger, "Error al notificar finalización de Query %d al Master", query_id >= 0 ? query_id : -1);
        exito = false;
    }

    // Liberar memoria
    free(resultado.file_name);
    free(resultado.tag);
    free(resultado.datos);
    free(payload);
    destroy_packet(packet);

    return exito;
}

/**
 * @brief Notifica al Master que la query ha terminado con error
 * @param error_message Mensaje descriptivo del error
 * @return true si la notificación fue exitosa, false en caso contrario
 */
bool notificar_error_query(const char* error_message) {
    log_debug(logger, "Notificando al Master que la query terminó con error: %s", error_message);

    // Obtener el query_id actual desde la query en ejecución
    extern t_worker_query_execution* query_actual; // Definido en worker_conexion.c

    if (query_actual == NULL) {
        log_error(logger, "Error: No hay query actual para notificar ERROR");
        return false;
    }

    // Crear resultado final indicando que la query terminó con error
    t_query_result resultado;
    resultado.file_name = string_duplicate("QUERY_ERROR");
    resultado.tag = string_duplicate("ERROR");
    resultado.datos = string_duplicate((char*)error_message);

    // Serializar el resultado
    char* payload;
    size_t payload_size;
    serialize_query_result(&resultado, &payload, &payload_size);

    // Crear y enviar packet con WORKER_FINISHED
    t_packet* packet = create_packet(WORKER_FINISHED, payload_size, payload, NULL);

    bool exito = false;
    extern int socketMaster;
    if (send_packet(socketMaster, packet)) {
        int query_id = get_current_query_id();
        log_debug(logger, "Notificación de error de Query %d enviada al Master exitosamente", query_id >= 0 ? query_id : -1);
        exito = true;
    } else {
        int query_id = get_current_query_id();
        log_error(logger, "Error al notificar error de Query %d al Master", query_id >= 0 ? query_id : -1);
    }

    // Liberar memoria
    free(resultado.file_name);
    free(resultado.tag);
    free(resultado.datos);
    free(payload);
    destroy_packet(packet);

    return exito;
}

// ==================== COMUNICACIÓN CON MASTER ====================

/**
 * @brief Envía los datos leídos por una instrucción READ al Master
 * @param datos Datos leídos de la memoria
 * @param tamaño Tamaño de los datos leídos
 * @return true si el envío fue exitoso, false en caso contrario
 */
bool enviar_datos_read_master(char* archivo, char* tag, char* datos, int tamaño) {
    // Crear resultado de query para enviar al Master
    t_query_result resultado;
    resultado.file_name = string_duplicate(archivo);
    resultado.tag = string_duplicate(tag);
    resultado.datos = string_duplicate(datos);

    // Serializar el resultado
    char* payload;
    size_t payload_size;
    serialize_query_result(&resultado, &payload, &payload_size);

    // Crear y enviar packet
    t_packet* packet = create_packet(WORKER_RESULT, payload_size, payload, NULL);

    bool exito = false;
    extern int socketMaster; // Socket definido en worker_conexion.c

    if (send_packet(socketMaster, packet)) {
        log_debug(logger, "Datos enviados al MASTER: %s:%s (tamaño: %d)", archivo, tag, tamaño);
        exito = true;
    } else {
        log_error(logger, "Error al enviar datos al MASTER");
        exito = false;
    }

    // Liberar memoria
    free(resultado.file_name);
    free(resultado.tag);
    free(resultado.datos);
    free(payload);
    destroy_packet(packet);

    return exito;
}

/**
 * @brief Notifica al Master que la query fue desalojada en un punto específico
 * @param query Contexto de ejecución con query_id y program_counter actual
 * @return true si la notificación fue exitosa, false en caso contrario
 */
bool notificar_desalojo_query(t_worker_query_execution* query){
    log_debug(logger, "Notificando desalojo de la query ID %d en PC %d al Master", query->query_id, query->program_counter);
    t_packet* packet;
    t_worker_desalojo* desalojo = malloc(sizeof(t_worker_desalojo));

    desalojo->query_id = query->query_id;
    desalojo->program_counter = query->program_counter;

    // Serializar la estructura
    char* payload;
    size_t payload_size;
    serialize_worker_desalojo(desalojo, &payload, &payload_size);

    // Crear y enviar el paquete
    packet = create_packet(WORKER_DESALOJO, payload_size, payload, NULL);
    bool exito = send_packet(socketMaster, packet);

    // Liberar memoria
    free(payload);
    destroy_packet(packet);

    return exito;
}
