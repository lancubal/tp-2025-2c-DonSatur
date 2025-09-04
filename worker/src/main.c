#include <worker_config.h>
#include "worker_conexion.h"
#include <utils/config.h>
#include <utils/logger.h>
#include <pthread.h>
#include <stdlib.h>
#include <stdio.h>
#include <commons/collections/list.h>

// Variables globales
t_log *logger = NULL;
worker_config_t *worker_config = NULL;
char *worker_id = NULL;

int main(int argc, char *argv[])
{
    // Verificar que se hayan pasado los parámetros correctos
    if (argc != 3) {
        printf("Uso: %s [archivo_config] [ID Worker]\n", argv[0]);
        printf("Ejemplo: %s worker.config WORKER_01\n", argv[0]);
        exit(EXIT_FAILURE);
    }

    // Obtener los parámetros de línea de comandos
    char *archivo_config = argv[1];
    worker_id = argv[2];

    // Cargar la configuracion
    worker_config = cargar_configuracion_worker(archivo_config);

    // Iniciar el logger
    t_log_level log_level = log_level_from_string(worker_config->log_level);
    logger = crear_logger_con_nivel(log_level);
    log_debug(logger, "Iniciando módulo worker");
    log_debug(logger, "Worker ID: %s", worker_id);
    log_debug(logger, "Configuración worker cargada correctamente");

    iniciarConexiones();

    log_debug(logger, "Finalizando módulo worker");
    fin_conexion();
}
