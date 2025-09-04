#include "master_config.h"

master_config_t *cargar_configuracion_master(char *path)
{
    t_config *config = cargarConfiguracion(path);

    master_config_t *master_config = malloc(sizeof(master_config_t));
    master_config->ip = string_duplicate(config_get_string_value(config, "IP_MASTER"));
    master_config->puerto_escucha = string_duplicate(config_get_string_value(config, "PUERTO_MASTER"));
    master_config->log_level = string_duplicate(config_get_string_value(config, "LOG_LEVEL"));

    config_destroy(config);
    return master_config;
}

void liberar_configuracion_master(master_config_t *config)
{
    free(config->ip);
    free(config->puerto_escucha);
    free(config->log_level);
    free(config);
}
