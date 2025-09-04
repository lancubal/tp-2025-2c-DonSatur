#ifndef STORAGE_CONFIG_H
#define STORAGE_CONFIG_H

#include <utils/config.h>
#include <utils/logger.h>
#include <commons/string.h>
#include <stdlib.h>
#include <string.h>

// Estructura para almacenar la configuración del Query
typedef struct
{
    char* puerto_escucha;
    bool fresh_start;
    char* punto_montaje;
    int retardo_operacion;
    int retardo_acceso_bloque;
    char* log_level;
} storage_config_t;

// Variable global para la configuración del Storage
extern storage_config_t *storage_config;

// Funcion para cargar la configuración del Storage
storage_config_t *cargar_configuracion_storage(char *path);

// Funcion para liberar la memoria de la configuración del Storage
void liberar_configuracion_storage(storage_config_t *config);

#endif // STORAGE_CONFIG_H
