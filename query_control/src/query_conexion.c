#include "query_conexion.h"

typedef struct
{
    int fd;
    char *server_name;
} t_procesar_conexion_args;

int socketMaster = -1;

void iniciarConexiones()
{
    socketMaster = connectToServer(query_config->ip_master, query_config->puerto_master);

    // Log obligatorio: Conexión al master
    log_info(logger, "## Conexión al Master exitosa. IP: %s, Puerto: %s",
             query_config->ip_master, query_config->puerto_master);

    t_query_info query_info;
    query_info.archivo_query = archivo_query;
    query_info.prioridad = prioridad;

    char* payload;
    size_t payload_size;

    serialize_query_info(&query_info, &payload, &payload_size);
    t_packet* packet = malloc(sizeof(t_packet));
    packet->op_code = QUERY_HANDSHAKE;
    packet->payload_size = payload_size;
    packet->payload = payload;

    // Log obligatorio: Envío de Query
    log_info(logger, "## Solicitud de ejecución de Query: %s, prioridad: %d",
             archivo_query, prioridad);

    send_packet(socketMaster, packet);
    free(payload);
    free(packet);

    t_packet* respuesta = malloc(sizeof(t_packet));
    if (recv_packet(socketMaster, respuesta)) {
        if (respuesta->op_code == OK) {
            log_debug(logger, "Handshake con MASTER exitoso");
            free(respuesta->payload);
            free(respuesta);

            // Después del handshake exitoso, quedarse esperando mensajes del master
            esperar_mensajes_master();
        } else {
            log_error(logger, "Error en el handshake con MASTER: código de operación %d", respuesta->op_code);
            free(respuesta->payload);
            free(respuesta);
        }
    } else {
        log_error(logger, "Error al recibir respuesta del handshake con MASTER");
        free(respuesta);
        return;
    }
}

/**
 * @brief Finaliza todas las conexiones y libera los recursos utilizados.
 *
 * Esta función se encarga de desconectar el socket de servidor de la Memoria
 * y liberar los recursos utilizados por el logger.
 */
void fin_conexion()
{
    disconnectServer(socketMaster);
    log_debug(logger, "Terminado conexiones Query");
    return;
}

/**
 * @brief Espera y procesa mensajes del módulo master.
 *
 * Esta función mantiene la conexión activa y procesa los mensajes
 * que llegan desde el módulo master después del handshake.
 */
void esperar_mensajes_master()
{
    log_debug(logger, "Query en espera de mensajes del MASTER...");

    while (socketMaster != -1) {
        t_packet* packet = malloc(sizeof(t_packet));

        if (recv_packet(socketMaster, packet)) {
            log_debug(logger, "Mensaje recibido del MASTER: op_code=%d", packet->op_code);

            // Procesar el mensaje según el código de operación
            switch (packet->op_code) {
                case OK:
                    log_debug(logger, "Mensaje OK recibido del MASTER");
                    break;

                case QUERY_RESULT:
                {
                    log_info(logger, "Resultado de query recibido del MASTER");

                    // Procesar la información leída por la Query
                    if (packet->payload != NULL && packet->payload_size > 0) {
                        // Deserializar el resultado de la query
                        t_query_result* resultado = malloc(sizeof(t_query_result));
                        deserialize_query_result((char*)packet->payload, packet->payload_size, resultado);

                        // Log obligatorio: Lectura de archivo con formato específico
                        log_info(logger, "## Lectura realizada: Archivo %s:%s, contenido: %s",
                                resultado->file_name, resultado->tag, resultado->datos);

                        // Mostrar los resultados
                        printf("RESULTADO QUERY: Archivo=%s, Tag=%s, Datos=%s\n",
                               resultado->file_name, resultado->tag, resultado->datos);

                        // Liberar memoria
                        free(resultado->file_name);
                        free(resultado->tag);
                        free(resultado->datos);
                        free(resultado);
                    } else {
                        log_warning(logger, "Resultado de query vacío recibido");
                    }
                    break;
                }                case QUERY_FINISHED:
                {
                    log_info(logger, "Query finalizada - Aviso recibido del MASTER");

                    // Procesar el aviso de finalización
                    if (packet->payload != NULL && packet->payload_size > 0) {
                        char* mensaje_finalizacion = malloc(packet->payload_size + 1);
                        memcpy(mensaje_finalizacion, packet->payload, packet->payload_size);
                        mensaje_finalizacion[packet->payload_size] = '\0';

                        // Log obligatorio: Finalización de la Query con motivo
                        log_info(logger, "## Query Finalizada - %s", mensaje_finalizacion);
                        printf("QUERY FINALIZADA: %s\n", mensaje_finalizacion);

                        free(mensaje_finalizacion);
                    } else {
                        // Log obligatorio: Finalización de la Query sin motivo específico
                        log_info(logger, "## Query Finalizada - Completada exitosamente");
                        printf("QUERY FINALIZADA\n");
                    }

                    // La query ha terminado, salir del bucle
                    free(packet->payload);
                    free(packet);
                    return;
                }

                case QUERY_ERROR:
                    // Log obligatorio: Finalización de la Query por error en ejecución
                    log_info(logger, "## Query Finalizada - Error durante ejecución");
                    if (packet->payload != NULL && packet->payload_size > 0) {
                        char* mensaje_error = malloc(packet->payload_size + 1);
                        memcpy(mensaje_error, packet->payload, packet->payload_size);
                        mensaje_error[packet->payload_size] = '\0';
                        log_error(logger, "Error durante ejecución: %s", mensaje_error);
                        free(mensaje_error);
                    } else {
                        log_error(logger, "Error durante ejecución (sin detalles)");
                    }
                    free(packet->payload);
                    free(packet);
                    return;

                case ERROR_OP:
                    // Log obligatorio: Finalización de la Query por error
                    log_info(logger, "## Query Finalizada - Error recibido del MASTER");
                    log_error(logger, "Error recibido del MASTER");
                    free(packet->payload);
                    free(packet);
                    return;

                default:
                    log_warning(logger, "Código de operación desconocido recibido: %d", packet->op_code);
                    break;
            }

            free(packet->payload);
            free(packet);
        } else {
            // Log obligatorio: Finalización de la Query por error de conexión
            log_info(logger, "## Query Finalizada - Error de conexión con el MASTER");
            log_error(logger, "Error al recibir mensaje del MASTER o conexión cerrada");
            free(packet);
            break;
        }
    }

    // Log obligatorio: Finalización de la Query por fin del bucle
    log_info(logger, "## Query Finalizada - Conexión terminada");
    log_debug(logger, "Finalizando espera de mensajes del MASTER");
}
