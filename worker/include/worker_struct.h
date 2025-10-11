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
    size_t cantidad_de_paginas; 
    instrucciones_t* instrucciones; // instruccasignado iones del proceso(no se si va)
    tabla_pagina_t* tabla_de_paginas; //Puntero al espacio asignado en memoria 
} filesTags_memoria_t;

typedef struct tabla_pagina {
    int frame; // marco en donde se encuentra la pagina 
    int bitDePresencia; // 0 o 1 
} tabla_pagina_t;

typedef struct {
    int* entradas;
    int desplazamiento;
} direccion_virtual_t;



#endif