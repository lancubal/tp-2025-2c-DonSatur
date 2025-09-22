#ifndef MEMORIA_ESTRUCTURAS_H
#define MEMORIA_ESTRUCTURAS_H

#include <commons/collections/list.h>
#include <commons/bitarray.h>
#include <utils/logger.h>
#include <stdlib.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>
#include <math.h>
#include <stdbool.h>
#include <string.h>
#include "memoria_instrucciones.h"
#include "memoria_config.h"
#include <pthread.h>
#include <semaphore.h>

extern t_list* procesos_en_memoria; // Lista global de procesos en memoria
extern void* espacio_usuario; // Espacio de memoria destinado al usuario
extern pthread_mutex_t mutex_procesos_en_memoria; // Mutex para proteger el acceso a procesos_en_memoria

// Estructura para representar las métricas de un proceso
typedef struct {
    int PID; // Identificador del proceso
    int accesos_tablas_paginas; // Cantidad de accesos a tablas de páginas
    int instrucciones_solicitadas; // Cantidad de instrucciones solicitadas
    int bajadas_a_swap; // Cantidad de bajadas a SWAP
    int subidas_a_memoria; // Cantidad de subidas a memoria principal
    int lecturas_memoria; // Cantidad de lecturas de memoria
    int escrituras_memoria; // Cantidad de escrituras de memoria
} metricas_proceso_t;

typedef struct pagina {
    int frame;
} pagina_t;

typedef struct tabla_pagina {
    void** entradas; // Puede ser tabla_pagina* o pagina_t* según el nivel
    int nivel;
} tabla_pagina_t;

// Estructura para representar un proceso en memoria
typedef struct {
    int PID; // Identificador del proceso
    void* espacio_asignado; // Puntero al espacio asignado en memoria
    size_t size; // Tamaño del espacio asignado
    metricas_proceso_t* metricas; // Métricas del proceso
    instrucciones_t* instrucciones; // Instrucciones del proceso
    tabla_pagina_t* tabla_raiz;
} proceso_memoria_t;

// Estructura para representar una dirección virtual
typedef struct {
    int* entradas;
    int desplazamiento;
} direccion_virtual_t;


// Funciones para manejar procesos en memoria
void inicializar_memoria_usuario();
proceso_memoria_t* inicializar_proceso(int PID, size_t size);
void suspender_proceso(proceso_memoria_t* proceso);
bool suspender_proceso_por_PID(int PID);
void desuspender_proceso(proceso_memoria_t* proceso);
bool desuspender_proceso_por_PID(int PID);
void finalizar_proceso(proceso_memoria_t* proceso);
void finalizar_proceso_por_PID(int PID);
bool escribir_espacio_usuario(proceso_memoria_t* proceso, size_t direccion, const void* buffer, size_t cantidad);
bool leer_espacio_usuario(proceso_memoria_t* proceso, size_t direccion, void* buffer, size_t cantidad);
proceso_memoria_t* buscar_proceso(int PID);
int obtener_cantidad_paginas(int PID);

// Funciones para manejar el espacio de memoria de usuario
void inicializar_bitmap_frames();
int contar_frames_libres();
direccion_virtual_t descomponer_direccion(size_t direccion, int niveles, int entradas_por_tabla, int bits_desplazamiento);
int traducir_direccion(proceso_memoria_t* proceso, size_t direccion_virtual, int* frame, int* desplazamiento);
int acceder_tabla_paginas(proceso_memoria_t* proceso, size_t direccion_virtual);
void leer_pagina_completa(int frame, void* buffer_destino);
void actualizar_pagina_completa(int frame, const void* buffer_origen);
bool memory_dump_proceso(proceso_memoria_t* proceso);
bool memory_dump_proceso_por_PID(int PID);
bool write_espacio_usuario(int frame, size_t desplazamiento, const void* buffer, size_t cantidad);
bool read_espacio_usuario(int frame, size_t desplazamiento, void* buffer, size_t cantidad);

// Funciones para manejar las metricas
metricas_proceso_t* inicializar_metricas(int PID);
void loggear_metricas(metricas_proceso_t* metricas);
void liberar_metricas(metricas_proceso_t* metricas);

// Funciones auxixliares para loggear estructuras
void loggear_tablas_paginas();
void loggear_bitmap();
void loggear_swapfile();
void loggear_procesos_en_memoria();
void loggear_contenido_swapfile();
void loggear_bytes_pagina(const void* pagina, int PID, int numero_pagina, const char* contexto);
void loggear_tabla_paginas_PID(int PID);
#endif // MEMORIA_ESTRUCTURAS_H
