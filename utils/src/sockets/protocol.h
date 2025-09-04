#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <inttypes.h>
#include <sys/socket.h>
#include <unistd.h>
#include <stdio.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <utils/module_tads.h>
#include <utils/logger.h>
#include <utils/codigos.h>

typedef struct {
    // Header
    OP_CODES op_code;
    size_t payload_size;
    // Payload
    char* payload;
} t_packet;

typedef struct {
    char* archivo_query;
    int prioridad;
} t_query_info;

void loggear_mensaje_recibido(OP_CODES op_code);

// Serializers and deserializers
typedef void (*serializer)(void *data, char **buffer, size_t *size);
void serialize_packet(void* packet, char** buffer, size_t *size);
void deserialize_packet(char* buffer, size_t size, t_packet* packet);

void serialize_query_info(void* data, char** buffer, size_t* size);
void deserialize_query_info(char* buffer, size_t size, t_query_info* query_info);

// Packet management
t_packet* create_packet(OP_CODES op_code, size_t payload_size, void* data, serializer serializer_func);
bool destroy_packet(t_packet* packet);
bool send_packet(int fd, t_packet* packet);
bool recv_packet(int fd, t_packet* packet);

void loggear_paquete(t_packet *packet);

#endif
