#include "worker_config.h"

worker_config_t *cargar_configuracion_worker(char *path)
{
    t_config *config = cargarConfiguracion(path);

    worker_config_t *worker_config = malloc(sizeof(worker_config_t));
    worker_config->ip_master = string_duplicate(config_get_string_value(config, "IP_MASTER"));
    worker_config->puerto_master = string_duplicate(config_get_string_value(config, "PUERTO_MASTER"));
    worker_config->ip_storage = string_duplicate(config_get_string_value(config, "IP_STORAGE"));
    worker_config->puerto_storage = string_duplicate(config_get_string_value(config, "PUERTO_STORAGE"));
    worker_config->tam_memoria = config_get_int_value(config, "TAM_MEMORIA");
    worker_config->tam_pagina = config_get_int_value(config, "TAM_PAGINA");
    worker_config->retardo_memoria = config_get_int_value(config, "RETARDO_MEMORIA");
    worker_config->algoritmo_reemplazo = string_duplicate(config_get_string_value(config, "ALGORITMO_REEMPLAZO"));
    worker_config->path_queries = string_duplicate(config_get_string_value(config, "PATH_QUERIES"));
    worker_config->log_level = string_duplicate(config_get_string_value(config, "LOG_LEVEL"));
    config_destroy(config);
    return worker_config;
}

void liberar_configuracion_worker(worker_config_t *config)
{
    free(config->ip_master);
    free(config->puerto_master);
    free(config->ip_storage);
    free(config->puerto_storage);
    free(config->algoritmo_reemplazo);
    free(config->path_queries);
    free(config->log_level);
    free(config);
}
