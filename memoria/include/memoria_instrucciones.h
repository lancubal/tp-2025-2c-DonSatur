#ifndef MEMORIA_INSTRUCCIONES_H
#define MEMORIA_INSTRUCCIONES_H

#include <commons/collections/list.h>
#include <utils/logger.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <utils/module_tads.h>
#include <pthread.h>
#include <semaphore.h>

extern t_list* instrucciones_en_memoria; // Lista global de instrucciones en memoria
extern pthread_mutex_t mutex_instrucciones_en_memoria; // Mutex para proteger el acceso a instrucciones_en_memoria

instrucciones_t* cargar_instrucciones(char* path, int PID);
instrucciones_t* buscar_instrucciones_por_PID(int PID);
void liberar_instrucciones(instrucciones_t* instrucciones);
void liberar_instrucciones_por_PID(int PID);
instruccion_t* obtener_instruccion(int PID, int pc);

void log_instruccion(void* elemento);

#endif // MEMORIA_INSTRUCCIONES_H
