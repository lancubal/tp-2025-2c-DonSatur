#ifndef WORKER_CONEXION_H
#define WORKER_CONEXION_H

#include "worker_config.h"
#include "ciclo_de_instruccion.h"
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
#include <sys/socket.h>
#include <unistd.h>
#include <utils/module_tads.h>

extern char *worker_id;
extern int storage_block_size;
extern t_worker_query_execution* query_actual;

bool realizar_handshake_storage();
void iniciarConexiones();
void iniciarThreads();
int server_escuchar(char* server_name);
void procesar_conexion(void* void_args);
void fin_conexion();
void esperar_mensajes_master();
void* thread_comunicacion_master(void* arg);
void* thread_ejecucion_queries(void* arg);
void procesar_ejecucion_query(t_worker_query_execution* query_exec);
void notificar_query_terminada(int query_id);
void solicitar_desalojo_asincrono(int query_id);
// Funciones de comunicación y respuesta
void enviar_respuesta_pc_desalojo(int query_id, int pc);
void notificar_query_cancelada(int query_id);
void enviarResultadoQuery(int query_id, int result);

#endif // WORKER_CONEXION_H
