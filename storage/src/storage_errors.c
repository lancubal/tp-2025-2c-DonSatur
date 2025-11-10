#include "storage_errors.h"
#include <sockets/protocol.h>
#include <string.h>

// Mensajes de error descriptivos
const char* STORAGE_ERROR_MESSAGES[] = {
    [STORAGE_SUCCESS] = "Operación exitosa",
    [STORAGE_ERROR_FILE_TAG_INEXISTENTE] = "El File:Tag especificado no existe",
    [STORAGE_ERROR_FILE_TAG_PREEXISTENTE] = "El File:Tag especificado ya existe",
    [STORAGE_ERROR_ESPACIO_INSUFICIENTE] = "No hay espacio suficiente para asignar un nuevo bloque físico",
    [STORAGE_ERROR_ESCRITURA_NO_PERMITIDA] = "No se puede escribir en un File:Tag en estado COMMITED",
    [STORAGE_ERROR_OPERACION_NO_PERMITIDA] = "Operación no permitida sin lock sobre el File:Tag",
    [STORAGE_ERROR_LECTURA_FUERA_LIMITE] = "Intento de lectura fuera del límite del File:Tag",
    [STORAGE_ERROR_ESCRITURA_FUERA_LIMITE] = "Intento de escritura fuera del límite del File:Tag",
    [STORAGE_ERROR_PARAMETROS_INVALIDOS] = "Parámetros inválidos en la operación",
    [STORAGE_ERROR_FILESYSTEM_ERROR] = "Error interno del sistema de archivos",
    [STORAGE_ERROR_MEMORIA_INSUFICIENTE] = "Memoria insuficiente para completar la operación"
};

void storage_log_error(t_log* logger, storage_error_t error_code, const char* context) {
    if (!logger) return;

    const char* error_msg = storage_get_error_message(error_code);
    if (context && strlen(context) > 0) {
        log_error(logger, "[ERROR STORAGE] %s - Contexto: %s", error_msg, context);
    } else {
        log_error(logger, "[ERROR STORAGE] %s", error_msg);
    }
}

const char* storage_get_error_message(storage_error_t error_code) {
    if (error_code >= 0 && error_code < sizeof(STORAGE_ERROR_MESSAGES) / sizeof(STORAGE_ERROR_MESSAGES[0])) {
        return STORAGE_ERROR_MESSAGES[error_code];
    }
    return "Error desconocido";
}

void storage_send_error_response(int client_socket, storage_error_t error_code) {
    if (client_socket <= 0) return;

    // Crear mensaje de error para enviar al Worker
    const char* error_message = storage_get_error_message(error_code);

    // Crear estructura de respuesta de error
    // Formato: [CODIGO_ERROR][LONGITUD_MENSAJE][MENSAJE]
    typedef struct {
        int error_code;
        int message_length;
        char message[];
    } __attribute__((packed)) error_response_t;

    int message_len = strlen(error_message);
    int total_size = sizeof(int) + sizeof(int) + message_len;

    char* response_data = malloc(total_size);
    if (!response_data) return;

    // Serializar respuesta de error
    int offset = 0;
    memcpy(response_data + offset, &error_code, sizeof(int));
    offset += sizeof(int);
    memcpy(response_data + offset, &message_len, sizeof(int));
    offset += sizeof(int);
    memcpy(response_data + offset, error_message, message_len);

    // Enviar paquete de error al Worker
    t_packet* error_packet = create_packet(ERROR_OP, total_size, response_data, NULL);
    send_packet(client_socket, error_packet);

    // Cleanup
    destroy_packet(error_packet);
    free(response_data);

    // Log del error enviado
    extern t_log* logger;
    if (logger) {
        log_info(logger, "[STORAGE ERROR] Enviado error %d al Worker: %s", error_code, error_message);
    }
}
