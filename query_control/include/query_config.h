#ifndef QUERY_CONFIG_H
#define QUERY_CONFIG_H

#include <utils/config.h>
#include <utils/logger.h>
#include <commons/string.h>
#include <stdlib.h>

// Estructura para almacenar la configuración del Query
typedef struct
{
    char *ip_master;
    char *puerto_escucha;
    char *log_level;
} query_config_t;

// Variable global para la configuración del Query
extern query_config_t *query_config;

// Funcion para cargar la configuración del Query
query_config_t *cargar_configuracion_query(char *path);

// Funcion para liberar la memoria de la configuración del Query
void liberar_configuracion_query(query_config_t *config);

#endif // QUERY_CONFIG_H
