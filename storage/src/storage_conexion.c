#include "storage_conexion.h"

typedef struct
{
    int fd;
    char *server_name;
} t_procesar_conexion_args;

int storageSocket = -1;

// Variables globales para manejo de Workers
int workers_conectados = 0;
pthread_mutex_t workers_mutex = PTHREAD_MUTEX_INITIALIZER;

// Variables globales para sistema de FileTag locks
t_list* active_filetag_locks = NULL;
pthread_mutex_t locks_mutex = PTHREAD_MUTEX_INITIALIZER;

// Variables globales para mapeo de Workers
typedef struct {
    int worker_id;
    int socket_storage;
} t_worker_connection;

t_list* worker_connections = NULL;
pthread_mutex_t worker_connections_mutex = PTHREAD_MUTEX_INITIALIZER;

// ==================== FUNCIONES DE MANEJO DE FILETAG LOCKS ====================

/**
 * @brief Inicializa el sistema de locks de FileTags
 */
void inicializar_sistema_locks() {
    if (active_filetag_locks == NULL) {
        active_filetag_locks = list_create();
        log_info(logger, "Sistema de FileTag locks inicializado");
    }
}

/**
 * @brief Inicializa el sistema de conexiones de Workers
 */
void inicializar_sistema_workers() {
    if (worker_connections == NULL) {
        worker_connections = list_create();
        log_info(logger, "Sistema de conexiones de Workers inicializado");
    }
}

/**
 * @brief Registra una nueva conexión de Worker
 */
void registrar_worker_connection(int worker_id, int socket_storage) {
    pthread_mutex_lock(&worker_connections_mutex);

    inicializar_sistema_workers();

    t_worker_connection* new_connection = malloc(sizeof(t_worker_connection));
    new_connection->worker_id = worker_id;
    new_connection->socket_storage = socket_storage;

    list_add(worker_connections, new_connection);

    log_info(logger, "[WORKER CONNECTION] Worker %d registrado con socket %d", worker_id, socket_storage);

    pthread_mutex_unlock(&worker_connections_mutex);
}

/**
 * @brief Busca el socket de Storage correspondiente a un Worker ID
 */
int buscar_worker_socket(int worker_id) {
    pthread_mutex_lock(&worker_connections_mutex);

    if (!worker_connections) {
        pthread_mutex_unlock(&worker_connections_mutex);
        return -1;
    }

    for (int i = 0; i < list_size(worker_connections); i++) {
        t_worker_connection* connection = (t_worker_connection*)list_get(worker_connections, i);
        if (connection && connection->worker_id == worker_id) {
            int socket = connection->socket_storage;
            pthread_mutex_unlock(&worker_connections_mutex);
            return socket;
        }
    }

    pthread_mutex_unlock(&worker_connections_mutex);
    return -1;
}

/**
 * @brief Busca el Worker ID correspondiente a un socket de Storage
 */
int buscar_worker_id_por_socket(int socket_storage) {
    pthread_mutex_lock(&worker_connections_mutex);

    if (!worker_connections) {
        pthread_mutex_unlock(&worker_connections_mutex);
        return -1;
    }

    for (int i = 0; i < list_size(worker_connections); i++) {
        t_worker_connection* connection = (t_worker_connection*)list_get(worker_connections, i);
        if (connection && connection->socket_storage == socket_storage) {
            int worker_id = connection->worker_id;
            pthread_mutex_unlock(&worker_connections_mutex);
            return worker_id;
        }
    }

    pthread_mutex_unlock(&worker_connections_mutex);
    return -1;
}

/**
 * @brief Elimina el registro de una conexión de Worker
 */
void desregistrar_worker_connection(int socket_storage) {
    pthread_mutex_lock(&worker_connections_mutex);

    if (!worker_connections) {
        pthread_mutex_unlock(&worker_connections_mutex);
        return;
    }

    for (int i = list_size(worker_connections) - 1; i >= 0; i--) {
        t_worker_connection* connection = (t_worker_connection*)list_get(worker_connections, i);
        if (connection && connection->socket_storage == socket_storage) {
            log_info(logger, "[WORKER CONNECTION] Worker %d desregistrado (socket %d)", connection->worker_id, socket_storage);
            list_remove(worker_connections, i);
            free(connection);
            break;
        }
    }

    pthread_mutex_unlock(&worker_connections_mutex);
}

/**
 * @brief Busca un lock existente para un FileTag específico
 */
static t_filetag_lock* buscar_lock(const char* archivo, const char* tag) {
    if (!active_filetag_locks) return NULL;

    for (int i = 0; i < list_size(active_filetag_locks); i++) {
        t_filetag_lock* lock = (t_filetag_lock*)list_get(active_filetag_locks, i);
        if (lock && strcmp(lock->archivo, archivo) == 0 && strcmp(lock->tag, tag) == 0) {
            return lock;
        }
    }
    return NULL;
}

/**
 * @brief Intenta adquirir un lock sobre un FileTag
 */
bool adquirir_filetag_lock(int query_id, const char* archivo, const char* tag, int client_socket, int worker_id) {
    pthread_mutex_lock(&locks_mutex);

    // Verificar si ya existe un lock para este FileTag
    t_filetag_lock* existing_lock = buscar_lock(archivo, tag);

    if (existing_lock) {
        if (existing_lock->owner_query_id == query_id) {
            // La misma query ya tiene el lock
            log_debug(logger, "[LOCK] Query %d ya posee lock sobre %s:%s", query_id, archivo, tag);
            pthread_mutex_unlock(&locks_mutex);
            return true;
        } else {
            // Otro query tiene el lock - agregar a lista de waiters y bloquear
            t_lock_waiter* waiter = malloc(sizeof(t_lock_waiter));
            waiter->query_id = query_id;
            waiter->worker_id = worker_id;
            waiter->client_socket = client_socket;
            waiter->wait_start_time = time(NULL);

            if (!existing_lock->waiters) {
                existing_lock->waiters = list_create();
            }
            list_add(existing_lock->waiters, waiter);

            log_info(logger, "[LOCK] Query %d (Worker %d) esperando lock sobre %s:%s (poseído por query %d)",
                     query_id, worker_id, archivo, tag, existing_lock->owner_query_id);

            // Liberar el mutex antes de bloquear en el semáforo
            pthread_mutex_unlock(&locks_mutex);

            // Bloquear esperando a que se libere el lock
            log_debug(logger, "[LOCK WAIT] Query %d esperando en semáforo para %s:%s", query_id, archivo, tag);
            sem_wait(&existing_lock->wait_semaphore);

            // Cuando el semáforo se libera, el lock ya fue transferido a esta query
            log_info(logger, "[LOCK ACQUIRED] Query %d despertó y ahora posee lock sobre %s:%s",
                     query_id, archivo, tag);
            return true;
        }
    }

    // Crear nuevo lock
    t_filetag_lock* new_lock = malloc(sizeof(t_filetag_lock));
    new_lock->archivo = string_duplicate((char*)archivo);
    new_lock->tag = string_duplicate((char*)tag);
    new_lock->owner_query_id = query_id;
    new_lock->is_locked = true;
    new_lock->lock_time = time(NULL);
    new_lock->waiters = list_create();  // Lista vacía de waiters

    // Inicializar semáforo con valor 0 (bloqueado hasta que se libere)
    if (sem_init(&new_lock->wait_semaphore, 0, 0) == -1) {
        log_error(logger, "[LOCK] Error inicializando semáforo para %s:%s", archivo, tag);
        free(new_lock->archivo);
        free(new_lock->tag);
        list_destroy(new_lock->waiters);
        free(new_lock);
        pthread_mutex_unlock(&locks_mutex);
        return false;
    }

    list_add(active_filetag_locks, new_lock);

    log_info(logger, "[LOCK] Lock adquirido sobre %s:%s por query %d", archivo, tag, query_id);

    pthread_mutex_unlock(&locks_mutex);
    return true;
}

/**
 * @brief Libera un lock sobre un FileTag y notifica al siguiente waiter
 */
bool liberar_filetag_lock(int query_id, const char* archivo, const char* tag) {
    pthread_mutex_lock(&locks_mutex);

    // Buscar el lock existente
    t_filetag_lock* existing_lock = buscar_lock(archivo, tag);

    if (!existing_lock) {
        log_warning(logger, "[UNLOCK] No existe lock para %s:%s", archivo, tag);
        pthread_mutex_unlock(&locks_mutex);
        return false;
    }

    if (existing_lock->owner_query_id != query_id) {
        log_error(logger, "[UNLOCK] Query %d intenta liberar lock de %s:%s poseído por query %d",
                 query_id, archivo, tag, existing_lock->owner_query_id);
        pthread_mutex_unlock(&locks_mutex);
        return false;
    }

    log_info(logger, "[UNLOCK] Liberando lock sobre %s:%s por query %d", archivo, tag, query_id);

    // Verificar si hay waiters
    if (existing_lock->waiters && !list_is_empty(existing_lock->waiters)) {
        // Tomar el primer waiter de la lista (FIFO)
        t_lock_waiter* next_waiter = (t_lock_waiter*)list_remove(existing_lock->waiters, 0);

        log_info(logger, "[UNLOCK] Transfiriendo lock de query %d a query %d (Worker %d) para %s:%s",
                query_id, next_waiter->query_id, next_waiter->worker_id, archivo, tag);

        // Transferir ownership directamente al siguiente waiter
        existing_lock->owner_query_id = next_waiter->query_id;
        existing_lock->lock_time = time(NULL);
        existing_lock->is_locked = true;

        // Liberar el semáforo para despertar al worker que ahora tiene el lock
        if (sem_post(&existing_lock->wait_semaphore) == -1) {
            log_error(logger, "[UNLOCK] Error al liberar semáforo para %s:%s", archivo, tag);
        } else {
            log_debug(logger, "[UNLOCK] Semáforo liberado para query %d sobre %s:%s",
                     next_waiter->query_id, archivo, tag);
        }

        free(next_waiter);
        pthread_mutex_unlock(&locks_mutex);
        return true;
    } else {
        // No hay waiters, eliminar completamente el lock
        bool removed = list_remove_element(active_filetag_locks, existing_lock);
        if (removed) {
            log_info(logger, "[UNLOCK] Lock completamente liberado para %s:%s", archivo, tag);

            // Destruir el semáforo
            if (sem_destroy(&existing_lock->wait_semaphore) == -1) {
                log_warning(logger, "[UNLOCK] Error al destruir semáforo para %s:%s", archivo, tag);
            }

            free(existing_lock->archivo);
            free(existing_lock->tag);
            list_destroy(existing_lock->waiters);
            free(existing_lock);
        }

        pthread_mutex_unlock(&locks_mutex);
        return removed;
    }
}

/**
 * @brief Libera todos los locks poseídos por una query específica
 */
void liberar_locks_de_query(int query_id) {
    pthread_mutex_lock(&locks_mutex);

    if (!active_filetag_locks) {
        pthread_mutex_unlock(&locks_mutex);
        return;
    }

    int locks_liberados = 0;

    // Iterar hacia atrás para poder remover elementos de forma segura
    for (int i = list_size(active_filetag_locks) - 1; i >= 0; i--) {
        t_filetag_lock* lock = (t_filetag_lock*)list_get(active_filetag_locks, i);
        if (lock && lock->owner_query_id == query_id) {
            log_info(logger, "[CLEANUP] Liberando lock órfano %s:%s de query %d",
                    lock->archivo, lock->tag, query_id);
            list_remove(active_filetag_locks, i);
            free(lock->archivo);
            free(lock->tag);
            free(lock);
            locks_liberados++;
        }
    }

    if (locks_liberados > 0) {
        log_info(logger, "[CLEANUP] %d locks liberados para query %d", locks_liberados, query_id);
    }

    pthread_mutex_unlock(&locks_mutex);
}

/**
 * @brief Verifica si una query tiene permisos para acceder a un FileTag
 */
bool verificar_permisos_filetag(int query_id, const char* archivo, const char* tag) {
    pthread_mutex_lock(&locks_mutex);

    t_filetag_lock* existing_lock = buscar_lock(archivo, tag);

    if (!existing_lock) {
        // No hay lock, acceso denegado
        log_warning(logger, "[PERMISOS] Query %d intenta acceder %s:%s sin lock", query_id, archivo, tag);
        pthread_mutex_unlock(&locks_mutex);
        return false;
    }

    bool tiene_permisos = (existing_lock->owner_query_id == query_id);

    if (!tiene_permisos) {
        log_warning(logger, "[PERMISOS] Query %d intenta acceder %s:%s poseído por query %d",
                   query_id, archivo, tag, existing_lock->owner_query_id);
    }

    pthread_mutex_unlock(&locks_mutex);
    return tiene_permisos;
}



// Función para manejar la creación de archivos
storage_error_t manejar_storage_create(int query_id, const char* archivo, const char* tag) {
    if (!archivo || !tag) {
        storage_log_error(logger, STORAGE_ERROR_PARAMETROS_INVALIDOS, "archivo o tag nulos en CREATE");
        return STORAGE_ERROR_PARAMETROS_INVALIDOS;
    }

    log_debug(logger, "[MANEJAR STORAGE CREATE] Creando %s:%s", archivo, tag);

    // Verificar si el archivo ya existe
    if (existe_file(archivo)) {
        log_debug(logger, "[MANEJAR STORAGE CREATE] El archivo '%s' ya existe", archivo);

        // Verificar si el tag ya existe
        if (existe_tag(archivo, tag)) {
            storage_log_error(logger, STORAGE_ERROR_FILE_TAG_PREEXISTENTE,
                            string_from_format("El tag %s:%s ya existe", archivo, tag));
            return STORAGE_ERROR_FILE_TAG_PREEXISTENTE;
        }
    }

    // Crear el tag (esto creará el file automáticamente si no existe)
    if (!crear_tag(archivo, tag)) {
        storage_log_error(logger, STORAGE_ERROR_FILESYSTEM_ERROR,
                        string_from_format("Error al crear tag %s:%s", archivo, tag));
        return STORAGE_ERROR_FILESYSTEM_ERROR;
    }

    // Crear metadata inicial
    tag_metadata_t* metadata = crear_tag_metadata(0, WORK_IN_PROGRESS);
    if (!metadata) {
        storage_log_error(logger, STORAGE_ERROR_MEMORIA_INSUFICIENTE,
                        string_from_format("Error al crear metadata para %s:%s", archivo, tag));
        return STORAGE_ERROR_MEMORIA_INSUFICIENTE;
    }

    // Guardar metadata
    if (!guardar_tag_metadata(archivo, tag, metadata)) {
        storage_log_error(logger, STORAGE_ERROR_FILESYSTEM_ERROR,
                        string_from_format("Error al guardar metadata para %s:%s", archivo, tag));
        liberar_tag_metadata(metadata);
        return STORAGE_ERROR_FILESYSTEM_ERROR;
    }

    liberar_tag_metadata(metadata);

    // Log obligatorio de File Creado
    log_info(logger, "##%d - File Creado %s:%s", query_id, archivo, tag);

    log_debug(logger, "[MANEJAR STORAGE CREATE] %s:%s creado exitosamente", archivo, tag);
    return STORAGE_SUCCESS;
}

// Función para manejar el truncado de archivos
storage_error_t manejar_storage_truncate(int query_id, const char* archivo, const char* tag, int tamaño) {
    if (!archivo || !tag || tamaño < 0) {
        storage_log_error(logger, STORAGE_ERROR_PARAMETROS_INVALIDOS, "parámetros inválidos en TRUNCATE");
        return STORAGE_ERROR_PARAMETROS_INVALIDOS;
    }

    log_debug(logger, "[MANEJAR STORAGE TRUNCATE] Truncando %s:%s a %d bytes", archivo, tag, tamaño);

    // Verificar que el tag existe
    if (!existe_tag(archivo, tag)) {
        storage_log_error(logger, STORAGE_ERROR_FILE_TAG_INEXISTENTE,
                        string_from_format("El tag %s:%s no existe", archivo, tag));
        return STORAGE_ERROR_FILE_TAG_INEXISTENTE;
    }

    // Verificar que el tag no esté en estado COMMITED
    tag_metadata_t* metadata = NULL;
    if (!cargar_tag_metadata(archivo, tag, &metadata)) {
        storage_log_error(logger, STORAGE_ERROR_FILESYSTEM_ERROR,
                        string_from_format("Error al cargar metadata de %s:%s", archivo, tag));
        return STORAGE_ERROR_FILESYSTEM_ERROR;
    }

    if (metadata->estado == COMMITED) {
        storage_log_error(logger, STORAGE_ERROR_ESCRITURA_NO_PERMITIDA,
                        string_from_format("No se puede truncar %s:%s: estado COMMITED", archivo, tag));
        liberar_tag_metadata(metadata);
        return STORAGE_ERROR_ESCRITURA_NO_PERMITIDA;
    }

    liberar_tag_metadata(metadata);

    // Ejecutar la operación de truncate
    if (!truncar_archivo(archivo, tag, tamaño)) {
        storage_log_error(logger, STORAGE_ERROR_FILESYSTEM_ERROR,
                        string_from_format("Error al truncar %s:%s a %d bytes", archivo, tag, tamaño));
        return STORAGE_ERROR_FILESYSTEM_ERROR;
    }

    // Log obligatorio de File Truncado
    log_info(logger, "##%d - File truncado %s:%s - Tamaño: %d", query_id, archivo, tag, tamaño);

    log_debug(logger, "[MANEJAR STORAGE TRUNCATE] %s:%s truncado exitosamente a %d bytes", archivo, tag, tamaño);
    return STORAGE_SUCCESS;
}

// Manejar operación STORAGE_TAG: copiar tag origen -> tag destino
storage_error_t manejar_storage_tag(int query_id, const char* archivo_origen, const char* tag_origen, const char* archivo_destino, const char* tag_destino) {
    if (!archivo_origen || !tag_origen || !archivo_destino || !tag_destino) {
        storage_log_error(logger, STORAGE_ERROR_PARAMETROS_INVALIDOS, "parámetros nulos en TAG");
        return STORAGE_ERROR_PARAMETROS_INVALIDOS;
    }

    log_debug(logger, "[MANEJAR STORAGE TAG] Copiando %s:%s -> %s:%s", archivo_origen, tag_origen, archivo_destino, tag_destino);

    // Verificar existencia origen
    if (!existe_tag(archivo_origen, tag_origen)) {
        storage_log_error(logger, STORAGE_ERROR_FILE_TAG_INEXISTENTE,
                        string_from_format("Tag origen %s:%s no existe", archivo_origen, tag_origen));
        return STORAGE_ERROR_FILE_TAG_INEXISTENTE;
    }

    // Verificar que el tag destino no exista ya
    if (existe_tag(archivo_destino, tag_destino)) {
        storage_log_error(logger, STORAGE_ERROR_FILE_TAG_PREEXISTENTE,
                        string_from_format("Tag destino %s:%s ya existe", archivo_destino, tag_destino));
        return STORAGE_ERROR_FILE_TAG_PREEXISTENTE;
    }

    bool success = copiar_tag(archivo_origen, tag_origen, archivo_destino, tag_destino);

    if (success) {
        // Log obligatorio de Tag creado
        log_info(logger, "##%d - Tag Creado %s:%s", query_id, archivo_destino, tag_destino);

        log_debug(logger, "[MANEJAR STORAGE TAG] Copiado exitosamente %s:%s -> %s:%s", archivo_origen, tag_origen, archivo_destino, tag_destino);
        return STORAGE_SUCCESS;
    } else {
        storage_log_error(logger, STORAGE_ERROR_FILESYSTEM_ERROR,
                        string_from_format("Error al copiar %s:%s -> %s:%s", archivo_origen, tag_origen, archivo_destino, tag_destino));
        return STORAGE_ERROR_FILESYSTEM_ERROR;
    }
}

storage_error_t manejar_storage_write(int query_id, const char* archivo, const char* tag, int numero_bloque, const char* datos) {
    if (!archivo || !tag || !datos) {
        storage_log_error(logger, STORAGE_ERROR_PARAMETROS_INVALIDOS, "parámetros nulos en WRITE");
        return STORAGE_ERROR_PARAMETROS_INVALIDOS;
    }

    log_debug(logger, "[MANEJAR STORAGE WRITE] Escribiendo en %s:%s bloque:%d",
             archivo, tag, numero_bloque);

    // Verificar que la query tiene permisos (lock) sobre el FileTag
    if (!verificar_permisos_filetag(query_id, archivo, tag)) {
        storage_log_error(logger, STORAGE_ERROR_OPERACION_NO_PERMITIDA,
                        string_from_format("Query %d no tiene lock sobre %s:%s", query_id, archivo, tag));
        return STORAGE_ERROR_OPERACION_NO_PERMITIDA;
    }

    if (numero_bloque < 0) {
        storage_log_error(logger, STORAGE_ERROR_ESCRITURA_FUERA_LIMITE,
                        string_from_format("Número de bloque inválido: %d", numero_bloque));
        return STORAGE_ERROR_ESCRITURA_FUERA_LIMITE;
    }

    // Verificar que el tag existe
    if (!existe_tag(archivo, tag)) {
        storage_log_error(logger, STORAGE_ERROR_FILE_TAG_INEXISTENTE,
                        string_from_format("Tag %s:%s no existe", archivo, tag));
        return STORAGE_ERROR_FILE_TAG_INEXISTENTE;
    }

    // Verificar que los datos tienen un tamaño válido para un bloque
    extern superblock_t* fs_superblock;
    if (!fs_superblock) {
        storage_log_error(logger, STORAGE_ERROR_FILESYSTEM_ERROR, "Superblock no inicializado");
        return STORAGE_ERROR_FILESYSTEM_ERROR;
    }

    int block_size = fs_superblock->block_size;
    int datos_len = strlen(datos);
    if (datos_len > block_size) {
        storage_log_error(logger, STORAGE_ERROR_ESCRITURA_FUERA_LIMITE,
                        string_from_format("Los datos exceden el tamaño del bloque (len:%d > block_size:%d)",
                                         datos_len, block_size));
        return STORAGE_ERROR_ESCRITURA_FUERA_LIMITE;
    }

    // Verificar que el tag no esté en estado COMMITED
    tag_metadata_t* metadata = NULL;
    if (!cargar_tag_metadata(archivo, tag, &metadata)) {
        storage_log_error(logger, STORAGE_ERROR_FILESYSTEM_ERROR,
                        string_from_format("Error al cargar metadata de %s:%s", archivo, tag));
        return STORAGE_ERROR_FILESYSTEM_ERROR;
    }

    if (metadata->estado == COMMITED) {
        storage_log_error(logger, STORAGE_ERROR_ESCRITURA_NO_PERMITIDA,
                        string_from_format("No se puede escribir en %s:%s: estado COMMITED", archivo, tag));
        liberar_tag_metadata(metadata);
        return STORAGE_ERROR_ESCRITURA_NO_PERMITIDA;
    }

    // Verificar que el bloque está dentro del tamaño del archivo
    int bloques_necesarios = (metadata->tamaño + block_size - 1) / block_size; // redondeo hacia arriba
    if (numero_bloque >= bloques_necesarios) {
        storage_log_error(logger, STORAGE_ERROR_ESCRITURA_FUERA_LIMITE,
                        string_from_format("Bloque fuera de límites en %s:%s (bloque:%d >= bloques_necesarios:%d)",
                                         archivo, tag, numero_bloque, bloques_necesarios));
        liberar_tag_metadata(metadata);
        return STORAGE_ERROR_ESCRITURA_FUERA_LIMITE;
    }
    // Crear un buffer del tamaño del bloque
    char* buffer_bloque = calloc(block_size, 1);
    if (!buffer_bloque) {
        storage_log_error(logger, STORAGE_ERROR_MEMORIA_INSUFICIENTE, "Error al asignar memoria para buffer write");
        liberar_tag_metadata(metadata);
        return STORAGE_ERROR_MEMORIA_INSUFICIENTE;
    }

    // Copiar los datos al buffer (completar con ceros si es necesario)
    memcpy(buffer_bloque, datos, datos_len);
    // El resto del buffer ya está en ceros por calloc

    log_debug(logger, "[MANEJAR STORAGE WRITE] Escribiendo bloque %d con %d bytes de datos",
             numero_bloque, datos_len);

    // Escribir el bloque completo
    bool success = escribir_bloque_logico(query_id, archivo, tag, numero_bloque, buffer_bloque, block_size);

    if (success) {
        log_debug(logger, "[MANEJAR STORAGE WRITE] Escritura exitosa en %s:%s bloque %d", archivo, tag, numero_bloque);
        free(buffer_bloque);
        liberar_tag_metadata(metadata);
        return STORAGE_SUCCESS;
    } else {
        storage_log_error(logger, STORAGE_ERROR_FILESYSTEM_ERROR,
                        string_from_format("Error al escribir en %s:%s bloque %d", archivo, tag, numero_bloque));
        free(buffer_bloque);
        liberar_tag_metadata(metadata);
        return STORAGE_ERROR_FILESYSTEM_ERROR;
    }
}

storage_error_t manejar_storage_read(int query_id, const char* archivo, const char* tag, int numero_bloque, char** datos_output) {
    if (!archivo || !tag || !datos_output) {
        storage_log_error(logger, STORAGE_ERROR_PARAMETROS_INVALIDOS, "parámetros nulos en READ");
        return STORAGE_ERROR_PARAMETROS_INVALIDOS;
    }

    *datos_output = NULL;

    log_debug(logger, "[MANEJAR STORAGE READ] Leyendo %s:%s bloque:%d", archivo, tag, numero_bloque);

    // Verificar que la query tiene permisos (lock) sobre el FileTag
    if (!verificar_permisos_filetag(query_id, archivo, tag)) {
        storage_log_error(logger, STORAGE_ERROR_OPERACION_NO_PERMITIDA,
                        string_from_format("Query %d no tiene lock sobre %s:%s", query_id, archivo, tag));
        return STORAGE_ERROR_OPERACION_NO_PERMITIDA;
    }

    // Verificar que el archivo:tag existe
    if (!existe_tag(archivo, tag)) {
        storage_log_error(logger, STORAGE_ERROR_FILE_TAG_INEXISTENTE,
                        string_from_format("El archivo:tag %s:%s no existe", archivo, tag));
        return STORAGE_ERROR_FILE_TAG_INEXISTENTE;
    }

    // Obtener información del superblock
    extern superblock_t* fs_superblock;
    if (!fs_superblock) {
        storage_log_error(logger, STORAGE_ERROR_FILESYSTEM_ERROR, "Superblock no inicializado");
        return STORAGE_ERROR_FILESYSTEM_ERROR;
    }

    // Verificar que el número de bloque es válido
    if (numero_bloque < 0) {
        storage_log_error(logger, STORAGE_ERROR_LECTURA_FUERA_LIMITE,
                        string_from_format("Número de bloque inválido en %s:%s (bloque:%d)",
                                         archivo, tag, numero_bloque));
        return STORAGE_ERROR_LECTURA_FUERA_LIMITE;
    }

    // Verificar límites del archivo
    tag_metadata_t* metadata = NULL;
    if (!cargar_tag_metadata(archivo, tag, &metadata)) {
        storage_log_error(logger, STORAGE_ERROR_FILESYSTEM_ERROR,
                        string_from_format("Error al cargar metadata de %s:%s", archivo, tag));
        return STORAGE_ERROR_FILESYSTEM_ERROR;
    }

    // Verificar que el bloque solicitado existe en el archivo
    int total_bloques = list_size(metadata->blocks);
    if (numero_bloque >= total_bloques) {
        storage_log_error(logger, STORAGE_ERROR_LECTURA_FUERA_LIMITE,
                        string_from_format("Bloque fuera de límites en %s:%s (bloque:%d, total_bloques:%d)",
                                         archivo, tag, numero_bloque, total_bloques));
        liberar_tag_metadata(metadata);
        return STORAGE_ERROR_LECTURA_FUERA_LIMITE;
    }

    int block_size = fs_superblock->block_size;

    // Crear buffer para el bloque completo
    char* buffer_bloque = malloc(block_size + 1);  // +1 para null terminator
    if (!buffer_bloque) {
        storage_log_error(logger, STORAGE_ERROR_MEMORIA_INSUFICIENTE, "Error al asignar memoria para bloque READ");
        liberar_tag_metadata(metadata);
        return STORAGE_ERROR_MEMORIA_INSUFICIENTE;
    }

    // Leer el bloque completo
    if (leer_bloque_logico(query_id, archivo, tag, numero_bloque, buffer_bloque, block_size)) {
        buffer_bloque[block_size] = '\0';  // Null terminator
        log_debug(logger, "[MANEJAR STORAGE READ] Bloque %d leído exitosamente (%d bytes)", numero_bloque, block_size);
        liberar_tag_metadata(metadata);
        *datos_output = buffer_bloque;
        return STORAGE_SUCCESS;
    } else {
        log_error(logger, "[MANEJAR STORAGE READ] Error al leer bloque %d", numero_bloque);
        free(buffer_bloque);
        liberar_tag_metadata(metadata);
        storage_log_error(logger, STORAGE_ERROR_FILESYSTEM_ERROR, "Error durante la lectura del bloque");
        return STORAGE_ERROR_FILESYSTEM_ERROR;
    }
}

storage_error_t manejar_storage_commit(int query_id, const char* archivo, const char* tag) {
    if (!archivo || !tag) {
        storage_log_error(logger, STORAGE_ERROR_PARAMETROS_INVALIDOS, "parámetros nulos en COMMIT");
        return STORAGE_ERROR_PARAMETROS_INVALIDOS;
    }

    log_debug(logger, "[MANEJAR STORAGE COMMIT] Confirmando %s:%s", archivo, tag);

    // Verificar que el tag existe
    if (!existe_tag(archivo, tag)) {
        storage_log_error(logger, STORAGE_ERROR_FILE_TAG_INEXISTENTE,
                        string_from_format("Tag %s:%s no existe", archivo, tag));
        return STORAGE_ERROR_FILE_TAG_INEXISTENTE;
    }

    bool success = commit_tag(archivo, tag);

    if (success) {
        // Log obligatorio de Commit de Tag
        log_info(logger, "##%d - Tag Commiteado %s:%s", query_id, archivo, tag);

        log_debug(logger, "[MANEJAR STORAGE COMMIT] %s:%s confirmado exitosamente", archivo, tag);
        return STORAGE_SUCCESS;
    } else {
        storage_log_error(logger, STORAGE_ERROR_FILESYSTEM_ERROR,
                        string_from_format("Error al confirmar %s:%s", archivo, tag));
        return STORAGE_ERROR_FILESYSTEM_ERROR;
    }
}

storage_error_t manejar_storage_delete(int query_id, const char* archivo, const char* tag) {
    if (!archivo || !tag) {
        storage_log_error(logger, STORAGE_ERROR_PARAMETROS_INVALIDOS, "archivo o tag nulos en DELETE");
        return STORAGE_ERROR_PARAMETROS_INVALIDOS;
    }

    log_debug(logger, "[MANEJAR STORAGE DELETE] Eliminando %s:%s", archivo, tag);

    // Verificar que el tag existe
    if (!existe_tag(archivo, tag)) {
        storage_log_error(logger, STORAGE_ERROR_FILE_TAG_INEXISTENTE,
                        string_from_format("Tag %s:%s no existe", archivo, tag));
        return STORAGE_ERROR_FILE_TAG_INEXISTENTE;
    }

    bool success = eliminar_tag(archivo, tag);

    if (success) {
        // Log obligatorio de Tag Eliminado
        log_info(logger, "##%d - Tag Eliminado %s:%s", query_id, archivo, tag);

        log_debug(logger, "[MANEJAR STORAGE DELETE] %s:%s eliminado exitosamente", archivo, tag);
        return STORAGE_SUCCESS;
    } else {
        storage_log_error(logger, STORAGE_ERROR_FILESYSTEM_ERROR,
                        string_from_format("Error al eliminar %s:%s", archivo, tag));
        return STORAGE_ERROR_FILESYSTEM_ERROR;
    }
}

void iniciarConexiones()
{
    storageSocket = iniciarServerProceso(storage_config->puerto_escucha, "Storage");
}

void procesar_conexion(void *void_args)
{
    // Convertimos los argumentos a su tipo correcto
    t_procesar_conexion_args *args = (t_procesar_conexion_args *)void_args;
    int cliente_socket = args->fd;
    char *server_name = args->server_name;
    free(args);

    // Entramos en un bucle donde recibimos y procesamos los mensajes de los clientes
    while (cliente_socket != -1)
    {
        // Recibir un paquete
        t_packet *packet = malloc(sizeof(t_packet));
        if (recv_packet(cliente_socket, packet))
        {
            loggear_mensaje_recibido(packet->op_code);
        }
        // Procesamos el mensaje de acuerdo a su código de operación
        switch (packet->op_code)
        {
        case STORAGE_HANDSHAKE:
        {
            char* id = strdup((char*)packet->payload);
            log_debug(logger, "HANDSHAKE '%s' conectando en socket: %d", id, cliente_socket);
            free(id);

            // Preparar respuesta con el tamaño de bloque
            t_storage_handshake_response response;
            response.block_size = fs_superblock->block_size;

            log_debug(logger, "Enviando block_size=%d al worker '%s'", response.block_size, id);

            // Serializar la respuesta primero para obtener el tamaño correcto
            char* serialized_data;
            size_t serialized_size;
            serialize_storage_handshake_response(&response, &serialized_data, &serialized_size);

            // Crear y enviar packet con la respuesta del handshake
            t_packet* response_packet = create_packet(OK, serialized_size, serialized_data, NULL);
            send_packet(cliente_socket, response_packet);

            // Limpiar memoria
            free(serialized_data);
            destroy_packet(response_packet);
            break;
        }
        case STORAGE_WORKER_HANDSHAKE:
        {
            // Deserializar worker ID del payload
            int worker_id;
            memcpy(&worker_id, packet->payload, sizeof(int));

            log_info(logger, "[WORKER HANDSHAKE] Worker %d conectando en socket %d", worker_id, cliente_socket);

            // Registrar la conexión del Worker
            registrar_worker_connection(worker_id, cliente_socket);

            // Preparar respuesta con el tamaño de bloque
            t_storage_handshake_response response;
            response.block_size = fs_superblock->block_size;

            // Serializar la respuesta
            char* serialized_data;
            size_t serialized_size;
            serialize_storage_handshake_response(&response, &serialized_data, &serialized_size);

            // Enviar respuesta
            t_packet* response_packet = create_packet(OK, serialized_size, serialized_data, NULL);
            send_packet(cliente_socket, response_packet);

            // Limpiar memoria
            free(serialized_data);
            destroy_packet(response_packet);
            break;
        }
        case STORAGE_CREATE:
        {
            log_debug(logger, "Recibido STORAGE_CREATE");

            // Deserializar los datos recibidos
            t_storage_create create_request;
            deserialize_storage_create((char*)packet->payload, packet->payload_size, &create_request);

            // Aplicar retardo de operación configurado
            usleep(storage_config->retardo_operacion * 1000); // retardo_operacion está en ms

            // Ejecutar la operación con logs obligatorios
            storage_error_t create_error = manejar_storage_create(create_request.query_id, create_request.archivo, create_request.tag);

            // Preparar respuesta
            if (create_error == STORAGE_SUCCESS) {
                t_packet* response = create_packet(OK, 0, NULL, NULL);
                send_packet(cliente_socket, response);
                destroy_packet(response);
            } else {
                // Error en la creación - enviar error específico al Worker
                storage_send_error_response(cliente_socket, create_error);
                log_warning(logger, "[STORAGE CREATE] Query finalizada con error %d para %s:%s",
                          create_error, create_request.archivo, create_request.tag);
            }

            // Liberar memoria de la deserialización
            if (create_request.archivo) free(create_request.archivo);
            if (create_request.tag) free(create_request.tag);

            break;
        }
        case STORAGE_TRUNCATE:
        {
            log_debug(logger, "Recibido STORAGE_TRUNCATE");

            // Deserializar los datos recibidos
            t_storage_truncate truncate_request;
            deserialize_storage_truncate((char*)packet->payload, packet->payload_size, &truncate_request);

            // Aplicar retardo de operación configurado
            usleep(storage_config->retardo_operacion * 1000); // retardo_operacion está en ms

            // Ejecutar la operación
            storage_error_t truncate_error = manejar_storage_truncate(truncate_request.query_id, truncate_request.archivo, truncate_request.tag, truncate_request.tamaño);

            // Preparar respuesta
            if (truncate_error == STORAGE_SUCCESS) {
                t_packet* response = create_packet(OK, 0, NULL, NULL);
                send_packet(cliente_socket, response);
                destroy_packet(response);
            } else {
                log_warning(logger, "[STORAGE TRUNCATE] Query finalizada con error %d para %s:%s",
                          truncate_error, truncate_request.archivo, truncate_request.tag);
                storage_send_error_response(cliente_socket, truncate_error);
            }

            // Liberar memoria de la deserialización
            if (truncate_request.archivo) free(truncate_request.archivo);
            if (truncate_request.tag) free(truncate_request.tag);

            break;
        }
        case STORAGE_WRITE:
        {
            log_debug(logger, "Recibido STORAGE_WRITE");

            // Deserializar la estructura t_storage_write
            t_storage_write write_request;
            deserialize_storage_write(packet->payload, packet->payload_size, &write_request);

            // Ejecutar la operación
            storage_error_t write_error = manejar_storage_write(write_request.query_id, write_request.archivo, write_request.tag,
                                                              write_request.numero_bloque, write_request.datos);

            // Enviar respuesta
            if (write_error == STORAGE_SUCCESS) {
                t_packet* response = create_packet(OK, 0, NULL, NULL);
                send_packet(cliente_socket, response);
                destroy_packet(response);
            } else {
                // Error en la escritura - enviar error específico al Worker
                storage_send_error_response(cliente_socket, write_error);
                log_warning(logger, "[STORAGE WRITE] Query finalizada con error %d para %s:%s",
                          write_error, write_request.archivo, write_request.tag);
            }

            // Liberar memoria
            if (write_request.archivo) free(write_request.archivo);
            if (write_request.tag) free(write_request.tag);
            if (write_request.datos) free(write_request.datos);

            break;
        }
        case STORAGE_READ:
        {
            log_debug(logger, "Recibido STORAGE_READ");

            // Deserializar la estructura t_storage_read
            t_storage_read read_request;
            deserialize_storage_read(packet->payload, packet->payload_size, &read_request);

            // Ejecutar la operación de lectura con archivo y tag separados
            char* datos_leidos = NULL;
            storage_error_t read_error = manejar_storage_read(read_request.query_id, read_request.archivo, read_request.tag, read_request.numero_bloque, &datos_leidos);

            // Enviar respuesta
            if (read_error == STORAGE_SUCCESS && datos_leidos) {
                // Usar el tamaño del bloque completo en lugar de strlen
                extern superblock_t* fs_superblock;
                size_t data_len = fs_superblock ? fs_superblock->block_size : 256;

                log_debug(logger, "[STORAGE READ] Enviando bloque completo de %zu bytes (no solo strlen)", data_len);
                t_packet* response = create_packet(OK, data_len, datos_leidos, NULL);
                send_packet(cliente_socket, response);
                destroy_packet(response);
                free(datos_leidos);
            } else {
                // Error en la lectura - enviar error específico al Worker
                storage_send_error_response(cliente_socket, read_error);
                log_warning(logger, "[STORAGE READ] Query finalizada con error %d para %s:%s",
                          read_error, read_request.archivo, read_request.tag);
            }

            // Liberar memoria
            if (read_request.archivo) free(read_request.archivo);
            if (read_request.tag) free(read_request.tag);

            break;
        }
        case STORAGE_TAG:
        {
            log_debug(logger, "Recibido STORAGE_TAG");

            // Deserializar los datos recibidos
            t_storage_tag tag_request;
            deserialize_storage_tag((char*)packet->payload, packet->payload_size, &tag_request);

            // Aplicar retardo de operación configurado
            usleep(storage_config->retardo_operacion * 1000);

            // Ejecutar la operación
            storage_error_t tag_error = manejar_storage_tag(tag_request.query_id, tag_request.archivo_origen, tag_request.tag_origen, tag_request.archivo_destino, tag_request.tag_destino);

            // Preparar respuesta
            if (tag_error == STORAGE_SUCCESS) {
                t_packet* response = create_packet(OK, 0, NULL, NULL);
                send_packet(cliente_socket, response);
                destroy_packet(response);
            } else {
                log_warning(logger, "[STORAGE TAG] Query finalizada con error %d para %s:%s -> %s:%s",
                          tag_error, tag_request.archivo_origen, tag_request.tag_origen,
                          tag_request.archivo_destino, tag_request.tag_destino);
                storage_send_error_response(cliente_socket, tag_error);
            }

            // Liberar memoria de la deserialización
            if (tag_request.archivo_origen) free(tag_request.archivo_origen);
            if (tag_request.tag_origen) free(tag_request.tag_origen);
            if (tag_request.archivo_destino) free(tag_request.archivo_destino);
            if (tag_request.tag_destino) free(tag_request.tag_destino);

            break;
        }
        case STORAGE_COMMIT:
        {
            log_debug(logger, "Recibido STORAGE_COMMIT");

            // Deserializar los datos recibidos
            t_storage_file_op commit_request;
            deserialize_storage_file_op((char*)packet->payload, packet->payload_size, &commit_request);

            // Aplicar retardo de operación configurado
            usleep(storage_config->retardo_operacion * 1000);

            // Ejecutar la operación
            storage_error_t commit_error = manejar_storage_commit(commit_request.query_id, commit_request.archivo, commit_request.tag);

            // Preparar respuesta
            if (commit_error == STORAGE_SUCCESS) {
                t_packet* response = create_packet(OK, 0, NULL, NULL);
                send_packet(cliente_socket, response);
                destroy_packet(response);
            } else {
                log_warning(logger, "[STORAGE COMMIT] Query finalizada con error %d para %s:%s",
                          commit_error, commit_request.archivo, commit_request.tag);
                storage_send_error_response(cliente_socket, commit_error);
            }

            // Liberar memoria de la deserialización
            if (commit_request.archivo) free(commit_request.archivo);
            if (commit_request.tag) free(commit_request.tag);

            break;
        }
        case STORAGE_FLUSH:
        {
            log_debug(logger, "Recibido STORAGE_FLUSH");
            sleep(5); // Simular 5 segundos de procesamiento

            // Respuesta mock exitosa
            t_packet* response = create_packet(OK, 0, NULL, NULL);
            send_packet(cliente_socket, response);
            destroy_packet(response);
            break;
        }
        case STORAGE_DELETE:
        {
            log_debug(logger, "Recibido STORAGE_DELETE");

            // Deserializar los datos recibidos
            t_storage_file_op delete_request;
            deserialize_storage_file_op((char*)packet->payload, packet->payload_size, &delete_request);

            // Aplicar retardo de operación configurado
            usleep(storage_config->retardo_operacion * 1000);

            // Ejecutar la operación
            storage_error_t delete_error = manejar_storage_delete(delete_request.query_id, delete_request.archivo, delete_request.tag);

            // Preparar respuesta
            if (delete_error == STORAGE_SUCCESS) {
                t_packet* response = create_packet(OK, 0, NULL, NULL);
                send_packet(cliente_socket, response);
                destroy_packet(response);
            } else {
                // Error en la eliminación - enviar error específico al Worker
                storage_send_error_response(cliente_socket, delete_error);
                log_warning(logger, "[STORAGE DELETE] Query finalizada con error %d para %s:%s",
                          delete_error, delete_request.archivo, delete_request.tag);
            }

            // Liberar memoria de la deserialización
            if (delete_request.archivo) free(delete_request.archivo);
            if (delete_request.tag) free(delete_request.tag);

            break;
        }

        case STORAGE_LOCK_FILETAG:
        {
            log_debug(logger, "Recibido STORAGE_LOCK_FILETAG");

            // Deserializar la solicitud de lock
            t_storage_filetag_lock_request lock_request;
            deserialize_storage_filetag_lock_request((char*)packet->payload, packet->payload_size, &lock_request);

            // Obtener el worker_id a partir del socket
            int worker_id = buscar_worker_id_por_socket(cliente_socket);
            if (worker_id == -1) {
                log_error(logger, "[STORAGE LOCK] No se encontró Worker ID para socket %d", cliente_socket);
                // Usar worker_id = 0 como fallback
                worker_id = 0;
            }

            // Adquirir el lock (bloquea hasta que esté disponible)
            log_info(logger, "[STORAGE LOCK] Solicitando lock para %s:%s por query %d (Worker %d)",
                    lock_request.archivo, lock_request.tag, lock_request.query_id, worker_id);

            bool lock_acquired = adquirir_filetag_lock(lock_request.query_id, lock_request.archivo, lock_request.tag, cliente_socket, worker_id);

            // Con semáforos, adquirir_filetag_lock bloquea hasta conseguir el lock
            if (lock_acquired) {
                t_packet* response = create_packet(STORAGE_LOCK_ACQUIRED, 0, NULL, NULL);
                send_packet(cliente_socket, response);
                destroy_packet(response);
                log_info(logger, "[STORAGE LOCK] Lock adquirido para %s:%s por query %d (Worker %d)",
                        lock_request.archivo, lock_request.tag, lock_request.query_id, worker_id);
            } else {
                // Error al adquirir lock
                t_packet* response = create_packet(ERROR_OP, 0, NULL, NULL);
                send_packet(cliente_socket, response);
                destroy_packet(response);
                log_error(logger, "[STORAGE LOCK] Error al adquirir lock para %s:%s por query %d",
                        lock_request.archivo, lock_request.tag, lock_request.query_id);
            }

            // Liberar memoria
            if (lock_request.archivo) free(lock_request.archivo);
            if (lock_request.tag) free(lock_request.tag);

            break;
        }

        case STORAGE_UNLOCK_FILETAG:
        {
            log_debug(logger, "Recibido STORAGE_UNLOCK_FILETAG");

            // Deserializar la solicitud de unlock
            t_storage_filetag_lock_request unlock_request;
            deserialize_storage_filetag_lock_request((char*)packet->payload, packet->payload_size, &unlock_request);

            // Liberar el lock
            bool unlock_success = liberar_filetag_lock(unlock_request.query_id, unlock_request.archivo, unlock_request.tag);

            // Preparar respuesta
            if (unlock_success) {
                t_packet* response = create_packet(OK, 0, NULL, NULL);
                send_packet(cliente_socket, response);
                destroy_packet(response);
                log_info(logger, "[STORAGE UNLOCK] Lock liberado para %s:%s por query %d",
                        unlock_request.archivo, unlock_request.tag, unlock_request.query_id);
            } else {
                t_packet* response = create_packet(ERROR_OP, 0, NULL, NULL);
                send_packet(cliente_socket, response);
                destroy_packet(response);
                log_warning(logger, "[STORAGE UNLOCK] Fallo al liberar lock para %s:%s por query %d",
                           unlock_request.archivo, unlock_request.tag, unlock_request.query_id);
            }

            // Liberar memoria
            if (unlock_request.archivo) free(unlock_request.archivo);
            if (unlock_request.tag) free(unlock_request.tag);

            break;
        }
        // Errores
        case ERROR_OP:
            log_debug(logger, "Cliente desconectado de %s...", server_name);
            // Limpiar registro de Worker si existe
            desregistrar_worker_connection(cliente_socket);
            return;
        default:
            log_error(logger, "Algo anduvo mal en el server de %s", server_name);
            log_debug(logger, "Cop: %d", packet->op_code);
            return;
        }
    }

    log_debug(logger, "El cliente se desconecto de %s server", server_name);
    // Limpiar registro de Worker si existe al desconectarse
    desregistrar_worker_connection(cliente_socket);
}

/**
 * @brief Escucha las conexiones entrantes de los clientes.
 *
 * Esta función se encarga de escuchar las conexiones entrantes de los clientes.
 * Cuando se establece una nueva conexión, crea un nuevo hilo para procesarla.
 *
 * @param server_name El nombre del servidor.
 * @return 1 si se estableció una nueva conexión, 0 en caso contrario.
 */
int server_escuchar(char *server_name)
{
    // Esperamos una nueva conexión de un cliente
    int cliente_socket = esperar_cliente(server_name, storageSocket);

    // Si se estableció una nueva conexión, creamos un nuevo hilo para procesarla
    if (cliente_socket != -1)
    {

        pthread_t hilo;
        t_procesar_conexion_args *args = malloc(sizeof(t_procesar_conexion_args));
        args->fd = cliente_socket;
        args->server_name = server_name;
        pthread_create(&hilo, NULL, (void *)procesar_conexion, (void *)args);
        pthread_detach(hilo);
        return 1;
    }
    return 0;
}

// Funciones para manejo de Workers
void worker_conectado(int worker_id) {
    pthread_mutex_lock(&workers_mutex);
    workers_conectados++;
    int cantidad = workers_conectados;
    pthread_mutex_unlock(&workers_mutex);

    log_info(logger, "##Se conecta el Worker %d - Cantidad de Workers: %d", worker_id, cantidad);
}

void worker_desconectado(int worker_id) {
    pthread_mutex_lock(&workers_mutex);
    workers_conectados--;
    int cantidad = workers_conectados;
    pthread_mutex_unlock(&workers_mutex);

    log_info(logger, "##Se desconecta el Worker %d - Cantidad de Workers: %d", worker_id, cantidad);
}

/**
 * @brief Finaliza todas las conexiones y libera los recursos utilizados.
 *
 * Esta función se encarga de desconectar el socket de servidor de la Memoria
 * y liberar los recursos utilizados por el logger.
 */
void fin_conexion()
{
    disconnectServer(storageSocket);
    log_debug(logger, "Terminado el Servidor Storage");
    return;
}
