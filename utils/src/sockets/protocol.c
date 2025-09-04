#include <commons/log.h>
#include <errno.h>
#include "protocol.h"

void serialize_packet(void *data, char **buffer, size_t *size)
{
    t_packet *packet = (t_packet *)data; // Convertir el puntero genérico a un puntero de paquete

    // Asignar memoria para el buffer
    *size = sizeof(OP_CODES) + sizeof(size_t) + packet->payload_size;

    *buffer = malloc(*size);
    if (*buffer == NULL)
    {
        log_error(logger, "Error al asignar memoria para el buffer: %s", strerror(errno));
        return;
    }

    // Copiar los datos del paquete en el buffer
    size_t offset = 0;                                   // Desplazamiento en el buffer
    memcpy(*buffer, &packet->op_code, sizeof(OP_CODES)); // Copiar el código de operación
    offset += sizeof(OP_CODES);
    memcpy(*buffer + sizeof(OP_CODES), &packet->payload_size, sizeof(size_t)); // Copiar el tamaño del payload
    offset += sizeof(size_t);
    memcpy(*buffer + sizeof(OP_CODES) + sizeof(size_t), packet->payload, packet->payload_size); // Copiar el payload
}

void deserialize_packet(char *buffer, size_t size, t_packet *packet)
{
    // Copiar los datos del buffer en el paquete
    size_t offset = 0;                                  // Desplazamiento en el buffer
    memcpy(&packet->op_code, buffer, sizeof(OP_CODES)); // Copiar el código de operación
    offset += sizeof(OP_CODES);
    memcpy(&packet->payload_size, buffer + sizeof(OP_CODES), sizeof(size_t)); // Copiar el tamaño del payload
    offset += sizeof(size_t);
    // Asignar memoria para el payload
    packet->payload = malloc(packet->payload_size);
    if (packet->payload == NULL)
    {
        log_error(logger, "Error al asignar memoria para el payload: %s", strerror(errno));
        return;
    }
    // Copiar los datos del buffer en el payload
    memcpy(packet->payload, buffer + sizeof(OP_CODES) + sizeof(size_t), packet->payload_size);
}

// Create a packet
t_packet* create_packet(OP_CODES op_code, size_t payload_size, void* data, serializer serializer_func) {
    // Asignar memoria para el paquete
    t_packet* packet = malloc(sizeof(t_packet));
    if (packet == NULL) {
        log_error(logger, "Error al asignar memoria para el paquete: %s", strerror(errno));
        return NULL;
    }

    // Asignar memoria para el payload
    packet->payload = malloc(payload_size);
    if (packet->payload == NULL) {
        log_error(logger, "Error al asignar memoria para el payload: %s", strerror(errno));
        free(packet);
        return NULL;
    }

    // Asignar los valores del paquete
    packet->op_code = op_code;
    packet->payload_size = payload_size;

    // Serializar data
    serializer_func != NULL ?
        serializer_func(data, &packet->payload, &payload_size) :
         data != NULL ? memcpy(packet->payload, data, payload_size) : NULL;

    return packet;
}

// Destroy a packet
bool destroy_packet(t_packet *packet)
{
    // Liberar la memoria del payload
    free(packet->payload);
    // Liberar la memoria del paquete
    free(packet);
    return true;
}

bool send_packet(int fd, t_packet *packet)
{
    log_debug(logger, "Enviando paquete: op_code=%s, payload_size=%zu", op_code_to_string(packet->op_code), packet->payload_size);
    // Serializar el paquete
    char *buffer;
    size_t size;
    serialize_packet(packet, &buffer, &size);

    // Enviar el tamaño del paquete
    if (send(fd, &size, sizeof(size_t), 0) < 0)
    {
        log_error(logger, "Error al enviar el paquete: %s", strerror(errno));
        return false;
    }

    // Enviar el paquete
    if (send(fd, buffer, size, 0) < 0)
    {
        log_error(logger, "Error al enviar el paquete: %s", strerror(errno));
        return false;
    }

    // Liberar la memoria del buffer
    free(buffer);

    // Los datos se enviaron correctamente
    return true;
}

bool recv_packet(int fd, t_packet *packet)
{
    // Inicializar packet para evitar garbage data
    if (packet)
    {
        packet->op_code = -1;
        packet->payload = NULL;
        packet->payload_size = 0;
    }

    // Recibir el tamaño del paquete
    size_t size;
    ssize_t bytes_received = recv(fd, &size, sizeof(size_t), MSG_WAITALL);
    if (bytes_received <= 0)
    {
        if (bytes_received == 0)
        {
            log_debug(logger, "Conexión cerrada por el peer");
        }
        else
        {
            log_error(logger, "Error al recibir el tamaño del paquete: %s", strerror(errno));
        }
        return false;
    }

    if (size > 10000 || size == 0)
    {
        log_error(logger, "Tamaño de paquete inválido: %zu", size);
        return false;
    }

    // Asignar memoria para el buffer
    char *buffer = malloc(size);
    if (buffer == NULL)
    {
        log_error(logger, "Error al asignar memoria para el buffer: %s", strerror(errno));
        return false;
    }

    // Recibir el paquete
    bytes_received = recv(fd, buffer, size, MSG_WAITALL);
    if (bytes_received <= 0)
    {
        if (bytes_received == 0)
        {
            log_warning(logger, "Conexión cerrada durante recepción del payload");
        }
        else
        {
            log_error(logger, "Error al recibir el paquete: %s", strerror(errno));
        }
        free(buffer);
        return false;
    }

    // Deserializar el paquete
    deserialize_packet(buffer, size, packet);

    // Liberar la memoria del buffer
    free(buffer);

    // Los datos se recibieron correctamente
    return true;
}

void loggear_paquete(t_packet *packet)
{
    if (packet == NULL)
    {
        log_error(logger, "El paquete es NULL");
        return;
    }

    log_debug(logger, "Paquete:");
    log_debug(logger, "  Código de operación: %d", packet->op_code);
    log_debug(logger, "  Tamaño del payload: %zu", packet->payload_size);
    if (packet->payload != NULL)
    {
        log_debug(logger, "  Payload: %.*s", (int)packet->payload_size, (char *)packet->payload);
    }
    else
    {
        log_debug(logger, "  Payload: NULL");
    }
}

// TODO: MOVER SERIALIZADORES A UN ARCHIVO APARTE JUNTO LAS ESTRUCTURAS

void loggear_mensaje_recibido(OP_CODES op_code)
{
    log_debug(logger, "Mensaje recibido: %s", op_code_to_string(op_code));
}

void serialize_query_info(void* data, char** buffer, size_t* size) {
    t_query_info* query_info = (t_query_info*)data;

    // Calcular el tamaño del buffer
    *size = sizeof(int) + strlen(query_info->archivo_query) + 1; // +1 para el null terminator

    // Asignar memoria para el buffer
    *buffer = malloc(*size);
    if (*buffer == NULL) {
        log_error(logger, "Error al asignar memoria para el buffer: %s", strerror(errno));
        return;
    }

    // Copiar los datos al buffer
    size_t offset = 0;
    memcpy(*buffer + offset, &query_info->prioridad, sizeof(int));
    offset += sizeof(int);
    strcpy(*buffer + offset, query_info->archivo_query); // Copiar la cadena con null terminator
}

void deserialize_query_info(char* buffer, size_t size, t_query_info* query_info) {
    // Copiar los datos del buffer a la estructura
    size_t offset = 0;
    memcpy(&query_info->prioridad, buffer + offset, sizeof(int));
    offset += sizeof(int);

    // Asignar memoria para la cadena y copiarla
    query_info->archivo_query = malloc(size - sizeof(int));
    if (query_info->archivo_query == NULL) {
        log_error(logger, "Error al asignar memoria para archivo_query: %s", strerror(errno));
        return;
    }
    strcpy(query_info->archivo_query, buffer + offset); // Copiar la cadena con null terminator
}
