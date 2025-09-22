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



extern t_list* filesTags_en_memoria;
extern void* espacio_usuario;

typedef struct {
    int PID; //identificador 
    int accesos_tablas_paginas; //Cantidad de accesos a tablas de paginas 
    int lectura_memoria; // Cantidad de lecturas 
    int escritura_memoria; // Cantidad de escrituras 
} filesTags_en_memoria_t;





#endif