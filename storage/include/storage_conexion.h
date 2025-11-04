#ifndef STORAGE_CONEXION_H
#define STORAGE_CONEXION_H

#include "storage_config.h"
#include "storage_filesystem.h"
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
#include <unistd.h>

void iniciarConexiones();
int server_escuchar(char* server_name);
void procesar_conexion(void* void_args);
void fin_conexion();

#endif // STORAGE_CONEXION_H
