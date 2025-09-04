#ifndef MASTER_CONEXION_H
#define MASTER_CONEXION_H

#include "master_config.h"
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


extern char* instrucciones[];

void iniciarConexiones();
int server_escuchar(char* server_name);
void procesar_conexion(void* void_args);
void fin_conexion();

#endif // MASTER_CONEXION_H
