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

    log_debug(logger, "[EJECUTAR WRITE] Ejecutando WRITE %s:%s %d %s",
             instruccion->archivo, instruccion->tag,
             instruccion->direccion_base, instruccion->datos);

    filesTag_memoria_t* fileTag = obtener_filetag_memoria(instruccion->archivo, instruccion->tag);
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
        log_error(logger, "[EJECUTAR WRITE] Error al escribir");
        return false;
    }

    log_debug(logger, "[EJECUTAR WRITE] Escritura completada de %s:%s", instruccion->archivo, instruccion->tag);
    return true;

}

/**
 * @brief Ejecuta la instrucción READ, leyendo datos de la dirección especificada
 * @param instruccion Instrucción READ con archivo, tag, dirección base y tamaño
 * @return true si la lectura fue exitosa, false en caso contrario
 */
bool ejecutar_read(t_instruccion* instruccion) {

    log_debug(logger, "[EJECUTAR READ] Ejecutando READ %s:%s %d %d",
             instruccion->archivo, instruccion->tag,
             instruccion->direccion_base, instruccion->tamaño);

    filesTag_memoria_t* fileTag = obtener_filetag_memoria(instruccion->archivo, instruccion->tag);
    if (fileTag == NULL) {
        log_error(logger, "[EJECUTAR READ] FileTag no encontrado en memoria: %s:%s",
                  instruccion->archivo, instruccion->tag);
        return false;
    }

    char* buffer = malloc(instruccion->tamaño + 1);
    bool resultado = leer(fileTag,
         instruccion->direccion_base,
         buffer,
         instruccion->tamaño);

    if (!resultado) {
        log_error(logger, "[EJECUTAR READ] Error al leer de memoria");
        return false;
    }

    // Enviar datos al Master
    bool resultado = enviar_datos_read_master(buffer, instruccion->tamaño);
    free(buffer);

    return resultado;
}

/**
 * @brief Ejecuta la instrucción CREATE, solicitando la creación de un archivo en Storage
 * @param instruccion Instrucción CREATE con archivo y tag
 * @return true si la creación fue exitosa, false en caso contrario
 */
bool ejecutar_create(t_instruccion* instruccion) {
    log_debug(logger, "[EJECUTAR CREATE] Ejecutando CREATE %s:%s",
             instruccion->archivo, instruccion->tag);

    // Solicito la creacion del archivo y si es exitosa lo agrego a memoria
    if (!solicitar_crear_archivo(instruccion->archivo, instruccion->tag)) {
        log_error(logger, "[EJECUTAR CREATE] Error al crear archivo en Storage");
        return false;
    }

    log_debug(logger, "[EJECUTAR CREATE] Archivo creado exitosamente en Storage: %s:%s",
              instruccion->archivo, instruccion->tag);
    inicializar_filetag(instruccion->archivo, instruccion->tag, 0);

    return true;
}

/**
 * @brief Ejecuta la instrucción TRUNCATE, ajustando el tamaño de un archivo
 * @param instruccion Instrucción TRUNCATE con archivo, tag y nuevo tamaño
 * @return true si el truncate fue exitoso, false en caso contrario
 */
bool ejecutar_truncate(t_instruccion* instruccion) {
    log_debug(logger, "Ejecutando TRUNCATE %s:%s %d",
             instruccion->archivo, instruccion->tag, instruccion->tamaño);

    return solicitar_truncate_archivo(instruccion->archivo, instruccion->tag, instruccion->tamaño);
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

    return solicitar_tag_archivo(instruccion->archivo, instruccion->tag,
                               instruccion->archivo_destino, instruccion->tag_destino);
}

/**
 * @brief Ejecuta la instrucción COMMIT, confirmando cambios en Storage
 * @param instruccion Instrucción COMMIT con archivo y tag
 * @return true si el commit fue exitoso, false en caso contrario
 */
bool ejecutar_commit(t_instruccion* instruccion) {
    log_debug(logger, "Ejecutando COMMIT %s:%s",
             instruccion->archivo, instruccion->tag);

    // Hacer FLUSH implícito antes del COMMIT
    if (!ejecutar_flush(instruccion)) {
        log_error(logger, "Error en FLUSH previo al COMMIT");
        return false;
    }

    return solicitar_commit_archivo(instruccion->archivo, instruccion->tag);
}

/**
 * @brief Ejecuta la instrucción FLUSH, volcando cambios pendientes a Storage
 * @param instruccion Instrucción FLUSH con archivo y tag
 * @return true si el flush fue exitoso, false en caso contrario
 */
bool ejecutar_flush(t_instruccion* instruccion) {
    log_debug(logger, "Ejecutando FLUSH %s:%s",
             instruccion->archivo, instruccion->tag);

    return solicitar_flush_archivo(instruccion->archivo, instruccion->tag);
}

/**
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
    log_info(logger, "Ejecutando END - Finalizando query");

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
    while(1){
        // Obtener instruccion
        t_instruccion* instruccion = leer_siguiente_instruccion(query);
        if(instruccion == NULL){
            log_info(logger, "Fin de la ejecución de la query ID %d", query->query_id);
            break;
        }

        // Ejecutar instrucción
        if(!ejecutar_instruccion(instruccion)){
            log_error(logger, "Error al ejecutar instrucción en PC %d de la query ID %d",
                      query->program_counter, query->query_id);
            liberar_instruccion(instruccion);
            break;
        }

        query->program_counter++;
        liberar_instruccion(instruccion);

        //Check desalojo pendiente
        if(desalojo_pendiente){
            log_info(logger, "Desalojo pendiente - pausando ejecución de la query ID %d en PC %d",
                     query->query_id, query->program_counter);
            // Notificar al Master del desalojo con el PC actual
            if(!notificar_desalojo_query(query)){
                log_error(logger, "Error al notificar desalojo de la query ID %d", query->query_id);
            }
            desalojo_pendiente = false;
            break;
        }

    }

}

// ==================== FUNCIONES AUXILIARES ====================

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

// ==================== COMUNICACIÓN CON STORAGE ====================

/**
 * @brief Solicita la creación de un archivo al Storage
 * @param archivo Nombre del archivo a crear
 * @param tag Tag del archivo
 * @return true si la operación fue exitosa, false en caso contrario
 */
bool solicitar_crear_archivo(char* archivo, char* tag) {
    log_debug(logger, "Enviando solicitud CREATE al Storage: %s:%s", archivo, tag);

    // Crear estructura y serializar
    t_storage_create create_op;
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
 * @return true si la operación fue exitosa, false en caso contrario
 */
bool solicitar_truncate_archivo(char* archivo, char* tag, int tamaño) {
    log_debug(logger, "Enviando solicitud TRUNCATE al Storage: %s:%s tamaño:%d", archivo, tag, tamaño);

    // Crear estructura y serializar
    t_storage_truncate truncate_op;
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

    // Crear estructura y serializar
    t_storage_read read_op;
    read_op.archivo = archivo;
    read_op.direccion_base = direccion_base;
    read_op.tamaño = tamaño;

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
 * @brief Notifica una escritura al Storage
 * @param archivo Nombre del archivo donde escribir
 * @param tag Tag del archivo
 * @param direccion_base Dirección base donde escribir
 * @param datos Datos a escribir
 * @return true si la operación fue exitosa, false en caso contrario
 */
bool notificar_escritura_storage(char* archivo, char* tag, int direccion_base, char* datos) {
    log_debug(logger, "Enviando solicitud WRITE al Storage: %s:%s base:%d datos:%s",
             archivo, tag, direccion_base, datos);

    // Crear estructura y serializar
    t_storage_write write_op;
    write_op.archivo = archivo;
    write_op.tag = tag;
    write_op.direccion_base = direccion_base;
    write_op.datos = datos;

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
    log_debug(logger, "Enviando solicitud TAG al Storage: %s:%s -> %s:%s",
             archivo_origen, tag_origen, archivo_destino, tag_destino);

    // Crear estructura y serializar
    t_storage_tag tag_op;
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
    log_debug(logger, "Enviando solicitud FLUSH al Storage: %s:%s", archivo, tag);

    // Crear estructura y serializar
    t_storage_file_op file_op;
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
    log_debug(logger, "Enviando solicitud COMMIT al Storage: %s:%s", archivo, tag);

    // Crear estructura y serializar
    t_storage_file_op file_op;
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
    // TODO: Implementar comunicación real con Storage
    log_debug(logger, "Solicitando DELETE al Storage: %s:%s", archivo, tag);
    return true;
}

/**
 * @brief Notifica al Master que la query ha terminado completamente
 * @return true si la notificación fue exitosa, false en caso contrario
 */
bool notificar_end_query() {
    log_info(logger, "Instrucción END ejecutada - Notificando al Master que la query terminó");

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
        log_info(logger, "## Worker notificó finalización de Query %d al Master", query_actual->query_id);
        exito = true;
    } else {
        log_error(logger, "Error al notificar finalización de Query %d al Master", query_actual->query_id);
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

// ==================== COMUNICACIÓN CON MASTER ====================

/**
 * @brief Envía los datos leídos por una instrucción READ al Master
 * @param datos Datos leídos de la memoria
 * @param tamaño Tamaño de los datos leídos
 * @return true si el envío fue exitoso, false en caso contrario
 */
bool enviar_datos_read_master(char* datos, int tamaño) {
    // Crear resultado de query para enviar al Master
    t_query_result resultado;
    resultado.file_name = string_duplicate("archivo_leido"); // TODO: Usar archivo real
    resultado.tag = string_duplicate("tag_leido");           // TODO: Usar tag real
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
        log_info(logger, "## Datos enviados al MASTER: %s (tamaño: %d)", datos, tamaño);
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
