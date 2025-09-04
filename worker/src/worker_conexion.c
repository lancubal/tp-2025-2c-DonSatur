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
    socketMaster = connectToServer(worker_config->ip_master, worker_config->puerto_master);
    if (socketMaster == -1) {
        log_error(logger, "Error al conectar con el MASTER en %s:%s", worker_config->ip_master, worker_config->puerto_master);
        exit(EXIT_FAILURE);
    }

    socketStorage = connectToServer(worker_config->ip_storage, worker_config->puerto_storage);
    if (socketStorage == -1) {
        log_error(logger, "Error al conectar con el STORAGE en %s:%s", worker_config->ip_storage, worker_config->puerto_storage);
        exit(EXIT_FAILURE);
    }
    // Realizar handshake con MASTER
    char* worker_id = "WORKER";
    t_packet* packet = create_packet(MASTER_HANDSHAKE, strlen(worker_id) + 1, worker_id, NULL);
    send_packet(socketMaster, packet);
    destroy_packet(packet);

    t_packet* respuesta = malloc(sizeof(t_packet));
    if (recv_packet(socketMaster, respuesta)) {
        if (respuesta->op_code == OK) {
            log_debug(logger, "Handshake con MASTER exitoso");
        } else {
            log_error(logger, "Error en el handshake con MASTER: código de operación %d", respuesta->op_code);
        }
        free(respuesta->payload);
        free(respuesta);
    } else {
        log_error(logger, "Error al recibir respuesta del handshake con MASTER");
        free(respuesta);
        return;
    }

    // Realizar handshake con STORAGE
    packet = create_packet(STORAGE_HANDSHAKE, strlen(worker_id) + 1, worker_id, NULL);
    send_packet(socketStorage, packet);
    destroy_packet(packet);
    respuesta = malloc(sizeof(t_packet));
    if (recv_packet(socketStorage, respuesta)) {
        if (respuesta->op_code == OK) {
            log_debug(logger, "Handshake con STORAGE exitoso");
        } else {
            log_error(logger, "Error en el handshake con STORAGE: código de operación %d", respuesta->op_code);
        }
        free(respuesta->payload);
        free(respuesta);
    } else {
        log_error(logger, "Error al recibir respuesta del handshake con STORAGE");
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
