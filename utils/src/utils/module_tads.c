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

void serialize_worker_query_execution(t_worker_query_execution* query_exec, char** buffer, size_t* size) {
    size_t path_len = strlen(query_exec->path_archivo) + 1;

    *size = sizeof(int) +               // query_id
            sizeof(size_t) +            // Tamaño del string path_archivo
            path_len +                  // String path_archivo
            sizeof(int);                // program_counter

    *buffer = malloc(*size);
    size_t offset = 0;

    // Serializar query_id
    memcpy(*buffer + offset, &query_exec->query_id, sizeof(int));
    offset += sizeof(int);

    // Serializar path_archivo
    memcpy(*buffer + offset, &path_len, sizeof(size_t));
    offset += sizeof(size_t);
    memcpy(*buffer + offset, query_exec->path_archivo, path_len);
    offset += path_len;

    // Serializar program_counter
    memcpy(*buffer + offset, &query_exec->program_counter, sizeof(int));
}

void deserialize_worker_query_execution(char* buffer, size_t size, t_worker_query_execution* query_exec) {
    size_t offset = 0;
    size_t path_len;

    // Deserializar query_id
    memcpy(&query_exec->query_id, buffer + offset, sizeof(int));
    offset += sizeof(int);

    // Deserializar path_archivo
    memcpy(&path_len, buffer + offset, sizeof(size_t));
    offset += sizeof(size_t);

    query_exec->path_archivo = malloc(path_len);
    memcpy(query_exec->path_archivo, buffer + offset, path_len);
    offset += path_len;

    // Deserializar program_counter
    memcpy(&query_exec->program_counter, buffer + offset, sizeof(int));
}

void serialize_storage_create(t_storage_create* create_op, char** buffer, size_t* size) {
    size_t archivo_len = strlen(create_op->archivo) + 1;
    size_t tag_len = strlen(create_op->tag) + 1;

    *size = sizeof(size_t) + archivo_len + sizeof(size_t) + tag_len;
    *buffer = malloc(*size);
    size_t offset = 0;

    // Serializar archivo
    memcpy(*buffer + offset, &archivo_len, sizeof(size_t));
    offset += sizeof(size_t);
    memcpy(*buffer + offset, create_op->archivo, archivo_len);
    offset += archivo_len;

    // Serializar tag
    memcpy(*buffer + offset, &tag_len, sizeof(size_t));
    offset += sizeof(size_t);
    memcpy(*buffer + offset, create_op->tag, tag_len);
}

void deserialize_storage_create(char* buffer, size_t size, t_storage_create* create_op) {
    size_t offset = 0;
    size_t archivo_len, tag_len;

    // Deserializar archivo
    memcpy(&archivo_len, buffer + offset, sizeof(size_t));
    offset += sizeof(size_t);
    create_op->archivo = malloc(archivo_len);
    memcpy(create_op->archivo, buffer + offset, archivo_len);
    offset += archivo_len;

    // Deserializar tag
    memcpy(&tag_len, buffer + offset, sizeof(size_t));
    offset += sizeof(size_t);
    create_op->tag = malloc(tag_len);
    memcpy(create_op->tag, buffer + offset, tag_len);
}

void serialize_storage_truncate(t_storage_truncate* truncate_op, char** buffer, size_t* size) {
    size_t archivo_len = strlen(truncate_op->archivo) + 1;
    size_t tag_len = strlen(truncate_op->tag) + 1;

    *size = sizeof(size_t) + archivo_len + sizeof(size_t) + tag_len + sizeof(int);
    *buffer = malloc(*size);
    size_t offset = 0;

    // Serializar archivo
    memcpy(*buffer + offset, &archivo_len, sizeof(size_t));
    offset += sizeof(size_t);
    memcpy(*buffer + offset, truncate_op->archivo, archivo_len);
    offset += archivo_len;

    // Serializar tag
    memcpy(*buffer + offset, &tag_len, sizeof(size_t));
    offset += sizeof(size_t);
    memcpy(*buffer + offset, truncate_op->tag, tag_len);
    offset += tag_len;

    // Serializar tamaño
    memcpy(*buffer + offset, &truncate_op->tamaño, sizeof(int));
}

void deserialize_storage_truncate(char* buffer, size_t size, t_storage_truncate* truncate_op) {
    size_t offset = 0;
    size_t archivo_len, tag_len;

    // Deserializar archivo
    memcpy(&archivo_len, buffer + offset, sizeof(size_t));
    offset += sizeof(size_t);
    truncate_op->archivo = malloc(archivo_len);
    memcpy(truncate_op->archivo, buffer + offset, archivo_len);
    offset += archivo_len;

    // Deserializar tag
    memcpy(&tag_len, buffer + offset, sizeof(size_t));
    offset += sizeof(size_t);
    truncate_op->tag = malloc(tag_len);
    memcpy(truncate_op->tag, buffer + offset, tag_len);
    offset += tag_len;

    // Deserializar tamaño
    memcpy(&truncate_op->tamaño, buffer + offset, sizeof(int));
}

void serialize_storage_read(t_storage_read* read_op, char** buffer, size_t* size) {
    size_t archivo_len = strlen(read_op->archivo) + 1;
    size_t tag_len = strlen(read_op->tag) + 1;

    *size = sizeof(size_t) + archivo_len + sizeof(size_t) + tag_len + sizeof(int);
    *buffer = malloc(*size);
    size_t offset = 0;

    // Serializar archivo
    memcpy(*buffer + offset, &archivo_len, sizeof(size_t));
    offset += sizeof(size_t);
    memcpy(*buffer + offset, read_op->archivo, archivo_len);
    offset += archivo_len;

    // Serializar tag
    memcpy(*buffer + offset, &tag_len, sizeof(size_t));
    offset += sizeof(size_t);
    memcpy(*buffer + offset, read_op->tag, tag_len);
    offset += tag_len;

    // Serializar numero_bloque
    memcpy(*buffer + offset, &read_op->numero_bloque, sizeof(int));
}

void deserialize_storage_read(char* buffer, size_t size, t_storage_read* read_op) {
    size_t offset = 0;
    size_t archivo_len;
    size_t tag_len;

    // Deserializar archivo
    memcpy(&archivo_len, buffer + offset, sizeof(size_t));
    offset += sizeof(size_t);
    read_op->archivo = malloc(archivo_len);
    memcpy(read_op->archivo, buffer + offset, archivo_len);
    offset += archivo_len;

    // Deserializar tag
    memcpy(&tag_len, buffer + offset, sizeof(size_t));
    offset += sizeof(size_t);
    read_op->tag = malloc(tag_len);
    memcpy(read_op->tag, buffer + offset, tag_len);
    offset += tag_len;

    // Deserializar numero_bloque
    memcpy(&read_op->numero_bloque, buffer + offset, sizeof(int));
}

void serialize_storage_write(t_storage_write* write_op, char** buffer, size_t* size) {
    size_t archivo_len = strlen(write_op->archivo) + 1;
    size_t tag_len = strlen(write_op->tag) + 1;
    size_t datos_len = strlen(write_op->datos) + 1;

    *size = sizeof(size_t) + archivo_len + sizeof(size_t) + tag_len +
            sizeof(int) + sizeof(size_t) + datos_len;
    *buffer = malloc(*size);
    size_t offset = 0;

    // Serializar archivo
    memcpy(*buffer + offset, &archivo_len, sizeof(size_t));
    offset += sizeof(size_t);
    memcpy(*buffer + offset, write_op->archivo, archivo_len);
    offset += archivo_len;

    // Serializar tag
    memcpy(*buffer + offset, &tag_len, sizeof(size_t));
    offset += sizeof(size_t);
    memcpy(*buffer + offset, write_op->tag, tag_len);
    offset += tag_len;

    // Serializar numero_bloque
    memcpy(*buffer + offset, &write_op->numero_bloque, sizeof(int));
    offset += sizeof(int);

    // Serializar datos
    memcpy(*buffer + offset, &datos_len, sizeof(size_t));
    offset += sizeof(size_t);
    memcpy(*buffer + offset, write_op->datos, datos_len);
}

void deserialize_storage_write(char* buffer, size_t size, t_storage_write* write_op) {
    size_t offset = 0;
    size_t archivo_len, tag_len, datos_len;

    // Deserializar archivo
    memcpy(&archivo_len, buffer + offset, sizeof(size_t));
    offset += sizeof(size_t);
    write_op->archivo = malloc(archivo_len);
    memcpy(write_op->archivo, buffer + offset, archivo_len);
    offset += archivo_len;

    // Deserializar tag
    memcpy(&tag_len, buffer + offset, sizeof(size_t));
    offset += sizeof(size_t);
    write_op->tag = malloc(tag_len);
    memcpy(write_op->tag, buffer + offset, tag_len);
    offset += tag_len;

    // Deserializar numero_bloque
    memcpy(&write_op->numero_bloque, buffer + offset, sizeof(int));
    offset += sizeof(int);

    // Deserializar datos
    memcpy(&datos_len, buffer + offset, sizeof(size_t));
    offset += sizeof(size_t);
    write_op->datos = malloc(datos_len);
    memcpy(write_op->datos, buffer + offset, datos_len);
}

void serialize_storage_tag(t_storage_tag* tag_op, char** buffer, size_t* size) {
    size_t archivo_origen_len = strlen(tag_op->archivo_origen) + 1;
    size_t tag_origen_len = strlen(tag_op->tag_origen) + 1;
    size_t archivo_destino_len = strlen(tag_op->archivo_destino) + 1;
    size_t tag_destino_len = strlen(tag_op->tag_destino) + 1;

    *size = sizeof(size_t) + archivo_origen_len + sizeof(size_t) + tag_origen_len +
            sizeof(size_t) + archivo_destino_len + sizeof(size_t) + tag_destino_len;
    *buffer = malloc(*size);
    size_t offset = 0;

    // Serializar archivo_origen
    memcpy(*buffer + offset, &archivo_origen_len, sizeof(size_t));
    offset += sizeof(size_t);
    memcpy(*buffer + offset, tag_op->archivo_origen, archivo_origen_len);
    offset += archivo_origen_len;

    // Serializar tag_origen
    memcpy(*buffer + offset, &tag_origen_len, sizeof(size_t));
    offset += sizeof(size_t);
    memcpy(*buffer + offset, tag_op->tag_origen, tag_origen_len);
    offset += tag_origen_len;

    // Serializar archivo_destino
    memcpy(*buffer + offset, &archivo_destino_len, sizeof(size_t));
    offset += sizeof(size_t);
    memcpy(*buffer + offset, tag_op->archivo_destino, archivo_destino_len);
    offset += archivo_destino_len;

    // Serializar tag_destino
    memcpy(*buffer + offset, &tag_destino_len, sizeof(size_t));
    offset += sizeof(size_t);
    memcpy(*buffer + offset, tag_op->tag_destino, tag_destino_len);
}

void deserialize_storage_tag(char* buffer, size_t size, t_storage_tag* tag_op) {
    size_t offset = 0;
    size_t archivo_origen_len, tag_origen_len, archivo_destino_len, tag_destino_len;

    // Deserializar archivo_origen
    memcpy(&archivo_origen_len, buffer + offset, sizeof(size_t));
    offset += sizeof(size_t);
    tag_op->archivo_origen = malloc(archivo_origen_len);
    memcpy(tag_op->archivo_origen, buffer + offset, archivo_origen_len);
    offset += archivo_origen_len;

    // Deserializar tag_origen
    memcpy(&tag_origen_len, buffer + offset, sizeof(size_t));
    offset += sizeof(size_t);
    tag_op->tag_origen = malloc(tag_origen_len);
    memcpy(tag_op->tag_origen, buffer + offset, tag_origen_len);
    offset += tag_origen_len;

    // Deserializar archivo_destino
    memcpy(&archivo_destino_len, buffer + offset, sizeof(size_t));
    offset += sizeof(size_t);
    tag_op->archivo_destino = malloc(archivo_destino_len);
    memcpy(tag_op->archivo_destino, buffer + offset, archivo_destino_len);
    offset += archivo_destino_len;

    // Deserializar tag_destino
    memcpy(&tag_destino_len, buffer + offset, sizeof(size_t));
    offset += sizeof(size_t);
    tag_op->tag_destino = malloc(tag_destino_len);
    memcpy(tag_op->tag_destino, buffer + offset, tag_destino_len);
}

void serialize_storage_file_op(t_storage_file_op* file_op, char** buffer, size_t* size) {
    size_t archivo_len = strlen(file_op->archivo) + 1;
    size_t tag_len = strlen(file_op->tag) + 1;

    *size = sizeof(size_t) + archivo_len + sizeof(size_t) + tag_len;
    *buffer = malloc(*size);
    size_t offset = 0;

    // Serializar archivo
    memcpy(*buffer + offset, &archivo_len, sizeof(size_t));
    offset += sizeof(size_t);
    memcpy(*buffer + offset, file_op->archivo, archivo_len);
    offset += archivo_len;

    // Serializar tag
    memcpy(*buffer + offset, &tag_len, sizeof(size_t));
    offset += sizeof(size_t);
    memcpy(*buffer + offset, file_op->tag, tag_len);
}

void deserialize_storage_file_op(char* buffer, size_t size, t_storage_file_op* file_op) {
    size_t offset = 0;
    size_t archivo_len, tag_len;

    // Deserializar archivo
    memcpy(&archivo_len, buffer + offset, sizeof(size_t));
    offset += sizeof(size_t);
    file_op->archivo = malloc(archivo_len);
    memcpy(file_op->archivo, buffer + offset, archivo_len);
    offset += archivo_len;

    // Deserializar tag
    memcpy(&tag_len, buffer + offset, sizeof(size_t));
    offset += sizeof(size_t);
    file_op->tag = malloc(tag_len);
    memcpy(file_op->tag, buffer + offset, tag_len);
}

void serialize_worker_desalojo(t_worker_desalojo* desalojo, char** buffer, size_t* size) {
    *size = sizeof(int) + sizeof(int);  // query_id + program_counter
    *buffer = malloc(*size);
    size_t offset = 0;

    // Serializar query_id
    memcpy(*buffer + offset, &desalojo->query_id, sizeof(int));
    offset += sizeof(int);

    // Serializar program_counter
    memcpy(*buffer + offset, &desalojo->program_counter, sizeof(int));
}

void deserialize_worker_desalojo(char* buffer, size_t size, t_worker_desalojo* desalojo) {
    size_t offset = 0;

    // Deserializar query_id
    memcpy(&desalojo->query_id, buffer + offset, sizeof(int));
    offset += sizeof(int);

    // Deserializar program_counter
    memcpy(&desalojo->program_counter, buffer + offset, sizeof(int));
}

void serialize_worker_finished(t_worker_finished* finished, char** buffer, size_t* size) {
    *size = sizeof(int);  // query_id
    *buffer = malloc(*size);

    // Serializar query_id
    memcpy(*buffer, &finished->query_id, sizeof(int));
}

void deserialize_worker_finished(char* buffer, size_t size, t_worker_finished* finished) {
    // Deserializar query_id
    memcpy(&finished->query_id, buffer, sizeof(int));
}

void serialize_worker_desalojar_request(t_worker_desalojar_request* request, char** buffer, size_t* size) {
    *size = sizeof(int);  // query_id
    *buffer = malloc(*size);

    // Serializar query_id
    memcpy(*buffer, &request->query_id, sizeof(int));
}

void deserialize_worker_desalojar_request(char* buffer, size_t size, t_worker_desalojar_request* request) {
    // Deserializar query_id
    memcpy(&request->query_id, buffer, sizeof(int));
}

void serialize_worker_pc_response(t_worker_pc_response* response, char** buffer, size_t* size) {
    *size = sizeof(int) + sizeof(int) + sizeof(bool);  // query_id + program_counter + success
    *buffer = malloc(*size);
    size_t offset = 0;

    // Serializar query_id
    memcpy(*buffer + offset, &response->query_id, sizeof(int));
    offset += sizeof(int);

    // Serializar program_counter
    memcpy(*buffer + offset, &response->program_counter, sizeof(int));
    offset += sizeof(int);

    // Serializar success
    memcpy(*buffer + offset, &response->success, sizeof(bool));
}

void deserialize_worker_pc_response(char* buffer, size_t size, t_worker_pc_response* response) {
    size_t offset = 0;

    // Deserializar query_id
    memcpy(&response->query_id, buffer + offset, sizeof(int));
    offset += sizeof(int);

    // Deserializar program_counter
    memcpy(&response->program_counter, buffer + offset, sizeof(int));
    offset += sizeof(int);

    // Deserializar success
    memcpy(&response->success, buffer + offset, sizeof(bool));
}

// Funciones para serialización de storage handshake response
void serialize_storage_handshake_response(t_storage_handshake_response* response, char** buffer, size_t* size) {
    // Calcular tamaño total
    *size = sizeof(int); // block_size

    // Asignar memoria
    *buffer = malloc(*size);
    size_t offset = 0;

    // Serializar block_size
    memcpy(*buffer + offset, &response->block_size, sizeof(int));
}

void deserialize_storage_handshake_response(char* buffer, size_t size, t_storage_handshake_response* response) {
    size_t offset = 0;

    // Deserializar block_size
    memcpy(&response->block_size, buffer + offset, sizeof(int));
}

// ==================== FUNCIONES DE SERIALIZACIÓN PARA FILETAG LOCKS ====================

void serialize_storage_filetag_lock_request(t_storage_filetag_lock_request* request, char** buffer, size_t* size) {
    // Calcular tamaños
    size_t archivo_len = strlen(request->archivo) + 1;
    size_t tag_len = strlen(request->tag) + 1;

    // Calcular tamaño total
    *size = sizeof(int) + sizeof(size_t) + archivo_len + sizeof(size_t) + tag_len;

    // Asignar memoria
    *buffer = malloc(*size);
    size_t offset = 0;

    // Serializar query_id
    memcpy(*buffer + offset, &request->query_id, sizeof(int));
    offset += sizeof(int);

    // Serializar archivo
    memcpy(*buffer + offset, &archivo_len, sizeof(size_t));
    offset += sizeof(size_t);
    memcpy(*buffer + offset, request->archivo, archivo_len);
    offset += archivo_len;

    // Serializar tag
    memcpy(*buffer + offset, &tag_len, sizeof(size_t));
    offset += sizeof(size_t);
    memcpy(*buffer + offset, request->tag, tag_len);
}

void deserialize_storage_filetag_lock_request(char* buffer, size_t size, t_storage_filetag_lock_request* request) {
    size_t offset = 0;

    // Deserializar query_id
    memcpy(&request->query_id, buffer + offset, sizeof(int));
    offset += sizeof(int);

    // Deserializar archivo
    size_t archivo_len;
    memcpy(&archivo_len, buffer + offset, sizeof(size_t));
    offset += sizeof(size_t);
    request->archivo = malloc(archivo_len);
    memcpy(request->archivo, buffer + offset, archivo_len);
    offset += archivo_len;

    // Deserializar tag
    size_t tag_len;
    memcpy(&tag_len, buffer + offset, sizeof(size_t));
    offset += sizeof(size_t);
    request->tag = malloc(tag_len);
    memcpy(request->tag, buffer + offset, tag_len);
}
