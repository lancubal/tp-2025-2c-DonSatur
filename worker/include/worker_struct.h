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
    int PID;                            //identificador 
    size_t tamanio;                     //tamanio de filetag en bytes 
    tabla_pagina_t* tabla_de_paginas;   //Puntero al espacio asignado en memoria 
} filesTags_memoria_t;

typedef struct tabla_pagina {
    int frame;                      // marco en donde se encuentra la pagina 
    bool bit_de_Presencia;          // 1 si esta en memoria 
    bool bit_de_Modificacion;       // 1 si fue escrita/modificada
    bool bit_de_Uso;                // 1 si fue recientemente accedida
    time_t ultima_referencia;       // tiempo LRU
    int numero_de_pagina_virtual; 
} tabla_pagina_t;

// Estructura para devolver los resultados de la traducción
typedef struct {
    int nro_frame;
    int desplazamiento;
    tabla_pagina_t* entrada_pagina;   // Contexto de la página virtual
} direccion_fisica_t;

typedef struct {
    int PID_propietario;              // PID de la página cargada en este marco
    tabla_pagina_t* entrada_asociada; // Puntero a la entrada de tabla de página del FileTag.
                                      // Permite modificar directamente los bits (U, D) de la página.
} marco_fisico_control_t;


#endif