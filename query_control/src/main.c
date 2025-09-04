#include <query_config.h>
//#include "master_conexion.h"
#include <utils/config.h>
#include <utils/logger.h>
#include <pthread.h>
#include <stdlib.h>
#include <commons/collections/list.h>

// Variables globales
t_log *logger = NULL;
query_config_t *query_config = NULL;

int main(void)
{
    // Cargar la configuracion
    query_config = cargar_configuracion_query("query.config");

    // Iniciar el logger
    t_log_level log_level = log_level_from_string(query_config->log_level);
    logger = crear_logger_con_nivel(log_level);
    log_debug(logger, "Iniciando módulo query");
    log_debug(logger, "Configuración query cargada correctamente");

    //iniciarConexiones();

    //while(server_escuchar("Servidor Query"));

    log_debug(logger, "Finalizando módulo query");
    //fin_conexion();
}
