#include <master_config.h>
#include "master_conexion.h"
#include <utils/config.h>
#include <utils/logger.h>
#include <pthread.h>
#include <stdlib.h>
#include <commons/collections/list.h>

// Variables globales
t_log *logger = NULL;
master_config_t *master_config = NULL;

int main(void)
{
    // Cargar la configuracion
    master_config = cargar_configuracion_master("master.config");

    // Iniciar el logger
    t_log_level log_level = log_level_from_string(master_config->log_level);
    logger = crear_logger_con_nivel(log_level);
    log_debug(logger, "Iniciando módulo master");
    log_debug(logger, "Configuración master cargada correctamente");

    iniciarConexiones();

    while(server_escuchar("Servidor Master"));

    log_debug(logger, "Finalizando módulo master");
    fin_conexion();
}
