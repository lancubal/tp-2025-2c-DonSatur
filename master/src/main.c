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
    if (master_config == NULL) {
        printf("Error: No se pudo cargar la configuración desde master.config\n");
        exit(EXIT_FAILURE);
    }

    // Iniciar el logger
    t_log_level log_level = log_level_from_string(master_config->log_level);
    logger = crear_logger_con_nivel(log_level);

    log_info(logger, "=== INICIANDO MASTER ===");
    log_debug(logger, "Archivo de configuración: master.config");
    log_debug(logger, "Puerto de escucha: %s", master_config->puerto_escucha);
    log_debug(logger, "Algoritmo de planificación: %s", master_config->algoritmo_planificacion);
    log_debug(logger, "Tiempo aging: %d ms", master_config->tiempo_aging);
    log_debug(logger, "Configuración Master cargada correctamente");

    iniciarConexiones();

    while(server_escuchar("Servidor Master"));

    log_info(logger, "=== FINALIZANDO MASTER ===");
    fin_conexion();

    // Liberar recursos
    liberar_configuracion_master(master_config);

    return 0;
}
