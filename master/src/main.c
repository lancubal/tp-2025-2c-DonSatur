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

int main(int argc, char* argv[])
{
    // Verificar parámetros
    if (argc != 2) {
        printf("Uso: %s <archivo_configuracion>\n", argv[0]);
        printf("Ejemplo: %s master.config\n", argv[0]);
        exit(EXIT_FAILURE);
    }

    // Cargar la configuracion
    master_config = cargar_configuracion_master(argv[1]);
    if (master_config == NULL) {
        printf("Error: No se pudo cargar la configuración desde %s\n", argv[1]);
        exit(EXIT_FAILURE);
    }

    // Iniciar el logger
    t_log_level log_level = log_level_from_string(master_config->log_level);
    logger = crear_logger_con_nombre_y_nivel("master.log", log_level);

    log_info(logger, "=== INICIANDO MASTER ===");
    log_debug(logger, "Archivo de configuración: %s", argv[1]);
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
