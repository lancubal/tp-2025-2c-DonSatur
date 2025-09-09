#ifndef WORKER_CONEXION_H
#define WORKER_CONEXION_H

#include "worker_config.h"
#include "worker_interpreter.h"
#include <utils/module_tads.h>

#include <stdint.h>
#include <string.h>
#include <inttypes.h>
#include <commons/log.h>
#include <pthread.h>
#include <sockets/server.h>
#include "sockets/protocol.h"
#include "sockets/client.h"
#include <semaphore.h>

extern char *worker_id;

void iniciarConexiones();
int server_escuchar(char* server_name);
void procesar_conexion(void* void_args);
void fin_conexion();
void esperar_mensajes_master();
void procesar_ejecucion_query(t_worker_query_execution* query_exec);
void notificar_query_terminada(int query_id);

#endif // WORKER_CONEXION_H
