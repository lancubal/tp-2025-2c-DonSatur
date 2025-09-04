#ifndef CODIGOS_H
#define CODIGOS_H

typedef enum
{
    OK = 0,
    // MASTER
    MASTER_HANDSHAKE = 100,
    // STORAGE
    STORAGE_HANDSHAKE = 200,
    // QUERY
    QUERY_HANDSHAKE = 300,
    // WORKER
    WORKER_HANDSHAKE = 400,
    // ERRORES
    ERROR_OP = -1,
} OP_CODES;

const char *op_code_to_string(OP_CODES op_code);

#endif // CODIGOS_H
