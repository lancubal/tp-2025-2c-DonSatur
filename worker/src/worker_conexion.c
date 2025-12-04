/**
 * @file worker_conexion.c
 * @brief Implementación de la gestión de conexiones del Worker
 *
 * Este módulo se encarga de:
 * - Establecimiento de conexiones con Master y Storage
 * - Threading para separar comunicación y ejecución
 * - Gestión del protocolo de handshake con ambos módulos
 * - Procesamiento de mensajes y queries del Master
 * - Manejo de desalojos y notificaciones de finalización
 */
#include "worker_conexion.h"

/**
 * @brief Estructura para pasar argumentos a threads de procesamiento de conexión
 */
typedef struct
{
    int fd;
    char *server_name;
} t_procesar_conexion_args;

// ==================== VARIABLES GLOBALES ====================

/** @brief Socket de conexión con el Master */
int socketMaster = -1;

/** @brief Socket de conexión con el Storage */
int socketStorage = -1;

/** @brief Handle del thread de comunicación con Master */
pthread_t hilo_comunicacion;

/** @brief Handle del thread de ejecución de queries */
pthread_t hilo_ejecucion;

/** @brief Mutex para proteger variables compartidas entre threads */
pthread_mutex_t mutex_ejecucion = PTHREAD_MUTEX_INITIALIZER;

/** @brief Condición para señalar nueva query disponible */
pthread_cond_t cond_nueva_query = PTHREAD_COND_INITIALIZER;

/** @brief Query pendiente de ejecución */
t_worker_query_execution* query_pendiente = NULL;

/** @brief Flag para controlar el ciclo de vida del thread de ejecución */
bool thread_ejecucion_activo = true;

/** @brief Flag para indicar cancelación pendiente de query */
bool cancelacion_pendiente = false;

// Variable global para almacenar el block_size recibido de storage
int storage_block_size = 0;

// ==================== FUNCIONES AUXILIARES ====================

/**
 * @brief Realiza handshake con un módulo remoto
 * @param socket Socket de conexión
 * @param op_code Código de operación para el handshake
 * @param module_name Nombre del módulo para logs
 * @return true si el handshake fue exitoso, false en caso contrario
 */

bool realizar_handshake_storage() {
    log_debug(logger, "Realizando handshake con STORAGE...");

    const int MAX_REINTENTOS = 3;
    const int TIMEOUT_SEGUNDOS = 5;

    // Convertir worker_id string a int para el nuevo handshake
    int worker_id_int = atoi(worker_id);

    for (int intento = 1; intento <= MAX_REINTENTOS; intento++) {
        log_debug(logger, "Intento %d/%d de handshake con STORAGE", intento, MAX_REINTENTOS);

        // Configurar timeout para el socket
        struct timeval timeout;
        timeout.tv_sec = TIMEOUT_SEGUNDOS;
        timeout.tv_usec = 0;

        if (setsockopt(socketStorage, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) < 0) {
            log_warning(logger, "No se pudo configurar timeout para STORAGE");
        }

        // Usar el nuevo handshake específico de Worker que incluye worker_id como int
        t_packet* packet = create_packet(STORAGE_WORKER_HANDSHAKE, sizeof(int), &worker_id_int, NULL);
        if (!send_packet(socketStorage, packet)) {
            log_error(logger, "ERROR: No se pudo enviar handshake al STORAGE (intento %d/%d)", intento, MAX_REINTENTOS);
            destroy_packet(packet);

            if (intento < MAX_REINTENTOS) {
                log_debug(logger, "Reintentando handshake con STORAGE en 2 segundos...");
                sleep(2);
                continue;
            }
            return false;
        }
        destroy_packet(packet);

        // Esperar respuesta con el block_size
        t_packet* respuesta = malloc(sizeof(t_packet));
        if (recv_packet(socketStorage, respuesta)) {
            if (respuesta->op_code == OK) {
                // Deserializar la respuesta del handshake para obtener el block_size
                t_storage_handshake_response response;
                deserialize_storage_handshake_response((char*)respuesta->payload, respuesta->payload_size, &response);

                storage_block_size = response.block_size;

                log_debug(logger, "Handshake con STORAGE completado exitosamente. Block size: %d bytes (intento %d/%d)",
                        storage_block_size, intento, MAX_REINTENTOS);
                free(respuesta->payload);
                free(respuesta);

                // Restaurar timeout a valores normales
                timeout.tv_sec = 0;
                timeout.tv_usec = 0;
                setsockopt(socketStorage, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));

                return true;
            } else {
                log_error(logger, "ERROR: Handshake con STORAGE falló - código: %d (intento %d/%d)",
                         respuesta->op_code, intento, MAX_REINTENTOS);
                free(respuesta->payload);
                free(respuesta);

                if (intento < MAX_REINTENTOS) {
                    log_debug(logger, "Reintentando handshake con STORAGE en 2 segundos...");
                    sleep(2);
                    continue;
                }
                return false;
            }
        } else {
            log_error(logger, "ERROR: No se recibió respuesta del STORAGE o timeout alcanzado (intento %d/%d)",
                     intento, MAX_REINTENTOS);
            free(respuesta);

            if (intento < MAX_REINTENTOS) {
                log_debug(logger, "Reintentando handshake con STORAGE en 2 segundos...");
                sleep(2);
                continue;
            }
            return false;
        }
    }

    log_error(logger, "ERROR: Handshake con STORAGE falló después de %d intentos", MAX_REINTENTOS);
    return false;
}

bool realizar_handshake(int socket, OP_CODES op_code, const char* module_name) {
    log_debug(logger, "Realizando handshake con %s...", module_name);

    const int MAX_REINTENTOS = 3;
    const int TIMEOUT_SEGUNDOS = 5;

    for (int intento = 1; intento <= MAX_REINTENTOS; intento++) {
        log_debug(logger, "Intento %d/%d de handshake con %s", intento, MAX_REINTENTOS, module_name);

        // Configurar timeout para el socket
        struct timeval timeout;
        timeout.tv_sec = TIMEOUT_SEGUNDOS;
        timeout.tv_usec = 0;

        if (setsockopt(socket, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) < 0) {
            log_warning(logger, "No se pudo configurar timeout para %s", module_name);
        }

        t_packet* packet = create_packet(op_code, strlen(worker_id) + 1, worker_id, NULL);
        if (!send_packet(socket, packet)) {
            log_error(logger, "ERROR: No se pudo enviar handshake al %s (intento %d/%d)", module_name, intento, MAX_REINTENTOS);
            destroy_packet(packet);

            if (intento < MAX_REINTENTOS) {
                log_debug(logger, "Reintentando handshake con %s en 2 segundos...", module_name);
                sleep(2);
                continue;
            }
            return false;
        }
        destroy_packet(packet);

        // Esperar respuesta con timeout
        t_packet* respuesta = malloc(sizeof(t_packet));
        if (recv_packet(socket, respuesta)) {
            if (respuesta->op_code == OK) {
                log_debug(logger, "Handshake con %s completado exitosamente (intento %d/%d)", module_name, intento, MAX_REINTENTOS);
                free(respuesta->payload);
                free(respuesta);

                // Restaurar timeout a valores normales (sin timeout)
                timeout.tv_sec = 0;
                timeout.tv_usec = 0;
                setsockopt(socket, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));

                return true;
            } else {
                log_error(logger, "ERROR: Handshake con %s falló - código: %d (intento %d/%d)",
                         module_name, respuesta->op_code, intento, MAX_REINTENTOS);
                free(respuesta->payload);
                free(respuesta);

                if (intento < MAX_REINTENTOS) {
                    log_debug(logger, "Reintentando handshake con %s en 2 segundos...", module_name);
                    sleep(2);
                    continue;
                }
                return false;
            }
        } else {
            log_error(logger, "ERROR: No se recibió respuesta del %s o timeout alcanzado (intento %d/%d)",
                     module_name, intento, MAX_REINTENTOS);
            free(respuesta);

            if (intento < MAX_REINTENTOS) {
                log_debug(logger, "Reintentando handshake con %s en 2 segundos...", module_name);
                sleep(2);
                continue;
            }
            return false;
        }
    }

    log_error(logger, "ERROR: Handshake con %s falló después de %d intentos", module_name, MAX_REINTENTOS);
    return false;
}

// ==================== FUNCIONES DE INICIALIZACIÓN ====================

/**
 * @brief Establece conexiones con Storage y Master, e inicia los threads de trabajo
 *
 * Secuencia de inicialización:
 * 1. Conexión y handshake con Storage
 * 2. Conexión y handshake con Master
 * 3. Creación de threads de ejecución y comunicación
 * 4. Espera a que terminen ambos threads
 */
void iniciarConexiones()
{
    log_debug(logger, "Iniciando proceso de conexión del Worker %s", worker_id);

    // Conectar con Storage
    log_debug(logger, "Conectando al módulo STORAGE en %s:%s...",
             worker_config->ip_storage, worker_config->puerto_storage);

    socketStorage = connectToServer(worker_config->ip_storage, worker_config->puerto_storage);
    if (socketStorage == -1) {
        log_error(logger, "ERROR: No se pudo conectar con el STORAGE en %s:%s",
                  worker_config->ip_storage, worker_config->puerto_storage);
        exit(EXIT_FAILURE);
    }
    log_debug(logger, "Conexión con STORAGE establecida exitosamente");

    if (!realizar_handshake_storage()) {
        exit(EXIT_FAILURE);
    }

    // Conectar con Master
    log_debug(logger, "Conectando al módulo MASTER en %s:%s...",
             worker_config->ip_master, worker_config->puerto_master);

    socketMaster = connectToServer(worker_config->ip_master, worker_config->puerto_master);
    if (socketMaster == -1) {
        log_error(logger, "ERROR: No se pudo conectar con el MASTER en %s:%s",
                  worker_config->ip_master, worker_config->puerto_master);
        exit(EXIT_FAILURE);
    }
    log_debug(logger, "Conexión con MASTER establecida exitosamente");

    if (!realizar_handshake(socketMaster, WORKER_HANDSHAKE, "MASTER")) {
        exit(EXIT_FAILURE);
    }

    log_debug(logger, "Worker %s conectado exitosamente a STORAGE y MASTER", worker_id);
    log_debug(logger, "Worker %s listo para recibir y procesar queries", worker_id);
}

void iniciarThreads()
{
    // Crear threads de trabajo
    if (pthread_create(&hilo_ejecucion, NULL, thread_ejecucion_queries, NULL) != 0) {
        log_error(logger, "Error al crear thread de ejecución de queries");
        exit(EXIT_FAILURE);
    }

    if (pthread_create(&hilo_comunicacion, NULL, thread_comunicacion_master, NULL) != 0) {
        log_error(logger, "Error al crear thread de comunicación con Master");
        exit(EXIT_FAILURE);
    }

    // Esperar a que terminen los threads
    pthread_join(hilo_comunicacion, NULL);
    pthread_join(hilo_ejecucion, NULL);
}

// ==================== FUNCIONES DE FINALIZACIÓN ====================

/**
 * @brief Finaliza todas las conexiones y libera los recursos utilizados
 *
 * Secuencia de finalización:
 * 1. Termina el thread de ejecución de queries
 * 2. Destruye los mutex y variables de condición
 * 3. Cierra las conexiones con Master y Storage
 */
void fin_conexion()
{
    log_debug(logger, "Iniciando proceso de desconexión del Worker %s", worker_id);

    // Terminar thread de ejecución
    pthread_mutex_lock(&mutex_ejecucion);
    thread_ejecucion_activo = false;
    pthread_cond_signal(&cond_nueva_query);
    pthread_mutex_unlock(&mutex_ejecucion);

    // Limpiar recursos de threading
    pthread_mutex_destroy(&mutex_ejecucion);
    pthread_cond_destroy(&cond_nueva_query);

    if (socketMaster != -1) {
        log_debug(logger, "Cerrando conexión con MASTER...");
        disconnectServer(socketMaster);
        socketMaster = -1;
        log_debug(logger, "Desconectado del MASTER exitosamente");
    }

    if (socketStorage != -1) {
        log_debug(logger, "Cerrando conexión con STORAGE...");
        disconnectServer(socketStorage);
        socketStorage = -1;
        log_debug(logger, "Desconectado del STORAGE exitosamente");
    }

    log_debug(logger, "Worker %s desconectado exitosamente de todos los módulos", worker_id);
    return;
}

// ==================== FUNCIONES DE THREADING ====================

/**
 * @brief Thread dedicado a la comunicación con el Master
 *
 * Este thread se encarga de recibir y procesar todos los mensajes
 * provenientes del Master, incluyendo asignación de queries y desalojos.
 *
 * @param arg Argumentos del thread (no usado)
 * @return NULL
 */
void* thread_comunicacion_master(void* arg) {
    log_debug(logger, "Thread de comunicación con Master iniciado");
    esperar_mensajes_master();
    return NULL;
}

/**
 * @brief Thread dedicado a la ejecución de queries
 *
 * Este thread espera queries asignadas por el thread de comunicación
 * y las ejecuta secuencialmente usando el ciclo de instrucciones.
 *
 * @param arg Argumentos del thread (no usado)
 * @return NULL
 */
void* thread_ejecucion_queries(void* arg) {
    log_debug(logger, "Thread de ejecución de queries iniciado");

    while (thread_ejecucion_activo) {
        pthread_mutex_lock(&mutex_ejecucion);

        // Esperar hasta que haya una query pendiente (query_pendiente != NULL)
        while (query_pendiente == NULL && thread_ejecucion_activo) {
            pthread_cond_wait(&cond_nueva_query, &mutex_ejecucion);
        }

        if (!thread_ejecucion_activo) {
            pthread_mutex_unlock(&mutex_ejecucion);
            break;
        }

        // Tomar la query pendiente y hacerla actual
        query_actual = query_pendiente;
        query_pendiente = NULL; // Limpiar para la siguiente query

        pthread_mutex_unlock(&mutex_ejecucion);

        // Log obligatorio: Inicio de ejecución
        log_debug(logger, "Iniciando ejecución de Query - ID: %d, Archivo: %s, PC: %d",
                query_actual->query_id, query_actual->path_archivo, query_actual->program_counter);

        ciclo_de_instruccion(query_actual);

        // Solo sincronizar si la query NO terminó con error
        // (Si hubo error, no queremos intentar comunicarnos con Storage que puede estar caído)
        if (!query_actual->error_ocurrido) {
            // Sincronizar todas las páginas modificadas antes de liberar la query (FLUSH implícito)
            sincronizar_todas_las_paginas_modificadas();
        } else {
            log_debug(logger, "Query terminó con error - omitiendo sincronización de páginas");
        }

        // Limpiar query actual y liberar memoria
        free(query_actual->path_archivo);
        free(query_actual);
        query_actual = NULL;
    }

    log_debug(logger, "Thread de ejecución de queries terminado");
    return NULL;
}

// ==================== FUNCIONES DE COMUNICACIÓN ====================

/**
 * @brief Espera y procesa mensajes del módulo Master
 *
 * Esta función mantiene la conexión activa y procesa los mensajes
 * que llegan desde el módulo Master, incluyendo:
 * - WORKER_EXECUTE_QUERY: Asignación de queries nuevas o reanudadas
 * - WORKER_CANCEL: Cancelación de queries (no implementado)
 * - WORKER_DESALOJAR: Solicitudes de desalojo con PC
 * - ERROR_OP: Errores que requieren cerrar la conexión
 */
void esperar_mensajes_master()
{
    log_debug(logger, "Worker %s en espera de queries del MASTER...", worker_id);

    while (socketMaster != -1) {
        t_packet* packet = malloc(sizeof(t_packet));

        if (recv_packet(socketMaster, packet)) {
            log_debug(logger, "Mensaje recibido del MASTER: op_code=%d", packet->op_code);

            // Procesar el mensaje según el código de operación
            switch (packet->op_code) {
                case OK:
                    log_debug(logger, "Mensaje OK recibido del MASTER");
                    break;

                case WORKER_EXECUTE_QUERY:
                {
                    log_debug(logger, "Solicitud de ejecución de Query recibida del MASTER");

                    // Deserializar la información de la query
                    if (packet->payload != NULL && packet->payload_size > 0) {
                        t_worker_query_execution* query_exec = malloc(sizeof(t_worker_query_execution));
                        deserialize_worker_query_execution((char*)packet->payload, packet->payload_size, query_exec);

                        // LOG OBLIGATORIO: Recepción de Query
                        log_info(logger, "## Query %d: Se recibe la Query. El path de operaciones es: %s",
                                query_exec->query_id, query_exec->path_archivo);

                        // Delegar query al thread de ejecución dedicado
                        pthread_mutex_lock(&mutex_ejecucion);
                        query_pendiente = query_exec;
                        pthread_cond_signal(&cond_nueva_query);
                        pthread_mutex_unlock(&mutex_ejecucion);

                        log_debug(logger, "Query delegada al thread de ejecución");
                    } else {
                        log_error(logger, "Error: Información de query vacía recibida del MASTER");
                    }
                    break;
                }

                case WORKER_CANCEL:
                {
                    log_warning(logger, "## Solicitud de cancelación/desalojo recibida del MASTER");

                    // Deserializar el query_id que debe ser cancelado
                    int query_id_a_cancelar;
                    memcpy(&query_id_a_cancelar, packet->payload, sizeof(int));

                    pthread_mutex_lock(&mutex_ejecucion);

                    // Verificar si hay una query ejecutándose y si coincide con la que debe cancelarse
                    if (query_actual != NULL && query_actual->query_id == query_id_a_cancelar) {
                        log_debug(logger, "Cancelando Query %d por desconexión de Query Control",
                                query_actual->query_id);

                        // Marcar cancelación pendiente - será verificada en el ciclo de instrucción
                        // IMPORTANTE: NO liberamos query_actual aca para evitar race condition
                        // El thread de ejecución la liberará cuando detecte la cancelación
                        cancelacion_pendiente = true;

                        // Notificar al Master que la query fue cancelada
                        notificar_query_cancelada(query_actual->query_id);

                        log_debug(logger, "Query %d marcada para cancelación por solicitud del MASTER", query_id_a_cancelar);
                    } else if (query_actual != NULL) {
                        log_warning(logger, "Solicitud de cancelación para Query %d, pero ejecutando Query %d - ignorando",
                                   query_id_a_cancelar, query_actual->query_id);
                    } else {
                        log_debug(logger, "Solicitud de cancelación para Query %d, pero no hay query ejecutándose - ignorando",
                                 query_id_a_cancelar);
                    }

                    pthread_mutex_unlock(&mutex_ejecucion);
                    break;
                }

                case WORKER_DESALOJAR:
                {
                    log_debug(logger, "Solicitud de desalojo con PC recibida del MASTER");

                    // Deserializar request
                    t_worker_desalojar_request desalojar_req;
                    deserialize_worker_desalojar_request((char*)packet->payload, packet->payload_size, &desalojar_req);

                    // LOG OBLIGATORIO: Desalojo de Query
                    log_info(logger, "## Query %d: Desalojada por pedido del Master", desalojar_req.query_id);

                    // Marcar desalojo pendiente - será verificado en el ciclo de instrucción
                    desalojo_pendiente = true;

                    log_debug(logger, "Desalojo marcado como pendiente para Query %d", desalojar_req.query_id);

                    break;
                }

                case ERROR_OP:
                    log_error(logger, "Error recibido del MASTER - cerrando conexión");
                    liberar_packet(packet);
                    return;

                default:
                    log_warning(logger, "Código de operación desconocido recibido del MASTER: %d", packet->op_code);
                    break;
            }

            liberar_packet(packet);
        } else {
            log_warning(logger, "Conexión con MASTER perdida o error al recibir mensaje");
            liberar_packet(packet);
            break;
        }
    }

    log_debug(logger, "Worker %s finalizando espera de mensajes del MASTER", worker_id);
}

// ==================== FUNCIONES DE DESALOJO ====================

/**
 * @brief Envía respuesta PC al Master cuando se completa el desalojo
 * @param query_id ID de la query desalojada
 * @param pc Program counter final
 */
void notificar_query_cancelada(int query_id) {
    // Crear packet de notificación de cancelación
    t_packet* cancel_packet = create_packet(WORKER_CANCELLED,
                                          sizeof(int),
                                          &query_id,
                                          NULL);

    if (send_packet(socketMaster, cancel_packet)) {
        log_debug(logger, "Query %d cancelada - notificación enviada al MASTER", query_id);
    } else {
        log_error(logger, "Error enviando notificación de cancelación para Query %d", query_id);
    }

    destroy_packet(cancel_packet);
}

void enviar_respuesta_pc_desalojo(int query_id, int pc) {
    t_worker_pc_response pc_response = {
        .query_id = query_id,
        .program_counter = pc,
        .success = true
    };

    char* payload;
    size_t payload_size;
    serialize_worker_pc_response(&pc_response, &payload, &payload_size);

    t_packet* response_packet = create_packet(WORKER_PC_RESPONSE,
                                            payload_size,
                                            payload,
                                            NULL);

    if (send_packet(socketMaster, response_packet)) {
        log_debug(logger, "Query %d desalojada completamente, PC %d enviado al master", query_id, pc);
    } else {
        log_error(logger, "Error enviando respuesta PC para Query %d desalojada", query_id);
    }

    destroy_packet(response_packet);
    free(payload);
}
