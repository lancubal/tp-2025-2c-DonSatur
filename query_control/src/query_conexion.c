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
