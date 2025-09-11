#include "worker_conexion.h"

typedef struct
{
    int fd;
    char *server_name;
} t_procesar_conexion_args;

// Variables globales de sockets
int socketMaster = -1;
int socketStorage = -1;

// Variables para manejo de threads
pthread_t hilo_comunicacion;
pthread_t hilo_ejecucion;
pthread_mutex_t mutex_ejecucion = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t cond_nueva_query = PTHREAD_COND_INITIALIZER;

// Variables compartidas entre threads
t_worker_query_execution* query_pendiente = NULL;
t_worker_query_execution* query_actual = NULL; // Query en ejecución actual
bool thread_ejecucion_activo = true;

void iniciarConexiones()
{
    log_debug(logger, "Iniciando proceso de conexión del Worker %s", worker_id);

    // Primero conectarse al STORAGE
    log_debug(logger, "Conectando al módulo STORAGE en %s:%s...",
             worker_config->ip_storage, worker_config->puerto_storage);

    socketStorage = connectToServer(worker_config->ip_storage, worker_config->puerto_storage);
    if (socketStorage == -1) {
        log_error(logger, "ERROR: No se pudo conectar con el STORAGE en %s:%s",
                  worker_config->ip_storage, worker_config->puerto_storage);
        exit(EXIT_FAILURE);
    }
    log_debug(logger, "Conexión con STORAGE establecida exitosamente");

    // Realizar handshake con STORAGE
    log_debug(logger, "Realizando handshake con STORAGE...");
    t_packet* packet = create_packet(STORAGE_HANDSHAKE, strlen(worker_id) + 1, worker_id, NULL);

    if (!send_packet(socketStorage, packet)) {
        log_error(logger, "ERROR: No se pudo enviar handshake al STORAGE");
        destroy_packet(packet);
        exit(EXIT_FAILURE);
    }
    destroy_packet(packet);

    // Esperar respuesta del STORAGE
    t_packet* respuesta = malloc(sizeof(t_packet));
    if (recv_packet(socketStorage, respuesta)) {
        if (respuesta->op_code == OK) {
            log_debug(logger, "Handshake con STORAGE completado exitosamente");
        } else {
            log_error(logger, "ERROR: Handshake con STORAGE falló - código: %d", respuesta->op_code);
            free(respuesta->payload);
            free(respuesta);
            exit(EXIT_FAILURE);
        }
        free(respuesta->payload);
        free(respuesta);
    } else {
        log_error(logger, "ERROR: No se recibió respuesta del STORAGE");
        free(respuesta);
        exit(EXIT_FAILURE);
    }

    // Luego conectarse al MASTER
    log_debug(logger, "Conectando al módulo MASTER en %s:%s...",
             worker_config->ip_master, worker_config->puerto_master);

    socketMaster = connectToServer(worker_config->ip_master, worker_config->puerto_master);
    if (socketMaster == -1) {
        log_error(logger, "ERROR: No se pudo conectar con el MASTER en %s:%s",
                  worker_config->ip_master, worker_config->puerto_master);
        exit(EXIT_FAILURE);
    }
    log_debug(logger, "Conexión con MASTER establecida exitosamente");

    // Realizar handshake con MASTER enviando el ID del worker
    log_debug(logger, "Realizando handshake con MASTER (enviando Worker ID: %s)...", worker_id);
    packet = create_packet(WORKER_HANDSHAKE, strlen(worker_id) + 1, worker_id, NULL);

    if (!send_packet(socketMaster, packet)) {
        log_error(logger, "ERROR: No se pudo enviar handshake al MASTER");
        destroy_packet(packet);
        exit(EXIT_FAILURE);
    }
    destroy_packet(packet);

    // Esperar respuesta del MASTER
    respuesta = malloc(sizeof(t_packet));
    if (recv_packet(socketMaster, respuesta)) {
        if (respuesta->op_code == OK) {
            log_debug(logger, "Handshake con MASTER completado exitosamente - Worker %s registrado", worker_id);
        } else {
            log_error(logger, "ERROR: Handshake con MASTER falló - código: %d", respuesta->op_code);
            free(respuesta->payload);
            free(respuesta);
            exit(EXIT_FAILURE);
        }
        free(respuesta->payload);
        free(respuesta);
    } else {
        log_error(logger, "ERROR: No se recibió respuesta del MASTER");
        free(respuesta);
        exit(EXIT_FAILURE);
    }

    log_debug(logger, "Worker %s conectado exitosamente a STORAGE y MASTER", worker_id);
    log_debug(logger, "Worker %s listo para recibir y procesar queries", worker_id);

    // Crear thread de ejecución de queries
    if (pthread_create(&hilo_ejecucion, NULL, thread_ejecucion_queries, NULL) != 0) {
        log_error(logger, "Error al crear thread de ejecución de queries");
        exit(EXIT_FAILURE);
    }

    // Crear thread de comunicación con Master
    if (pthread_create(&hilo_comunicacion, NULL, thread_comunicacion_master, NULL) != 0) {
        log_error(logger, "Error al crear thread de comunicación con Master");
        exit(EXIT_FAILURE);
    }

    // Esperar a que terminen los threads
    pthread_join(hilo_comunicacion, NULL);
    pthread_join(hilo_ejecucion, NULL);
}

/**
 * @brief Finaliza todas las conexiones y libera los recursos utilizados.
 *
 * Esta función se encarga de desconectar los sockets de servidor del Master y Storage
 * y liberar los recursos utilizados por el logger.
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

/**
 * @brief Thread dedicado a la comunicación con el Master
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
        log_info(logger, "## Iniciando ejecución de Query - ID: %d, Archivo: %s, PC: %d",
                query_actual->query_id, query_actual->path_archivo, query_actual->program_counter);

        ciclo_de_instruccion(query_actual);

        // Limpiar query actual y liberar memoria
        free(query_actual->path_archivo);
        free(query_actual);
        query_actual = NULL;
    }

    log_debug(logger, "Thread de ejecución de queries terminado");
    return NULL;
}

/**
 * @brief Espera y procesa mensajes del módulo master.
 *
 * Esta función mantiene la conexión activa y procesa los mensajes
 * que llegan desde el módulo master después de los handshakes.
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
                    log_info(logger, "## Solicitud de ejecución de Query recibida del MASTER");

                    // Deserializar la información de la query
                    if (packet->payload != NULL && packet->payload_size > 0) {
                        t_worker_query_execution* query_exec = malloc(sizeof(t_worker_query_execution));
                        deserialize_worker_query_execution((char*)packet->payload, packet->payload_size, query_exec);

                        // Log obligatorio: Query asignada con información de PC
                        if (query_exec->program_counter > 0) {
                            log_info(logger, "## Query reanudada - ID: %d, Archivo: %s, PC: %d",
                                    query_exec->query_id, query_exec->path_archivo, query_exec->program_counter);
                        } else {
                            log_info(logger, "## Query asignada - ID: %d, Archivo: %s, PC: %d (nueva)",
                                    query_exec->query_id, query_exec->path_archivo, query_exec->program_counter);
                        }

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
                    log_warning(logger, "## Solicitud de cancelación/desalojo recibida del MASTER");
                    /// TODO: Implementar cancelacion (por desconeccion de query)
                    log_info(logger, "Query pausada por solicitud de desalojo");
                    break;

                case WORKER_DESALOJAR:
                {
                    log_info(logger, "## Solicitud de desalojo con PC recibida del MASTER");

                    // Deserializar request
                    t_worker_desalojar_request desalojar_req;
                    deserialize_worker_desalojar_request((char*)packet->payload, packet->payload_size, &desalojar_req);

                    log_info(logger, "## Solicitud de desalojo para Query ID: %d", desalojar_req.query_id);

                    // Marcar desalojo pendiente - será verificado en el ciclo de instrucción
                    desalojo_pendiente = true;

                    log_debug(logger, "Desalojo marcado como pendiente para Query %d", desalojar_req.query_id);

                    break;
                }

                case ERROR_OP:
                    log_error(logger, "Error recibido del MASTER - cerrando conexión");
                    free(packet->payload);
                    free(packet);
                    return;

                default:
                    log_warning(logger, "Código de operación desconocido recibido del MASTER: %d", packet->op_code);
                    break;
            }

            free(packet->payload);
            free(packet);
        } else {
            log_warning(logger, "Conexión con MASTER perdida o error al recibir mensaje");
            free(packet);
            break;
        }
    }

    log_debug(logger, "Worker %s finalizando espera de mensajes del MASTER", worker_id);
}

/**
 * @brief Procesa la ejecución de una query asignada por el Master
 * @param query_exec Información de la query a ejecutar (incluye PC)
 */
void procesar_ejecucion_query(t_worker_query_execution* query_exec) {
    log_debug(logger, "Iniciando procesamiento de Query ID: %d con PC: %d", query_exec->query_id, query_exec->program_counter);

    // Log obligatorio: Inicio de ejecución
    log_info(logger, "## Iniciando ejecución de Query - ID: %d, Archivo: %s, PC: %d",
             query_exec->query_id, query_exec->path_archivo, query_exec->program_counter);

    // Ejecutar usando el ciclo de instrucción
    ciclo_de_instruccion(query_exec);

    // Cuando el ciclo termina, notificar al master
    notificar_query_terminada(query_exec->query_id);
}

/**
 * @brief Notifica al Master que una query ha terminado
 * @param query_id ID de la query que terminó
 */
void notificar_query_terminada(int query_id) {
    log_debug(logger, "Notificando al MASTER que Query ID %d ha terminado", query_id);

    // Crear un resultado final de la query
    t_query_result* resultado_final = malloc(sizeof(t_query_result));
    resultado_final->file_name = string_duplicate("QUERY_COMPLETED");
    resultado_final->tag = string_duplicate("FINAL");

    // Crear mensaje de finalización
    char mensaje_final[256];
    snprintf(mensaje_final, sizeof(mensaje_final), "Query %d completada exitosamente por Worker %s", query_id, worker_id);
    resultado_final->datos = string_duplicate(mensaje_final);

    // Serializar el resultado final
    char* serialized_result;
    size_t serialized_size;
    serialize_query_result(resultado_final, &serialized_result, &serialized_size);

    // Crear packet con el resultado serializado
    t_packet* packet = create_packet(WORKER_FINISHED, serialized_size, serialized_result, NULL);

    if (!send_packet(socketMaster, packet)) {
        log_error(logger, "Error al notificar finalización de Query ID %d al MASTER", query_id);
    } else {
        // Log obligatorio: Notificación enviada
        log_info(logger, "## Notificación de finalización enviada al MASTER - Query ID: %d", query_id);
        log_debug(logger, "Finalización de Query ID %d notificada exitosamente al MASTER", query_id);
    }

    // Liberar recursos
    free(resultado_final->file_name);
    free(resultado_final->tag);
    free(resultado_final->datos);
    free(resultado_final);
    free(serialized_result);
    destroy_packet(packet);
}

/**
 * @brief Envía respuesta PC al Master cuando se completa el desalojo
 * @param query_id ID de la query desalojada
 * @param pc Program counter final
 */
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
        log_info(logger, "Query %d desalojada completamente, PC %d enviado al master", query_id, pc);
    } else {
        log_error(logger, "Error enviando respuesta PC para Query %d desalojada", query_id);
    }

    destroy_packet(response_packet);
    free(payload);
}
