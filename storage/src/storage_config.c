#include "storage_config.h"

storage_config_t *cargar_configuracion_storage(char *path)
{
    t_config *config = cargarConfiguracion(path);

    storage_config_t *storage_config = malloc(sizeof(storage_config_t));
    // Seteo el puerto del servidor. Van a ser conexiones concurrentes.
    storage_config->puerto_escucha = string_duplicate(config_get_string_value(config, "PUERTO_ESCUCHA"));
    // Flag para validar si se inicializan o cargan las estructuras del FS.
    storage_config->fresh_start = strcmp(config_get_string_value(config, "FRESH_START"), "TRUE") == 0;
    // Es el path donde se encuentran las estructuras del FS.
    storage_config->punto_montaje = string_duplicate(config_get_string_value(config, "PUNTO_MONTAJE"));
    // Retardos para simular latencias.
    storage_config->retardo_operacion = config_get_int_value(config, "RETARDO_OPERACION");
    storage_config->retardo_acceso_bloque = config_get_int_value(config, "RETARDO_ACCESO_BLOQUE");
    storage_config->log_level = string_duplicate(config_get_string_value(config, "LOG_LEVEL"));

    config_destroy(config);
    return storage_config;
}

void liberar_configuracion_storage(storage_config_t *config)
{
    free(config->puerto_escucha);
    free(config->punto_montaje);
    free(config->log_level);
    free(config);
}
