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

                case ERROR_OP:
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
            log_error(logger, "Error al recibir mensaje del MASTER o conexión cerrada");
            free(packet);
            break;
        }
    }

    log_debug(logger, "Finalizando espera de mensajes del MASTER");
}
