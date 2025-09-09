#include "worker_interpreter.h"
#include <sockets/protocol.h>

t_instruccion* crear_instruccion(void);
void liberar_instruccion(t_instruccion* instruccion);
char* obtener_nombre_instruccion(t_tipo_instruccion tipo);

// Variable global del intérprete
t_interpreter_state* interpreter_state = NULL;

// ==================== FUNCIONES PRINCIPALES ====================

void inicializar_interpreter() {
    interpreter_state = malloc(sizeof(t_interpreter_state));
    interpreter_state->archivo_query_actual = NULL;
    interpreter_state->archivo_abierto = NULL;
    interpreter_state->pc = 0;
    interpreter_state->ejecutando = false;
    interpreter_state->lineas_cache = list_create();

    log_info(logger, "Intérprete de queries inicializado");
}

void finalizar_interpreter() {
    if (interpreter_state == NULL) return;

    log_debug(logger, "Finalizando intérprete de queries...");

    // Cerrar archivo si está abierto
    if (interpreter_state->archivo_abierto) {
        fclose(interpreter_state->archivo_abierto);
        interpreter_state->archivo_abierto = NULL;
    }

    // Liberar lista de líneas en caché
    if (interpreter_state->lineas_cache) {
        list_destroy_and_destroy_elements(interpreter_state->lineas_cache, free);
    }

    // Liberar el estado del intérprete
    free(interpreter_state);
    interpreter_state = NULL;

    log_debug(logger, "Intérprete de queries finalizado");
}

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

// ==================== GESTIÓN DE QUERIES ====================

bool cargar_archivo_query(char* path_archivo) {
    // Cerrar archivo anterior si existe
    cerrar_archivo_query();

    // Construir ruta completa usando PATH_QUERIES del config
    char* ruta_completa = string_from_format("%s/%s", worker_config->path_queries, path_archivo);

    log_debug(logger, "Intentando abrir archivo: %s", path_archivo);
    log_debug(logger, "PATH_QUERIES configurado: %s", worker_config->path_queries);
    log_debug(logger, "Ruta completa construida: %s", ruta_completa);

    // Abrir nuevo archivo
    interpreter_state->archivo_abierto = fopen(ruta_completa, "r");
    if (interpreter_state->archivo_abierto == NULL) {
        log_error(logger, "Error al abrir archivo de query: %s (ruta utilizada: %s)", path_archivo, ruta_completa);
        free(ruta_completa);
        return false;
    }

    // Guardar path del archivo (usar la ruta completa)
    interpreter_state->archivo_query_actual = string_duplicate(ruta_completa);
    interpreter_state->pc = 0;

    log_info(logger, "Archivo de query cargado: %s", ruta_completa);
    free(ruta_completa);

    return true;
}

void cerrar_archivo_query() {
    if (interpreter_state->archivo_abierto != NULL) {
        fclose(interpreter_state->archivo_abierto);
        interpreter_state->archivo_abierto = NULL;
    }

    if (interpreter_state->archivo_query_actual != NULL) {
        free(interpreter_state->archivo_query_actual);
        interpreter_state->archivo_query_actual = NULL;
    }

    // Limpiar cache
    if (interpreter_state->lineas_cache) {
        list_clean_and_destroy_elements(interpreter_state->lineas_cache, free);
    }
}

t_instruccion* leer_siguiente_instruccion() {
    if (interpreter_state->archivo_abierto == NULL) {
        log_error(logger, "No hay archivo de query abierto");
        return NULL;
    }

    // Ir a la línea correspondiente al PC
    ir_a_linea(interpreter_state->pc);

    char* linea = NULL;
    size_t len = 0;
    ssize_t read;

    // Leer líneas hasta encontrar una instrucción válida
    while ((read = getline(&linea, &len, interpreter_state->archivo_abierto)) != -1) {
        // Eliminar salto de línea
        if (linea[read - 1] == '\n') {
            linea[read - 1] = '\0';
        }

        // Eliminar espacios
        string_trim(&linea);

        // Ignorar líneas vacías y comentarios
        if (strlen(linea) > 0 && linea[0] != '#') {
            t_instruccion* instruccion = parsear_instruccion(linea);
            free(linea);

            if (instruccion != NULL) {
                log_debug(logger, "Instrucción leída en PC %d: %s",
                         interpreter_state->pc,
                         obtener_nombre_instruccion(instruccion->tipo));
                return instruccion;
            }
        }

        interpreter_state->pc++;
    }

    free(linea);
    log_debug(logger, "Fin del archivo de query alcanzado");
    return NULL;
}

void ir_a_linea(int numero_linea) {
    if (interpreter_state->archivo_abierto == NULL) return;

    // Volver al inicio del archivo
    rewind(interpreter_state->archivo_abierto);

    // Saltar las líneas hasta llegar a la deseada
    char* linea = NULL;
    size_t len = 0;

    for (int i = 0; i < numero_linea; i++) {
        if (getline(&linea, &len, interpreter_state->archivo_abierto) == -1) {
            break; // Fin de archivo
        }
    }

    if (linea) free(linea);
}

// ==================== EJECUCIÓN DE QUERIES ====================

bool ejecutar_query_desde_archivo(char* path_archivo) {
    if (!cargar_archivo_query(path_archivo)) {
        return false;
    }

    log_info(logger, "Iniciando ejecución de query desde archivo: %s", path_archivo);

    interpreter_state->pc = 0;
    interpreter_state->ejecutando = true;

    return ejecutar_query_desde_pc(0);
}

bool ejecutar_query_desde_pc(int pc_inicial) {
    if (interpreter_state->archivo_abierto == NULL) {
        log_error(logger, "No hay archivo de query cargado");
        return false;
    }

    interpreter_state->pc = pc_inicial;
    interpreter_state->ejecutando = true;

    log_info(logger, "Ejecutando query desde PC: %d", pc_inicial);

    while (interpreter_state->ejecutando) {
        t_instruccion* instruccion = leer_siguiente_instruccion();

        if (instruccion == NULL) {
            // Fin de archivo o error
            break;
        }

        log_debug(logger, "Ejecutando instrucción PC %d: %s",
                 interpreter_state->pc,
                 obtener_nombre_instruccion(instruccion->tipo));

        if (!ejecutar_instruccion(instruccion)) {
            log_error(logger, "Error al ejecutar instrucción en PC %d",
                     interpreter_state->pc);
            liberar_instruccion(instruccion);
            interpreter_state->ejecutando = false;
            return false;
        }

        liberar_instruccion(instruccion);
        interpreter_state->pc++;

        // Verificar si se debe pausar la ejecución (por desalojo, etc.)
        if (!interpreter_state->ejecutando) {
            log_info(logger, "Ejecución pausada en PC %d", interpreter_state->pc);
            return true; // Pausado, no error
        }
    }

    interpreter_state->ejecutando = false;
    log_info(logger, "Query ejecutada completamente");

    return true;
}

// ==================== CONTROL DE EJECUCIÓN ====================

void pausar_ejecucion() {
    if (interpreter_state != NULL) {
        interpreter_state->ejecutando = false;
        log_info(logger, "Ejecución pausada en PC %d", interpreter_state->pc);
    }
}

void reanudar_ejecucion() {
    if (interpreter_state != NULL && interpreter_state->archivo_abierto != NULL) {
        log_info(logger, "Reanudando ejecución desde PC %d", interpreter_state->pc);
        interpreter_state->ejecutando = true;
        ejecutar_query_desde_pc(interpreter_state->pc);
    }
}

void detener_ejecucion() {
    if (interpreter_state != NULL) {
        interpreter_state->ejecutando = false;
        cerrar_archivo_query();
        log_info(logger, "Ejecución detenida completamente");
    }
}

int obtener_pc_actual() {
    return interpreter_state ? interpreter_state->pc : -1;
}

bool esta_ejecutando() {
    return interpreter_state ? interpreter_state->ejecutando : false;
}

// ==================== PARSING DE INSTRUCCIONES ====================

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

bool ejecutar_instruccion(t_instruccion* instruccion) {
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
            log_error(logger, "Tipo de instrucción no implementada: %d", instruccion->tipo);
            return false;
    }
}

// ==================== IMPLEMENTACIÓN DE INSTRUCCIONES ====================

bool ejecutar_wait(t_instruccion* instruccion) {
    int milisegundos = instruccion->retardo;

    log_debug(logger, "Ejecutando WAIT %d ms", milisegundos);

    usleep(milisegundos * 1000); // usleep usa microsegundos

    return true;
}

bool ejecutar_write(t_instruccion* instruccion) {
    log_debug(logger, "Ejecutando WRITE %s:%s %d %s",
             instruccion->archivo, instruccion->tag,
             instruccion->direccion_base, instruccion->datos);

    // Escribir en memoria local
    bool resultado = escribir_en_memoria(instruccion->archivo,
                                       instruccion->tag,
                                       instruccion->direccion_base,
                                       instruccion->datos,
                                       strlen(instruccion->datos));

    if (!resultado) {
        log_error(logger, "Error al escribir en memoria local");
        return false;
    }

    // Notificar al Storage del cambio
    return notificar_escritura_storage(instruccion->archivo,
                                     instruccion->tag,
                                     instruccion->direccion_base,
                                     instruccion->datos);
}

bool ejecutar_read(t_instruccion* instruccion) {
    log_debug(logger, "Ejecutando READ %s:%s %d %d",
             instruccion->archivo, instruccion->tag,
             instruccion->direccion_base, instruccion->tamaño);

    char* datos = leer_de_memoria(instruccion->archivo,
                                instruccion->tag,
                                instruccion->direccion_base,
                                instruccion->tamaño);

    if (datos == NULL) {
        log_error(logger, "Error al leer de memoria");
        return false;
    }

    // Enviar datos al Master
    bool resultado = enviar_datos_read_master(datos, instruccion->tamaño);
    free(datos);

    return resultado;
}

bool ejecutar_create(t_instruccion* instruccion) {
    log_debug(logger, "Ejecutando CREATE %s:%s",
             instruccion->archivo, instruccion->tag);

    return solicitar_crear_archivo(instruccion->archivo, instruccion->tag);
}

bool ejecutar_truncate(t_instruccion* instruccion) {
    log_debug(logger, "Ejecutando TRUNCATE %s:%s %d",
             instruccion->archivo, instruccion->tag, instruccion->tamaño);

    return solicitar_truncate_archivo(instruccion->archivo, instruccion->tag, instruccion->tamaño);
}

bool ejecutar_tag(t_instruccion* instruccion) {
    log_debug(logger, "Ejecutando TAG %s:%s %s:%s",
             instruccion->archivo, instruccion->tag,
             instruccion->archivo_destino, instruccion->tag_destino);

    return solicitar_tag_archivo(instruccion->archivo, instruccion->tag,
                               instruccion->archivo_destino, instruccion->tag_destino);
}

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

bool ejecutar_flush(t_instruccion* instruccion) {
    log_debug(logger, "Ejecutando FLUSH %s:%s",
             instruccion->archivo, instruccion->tag);

    return solicitar_flush_archivo(instruccion->archivo, instruccion->tag);
}

bool ejecutar_delete(t_instruccion* instruccion) {
    log_debug(logger, "Ejecutando DELETE %s:%s",
             instruccion->archivo, instruccion->tag);

    return solicitar_delete_archivo(instruccion->archivo, instruccion->tag);
}

bool ejecutar_end(t_instruccion* instruccion) {
    log_info(logger, "Ejecutando END - Finalizando query");

    // Notificar al Master que la query ha terminado
    bool resultado = notificar_end_query();

    // Detener la ejecución del intérprete
    detener_ejecucion();

    return resultado;
}

// ==================== FUNCIONES AUXILIARES ====================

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

void liberar_instruccion(t_instruccion* instruccion) {
    if (instruccion == NULL) return;

    if (instruccion->archivo) free(instruccion->archivo);
    if (instruccion->tag) free(instruccion->tag);
    if (instruccion->archivo_destino) free(instruccion->archivo_destino);
    if (instruccion->tag_destino) free(instruccion->tag_destino);
    if (instruccion->datos) free(instruccion->datos);
    free(instruccion);
}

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

bool solicitar_delete_archivo(char* archivo, char* tag) {
    // TODO: Implementar comunicación real con Storage
    log_debug(logger, "Solicitando DELETE al Storage: %s:%s", archivo, tag);
    return true;
}

bool notificar_end_query() {
    // La notificación real se hace en worker_conexion.c después de ejecutar_query_desde_archivo
    log_info(logger, "Instrucción END ejecutada - Query terminada");
    return true;
}

// ==================== COMUNICACIÓN CON MASTER ====================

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

bool parsear_archivo_tag(char* archivo_tag, char** archivo, char** tag) {
    char** partes = string_split(archivo_tag, ":");

    if (partes[0] == NULL || partes[1] == NULL) {
        log_error(logger, "Formato de archivo:tag inválido: %s", archivo_tag);
        string_array_destroy(partes);
        return false;
    }

    *archivo = string_duplicate(partes[0]);
    *tag = string_duplicate(partes[1]);

    string_array_destroy(partes);
    return true;
}
