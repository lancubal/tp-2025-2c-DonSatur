#include <worker_config.h>
#include "worker_conexion.h"
#include "ciclo_de_instruccion.h"
#include "worker_memoria.h"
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
t_list* filesTags_en_memoria = NULL; // Lista global de filestags
void* espacio_usuario = NULL; // Espacio de memoria destinado al usuario 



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
    if (worker_config == NULL) {
        printf("Error: No se pudo cargar la configuración desde %s\n", archivo_config);
        exit(EXIT_FAILURE);
    }

    // Iniciar el logger
    char log_filename[64];
    snprintf(log_filename, sizeof(log_filename), "worker_%s.log", worker_id);
    t_log_level log_level = log_level_from_string(worker_config->log_level);
    logger = crear_logger_con_nombre_y_nivel(log_filename, log_level);

    log_info(logger, "=== INICIANDO WORKER %s ===", worker_id);
    log_debug(logger, "Archivo de configuración: %s", archivo_config);
    log_debug(logger, "Worker ID: %s", worker_id);
    log_debug(logger, "Master: %s:%s", worker_config->ip_master, worker_config->puerto_master);
    log_debug(logger, "Storage: %s:%s", worker_config->ip_storage, worker_config->puerto_storage);
    log_debug(logger, "Tamaño de memoria: %d KB", worker_config->tam_memoria);
    log_debug(logger, "Retardo de memoria: %d ms", worker_config->retardo_memoria);
    log_debug(logger, "Algoritmo de reemplazo: %s", worker_config->algoritmo_reemplazo);
    log_debug(logger, "Path queries: %s", worker_config->path_queries);

    // Inicializar memoria interna y intérprete
    inicializar_memoria();

    // Iniciar conexiones con Storage y Master
    iniciarConexiones();

    log_info(logger, "=== FINALIZANDO WORKER %s ===", worker_id);

    // Finalizar componentes
    finalizar_memoria();
    fin_conexion();

    // Liberar recursos
    liberar_configuracion_worker(worker_config);

    return 0;
}
