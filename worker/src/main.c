#include <worker_config.h>
// #include "query_conexion.h"
#include <utils/config.h>
#include <utils/logger.h>
#include <pthread.h>
#include <stdlib.h>
#include <commons/collections/list.h>

// Variables globales
t_log *logger = NULL;
worker_config_t *worker_config = NULL;

int main(void)
{
    // Cargar la configuracion
    worker_config = cargar_configuracion_worker("worker.config");

    // Iniciar el logger
    t_log_level log_level = log_level_from_string(worker_config->log_level);
    logger = crear_logger_con_nivel(log_level);
    log_debug(logger, "Iniciando módulo worker");
    log_debug(logger, "Configuración worker cargada correctamente");

    // iniciarConexiones();

    log_debug(logger, "Finalizando módulo worker");
    // fin_conexion();
}
