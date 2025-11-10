#ifndef STORAGE_ERRORS_H
#define STORAGE_ERRORS_H

#include <commons/log.h>

// Códigos de error del módulo Storage
typedef enum {
    STORAGE_SUCCESS = 0,
    STORAGE_ERROR_FILE_TAG_INEXISTENTE,
    STORAGE_ERROR_FILE_TAG_PREEXISTENTE,
    STORAGE_ERROR_ESPACIO_INSUFICIENTE,
    STORAGE_ERROR_ESCRITURA_NO_PERMITIDA,
    STORAGE_ERROR_OPERACION_NO_PERMITIDA,
    STORAGE_ERROR_LECTURA_FUERA_LIMITE,
    STORAGE_ERROR_ESCRITURA_FUERA_LIMITE,
    STORAGE_ERROR_PARAMETROS_INVALIDOS,
    STORAGE_ERROR_FILESYSTEM_ERROR,
    STORAGE_ERROR_MEMORIA_INSUFICIENTE
} storage_error_t;

// Mensajes de error
extern const char* STORAGE_ERROR_MESSAGES[];

// Funciones para manejo de errores
void storage_log_error(t_log* logger, storage_error_t error_code, const char* context);
const char* storage_get_error_message(storage_error_t error_code);
void storage_send_error_response(int client_socket, storage_error_t error_code);

#endif // STORAGE_ERRORS_H
