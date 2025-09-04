#include "codigos.h"
#include <commons/log.h>

extern t_log *logger;

const char *op_code_to_string(OP_CODES op_code)
{
    switch (op_code)
    {
    case OK:
        return "OK";
    case MASTER_HANDSHAKE:
        return "MASTER_HANDSHAKE";
    case WORKER_HANDSHAKE:
        return "WORKER_HANDSHAKE";
    case STORAGE_HANDSHAKE:
        return "STORAGE_HANDSHAKE";
    case QUERY_HANDSHAKE:
        return "QUERY_HANDSHAKE";
    case ERROR_OP:
        return "ERROR_OP";
    default:
        log_error(logger, "[op_code_to_string] Código de operación desconocido: %d", op_code);
        return "UNKNOWN";
    }
}
