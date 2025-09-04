#include "module_tads.h"
#include <string.h>
#include <commons/string.h>

// Funciones para serialización de query_info
void serialize_query_info(t_query_info* query_info, char** buffer, size_t* size) {
    size_t archivo_len = strlen(query_info->archivo_query) + 1;

    *size = sizeof(size_t) +            // Tamaño del string archivo_query
            archivo_len +               // String archivo_query
            sizeof(int);                // prioridad

    *buffer = malloc(*size);
    size_t offset = 0;

    // Serializar archivo_query
    memcpy(*buffer + offset, &archivo_len, sizeof(size_t));
    offset += sizeof(size_t);
    memcpy(*buffer + offset, query_info->archivo_query, archivo_len);
    offset += archivo_len;

    // Serializar prioridad
    memcpy(*buffer + offset, &query_info->prioridad, sizeof(int));
}

void deserialize_query_info(char* buffer, size_t size, t_query_info* query_info) {
    size_t offset = 0;
    size_t archivo_len;

    // Deserializar archivo_query
    memcpy(&archivo_len, buffer + offset, sizeof(size_t));
    offset += sizeof(size_t);

    query_info->archivo_query = malloc(archivo_len);
    memcpy(query_info->archivo_query, buffer + offset, archivo_len);
    offset += archivo_len;

    // Deserializar prioridad
    memcpy(&query_info->prioridad, buffer + offset, sizeof(int));
}

// Funciones para serialización de query_result
void serialize_query_result(t_query_result* query_result, char** buffer, size_t* size) {
    size_t file_name_len = strlen(query_result->file_name) + 1;
    size_t tag_len = strlen(query_result->tag) + 1;
    size_t datos_len = strlen(query_result->datos) + 1;

    *size = sizeof(size_t) +            // Tamaño del string file_name
            file_name_len +             // String file_name
            sizeof(size_t) +            // Tamaño del string tag
            tag_len +                   // String tag
            sizeof(size_t) +            // Tamaño del string datos
            datos_len;                  // String datos

    *buffer = malloc(*size);
    size_t offset = 0;

    // Serializar file_name
    memcpy(*buffer + offset, &file_name_len, sizeof(size_t));
    offset += sizeof(size_t);
    memcpy(*buffer + offset, query_result->file_name, file_name_len);
    offset += file_name_len;

    // Serializar tag
    memcpy(*buffer + offset, &tag_len, sizeof(size_t));
    offset += sizeof(size_t);
    memcpy(*buffer + offset, query_result->tag, tag_len);
    offset += tag_len;

    // Serializar datos
    memcpy(*buffer + offset, &datos_len, sizeof(size_t));
    offset += sizeof(size_t);
    memcpy(*buffer + offset, query_result->datos, datos_len);
}

void deserialize_query_result(char* buffer, size_t size, t_query_result* query_result) {
    size_t offset = 0;
    size_t file_name_len, tag_len, datos_len;

    // Deserializar file_name
    memcpy(&file_name_len, buffer + offset, sizeof(size_t));
    offset += sizeof(size_t);

    query_result->file_name = malloc(file_name_len);
    memcpy(query_result->file_name, buffer + offset, file_name_len);
    offset += file_name_len;

    // Deserializar tag
    memcpy(&tag_len, buffer + offset, sizeof(size_t));
    offset += sizeof(size_t);

    query_result->tag = malloc(tag_len);
    memcpy(query_result->tag, buffer + offset, tag_len);
    offset += tag_len;

    // Deserializar datos
    memcpy(&datos_len, buffer + offset, sizeof(size_t));
    offset += sizeof(size_t);

    query_result->datos = malloc(datos_len);
    memcpy(query_result->datos, buffer + offset, datos_len);
}
