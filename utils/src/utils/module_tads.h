#ifndef MODULE_TADS_H
#define MODULE_TADS_H

#include <stdint.h>
#include <stddef.h>
#include <malloc.h>
#include <commons/collections/list.h>
#include <sys/time.h>
#include <string.h>
#include <commons/string.h>
#include <semaphore.h>

// Estructura para información de query (Query Control -> Master)
typedef struct {
    char* archivo_query;
    int prioridad;
} t_query_info;

// Estructura para ejecución de query en worker (Master -> Worker)
typedef struct {
    int query_id;
    char* path_archivo;
    int program_counter;
} t_worker_query_execution;

// Estructuras para operaciones de Storage
typedef struct {
    int query_id;
    char* archivo;
    char* tag;
} t_storage_create;

typedef struct {
    int query_id;
    char* archivo;
    char* tag;
    int tamaño;
} t_storage_truncate;

typedef struct {
    int query_id;
    char* archivo;
    char* tag;
    int numero_bloque;
} t_storage_read;

typedef struct {
    int query_id;
    char* archivo;
    char* tag;
    int numero_bloque;
    char* datos;
} t_storage_write;

typedef struct {
    int query_id;
    char* archivo_origen;
    char* tag_origen;
    char* archivo_destino;
    char* tag_destino;
} t_storage_tag;

typedef struct {
    int query_id;
    char* archivo;
    char* tag;
} t_storage_file_op; // Para COMMIT, FLUSH, DELETE

// Estructura para resultado de query (datos leídos)
typedef struct {
    char* file_name;    // Nombre del archivo
    char* tag;          // Tag del archivo
    char* datos;        // Datos leídos
} t_query_result;

typedef struct {
    int query_id;
    int program_counter;
} t_worker_desalojo;

typedef struct {
    int query_id;
} t_worker_finished;

// Estructura para respuesta del handshake de storage
typedef struct {
    int block_size;
} t_storage_handshake_response;

// Estructuras para mensajes de desalojo
typedef struct {
    int query_id;
} t_worker_desalojar_request;

typedef struct {
    int query_id;
    int program_counter;
    bool success;
} t_worker_pc_response;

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

void serialize_worker_desalojo(t_worker_desalojo* desalojo, char** buffer, size_t* size);
void deserialize_worker_desalojo(char* buffer, size_t size, t_worker_desalojo* desalojo);

void serialize_worker_finished(t_worker_finished* finished, char** buffer, size_t* size);
void deserialize_worker_finished(char* buffer, size_t size, t_worker_finished* finished);

// Funciones para serialización de storage handshake response
void serialize_storage_handshake_response(t_storage_handshake_response* response, char** buffer, size_t* size);
void deserialize_storage_handshake_response(char* buffer, size_t size, t_storage_handshake_response* response);

// Funciones para serialización de mensajes de desalojo
void serialize_worker_desalojar_request(t_worker_desalojar_request* request, char** buffer, size_t* size);
void deserialize_worker_desalojar_request(char* buffer, size_t size, t_worker_desalojar_request* request);

void serialize_worker_pc_response(t_worker_pc_response* response, char** buffer, size_t* size);
void deserialize_worker_pc_response(char* buffer, size_t size, t_worker_pc_response* response);

// ==================== ESTRUCTURAS PARA LOCKING DE FILETAGS ====================

// Estructura para solicitar lock sobre un FileTag
typedef struct {
    int query_id;
    char* archivo;
    char* tag;
} t_storage_filetag_lock_request;

// Estructura interna para manejo de locks en Storage
typedef struct {
    char* archivo;
    char* tag;
    int owner_query_id;
    bool is_locked;
    time_t lock_time;
    t_list* waiters;  // Lista de workers esperando este lock
    sem_t wait_semaphore;  // Semáforo para bloquear workers esperando
} t_filetag_lock;

// Estructura para workers en espera
typedef struct {
    int query_id;
    int worker_id;
    int client_socket;
    time_t wait_start_time;
} t_lock_waiter;

// Funciones para serialización de lock requests
void serialize_storage_filetag_lock_request(t_storage_filetag_lock_request* request, char** buffer, size_t* size);
void deserialize_storage_filetag_lock_request(char* buffer, size_t size, t_storage_filetag_lock_request* request);

#endif // MODULE_TADS_H
