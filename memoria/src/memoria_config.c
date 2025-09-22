#include "memoria_config.h"

memoria_config_t* cargar_configuracion_memoria(char* path) {
    t_config* config = cargarConfiguracion(path);

    memoria_config_t* memoria_config = malloc(sizeof(memoria_config_t));
    memoria_config->puerto_escucha = string_duplicate(config_get_string_value(config, "PUERTO_ESCUCHA"));
    memoria_config->tam_memoria = config_get_int_value(config, "TAM_MEMORIA");
    memoria_config->tam_pagina = config_get_int_value(config, "TAM_PAGINA");
    memoria_config->entradas_por_tabla = config_get_int_value(config, "ENTRADAS_POR_TABLA");
    memoria_config->cantidad_niveles = config_get_int_value(config, "CANTIDAD_NIVELES");
    memoria_config->retardo_memoria = config_get_int_value(config, "RETARDO_MEMORIA");
    memoria_config->path_swapfile = string_duplicate(config_get_string_value(config, "PATH_SWAPFILE"));
    memoria_config->retardo_swap = config_get_int_value(config, "RETARDO_SWAP");
    memoria_config->log_level = string_duplicate(config_get_string_value(config, "LOG_LEVEL"));
    memoria_config->dump_path = string_duplicate(config_get_string_value(config, "DUMP_PATH"));

    config_destroy(config);
    return memoria_config;
}

void liberar_configuracion_memoria(memoria_config_t* config) {
    free(config->puerto_escucha);
    free(config->path_swapfile);
    free(config->log_level);
    free(config->dump_path);
    free(config->path_instrucciones);
    free(config);
}
