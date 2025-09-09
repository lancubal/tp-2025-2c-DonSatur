#ifndef MODULE_TADS_H
#define MODULE_TADS_H

#include <stdint.h>
#include <stddef.h>
#include <malloc.h>
#include <commons/collections/list.h>
#include <sys/time.h>
#include <string.h>
#include <commons/string.h>

// Estructura para información de query (Query Control -> Master)
typedef struct {
    char* archivo_query;
    int prioridad;
} t_query_info;

// Estructura para ejecución de query en worker (Master -> Worker)
typedef struct {
    int query_id;
    char* path_archivo;
} t_worker_query_execution;

// Estructuras para operaciones de Storage
typedef struct {
    char* archivo;
    char* tag;
} t_storage_create;

typedef struct {
    char* archivo;
    char* tag;
    int tamaño;
} t_storage_truncate;

typedef struct {
    char* archivo;
    int direccion_base;
    int tamaño;
} t_storage_read;

typedef struct {
    char* archivo;
    char* tag;
    int direccion_base;
    char* datos;
} t_storage_write;

typedef struct {
    char* archivo_origen;
    char* tag_origen;
    char* archivo_destino;
    char* tag_destino;
} t_storage_tag;

typedef struct {
    char* archivo;
    char* tag;
} t_storage_file_op; // Para COMMIT, FLUSH, DELETE

// Estructura para resultado de query (datos leídos)
typedef struct {
    char* file_name;    // Nombre del archivo
    char* tag;          // Tag del archivo
    char* datos;        // Datos leídos
} t_query_result;

// Funciones para serialización de query_info
void serialize_query_info(t_query_info* query_info, char** buffer, size_t* size);
void deserialize_query_info(char* buffer, size_t size, t_query_info* query_info);

// Funciones para serialización de worker_query_execution
void serialize_worker_query_execution(t_worker_query_execution* query_exec, char** buffer, size_t* size);
void deserialize_worker_query_execution(char* buffer, size_t size, t_worker_query_execution* query_exec);

// Funciones para serialización de operaciones de Storage
void serialize_storage_create(t_storage_create* create_op, char** buffer, size_t* size);
void deserialize_storage_create(char* buffer, size_t size, t_storage_create* create_op);

void serialize_storage_truncate(t_storage_truncate* truncate_op, char** buffer, size_t* size);
void deserialize_storage_truncate(char* buffer, size_t size, t_storage_truncate* truncate_op);

void serialize_storage_read(t_storage_read* read_op, char** buffer, size_t* size);
void deserialize_storage_read(char* buffer, size_t size, t_storage_read* read_op);

void serialize_storage_write(t_storage_write* write_op, char** buffer, size_t* size);
void deserialize_storage_write(char* buffer, size_t size, t_storage_write* write_op);

void serialize_storage_tag(t_storage_tag* tag_op, char** buffer, size_t* size);
void deserialize_storage_tag(char* buffer, size_t size, t_storage_tag* tag_op);

void serialize_storage_file_op(t_storage_file_op* file_op, char** buffer, size_t* size);
void deserialize_storage_file_op(char* buffer, size_t size, t_storage_file_op* file_op);

// Funciones para serialización de query_result
void serialize_query_result(t_query_result* query_result, char** buffer, size_t* size);
void deserialize_query_result(char* buffer, size_t size, t_query_result* query_result);

#endif // MODULE_TADS_H
