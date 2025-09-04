#include "module_tads.h"

/**
 * DOCUMENTACIÓN: CÓMO CREAR FUNCIONES DE SERIALIZACIÓN Y DESERIALIZACIÓN
 * =========================================================================
 *
 * Las funciones de serialización convierten estructuras en C a un buffer de bytes
 * que puede ser enviado a través de la red. La deserialización hace el proceso inverso.
 *
 * PASOS PARA CREAR FUNCIONES DE SERIALIZACIÓN:
 *
 * 1. CALCULAR EL TAMAÑO TOTAL:
 *    - Para cada string: sizeof(size_t) + strlen(string) + 1
 *    - Para cada int/entero: sizeof(int) o sizeof(tipo)
 *    - Sumar todos los tamaños para obtener el tamaño total del buffer
 *
 * 2. ASIGNAR MEMORIA:
 *    - *buffer = malloc(*size);
 *    - Inicializar offset = 0 para llevar control de la posición
 *
 * 3. SERIALIZAR CADA CAMPO:
 *    Para strings:
 *    - memcpy(buffer + offset, &longitud_string, sizeof(size_t));
 *    - offset += sizeof(size_t);
 *    - memcpy(buffer + offset, string, longitud_string);
 *    - offset += longitud_string;
 *
 *    Para enteros:
 *    - memcpy(buffer + offset, &valor_entero, sizeof(int));
 *    - offset += sizeof(int);
 *
 * PASOS PARA CREAR FUNCIONES DE DESERIALIZACIÓN:
 *
 * 1. INICIALIZAR:
 *    - size_t offset = 0;
 *    - Declarar variables para longitudes de strings
 *
 * 2. DESERIALIZAR CADA CAMPO EN EL MISMO ORDEN:
 *    Para strings:
 *    - memcpy(&longitud_string, buffer + offset, sizeof(size_t));
 *    - offset += sizeof(size_t);
 *    - estructura->campo = malloc(longitud_string);
 *    - memcpy(estructura->campo, buffer + offset, longitud_string);
 *    - offset += longitud_string;
 *
 *    Para enteros:
 *    - memcpy(&estructura->campo, buffer + offset, sizeof(int));
 *    - offset += sizeof(int);
 *
 * IMPORTANTE:
 * - El orden de serialización y deserialización DEBE ser exactamente el mismo
 * - Siempre incluir el '\0' en los strings (+1 en strlen)
 * - Verificar que offset no exceda el tamaño del buffer
 * - Liberar memoria en las funciones que consumen las estructuras deserializadas
 */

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
