#ifndef MEMORIA_SWAP_H
#define MEMORIA_SWAP_H

#include <memoria_config.h>
#include <commons/collections/list.h>
#include <utils/logger.h>
#include "memoria_estructuras.h"
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    int PID;
    size_t size;
    size_t offset_base;
    int paginas;
    int accesos_tablas_paginas; // Cantidad de accesos a tablas de páginas
    int instrucciones_solicitadas; // Cantidad de instrucciones solicitadas
    int bajadas_a_swap; // Cantidad de bajadas a SWAP
    int subidas_a_memoria; // Cantidad de subidas a memoria principal
    int lecturas_memoria; // Cantidad de lecturas de memoria
    int escrituras_memoria; // Cantidad de escrituras de memoria
} swap_proc_t;

typedef t_list swapfile_t;
extern swapfile_t* swapfile;
extern memoria_config_t* memoria_config;
extern int obtener_cantidad_paginas(int PID);

// Funciones para manejar SWAP
swapfile_t* inicializar_swapfile();
void agregar_proceso_swap(int PID, size_t tamanio_proceso, metricas_proceso_t* metricas);
metricas_proceso_t* quitar_proceso_swap(int PID);
void liberar_swapfile();
void escribir_pagina_swap(FILE* swap_file, int PID, void* pagina, int numero_pagina);
void leer_pagina_swap(FILE* swap_file, int PID, void* buffer, int numero_pagina);
size_t calcular_offset_swap(int PID, int numero_pagina);
void loggear_bytes_swap(const void* buffer, int PID, int numero_pagina, size_t offset, const char* contexto);

#endif // MEMORIA_SWAP_H
