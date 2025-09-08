#include "codigos.h"
#include <commons/log.h>

extern t_log *logger;

const char *op_code_to_string(OP_CODES op_code)
{
    switch (op_code)
    {
    case OK:
        return "OK";
    case WORKER_HANDSHAKE:
        return "WORKER_HANDSHAKE";
    case STORAGE_HANDSHAKE:
        return "STORAGE_HANDSHAKE";
    case QUERY_HANDSHAKE:
        return "QUERY_HANDSHAKE";
    case QUERY_RESULT:
        return "QUERY_RESULT";
    case QUERY_FINISHED:
        return "QUERY_FINISHED";
    case QUERY_ERROR:
        return "QUERY_ERROR";
    case WORKER_RESULT:
        return "WORKER_RESULT";
    case WORKER_FINISHED:
        return "WORKER_FINISHED";
    case WORKER_CANCEL:
        return "WORKER_CANCEL";
    case ERROR_OP:
        return "ERROR_OP";
    default:
        log_error(logger, "[op_code_to_string] Código de operación desconocido: %d", op_code);
        return "UNKNOWN";
    }
}
