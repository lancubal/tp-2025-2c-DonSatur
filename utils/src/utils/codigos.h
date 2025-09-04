#ifndef CODIGOS_H_
#define CODIGOS_H_

typedef enum
{
    OK = 0,
    // MASTER
    MASTER_HANDSHAKE = 100,
    // STORAGE
    STORAGE_HANDSHAKE = 200,
    // ERRORES
    ERROR_OP = -1,
} OP_CODES;

#endif // CODIGOS_H_
