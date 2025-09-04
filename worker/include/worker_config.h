#ifndef WORKER_CONFIG_H
#define WORKER_CONFIG_H

#include <utils/config.h>
#include <utils/logger.h>
#include <commons/string.h>
#include <stdlib.h>

// Estructura para almacenar la configuración del Query
typedef struct
{
    char* ip_master;
    char* puerto_master;
    char* ip_storage;
    char* puerto_storage;
    int tam_memoria;
    int retardo_memoria;
    char* algoritmo_reemplazo;
    char* path_queries;
    char* log_level;
} worker_config_t;

// Variable global para la configuración del Worker
extern worker_config_t *worker_config;

// Funcion para cargar la configuración del Worker
worker_config_t *cargar_configuracion_worker(char *path);

// Funcion para liberar la memoria de la configuración del Worker
void liberar_configuracion_worker(worker_config_t *config);

#endif // WORKER_CONFIG_H
