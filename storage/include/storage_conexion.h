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

// Funciones para manejar operaciones Storage con manejo de errores
storage_error_t manejar_storage_create(const char* archivo, const char* tag);
storage_error_t manejar_storage_truncate(const char* archivo, const char* tag, int tamaño);
storage_error_t manejar_storage_write(const char* archivo, const char* tag, int direccion_base, const char* datos);
storage_error_t manejar_storage_read(const char* archivo, const char* tag, int direccion_base, int tamaño, char** datos_output);
storage_error_t manejar_storage_tag(const char* archivo_origen, const char* tag_origen, const char* archivo_destino, const char* tag_destino);
storage_error_t manejar_storage_commit(const char* archivo, const char* tag);
storage_error_t manejar_storage_delete(const char* archivo, const char* tag);

#endif // STORAGE_CONEXION_H
