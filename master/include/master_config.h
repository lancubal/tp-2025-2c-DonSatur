#ifndef MASTER_CONFIG_H
#define MASTER_CONFIG_H

#include <utils/config.h>
#include <utils/logger.h>
#include <commons/string.h>
#include <stdlib.h>

// Estructura para almacenar la configuración del Master
typedef struct
{
    char* puerto_escucha;
    char* algoritmo_planificacion;
    int tiempo_aging;
    char* log_level;
} master_config_t;

// Variable global para la configuración del Master
extern master_config_t *master_config;

// Funcion para cargar la configuración del Master
master_config_t *cargar_configuracion_master(char *path);

// Funcion para liberar la memoria de la configuración del Master
void liberar_configuracion_master(master_config_t *config);

#endif // MASTER_CONFIG_H
