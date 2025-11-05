#ifndef STORAGE_CONEXION_H
#define STORAGE_CONEXION_H

#include "storage_config.h"
#include "storage_filesystem.h"
#include "storage_errors.h"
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
#include <dirent.h>
#include <sys/stat.h>

void iniciarConexiones();
int server_escuchar(char* server_name);
void procesar_conexion(void* void_args);
void fin_conexion();

// Variables globales para manejo de Workers
extern int workers_conectados;
extern pthread_mutex_t workers_mutex;

// Funciones para manejo de Workers
void worker_conectado(int worker_id);
void worker_desconectado(int worker_id);

// Funciones para manejar operaciones Storage con manejo de errores
storage_error_t manejar_storage_create(int query_id, const char* archivo, const char* tag);
storage_error_t manejar_storage_truncate(int query_id, const char* archivo, const char* tag, int tamaño);
storage_error_t manejar_storage_write(int query_id, const char* archivo, const char* tag, int direccion_base, const char* datos);
storage_error_t manejar_storage_read(int query_id, const char* archivo, const char* tag, int direccion_base, int tamaño, char** datos_output);
storage_error_t manejar_storage_tag(int query_id, const char* archivo_origen, const char* tag_origen, const char* archivo_destino, const char* tag_destino);
storage_error_t manejar_storage_commit(int query_id, const char* archivo, const char* tag);
storage_error_t manejar_storage_delete(int query_id, const char* archivo, const char* tag);

#endif // STORAGE_CONEXION_H
