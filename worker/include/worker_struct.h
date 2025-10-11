#ifndef WORKER_ESTRUC_H
#define WORKER_ESTRUC_H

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
#include <pthread.h>
#include <semaphore.h>
#include "worker_config.h"

extern t_list* filesTags_memoria;
extern void* espacio_usuario;

// Representacion de un proceso en memoria
typedef struct {
    int PID; //identificador 
    void espacio_asignado; //Puntero al espacio asignado en memoria 
    size_t size; // tamanio del espacio asignado 
    instrucciones_t* instrucciones; // instrucciones del proceso(no se si va)
    tabla_pagina_t* tabla_raiz;
} filesTags_memoria_t;


typedef struct pagina {
    int frame; // Marco 
} pagina_t;

typedef struct tabla_pagina {
    void** entradas;
    int nivel;
} tabla_pagina_t;

typedef struct {
    int* entradas;
    int desplazamiento;
} direccion_virtual_t;



#endif