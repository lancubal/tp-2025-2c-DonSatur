#ifndef MODULE_TADS_H
#define MODULE_TADS_H

#include <stdint.h>
#include <stddef.h>
#include <malloc.h>
#include <commons/collections/list.h>
#include <sys/time.h>
#include <string.h>
#include <commons/string.h>

// Estructura para información de query (handshake)
typedef struct {
    char* archivo_query;
    int prioridad;
} t_query_info;

// Estructura para resultado de query (datos leídos)
typedef struct {
    char* file_name;    // Nombre del archivo
    char* tag;          // Tag del archivo
    char* datos;        // Datos leídos
} t_query_result;

// Funciones para serialización de query_info
void serialize_query_info(t_query_info* query_info, char** buffer, size_t* size);
void deserialize_query_info(char* buffer, size_t size, t_query_info* query_info);

// Funciones para serialización de query_result
void serialize_query_result(t_query_result* query_result, char** buffer, size_t* size);
void deserialize_query_result(char* buffer, size_t size, t_query_result* query_result);

#endif // MODULE_TADS_H
