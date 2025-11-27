/**
 * @file master_conexion.c
 * @brief Sistema de conexiones y comunicaciones del módulo Master
 * @date 2025
 *
 * Este archivo implementa el sistema completo de gestión de conexiones del Master,
 * incluyendo la comunicación con Query Controls y Workers, manejo de asignaciones
 * y coordinación del flujo de mensajes bidireccional.
 *
 * Funcionalidades principales:
 * - Gestión de conexiones entrantes de Query Controls y Workers
 * - Manejo de listas thread-safe de queries, workers y asignaciones
 * - Protocolo de comunicación bidireccional Master-Worker-Query
 * - Gestión de desconexiones y cancelaciones de queries
 * - Reenvío de mensajes entre Workers y Query Controls
 * - Logs obligatorios del sistema según especificación
 */

#include "master_conexion.h"

// ==================== ESTRUCTURAS AUXILIARES ====================

/**
 * @brief Estructura para argumentos de hilos de procesamiento de conexiones
 */
typedef struct
{
    int fd;
    char *server_name;
} t_procesar_conexion_args;

// ==================== VARIABLES GLOBALES DE CONEXIÓN ====================

/** @brief Socket del servidor Master */
int masterSocket = -1;

// ==================== VARIABLES GLOBALES DE GESTIÓN DE LISTAS ====================

/** @brief Lista de queries conectadas al sistema */
t_list* lista_querys_conectadas = NULL;
/** @brief Mutex para protección thread-safe de lista de queries */
pthread_mutex_t mutex_lista_querys = PTHREAD_MUTEX_INITIALIZER;
/** @brief Contador incremental para IDs únicos de queries */
int next_query_id = 1;

/** @brief Lista de workers conectados al sistema */
t_list* lista_workers_conectados = NULL;
/** @brief Mutex para protección thread-safe de lista de workers */
pthread_mutex_t mutex_lista_workers = PTHREAD_MUTEX_INITIALIZER;
/** @brief Contador incremental para números únicos de workers */
int next_worker_numero = 1;

/** @brief Lista de asignaciones activas query-worker */
t_list* lista_asignaciones = NULL;
/** @brief Mutex para protección thread-safe de lista de asignaciones */
pthread_mutex_t mutex_asignaciones = PTHREAD_MUTEX_INITIALIZER;

// ==================== FUNCIONES DE GESTIÓN DE QUERIES ====================
/**
 * @brief Inicializa la lista de queries conectadas
 *
 * Crea la lista que contendrá todas las queries que se conecten al sistema.
 * Esta función debe ser llamada antes de aceptar conexiones de Query Controls.
 */
void inicializar_lista_querys() {
    lista_querys_conectadas = list_create();
}

/**
 * @brief Agrega una nueva query al sistema y la registra para planificación
 * @param socket_fd Socket file descriptor de la conexión con Query Control
 * @param archivo_query Nombre del archivo de query a ejecutar
 * @param prioridad Prioridad de la query (0 = mayor prioridad)
 * @return Puntero a la query conectada creada
 *
 * Esta función registra una nueva query en el sistema, realiza verificación
 * de desalojo preemptivo si es necesario y notifica al planificador.
 */

t_query_conectada* agregar_query_conectada(int socket_fd, char* archivo_query, int prioridad) {
    pthread_mutex_lock(&mutex_lista_querys);

    t_query_conectada* nueva_query = malloc(sizeof(t_query_conectada));
    nueva_query->socket_fd = socket_fd;
    nueva_query->archivo_query = string_duplicate(archivo_query);
    nueva_query->prioridad = prioridad;
    nueva_query->prioridad_inicial = prioridad;  // Guardar prioridad original para aging
    nueva_query->query_id = next_query_id++;
    nueva_query->estado = QUERY_READY;  // Estado inicial
    nueva_query->program_counter = 0;   // PC inicial
    nueva_query->tiempo_llegada_ready = time(NULL);  // Tiempo inicial para aging

    list_add(lista_querys_conectadas, nueva_query);

    // LOG OBLIGATORIO: Conexión de Query Control
    int cantidad_querys = list_size(lista_querys_conectadas);
    log_info(logger, "## Se conecta un Query Control para ejecutar la Query %s con prioridad %d - Id asignado: %d. Nivel multiprocesamiento %d",
             archivo_query, prioridad, nueva_query->query_id, cantidad_querys);

    pthread_mutex_unlock(&mutex_lista_querys);

    // Si usamos algoritmo de prioridades, verificar si la nueva query requiere desalojo
    bool desalojo_realizado = false;
    if (string_equals_ignore_case(master_config->algoritmo_planificacion, "PRIORIDADES")) {
        if (requiere_desalojo(nueva_query)) {
            // Desalojar la query de menor prioridad que está ejecutando
            t_query_conectada* query_a_desalojar = obtener_query_menor_prioridad_ejecutando();
            if (query_a_desalojar != NULL) {
                // Obtener información del worker antes del desalojo para el log
                char* worker_id = NULL;
                pthread_mutex_lock(&mutex_asignaciones);
                for (int i = 0; i < list_size(lista_asignaciones); i++) {
                    t_query_worker_asignacion* asignacion = list_get(lista_asignaciones, i);
                    if (asignacion->query_id == query_a_desalojar->query_id) {
                        pthread_mutex_lock(&mutex_lista_workers);
                        for (int j = 0; j < list_size(lista_workers_conectados); j++) {
                            t_worker_conectado* worker = list_get(lista_workers_conectados, j);
                            if (worker->socket_fd == asignacion->worker_socket_fd) {
                                worker_id = string_duplicate(worker->worker_id);
                                break;
                            }
                        }
                        pthread_mutex_unlock(&mutex_lista_workers);
                        break;
                    }
                }
                pthread_mutex_unlock(&mutex_asignaciones);

                // LOG OBLIGATORIO: Desalojo de Query en Worker por Prioridad
                if (worker_id != NULL) {
                    log_info(logger, "## Se desaloja la Query %d (%d) y comienza a ejecutar la Query %d (%d) en el Worker %s",
                             query_a_desalojar->query_id, query_a_desalojar->prioridad,
                             nueva_query->query_id, nueva_query->prioridad, worker_id);
                    free(worker_id);
                }

                desalojar_query(query_a_desalojar);
                log_debug(logger, "Query %d requirió desalojo al llegar. Se desalojó Query %d",
                         nueva_query->query_id, query_a_desalojar->query_id);
                desalojo_realizado = true;
            }
        }
    }

    // Notificar al planificador que hay una nueva query pendiente
    // SOLO si no hubo desalojo (el desalojo ya notificará cuando termine)
    if (!desalojo_realizado) {
        notificar_query_ready();
    }

    return nueva_query;
}

void remover_query_conectada(int socket_fd) {
    pthread_mutex_lock(&mutex_lista_querys);

    bool _es_query_a_remover(void* elemento) {
        t_query_conectada* query = (t_query_conectada*)elemento;
        return query->socket_fd == socket_fd;
    }

    void _liberar_query(void* elemento) {
        t_query_conectada* query = (t_query_conectada*)elemento;
        log_debug(logger, "Query removida - ID: %d, Socket: %d, Archivo: %s",
                 query->query_id, query->socket_fd, query->archivo_query);
        free(query->archivo_query);
        free(query);
    }

    list_remove_and_destroy_by_condition(lista_querys_conectadas, _es_query_a_remover, _liberar_query);

    pthread_mutex_unlock(&mutex_lista_querys);
}

t_query_conectada* buscar_query_por_socket(int socket_fd) {
    pthread_mutex_lock(&mutex_lista_querys);

    bool _es_query_buscada(void* elemento) {
        t_query_conectada* query = (t_query_conectada*)elemento;
        return query->socket_fd == socket_fd;
    }

    t_query_conectada* query_encontrada = list_find(lista_querys_conectadas, _es_query_buscada);

    pthread_mutex_unlock(&mutex_lista_querys);
    return query_encontrada;
}

void liberar_lista_querys() {
    pthread_mutex_lock(&mutex_lista_querys);

    void _liberar_query(void* elemento) {
        t_query_conectada* query = (t_query_conectada*)elemento;
        free(query->archivo_query);
        free(query);
    }

    list_destroy_and_destroy_elements(lista_querys_conectadas, _liberar_query);
    lista_querys_conectadas = NULL;

    pthread_mutex_unlock(&mutex_lista_querys);
}

// ==================== FUNCIONES DE GESTIÓN DE WORKERS ====================

/**
 * @brief Inicializa la lista de workers conectados
 *
 * Crea la lista que contendrá todos los workers que se conecten al sistema.
 * Esta función debe ser llamada antes de aceptar conexiones de Workers.
 */
void inicializar_lista_workers() {
    lista_workers_conectados = list_create();
}

/**
 * @brief Agrega un nuevo worker al sistema y notifica al planificador
 * @param socket_fd Socket file descriptor de la conexión con Worker
 * @param worker_id Identificador único del worker
 *
 * Registra un nuevo worker como disponible y notifica al planificador
 * para que pueda asignar queries pendientes.
 */

void agregar_worker_conectado_sin_notificar(int socket_fd, char* worker_id) {
    pthread_mutex_lock(&mutex_lista_workers);

    // Verificar si ya existe un worker con este socket
    bool _worker_existe(void* elemento) {
        t_worker_conectado* worker = (t_worker_conectado*)elemento;
        return worker->socket_fd == socket_fd;
    }

    t_worker_conectado* worker_existente = list_find(lista_workers_conectados, _worker_existe);
    if (worker_existente != NULL) {
        log_warning(logger, "Worker con socket %d ya existe - ignorando duplicado", socket_fd);
        pthread_mutex_unlock(&mutex_lista_workers);
        return;
    }

    t_worker_conectado* nuevo_worker = malloc(sizeof(t_worker_conectado));
    nuevo_worker->socket_fd = socket_fd;
    nuevo_worker->worker_id = string_duplicate(worker_id);
    nuevo_worker->worker_numero = next_worker_numero++;
    nuevo_worker->disponible = true;  // Worker disponible al conectarse

    list_add(lista_workers_conectados, nuevo_worker);

    // LOG OBLIGATORIO: Conexión de Worker
    int cantidad_workers = list_size(lista_workers_conectados);
    log_info(logger, "## Se conecta el Worker %s - Cantidad total de Workers: %d",
             worker_id, cantidad_workers);

    pthread_mutex_unlock(&mutex_lista_workers);

    // NO notificar al planificador, se hará después del handshake exitoso
    log_debug(logger, "Worker agregado a la lista, esperando completar handshake antes de notificar");
}

void remover_worker_conectado(int socket_fd) {
    pthread_mutex_lock(&mutex_lista_workers);

    bool _es_worker_a_remover(void* elemento) {
        t_worker_conectado* worker = (t_worker_conectado*)elemento;
        return worker->socket_fd == socket_fd;
    }

    void _liberar_worker(void* elemento) {
        t_worker_conectado* worker = (t_worker_conectado*)elemento;
        log_debug(logger, "Worker removido - Número: %d, Socket: %d, ID: %s",
                 worker->worker_numero, worker->socket_fd, worker->worker_id);
        free(worker->worker_id);
        free(worker);
    }

    list_remove_and_destroy_by_condition(lista_workers_conectados, _es_worker_a_remover, _liberar_worker);

    pthread_mutex_unlock(&mutex_lista_workers);
}

t_worker_conectado* buscar_worker_por_socket(int socket_fd) {
    pthread_mutex_lock(&mutex_lista_workers);

    bool _es_worker_buscado(void* elemento) {
        t_worker_conectado* worker = (t_worker_conectado*)elemento;
        return worker->socket_fd == socket_fd;
    }

    t_worker_conectado* worker_encontrado = list_find(lista_workers_conectados, _es_worker_buscado);

    pthread_mutex_unlock(&mutex_lista_workers);
    return worker_encontrado;
}

void liberar_lista_workers() {
    pthread_mutex_lock(&mutex_lista_workers);

    void _liberar_worker(void* elemento) {
        t_worker_conectado* worker = (t_worker_conectado*)elemento;
        free(worker->worker_id);
        free(worker);
    }

    list_destroy_and_destroy_elements(lista_workers_conectados, _liberar_worker);
    lista_workers_conectados = NULL;

    pthread_mutex_unlock(&mutex_lista_workers);
}

// ==================== FUNCIONES DE GESTIÓN DE ASIGNACIONES ====================

/**
 * @brief Inicializa la lista de asignaciones query-worker
 *
 * Crea la lista que mantendrá el mapeo entre queries y workers asignados.
 * Esencial para el reenvío de mensajes y gestión de estados.
 */
void inicializar_asignaciones() {
    lista_asignaciones = list_create();
}

/**
 * @brief Crea una nueva asignación entre una query y un worker
 * @param query Puntero a la query a asignar
 * @param worker Puntero al worker que ejecutará la query
 *
 * Registra la asignación para permitir el reenvío de mensajes bidireccional
 * entre Query Control y Worker a través del Master.
 */

void asignar_query_a_worker(t_query_conectada* query, t_worker_conectado* worker) {
    pthread_mutex_lock(&mutex_asignaciones);

    t_query_worker_asignacion* nueva_asignacion = malloc(sizeof(t_query_worker_asignacion));
    nueva_asignacion->query_id = query->query_id;
    nueva_asignacion->worker_numero = worker->worker_numero;
    nueva_asignacion->query_socket_fd = query->socket_fd;
    nueva_asignacion->worker_socket_fd = worker->socket_fd;
    nueva_asignacion->archivo_query = string_duplicate(query->archivo_query);

    list_add(lista_asignaciones, nueva_asignacion);

    // LOG OBLIGATORIO: Envío de Query a Worker
    log_info(logger, "## Se envía la Query %d al Worker %s",
             query->query_id, worker->worker_id);

    pthread_mutex_unlock(&mutex_asignaciones);
}

void remover_asignacion_por_query(int query_id) {
    pthread_mutex_lock(&mutex_asignaciones);

    bool _es_asignacion_query(void* elemento) {
        t_query_worker_asignacion* asignacion = (t_query_worker_asignacion*)elemento;
        return asignacion->query_id == query_id;
    }

    void _liberar_asignacion(void* elemento) {
        t_query_worker_asignacion* asignacion = (t_query_worker_asignacion*)elemento;
        log_info(logger, "Removiendo asignación: Query %d - Worker %d",
                 asignacion->query_id, asignacion->worker_numero);
        free(asignacion->archivo_query);
        free(asignacion);
    }

    list_remove_and_destroy_by_condition(lista_asignaciones, _es_asignacion_query, _liberar_asignacion);

    pthread_mutex_unlock(&mutex_asignaciones);
}

void remover_asignacion_por_worker(int worker_numero) {
    pthread_mutex_lock(&mutex_asignaciones);

    bool _es_asignacion_worker(void* elemento) {
        t_query_worker_asignacion* asignacion = (t_query_worker_asignacion*)elemento;
        return asignacion->worker_numero == worker_numero;
    }

    void _liberar_asignacion(void* elemento) {
        t_query_worker_asignacion* asignacion = (t_query_worker_asignacion*)elemento;
        log_info(logger, "Removiendo asignación por worker: Query %d - Worker %d",
                 asignacion->query_id, asignacion->worker_numero);
        free(asignacion->archivo_query);
        free(asignacion);
    }

    list_remove_and_destroy_by_condition(lista_asignaciones, _es_asignacion_worker, _liberar_asignacion);

    pthread_mutex_unlock(&mutex_asignaciones);
}

t_query_worker_asignacion* buscar_asignacion_por_worker(int worker_socket_fd) {
    pthread_mutex_lock(&mutex_asignaciones);

    bool _es_asignacion_worker(void* elemento) {
        t_query_worker_asignacion* asignacion = (t_query_worker_asignacion*)elemento;
        return asignacion->worker_socket_fd == worker_socket_fd;
    }

    t_query_worker_asignacion* asignacion_encontrada = list_find(lista_asignaciones, _es_asignacion_worker);

    pthread_mutex_unlock(&mutex_asignaciones);
    return asignacion_encontrada;
}

t_query_worker_asignacion* buscar_asignacion_por_query(int query_socket_fd) {
    pthread_mutex_lock(&mutex_asignaciones);

    bool _es_asignacion_query(void* elemento) {
        t_query_worker_asignacion* asignacion = (t_query_worker_asignacion*)elemento;
        return asignacion->query_socket_fd == query_socket_fd;
    }

    t_query_worker_asignacion* asignacion_encontrada = list_find(lista_asignaciones, _es_asignacion_query);

    pthread_mutex_unlock(&mutex_asignaciones);
    return asignacion_encontrada;
}

void liberar_asignaciones() {
    pthread_mutex_lock(&mutex_asignaciones);

    void _liberar_asignacion(void* elemento) {
        t_query_worker_asignacion* asignacion = (t_query_worker_asignacion*)elemento;
        free(asignacion->archivo_query);
        free(asignacion);
    }

    list_destroy_and_destroy_elements(lista_asignaciones, _liberar_asignacion);
    lista_asignaciones = NULL;

    pthread_mutex_unlock(&mutex_asignaciones);
}

// ==================== FUNCIONES DE GESTIÓN DE COMUNICACIONES ====================

/**
 * @brief Notifica un error a una Query Control específica
 * @param query_socket_fd Socket de la Query Control a notificar
 * @param mensaje_error Mensaje descriptivo del error ocurrido
 *
 * Envía un paquete QUERY_ERROR con información del error,
 * típicamente usado cuando un Worker se desconecta inesperadamente.
 */
void notificar_error_query(int query_socket_fd, char* mensaje_error) {
    log_info(logger, "Notificando error a Query (socket %d): %s", query_socket_fd, mensaje_error);

    // Crear estructura de error para enviar a la query
    t_query_result* error_result = malloc(sizeof(t_query_result));
    error_result->file_name = string_duplicate("ERROR");
    error_result->tag = string_duplicate("WORKER_DISCONNECTED");
    error_result->datos = string_duplicate(mensaje_error);

    // Serializar el resultado de error
    char* serialized_error;
    size_t serialized_size;
    serialize_query_result(error_result, &serialized_error, &serialized_size);

    // Crear paquete de error
    t_packet* error_packet = malloc(sizeof(t_packet));
    error_packet->op_code = QUERY_ERROR;
    error_packet->payload_size = serialized_size;
    error_packet->payload = serialized_error;

    if (send_packet(query_socket_fd, error_packet)) {
        log_debug(logger, "Notificación de error enviada exitosamente a Query");
    } else {
        log_error(logger, "Error al enviar notificación de error a Query");
    }

    // Liberar recursos
    free(error_result->file_name);
    free(error_result->tag);
    free(error_result->datos);
    free(error_result);
    free(error_packet);
    // serialized_error se libera con el packet
}

/**
 * @brief Limpia queries huérfanas que quedaron en estado EXEC sin worker asignado
 * Necesario para cuando se desconecta un worker
 */
void limpiar_queries_huerfanas_por_worker(int worker_socket_fd) {
    pthread_mutex_lock(&mutex_lista_querys);

    int queries_limpiadas = 0;

    // Revisar todas las queries y limpiar SOLO las que estaban asignadas a ESTE worker
    int total_queries = list_size(lista_querys_conectadas);
    for (int i = 0; i < total_queries; i++) {
        t_query_conectada* query = list_get(lista_querys_conectadas, i);

        // Verificar si está en EXEC y tiene asignación con ESTE worker específico
        if (query->estado == QUERY_EXEC) {
            pthread_mutex_lock(&mutex_asignaciones);

            bool asignada_a_este_worker = false;
            for (int j = 0; j < list_size(lista_asignaciones); j++) {
                t_query_worker_asignacion* asignacion = list_get(lista_asignaciones, j);
                // CRÍTICO: SOLO marcar como huérfana si estaba asignada a ESTE worker que se desconectó
                if (asignacion->query_id == query->query_id && asignacion->worker_socket_fd == worker_socket_fd) {
                    asignada_a_este_worker = true;
                    break;
                }
            }

            pthread_mutex_unlock(&mutex_asignaciones);

            // SOLO si estaba asignada a este worker, marcarla como READY para replanificar
            if (asignada_a_este_worker) {
                log_info(logger, "## [LIMPIEZA] Query %d estaba asignada al worker desconectado - regresando a READY", query->query_id);
                query->estado = QUERY_READY;
                queries_limpiadas++;
            }
        }
    }

    pthread_mutex_unlock(&mutex_lista_querys);

    if (queries_limpiadas > 0) {
        log_info(logger, "## [LIMPIEZA] %d queries huérfanas regresadas a READY para replanificación", queries_limpiadas);
        // Notificar al planificador para procesar queries READY
        notificar_worker_disponible();
    }
}

/**
 * @brief Maneja la desconexión inesperada de un worker
 * @param worker_socket_fd Socket del worker desconectado
 *
 * Gestiona la desconexión de un worker, notifica errores a queries afectadas,
 * actualiza estados y registra logs obligatorios del sistema.
 */
void manejar_desconexion_worker(int worker_socket_fd) {
    // Buscar el worker para obtener su información antes de removerlo
    t_worker_conectado* worker = buscar_worker_por_socket(worker_socket_fd);
    char* worker_id = worker ? string_duplicate(worker->worker_id) : NULL;
    int query_id_afectada = -1;

    // Buscar si el worker tenía una asignación activa
    t_query_worker_asignacion* asignacion = buscar_asignacion_por_worker(worker_socket_fd);

    if (asignacion != NULL) {
        query_id_afectada = asignacion->query_id;
        log_warning(logger, "Worker desconectado tenía Query %d en ejecución - notificando error",
                   asignacion->query_id);

        // Buscar la query afectada
        t_query_conectada* query_afectada = buscar_query_por_socket(asignacion->query_socket_fd);
        if (query_afectada != NULL && query_afectada->estado != QUERY_DESALOJANDO) {
            // Solo procesar si no está siendo desalojada
            cambiar_estado_query(query_afectada, QUERY_EXIT);

            // Notificar error al Query Control
            char mensaje_error[256];
            snprintf(mensaje_error, sizeof(mensaje_error),
                    "Worker desconectado durante ejecución de Query %d", query_afectada->query_id);
            notificar_error_query(asignacion->query_socket_fd, mensaje_error);
        } else if (query_afectada != NULL) {
            log_debug(logger, "Query %d está siendo desalojada, no se marca como EXIT por desconexión de worker",
                     query_afectada->query_id);
        }

        // Remover la asignación
        remover_asignacion_por_query(asignacion->query_id);
    }

    // CRÍTICO: Limpiar queries huérfanas antes de remover el worker
    limpiar_queries_huerfanas_por_worker(worker_socket_fd);

    // Remover el worker de la lista y obtener cantidad actualizada
    remover_worker_conectado(worker_socket_fd);

    // LOG OBLIGATORIO: Desconexión de Worker
    pthread_mutex_lock(&mutex_lista_workers);
    int cantidad_workers = list_size(lista_workers_conectados);
    pthread_mutex_unlock(&mutex_lista_workers);

    if (worker_id != NULL) {
        if (query_id_afectada != -1) {
            log_info(logger, "## Se desconecta el Worker %s - Se finaliza la Query %d - Cantidad total de Workers: %d",
                     worker_id, query_id_afectada, cantidad_workers);
        } else {
            log_info(logger, "## Se desconecta el Worker %s - Cantidad total de Workers: %d",
                     worker_id, cantidad_workers);
        }
        free(worker_id);
    }
}
/**
 * @brief Maneja la desconexión de cualquier tipo de cliente (Query Control o Worker)
 * @param cliente_socket Socket del cliente desconectado
 *
 * Identifica el tipo de cliente desconectado y delega el manejo específico.
 * Registra logs obligatorios y mantiene la consistencia del sistema.
 */
void manejar_desconexion_cliente(int cliente_socket) {
    // Verificar si es una Query Control que se desconecta
    t_query_conectada* query = buscar_query_por_socket(cliente_socket);

    if (query != NULL) {
        // Guardar información antes de procesar cancelación
        int query_id = query->query_id;
        int prioridad = query->prioridad;
        t_query_estado estado_actual = query->estado;

        log_debug(logger, "Query Control desconectada - Query ID: %d, Estado actual: %s",
                 query_id,
                 estado_actual == QUERY_READY ? "READY" :
                 estado_actual == QUERY_EXEC ? "EXEC" :
                 estado_actual == QUERY_DESALOJANDO ? "DESALOJANDO" : "EXIT");

        // Solo procesar cancelación si la query no está ya en EXIT
        if (estado_actual != QUERY_EXIT) {
            manejar_cancelacion_query(query);
        } else {
            log_debug(logger, "Query %d ya estaba en estado EXIT - solo removiendo de lista", query_id);
        }

        // Remover query de la lista (libera memoria)
        remover_query_conectada(cliente_socket);

        // LOG OBLIGATORIO: Desconexión de Query Control
        pthread_mutex_lock(&mutex_lista_querys);
        int cantidad_querys = list_size(lista_querys_conectadas);
        pthread_mutex_unlock(&mutex_lista_querys);

        log_info(logger, "## Se desconecta un Query Control. Se finaliza la Query %d con prioridad %d. Nivel multiprocesamiento %d",
                 query_id, prioridad, cantidad_querys);

        return;
    }

    // Verificar si es un Worker que se desconecta
    t_worker_conectado* worker = buscar_worker_por_socket(cliente_socket);
    if (worker != NULL) {
        log_debug(logger, "Worker desconectado - Worker ID: %s, Número: %d",
                 worker->worker_id, worker->worker_numero);

        // Usar la función específica para manejar desconexión de workers
        manejar_desconexion_worker(cliente_socket);
        return;
    }

    log_debug(logger, "Cliente desconocido desconectado del socket %d", cliente_socket);
}

/**
 * @brief Maneja la cancelación de una query por desconexión del Query Control
 * @param query Puntero a la query a cancelar
 *
 * Cancela una query según su estado actual: READY, EXEC o DESALOJANDO.
 * Notifica al worker si es necesario y libera recursos apropiadamente.
 */
void manejar_cancelacion_query(t_query_conectada* query) {

    if (query == NULL) {
        log_warning(logger, "Intento de cancelar query NULL");
        return;
    }

    log_debug(logger, "Cancelando Query %d en estado %s", query->query_id,
              query->estado == QUERY_READY ? "READY" :
              query->estado == QUERY_EXEC ? "EXEC" :
              query->estado == QUERY_DESALOJANDO ? "DESALOJANDO" : "EXIT");

    switch (query->estado) {
        case QUERY_READY:
            log_info(logger, "Cancelando Query %d en estado READY - cambio directo a EXIT", query->query_id);
            cambiar_estado_query(query, QUERY_EXIT);
            break;

        case QUERY_EXEC: {
            // CRÍTICO: Proteger todo el bloque de búsqueda y lectura de asignación con mutex
            // para evitar use-after-free si otro thread elimina la asignación concurrentemente
            pthread_mutex_lock(&mutex_asignaciones);

            // Buscar la asignación MIENTRAS tenemos el mutex
            t_query_worker_asignacion* asignacion = NULL;
            for (int i = 0; i < list_size(lista_asignaciones); i++) {
                t_query_worker_asignacion* a = list_get(lista_asignaciones, i);
                if (a->query_socket_fd == query->socket_fd) {
                    asignacion = a;
                    break;
                }
            }

            if (asignacion != NULL) {
                // Copiar valores necesarios MIENTRAS tenemos el mutex
                int worker_socket_fd = asignacion->worker_socket_fd;
                int query_id = query->query_id;

                pthread_mutex_unlock(&mutex_asignaciones);

                // Validar que el socket es válido antes de usarlo
                if (worker_socket_fd <= 0) {
                    log_error(logger, "Query %d tiene asignación con socket inválido %d - probablemente worker ya desconectado",
                             query_id, worker_socket_fd);
                    cambiar_estado_query(query, QUERY_EXIT);
                    break;
                }

                log_info(logger, "Cancelando Query %d en estado EXEC - notificando desalojo al Worker (socket %d)",
                         query_id, worker_socket_fd);

                // Notificar al worker que debe desalojar la query
                notificar_desalojo_worker(worker_socket_fd, query);

                // Cambiar estado a EXIT
                cambiar_estado_query(query, QUERY_EXIT);

                // Marcar worker como disponible (usa la copia del socket)
                marcar_worker_disponible(worker_socket_fd);

                // Remover asignación (usa la copia del query_id)
                remover_asignacion_por_query(query_id);
            } else {
                pthread_mutex_unlock(&mutex_asignaciones);
                log_debug(logger, "Query %d en estado EXEC sin asignación activa - ya terminó normalmente", query->query_id);
                cambiar_estado_query(query, QUERY_EXIT);
            }
            break;
        }

        case QUERY_DESALOJANDO: {
            log_info(logger, "Cancelando Query %d en estado DESALOJANDO - cambio directo a EXIT", query->query_id);
            cambiar_estado_query(query, QUERY_EXIT);

            // CRÍTICO: Proteger búsqueda y lectura de asignación con mutex
            pthread_mutex_lock(&mutex_asignaciones);

            t_query_worker_asignacion* asignacion_desalojando = NULL;
            for (int i = 0; i < list_size(lista_asignaciones); i++) {
                t_query_worker_asignacion* a = list_get(lista_asignaciones, i);
                if (a->query_socket_fd == query->socket_fd) {
                    asignacion_desalojando = a;
                    break;
                }
            }

            if (asignacion_desalojando != NULL) {
                // Copiar valores necesarios MIENTRAS tenemos el mutex
                int worker_socket_fd = asignacion_desalojando->worker_socket_fd;
                int query_id = query->query_id;

                pthread_mutex_unlock(&mutex_asignaciones);

                // Validar que el socket es válido
                if (worker_socket_fd > 0) {
                    // Marcar worker como disponible (usa la copia del socket)
                    marcar_worker_disponible(worker_socket_fd);
                }

                // Remover asignación (usa la copia del query_id)
                remover_asignacion_por_query(query_id);
            } else {
                pthread_mutex_unlock(&mutex_asignaciones);
            }
            break;
        }

        case QUERY_EXIT:
            log_debug(logger, "Query %d ya estaba en estado EXIT - no se requiere cancelación", query->query_id);
            break;
    }

}

/**
 * @brief Notifica a un worker que debe desalojar la query actual
 * @param worker_socket_fd Socket del worker que debe realizar el desalojo
 * @param query Puntero a la query que debe ser desalojada
 *
 * Envía un mensaje de cancelación al worker para que termine la ejecución
 * de la query actual y libere el worker para nuevas asignaciones.
 */
void notificar_desalojo_worker(int worker_socket_fd, t_query_conectada* query) {
    log_info(logger, "Notificando desalojo de Query %d al Worker (socket %d)",
             query->query_id, worker_socket_fd);

    t_packet* desalojo_packet = malloc(sizeof(t_packet));
    desalojo_packet->op_code = WORKER_CANCEL;
    desalojo_packet->payload_size = sizeof(int);
    desalojo_packet->payload = malloc(sizeof(int));
    memcpy(desalojo_packet->payload, &(query->query_id), sizeof(int));

    if (send_packet(worker_socket_fd, desalojo_packet)) {
        log_debug(logger, "Notificación de desalojo enviada exitosamente al Worker");
    } else {
        log_error(logger, "Error al enviar notificación de desalojo al Worker");
    }

    free(desalojo_packet->payload);
    free(desalojo_packet);
}

/**
 * @brief Envía una query a un worker específico para su ejecución
 * @param worker Puntero al worker que ejecutará la query
 * @param query Puntero a la query a ejecutar
 *
 * Serializa la información de la query y la envía al worker.
 * Maneja tanto queries nuevas (PC=0) como reanudación tras desalojo (PC>0).
 */
void enviar_query_a_worker(t_worker_conectado* worker, t_query_conectada* query) {
    log_info(logger, "Enviando Query %d al Worker %s (socket %d) - Archivo: %s, PC: %d",
             query->query_id, worker->worker_id, worker->socket_fd, query->archivo_query, query->program_counter);

    t_worker_query_execution query_exec;
    query_exec.query_id = query->query_id;
    query_exec.path_archivo = query->archivo_query;
    query_exec.program_counter = query->program_counter;  // 0 si es nueva, >0 si fue desalojada

    if (query->program_counter > 0) {
        log_info(logger, "Reanudando Query %d desde PC %d", query->query_id, query->program_counter);
    } else {
        log_info(logger, "Iniciando Query %d desde PC %d", query->query_id, query->program_counter);
    }

    // Serializar la estructura
    char* serialized_data;
    size_t serialized_size;
    serialize_worker_query_execution(&query_exec, &serialized_data, &serialized_size);

    t_packet* query_packet = create_packet(WORKER_EXECUTE_QUERY, serialized_size, serialized_data, NULL);

    // Enviar al worker
    if (send_packet(worker->socket_fd, query_packet)) {
        log_info(logger, "Query %d enviada exitosamente al Worker %s",
                 query->query_id, worker->worker_id);

        // Cambiar estado de la query a EXEC
        cambiar_estado_query(query, QUERY_EXEC);

        // Marcar worker como ocupado
        marcar_worker_ocupado(worker->socket_fd);

    } else {
        log_error(logger, "Error al enviar Query %d al Worker %s",
                  query->query_id, worker->worker_id);

        // En caso de error, remover la asignación y mantener query en READY
        remover_asignacion_por_query(query->query_id);
    }

    // Liberar recursos
    destroy_packet(query_packet);
}

/**
 * @brief Reenvía un mensaje de worker a su query correspondiente
 * @param worker_socket_fd Socket del worker que envía el mensaje
 * @param mensaje Paquete a reenviar al Query Control
 *
 * Encuentra la asignación correspondiente y reenvía el mensaje al Query Control.
 * Esencial para la comunicación bidireccional Master-Worker-Query.
 */
void reenviar_mensaje_a_query(int worker_socket_fd, t_packet* mensaje) {
    // Buscar la asignación para este worker
    t_query_worker_asignacion* asignacion = buscar_asignacion_por_worker(worker_socket_fd);

    if (asignacion == NULL) {
        log_warning(logger, "No se encontró asignación para worker con socket %d", worker_socket_fd);
        return;
    }

    log_debug(logger, "Reenviando mensaje de Worker %d a Query %d",
              asignacion->worker_numero, asignacion->query_id);

    // Copiar valores antes de cualquier operación que pueda eliminar la asignación
    int query_socket_fd = asignacion->query_socket_fd;
    int query_id = asignacion->query_id;

    // Reenviar el mensaje a la query correspondiente
    if (send_packet(query_socket_fd, mensaje)) {
        log_debug(logger, "Mensaje reenviado exitosamente a Query %d", query_id);
    } else {
        // Broken pipe: la query se desconectó antes de que el worker termine
        log_debug(logger, "Query %d desconectada - removiendo asignación (Worker continuará hasta recibir WORKER_FINISHED)", query_id);

        // Remover asignación para evitar intentos adicionales de reenvío
        // El Worker eventualmente enviará WORKER_FINISHED y limpiará correctamente
        remover_asignacion_por_query(query_id);
    }
}

// ==================== FUNCIONES PRINCIPALES DEL SERVIDOR ====================

/**
 * @brief Inicializa todas las conexiones y servicios del Master
 *
 * Inicializa las listas de queries, workers y asignaciones,
 * el sistema de planificación y el socket servidor del Master.
 */
void iniciarConexiones()
{
    inicializar_lista_querys();
    inicializar_lista_workers();
    inicializar_asignaciones();
    inicializar_planificador();  // Inicializar el sistema de planificación
    masterSocket = iniciarServerProceso(master_config->puerto_escucha, "Master");
}

/**
 * @brief Procesa las conexiones entrantes en un hilo dedicado
 * @param void_args Argumentos del hilo conteniendo socket y nombre del servidor
 *
 * Función principal de procesamiento de mensajes para cada cliente conectado.
 * Maneja el protocolo completo de comunicación Master-Worker y Master-Query.
 */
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
        if (!recv_packet(cliente_socket, packet))
        {
            // Error al recibir paquete o conexión cerrada
            log_debug(logger, "Error al recibir paquete o conexión cerrada para socket %d", cliente_socket);
            free(packet);
            break;
        }

        // Verificar si es un código de error que indica desconexión
        if (packet->op_code == ERROR_OP) {
            log_debug(logger, "Cliente desconectado de %s...", server_name);
            free(packet->payload);
            free(packet);
            break;
        }

        loggear_mensaje_recibido(packet->op_code);
        // Procesamos el mensaje de acuerdo a su código de operación
        switch (packet->op_code)
        {
        case WORKER_HANDSHAKE:
        {
            char* id = strdup((char*)packet->payload);
            log_info(logger, "WORKER HANDSHAKE '%s' conectando en socket: %d", id, cliente_socket);

            // Agregar el worker a la lista SIN notificar aún al planificador
            agregar_worker_conectado_sin_notificar(cliente_socket, id);

            log_info(logger, "Worker '%s' conectado exitosamente - el planificador replanificará queries pendientes", id);

            free(id);

            // Enviar ACK
            t_packet* ack_packet = malloc(sizeof(t_packet));
            ack_packet->op_code = OK;
            ack_packet->payload_size = 0;
            ack_packet->payload = NULL;

            if (send_packet(cliente_socket, ack_packet) > 0) {
                // Solo notificar al planificador si el ACK se envió exitosamente
                log_debug(logger, "Handshake completado exitosamente, notificando al planificador");
                notificar_worker_disponible();
            } else {
                log_error(logger, "Error enviando ACK al Worker '%s', no notificando al planificador", id);
                // Si falla el ACK, remover el worker que acabamos de agregar
                remover_worker_conectado(cliente_socket);
            }

            free(ack_packet->payload);
            free(ack_packet);
            break;
        }
        case QUERY_HANDSHAKE:
        {
            t_query_info* query_info = malloc(sizeof(t_query_info));
            deserialize_query_info((char*)packet->payload, packet->payload_size, query_info);
            log_debug(logger, "QUERY '%s' con prioridad %d conectando en socket: %d",
                     query_info->archivo_query, query_info->prioridad, cliente_socket);

            // Agregar la query a la lista y notificar al planificador
            t_query_conectada* nueva_query = agregar_query_conectada(cliente_socket,
                                                                   query_info->archivo_query,
                                                                   query_info->prioridad);

            if (nueva_query != NULL) {
                log_info(logger, "Query %d registrada en estado READY", nueva_query->query_id);
            }

            free(query_info->archivo_query);
            free(query_info);

            // Enviar ACK
            t_packet* ack_packet = malloc(sizeof(t_packet));
            ack_packet->op_code = OK;
            ack_packet->payload_size = 0;
            ack_packet->payload = NULL;
            send_packet(cliente_socket, ack_packet);
            free(ack_packet->payload);
            free(ack_packet);
            break;
        }
        case WORKER_RESULT:
        {
            log_debug(logger, "Resultado de worker recibido en socket: %d", cliente_socket);

            // Deserializar el resultado del worker
            t_query_result* worker_result = malloc(sizeof(t_query_result));
            deserialize_query_result((char*)packet->payload, packet->payload_size, worker_result);

            log_debug(logger, "Worker envió resultado - File: %s, Tag: %s, Datos: %.50s%s",
                     worker_result->file_name,
                     worker_result->tag,
                     worker_result->datos,
                     strlen(worker_result->datos) > 50 ? "..." : "");

            // LOG OBLIGATORIO: Envío de lectura de Query a Query Control
            t_query_worker_asignacion* asignacion = buscar_asignacion_por_worker(cliente_socket);
            if (asignacion != NULL) {
                t_worker_conectado* worker = buscar_worker_por_socket(cliente_socket);
                if (worker != NULL) {
                    log_info(logger, "## Se envía un mensaje de lectura de la Query %d en el Worker %s al Query Control",
                             asignacion->query_id, worker->worker_id);
                }
            }

            // Crear paquete QUERY_RESULT para reenviar a la query
            t_packet* query_packet = malloc(sizeof(t_packet));
            query_packet->op_code = QUERY_RESULT;
            query_packet->payload_size = packet->payload_size;
            if (packet->payload_size > 0) {
                query_packet->payload = malloc(packet->payload_size);
                memcpy(query_packet->payload, packet->payload, packet->payload_size);
            } else {
                query_packet->payload = NULL;
            }

            // Reenviar mensaje a la query correspondiente
            reenviar_mensaje_a_query(cliente_socket, query_packet);

            // Liberar recursos
            free(worker_result->file_name);
            free(worker_result->tag);
            free(worker_result->datos);
            free(worker_result);
            free(query_packet->payload);
            free(query_packet);
            break;
        }
        case WORKER_FINISHED:
        {
            log_debug(logger, "Worker terminó procesamiento en socket: %d", cliente_socket);

            // Deserializar el resultado final del worker
            t_query_result* worker_result = malloc(sizeof(t_query_result));
            deserialize_query_result((char*)packet->payload, packet->payload_size, worker_result);

            log_info(logger, "Worker terminó - File: %s, Tag: %s, Datos finales: %.50s%s",
                     worker_result->file_name,
                     worker_result->tag,
                     worker_result->datos,
                     strlen(worker_result->datos) > 50 ? "..." : "");

            // CRÍTICO: Cambiar estado a EXIT ANTES de reenviar resultado
            // para evitar race condition si Query Control se desconecta durante el reenvío
            t_query_worker_asignacion* asignacion = buscar_asignacion_por_worker(cliente_socket);
            if (asignacion != NULL) {
                // Buscar el worker para obtener su ID
                t_worker_conectado* worker = buscar_worker_por_socket(cliente_socket);

                // LOG OBLIGATORIO: Finalización de Query en Worker
                if (worker != NULL) {
                    log_info(logger, "## Se terminó la Query %d en el Worker %s",
                             asignacion->query_id, worker->worker_id);
                }

                // IMPORTANTE: Copiar valores necesarios ANTES de liberar la asignación
                int query_socket_fd = asignacion->query_socket_fd;
                int query_id = asignacion->query_id;

                // Buscar la query para cambiar su estado a EXIT ANTES de reenviar
                t_query_conectada* query = buscar_query_por_socket(query_socket_fd);
                if (query != NULL) {
                    if (query->estado == QUERY_DESALOJANDO) {
                        log_info(logger, "Query %d completada mientras estaba siendo desalojada - cambiando a EXIT", query->query_id);
                    }
                    cambiar_estado_query(query, QUERY_EXIT);
                }

                // Ahora reenviar el resultado (si falla por broken pipe, no habrá cancelación espuria)
                t_packet* query_packet = malloc(sizeof(t_packet));
                query_packet->op_code = QUERY_FINISHED;
                query_packet->payload_size = packet->payload_size;
                if (packet->payload_size > 0) {
                    query_packet->payload = malloc(packet->payload_size);
                    memcpy(query_packet->payload, packet->payload, packet->payload_size);
                } else {
                    query_packet->payload = NULL;
                }

                reenviar_mensaje_a_query(cliente_socket, query_packet);

                // Liberar recursos
                free(worker_result->file_name);
                free(worker_result->tag);
                free(worker_result->datos);
                free(worker_result);
                free(query_packet->payload);
                free(query_packet);

                // Marcar worker como disponible para nuevas asignaciones
                marcar_worker_disponible(cliente_socket);

                // Remover la asignación (usa la copia del query_id)
                remover_asignacion_por_query(query_id);
            }
            break;
        }
        case WORKER_DESALOJO:
        {
            log_debug(logger, "Desalojo completado por worker en socket: %d", cliente_socket);

            // Deserializar la información de desalojo
            t_worker_desalojo desalojo_info;
            size_t offset = 0;
            memcpy(&desalojo_info.query_id, packet->payload + offset, sizeof(int));
            offset += sizeof(int);
            memcpy(&desalojo_info.program_counter, packet->payload + offset, sizeof(int));

            log_debug(logger, "Worker completó desalojo - Query ID: %d, PC: %d",
                     desalojo_info.query_id, desalojo_info.program_counter);

            // Buscar información del worker para el log
            t_query_worker_asignacion* asignacion = buscar_asignacion_por_worker(cliente_socket);
            if (asignacion != NULL) {
                t_worker_conectado* worker = buscar_worker_por_socket(cliente_socket);
                if (worker != NULL) {
                    // LOG OBLIGATORIO: Desalojo completado por Worker
                    log_info(logger, "## Worker %s completó desalojo de Query %d con PC %d",
                             worker->worker_id, desalojo_info.query_id, desalojo_info.program_counter);
                }
            }

            // Completar el proceso de desalojo
            completar_desalojo_query(desalojo_info.query_id, desalojo_info.program_counter, cliente_socket);

            break;
        }
        case WORKER_PC_RESPONSE:
        {
            log_debug(logger, "Respuesta PC recibida de worker en socket: %d", cliente_socket);

            // Deserializar PC response
            t_worker_pc_response pc_response;
            deserialize_worker_pc_response((char*)packet->payload, packet->payload_size, &pc_response);

            if (!pc_response.success) {
                log_warning(logger, "Worker reportó que Query %d ya terminó - no se puede desalojar", pc_response.query_id);

                // Buscar la query y cambiarla a EXIT si aún no está
                pthread_mutex_lock(&mutex_lista_querys);
                for (int i = 0; i < list_size(lista_querys_conectadas); i++) {
                    t_query_conectada* query = list_get(lista_querys_conectadas, i);
                    if (query->query_id == pc_response.query_id && query->estado != QUERY_EXIT) {
                        log_debug(logger, "Cambiando Query %d a EXIT por terminación en worker", query->query_id);
                        cambiar_estado_query(query, QUERY_EXIT);
                        break;
                    }
                }
                pthread_mutex_unlock(&mutex_lista_querys);
            } else {
                log_debug(logger, "PC recibido para Query %d: %d", pc_response.query_id, pc_response.program_counter);

                // Completar el proceso de desalojo asíncronamente
                completar_desalojo_query(pc_response.query_id, pc_response.program_counter, cliente_socket);
            }
            break;
        }
        case WORKER_CANCELLED:
        {
            log_debug(logger, "Worker notificó cancelación de query");

            // Deserializar el query_id cancelado
            int query_id;
            memcpy(&query_id, packet->payload, sizeof(int));

            log_info(logger, "## Worker canceló la Query %d por desconexión de Query Control", query_id);

            // Buscar la query y cambiar su estado a EXIT
            pthread_mutex_lock(&mutex_lista_querys);
            for (int i = 0; i < list_size(lista_querys_conectadas); i++) {
                t_query_conectada* query = list_get(lista_querys_conectadas, i);
                if (query->query_id == query_id) {
                    log_debug(logger, "Cambiando Query %d a EXIT por cancelación del worker", query_id);
                    cambiar_estado_query(query, QUERY_EXIT);
                    break;
                }
            }
            pthread_mutex_unlock(&mutex_lista_querys);

            // Liberar worker y remover asignación
            pthread_mutex_lock(&mutex_asignaciones);
            for (int i = 0; i < list_size(lista_asignaciones); i++) {
                t_query_worker_asignacion* asignacion = list_get(lista_asignaciones, i);
                if (asignacion->query_id == query_id) {
                    // Marcar worker como disponible
                    marcar_worker_disponible(asignacion->worker_socket_fd);
                    log_debug(logger, "Worker %d liberado tras cancelación de Query %d",
                             asignacion->worker_numero, query_id);

                    // Remover asignación
                    list_remove(lista_asignaciones, i);
                    free(asignacion->archivo_query);
                    free(asignacion);
                    break;
                }
            }
            pthread_mutex_unlock(&mutex_asignaciones);

            log_info(logger, "Query %d cancelada y limpiada correctamente", query_id);
            break;
        }
        // Casos de error
        default:
            log_error(logger, "Algo anduvo mal en el server de %s - Código desconocido: %d", server_name, packet->op_code);
            manejar_desconexion_cliente(cliente_socket);
            free(packet->payload);
            free(packet);
            return;
        }

        // Liberar el paquete recibido
        free(packet->payload);
        free(packet);
    }

    log_debug(logger, "El cliente se desconecto de %s server", server_name);
    manejar_desconexion_cliente(cliente_socket);
}

/**
 * @brief Acepta conexiones de forma no-bloqueante usando select()
 * @param server_name El nombre del servidor
 * @return 1 siempre (para mantener el servidor activo)
 *
 * MEJORA: Usa select() para aceptar múltiples conexiones concurrentes sin bloqueo.
 * Esto resuelve el problema de handshakes que fallan bajo carga alta.
 * CORRECCION: Siempre retorna 1 para mantener el bucle while activo.
 */
int server_escuchar_mejorado(char *server_name)
{
    fd_set read_fds;
    struct timeval timeout;
    int max_sd, activity, new_socket;
    struct sockaddr_in address;
    int addrlen = sizeof(address);

    // Configurar timeout para select (100ms para ser responsive)
    timeout.tv_sec = 0;
    timeout.tv_usec = 100000; // 100ms

    // Limpiar el set de file descriptors
    FD_ZERO(&read_fds);

    // Agregar el socket del servidor al set
    FD_SET(masterSocket, &read_fds);
    max_sd = masterSocket;

    // Usar select para detectar conexiones entrantes sin bloquear indefinidamente
    activity = select(max_sd + 1, &read_fds, NULL, NULL, &timeout);

    if (activity < 0) {
        log_error(logger, "Error en select(): %s", strerror(errno));
        return 1; // Mantener servidor activo incluso con errores
    }

    if (activity == 0) {
        // Timeout - no hay conexiones entrantes, pero mantener servidor activo
        return 1;
    }

    // Verificar si hay una nueva conexión en el socket del servidor
    if (FD_ISSET(masterSocket, &read_fds)) {
        // Aceptar la conexión
        new_socket = accept(masterSocket, (struct sockaddr *)&address, (socklen_t*)&addrlen);

        if (new_socket < 0) {
            log_warning(logger, "Error al aceptar conexión: %s", strerror(errno));
            return 1; // Mantener servidor activo incluso con errores de accept
        }

        log_info(logger, "Nueva conexión aceptada en socket %d desde %s:%d",
                 new_socket, inet_ntoa(address.sin_addr), ntohs(address.sin_port));

        // Crear hilo para procesar la conexión inmediatamente
        pthread_t hilo;
        t_procesar_conexion_args *args = malloc(sizeof(t_procesar_conexion_args));
        args->fd = new_socket;
        args->server_name = server_name;

        if (pthread_create(&hilo, NULL, (void *)procesar_conexion, (void *)args) != 0) {
            log_error(logger, "Error al crear hilo para nueva conexión");
            close(new_socket);
            free(args);
            return 1; // Mantener servidor activo incluso con errores de hilo
        }

        pthread_detach(hilo);
        log_debug(logger, "Hilo creado para procesar conexión en socket %d", new_socket);

        return 1;
    }

    return 1; // Siempre mantener el servidor activo
}

/**
 * @brief Escucha las conexiones entrantes de los clientes (versión original).
 *
 * Esta función se encarga de escuchar las conexiones entrantes de los clientes.
 * Cuando se establece una nueva conexión, crea un nuevo hilo para procesarla.
 *
 * @param server_name El nombre del servidor.
 * @return 1 si se estableció una nueva conexión, 0 en caso contrario.
 */
int server_escuchar(char *server_name)
{
    // Usar la versión mejorada que maneja múltiples conexiones concurrentes
    return server_escuchar_mejorado(server_name);
}

/**
 * @brief Finaliza todas las conexiones y libera los recursos utilizados.
 *
 * Esta función se encarga de desconectar el socket de servidor de la Memoria
 * y liberar los recursos utilizados por el logger.
 */
void fin_conexion()
{
    finalizar_planificador();  // Finalizar planificador antes de liberar recursos
    liberar_lista_querys();
    liberar_lista_workers();
    liberar_asignaciones();
    disconnectServer(masterSocket);
    log_debug(logger, "Terminado el Servidor Master");
}
