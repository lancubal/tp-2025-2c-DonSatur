#ifndef MEMORIA_CONFIG_H
#define MEMORIA_CONFIG_H

#include <utils/config.h>
#include <utils/logger.h>
#include <commons/string.h>
#include <stdlib.h>

/* Estructura para la configuración del módulo de memoria */
typedef struct {
    char* puerto_escucha;
    int tam_memoria; // Tamaño del espacio de usuario en bytes
    int tam_pagina; // Tamaño de las páginas en bytes
    int entradas_por_tabla; // Cantidad de entradas por tabla
    int cantidad_niveles; // Cantidad de niveles de paginación
    int retardo_memoria; // Retardo en milisegundos para responder peticiones de memoria
    char* path_swapfile; // Path del archivo de SWAP
    int retardo_swap; // Retardo en milisegundos para responder peticiones de SWAP
    char* log_level; // Nivel de detalle máximo para logs
    char* dump_path; // Path para almacenar archivos de DUMP
    char* path_instrucciones; // Path donde se encuentran los scripts de instrucciones
} memoria_config_t;

/* Variable global para la configuración */
extern memoria_config_t* memoria_config;

/* Función para cargar la configuración del módulo de memoria */
memoria_config_t* cargar_configuracion_memoria(char* path);

/* Función para liberar la configuración */
void liberar_configuracion_memoria(memoria_config_t* config);

#endif // MEMORIA_CONFIG_H
