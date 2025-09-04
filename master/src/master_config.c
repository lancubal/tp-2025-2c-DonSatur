#include "master_config.h"

master_config_t *cargar_configuracion_master(char *path)
{
    t_config *config = cargarConfiguracion(path);

    master_config_t *master_config = malloc(sizeof(master_config_t));
    master_config->puerto_escucha = string_duplicate(config_get_string_value(config, "PUERTO_ESCUCHA"));
    master_config->algoritmo_planificacion = string_duplicate(config_get_string_value(config, "ALGORITMO_PLANIFICACION"));
    master_config->tiempo_aging = config_get_int_value(config, "TIEMPO_AGING");
    master_config->log_level = string_duplicate(config_get_string_value(config, "LOG_LEVEL"));

    config_destroy(config);
    return master_config;
}

void liberar_configuracion_master(master_config_t *config)
{
    free(config->puerto_escucha);
    free(config->algoritmo_planificacion);
    free(config->log_level);
    free(config);
}
