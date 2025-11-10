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
    case STORAGE_CREATE:
        return "STORAGE_CREATE";
    case STORAGE_TRUNCATE:
        return "STORAGE_TRUNCATE";
    case STORAGE_READ:
        return "STORAGE_READ";
    case STORAGE_WRITE:
        return "STORAGE_WRITE";
    case STORAGE_TAG:
        return "STORAGE_TAG";
    case STORAGE_COMMIT:
        return "STORAGE_COMMIT";
    case STORAGE_FLUSH:
        return "STORAGE_FLUSH";
    case STORAGE_DELETE:
        return "STORAGE_DELETE";
    case STORAGE_LOCK_FILETAG:
        return "STORAGE_LOCK_FILETAG";
    case STORAGE_UNLOCK_FILETAG:
        return "STORAGE_UNLOCK_FILETAG";
    case STORAGE_LOCK_ACQUIRED:
        return "STORAGE_LOCK_ACQUIRED";
    case QUERY_HANDSHAKE:
        return "QUERY_HANDSHAKE";
    case QUERY_RESULT:
        return "QUERY_RESULT";
    case QUERY_FINISHED:
        return "QUERY_FINISHED";
    case QUERY_ERROR:
        return "QUERY_ERROR";
    case WORKER_EXECUTE_QUERY:
        return "WORKER_EXECUTE_QUERY";
    case WORKER_RESULT:
        return "WORKER_RESULT";
    case WORKER_FINISHED:
        return "WORKER_FINISHED";
    case WORKER_CANCEL:
        return "WORKER_CANCEL";
    case WORKER_CANCELLED:
        return "WORKER_CANCELLED";
    case WORKER_DESALOJAR:
        return "WORKER_DESALOJAR";
    case WORKER_PC_RESPONSE:
        return "WORKER_PC_RESPONSE";
    case WORKER_RESUME:
        return "WORKER_RESUME";
    case WORKER_DESALOJO:
        return "WORKER_DESALOJO";
    case ERROR_OP:
        return "ERROR_OP";
    default:
        log_error(logger, "[op_code_to_string] Código de operación desconocido: %d", op_code);
        return "UNKNOWN";
    }
}
