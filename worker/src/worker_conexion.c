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
    // Primero conectarse al STORAGE
    log_debug(logger, "Conectando al módulo STORAGE...");
    socketStorage = connectToServer(worker_config->ip_storage, worker_config->puerto_storage);
    if (socketStorage == -1) {
        log_error(logger, "Error al conectar con el STORAGE en %s:%s", worker_config->ip_storage, worker_config->puerto_storage);
        exit(EXIT_FAILURE);
    }

    // Realizar handshake con STORAGE
    t_packet* packet = create_packet(STORAGE_HANDSHAKE, strlen(worker_id) + 1, worker_id, NULL);
    send_packet(socketStorage, packet);
    destroy_packet(packet);

    t_packet* respuesta = malloc(sizeof(t_packet));
    if (recv_packet(socketStorage, respuesta)) {
        if (respuesta->op_code == OK) {
            log_debug(logger, "Handshake con STORAGE exitoso");
        } else {
            log_error(logger, "Error en el handshake con STORAGE: código de operación %d", respuesta->op_code);
            free(respuesta->payload);
            free(respuesta);
            exit(EXIT_FAILURE);
        }
        free(respuesta->payload);
        free(respuesta);
    } else {
        log_error(logger, "Error al recibir respuesta del handshake con STORAGE");
        free(respuesta);
        exit(EXIT_FAILURE);
    }

    // Luego conectarse al MASTER
    log_debug(logger, "Conectando al módulo MASTER...");
    socketMaster = connectToServer(worker_config->ip_master, worker_config->puerto_master);
    if (socketMaster == -1) {
        log_error(logger, "Error al conectar con el MASTER en %s:%s", worker_config->ip_master, worker_config->puerto_master);
        exit(EXIT_FAILURE);
    }

    // Realizar handshake con MASTER enviando el ID del worker
    packet = create_packet(WORKER_HANDSHAKE, strlen(worker_id) + 1, worker_id, NULL);
    send_packet(socketMaster, packet);
    destroy_packet(packet);

    respuesta = malloc(sizeof(t_packet));
    if (recv_packet(socketMaster, respuesta)) {
        if (respuesta->op_code == OK) {
            log_debug(logger, "Handshake con MASTER exitoso - Worker ID: %s registrado", worker_id);
        } else {
            log_error(logger, "Error en el handshake con MASTER: código de operación %d", respuesta->op_code);
            free(respuesta->payload);
            free(respuesta);
            exit(EXIT_FAILURE);
        }
        free(respuesta->payload);
        free(respuesta);
    } else {
        log_error(logger, "Error al recibir respuesta del handshake con MASTER");
        free(respuesta);
        exit(EXIT_FAILURE);
    }

    log_debug(logger, "Worker %s conectado exitosamente a STORAGE y MASTER", worker_id);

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
    if (socketMaster != -1) {
        disconnectServer(socketMaster);
        log_debug(logger, "Desconectado del MASTER");
    }

    if (socketStorage != -1) {
        disconnectServer(socketStorage);
        log_debug(logger, "Desconectado del STORAGE");
    }

    log_debug(logger, "Terminadas todas las conexiones del Worker %s", worker_id);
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
    log_debug(logger, "Worker %s en espera de mensajes del MASTER...", worker_id);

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
                    log_warning(logger, "Código de operación desconocido recibido del MASTER: %d", packet->op_code);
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

    log_debug(logger, "Worker %s finalizando espera de mensajes del MASTER", worker_id);
}
