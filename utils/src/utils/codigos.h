#ifndef CODIGOS_H_
#define CODIGOS_H_

typedef enum
{
    OK = 0,
    // MASTER
    MASTER_HANDSHAKE = 100,
    // STORAGE
    STORAGE_HANDSHAKE = 200,
    // QUERY
    QUERY_HANDSHAKE = 300,
    // ERRORES
    ERROR_OP = -1,
} OP_CODES;

const char *op_code_to_string(OP_CODES op_code);

#endif // CODIGOS_H_
