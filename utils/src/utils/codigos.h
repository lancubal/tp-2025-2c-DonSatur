#ifndef CODIGOS_H
#define CODIGOS_H

typedef enum
{
    OK = 0,
    // STORAGE
    STORAGE_HANDSHAKE = 200,
    // QUERY
    QUERY_HANDSHAKE = 300,      // Se conecta una Query al master
    QUERY_RESULT = 301,        // Resultado/información leída de la query
    QUERY_FINISHED = 302,      // Aviso de finalización de la query
    QUERY_ERROR = 303,         // Error en la ejecución de la query
    // WORKER MESSAGES
    WORKER_RESULT = 350,       // Worker envía resultado al master
    WORKER_FINISHED = 351,     // Worker indica que terminó la query
    WORKER_CANCEL = 352,       // Master solicita al worker cancelar/desalojar query
    // WORKER
    WORKER_HANDSHAKE = 400, // Se conecta un Worker al master
    // ERRORES
    ERROR_OP = -1,
} OP_CODES;

const char *op_code_to_string(OP_CODES op_code);

#endif // CODIGOS_H
