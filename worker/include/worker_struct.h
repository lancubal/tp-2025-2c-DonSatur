#ifndef WORKER_STRUCT_H
#define WORKER_STRUCT_H 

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
#include "worker_conexion.h"

typedef struct  {
    int frame;                      // marco en donde se encuentra la pagina
    bool bit_de_Presencia;          // 1 si esta en memoria
    bool bit_de_Modificacion;       // 1 si fue escrita/modificada
    bool bit_de_Uso;                // 1 si fue recientemente accedida
    time_t ultima_referencia;       // tiempo LRU
    int numero_de_pagina_virtual;
} tabla_pagina_t;

typedef struct {
    char* file;                        //nombre del archivo asociado
    char* tag;  //tag del archivo asociado, es el tipo de archivo, describe cómo el programa debe tratarlo o a qué grupo pertenece en memoria.
    size_t tamanio; // tamanio en bytes del proceso
    tabla_pagina_t* tabla_de_paginas; // puntero a la tdp del proceso
} fileTag_memoria_t;

typedef struct{
    int nro_frame;
    int desplazamiento;
    tabla_pagina_t* entrada_pagina;// Contexto de la página virtual
    //sin esta TDP debería Buscar en todas las tablas de páginas cuál corresponde a ese frame.
}direccion_fisica_t;

typedef struct{
    char* file;
    char* tag;
    tabla_pagina_t* entrada_asociada;//puntero a la entrada de la tabla de páginas que corresponde a la página virtual que se está queriendo acceder.
} marco_fisico_control_t;

#endif
