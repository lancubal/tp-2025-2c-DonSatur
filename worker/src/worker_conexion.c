#include "worker_conexion.h"

typedef struct
{
    int fd;
    char *server_name;
} t_procesar_conexion_args;

int socketMaster = -1;
int socketStorage = -1;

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

    // Después de los handshakes exitosos, quedarse esperando mensajes del master
    esperar_mensajes_master();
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

                        // Log obligatorio: Query asignada
                        log_info(logger, "## Query asignada - ID: %d, Archivo: %s",
                                query_exec->query_id, query_exec->path_archivo);

                        // Procesar la ejecución de la query
                        procesar_ejecucion_query(query_exec);

                        // Liberar memoria
                        free(query_exec->path_archivo);
                        free(query_exec);
                    } else {
                        log_error(logger, "Error: Información de query vacía recibida del MASTER");
                    }
                    break;
                }

                case WORKER_CANCEL:
                    log_warning(logger, "## Solicitud de cancelación/desalojo recibida del MASTER");
                    // Pausar la ejecución actual
                    pausar_ejecucion();
                    log_info(logger, "Query pausada por solicitud de desalojo");
                    break;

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
 * @param query_exec Información de la query a ejecutar
 */
void procesar_ejecucion_query(t_worker_query_execution* query_exec) {
    log_debug(logger, "Iniciando procesamiento de Query ID: %d", query_exec->query_id);

    // Log obligatorio: Inicio de ejecución
    log_info(logger, "## Iniciando ejecución de Query - ID: %d, Archivo: %s",
             query_exec->query_id, query_exec->path_archivo);

    // Ejecutar la query usando el intérprete
    bool resultado = ejecutar_query_desde_archivo(query_exec->path_archivo);

    if (resultado) {
        // Log obligatorio: Query completada exitosamente
        log_info(logger, "## Query completada exitosamente - ID: %d", query_exec->query_id);
        log_debug(logger, "Query ID %d ejecutada exitosamente", query_exec->query_id);
    } else {
        // Log obligatorio: Query falló
        log_info(logger, "## Query falló durante la ejecución - ID: %d", query_exec->query_id);
        log_error(logger, "Error al ejecutar Query ID %d desde archivo: %s",
                 query_exec->query_id, query_exec->path_archivo);
    }

    // Notificar al Master que la query terminó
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
