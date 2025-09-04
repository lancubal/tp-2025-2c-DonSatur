#include "query_config.h"

query_config_t *cargar_configuracion_query(char *path)
{
    t_config *config = cargarConfiguracion(path);

    query_config_t *query_config = malloc(sizeof(query_config_t));
    query_config->ip_master = string_duplicate(config_get_string_value(config, "IP_MASTER"));
    query_config->puerto_escucha = string_duplicate(config_get_string_value(config, "PUERTO_MASTER"));
    query_config->log_level = string_duplicate(config_get_string_value(config, "LOG_LEVEL"));

    config_destroy(config);
    return query_config;
}

void liberar_configuracion_query(query_config_t *config)
{
    free(config->ip_master);
    free(config->puerto_escucha);
    free(config->log_level);
    free(config);
}
