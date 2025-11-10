#ifndef CODIGOS_H
#define CODIGOS_H

typedef enum
{
    OK = 0,
    // STORAGE
    STORAGE_HANDSHAKE = 200,
    STORAGE_WORKER_HANDSHAKE = 213,  // Handshake específico de Worker con Storage
    STORAGE_CREATE = 201,       // Crear archivo
    STORAGE_TRUNCATE = 202,     // Truncar archivo
    STORAGE_READ = 203,         // Leer datos
    STORAGE_WRITE = 204,        // Escribir datos
    STORAGE_TAG = 205,          // Crear tag
    STORAGE_COMMIT = 206,       // Commit archivo
    STORAGE_FLUSH = 207,        // Flush archivo
    STORAGE_DELETE = 208,       // Eliminar archivo
    STORAGE_LOCK_FILETAG = 209,    // Solicitar lock exclusivo sobre FileTag
    STORAGE_UNLOCK_FILETAG = 210,  // Liberar lock sobre FileTag
    STORAGE_LOCK_ACQUIRED = 211,   // Confirmación de lock adquirido
    // QUERY
    QUERY_HANDSHAKE = 300,      // Se conecta una Query al master
    QUERY_RESULT = 301,        // Resultado/información leída de la query
    QUERY_FINISHED = 302,      // Aviso de finalización de la query
    QUERY_ERROR = 303,         // Error en la ejecución de la query
    // WORKER MESSAGES
    WORKER_EXECUTE_QUERY = 350, // Master solicita al worker ejecutar una query
    WORKER_RESULT = 351,       // Worker envía resultado al master
    WORKER_FINISHED = 352,     // Worker indica que terminó la query
    WORKER_CANCEL = 353,       // Master solicita al worker cancelar/desalojar query
    WORKER_CANCELLED = 354,    // Worker notifica que canceló la query
    WORKER_DESALOJAR = 355,    // Master solicita al worker desalojar query y obtener PC
    WORKER_PC_RESPONSE = 356,  // Worker responde con PC actual de la query
    WORKER_RESUME = 357,       // Master solicita al worker reanudar query desde PC específico
    WORKER_DESALOJO = 358,    // Worker notifica al Master que la query fue desalojada y envía el PC
    // WORKER
    WORKER_HANDSHAKE = 400, // Se conecta un Worker al master
    // ERRORES
    ERROR_OP = -1,
} OP_CODES;

const char *op_code_to_string(OP_CODES op_code);

#endif // CODIGOS_H
