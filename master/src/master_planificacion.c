/**
 * @file master_planificacion.c
 * @brief Sistema de planificación de queries del módulo Master
 * @date 2025
 *
 * Este archivo implementa el sistema completo de planificación de queries del Master,
 * incluyendo algoritmos FIFO y por prioridades, desalojo preemptivo y aging.
 *
 * Funcionalidades principales:
 * - Planificación de queries con algoritmos FIFO y PRIORIDADES
 * - Sistema de desalojo preemptivo para algoritmo de prioridades
 * - Aging automático para prevenir inanición
 * - Gestión thread-safe de workers y queries
 * - Sincronización mediante semáforos y mutexes
 */

#include "master_planificacion.h"

// ==================== VARIABLES GLOBALES DE PLANIFICACIÓN ====================

// Estado centralizado del planificador
t_estado_planificador estado_planificador = {
    .mutex_estado = PTHREAD_MUTEX_INITIALIZER,
    .cond_trabajo_disponible = PTHREAD_COND_INITIALIZER,
    .hay_queries_ready = false,
    .hay_workers_disponibles = false,
    .planificador_activo = false
};

// Hilos planificador
pthread_t hilo_planificador;
pthread_t hilo_aging_thread;
bool aging_activo = false;

// Puntero a función del algoritmo de planificación
t_query_conectada* (*algoritmo_planificacion_func)(void) = NULL;

// ==================== DECLARACIONES DE FUNCIONES INTERNAS ====================

static void procesar_asignacion_query_worker(void);

// ==================== FUNCIONES AUXILIARES ====================

/**
 * @brief Busca una query por su ID en una lista específica
 * @param query_id ID de la query a buscar
 * @param estado Estado específico de la query (opcional, usar -1 para cualquier estado)
 * @return Puntero a la query encontrada o NULL si no existe
 *
 * Función auxiliar para buscar queries. Requiere que el mutex esté tomado.
 */
static t_query_conectada* buscar_query_por_id_y_estado(int query_id, t_query_estado estado) {
    for (int i = 0; i < list_size(lista_querys_conectadas); i++) {
        t_query_conectada* query = list_get(lista_querys_conectadas, i);
        if (query->query_id == query_id) {
            if (estado == -1 || query->estado == estado) {
                return query;
            }
        }
    }
    return NULL;
}

// ==================== FUNCIONES DE ESTADO DEL PLANIFICADOR ====================

/**
 * @brief Evalúa si hay queries en estado READY esperando ejecución
 * @return true si hay al menos una query READY, false en caso contrario
 *
 * IMPORTANTE: Requiere que el mutex de queries esté tomado por el caller
 */
bool evaluar_hay_queries_ready() {
    for (int i = 0; i < list_size(lista_querys_conectadas); i++) {
        t_query_conectada* query = list_get(lista_querys_conectadas, i);
        if (query->estado == QUERY_READY) {
            return true;
        }
    }
    return false;
}

/**
 * @brief Evalúa si hay workers disponibles para ejecutar queries
 * @return true si hay al menos un worker disponible, false en caso contrario
 *
 * IMPORTANTE: Requiere que el mutex de workers esté tomado por el caller
 */
bool evaluar_hay_workers_disponibles() {
    for (int i = 0; i < list_size(lista_workers_conectados); i++) {
        t_worker_conectado* worker = list_get(lista_workers_conectados, i);
        if (worker->disponible) {
            return true;
        }
    }
    return false;
}

/**
 * @brief Notifica al planificador que hay queries ready
 *
 * Evalúa el estado actual y notifica al planificador si hay trabajo disponible.
 * Esta función debe llamarse cada vez que una query pasa a estado READY.
 */
void notificar_query_ready() {
    pthread_mutex_lock(&estado_planificador.mutex_estado);

    // Evaluar si realmente hay queries ready
    pthread_mutex_lock(&mutex_lista_querys);
    estado_planificador.hay_queries_ready = evaluar_hay_queries_ready();
    pthread_mutex_unlock(&mutex_lista_querys);

    // Si hay trabajo disponible (queries ready Y workers disponibles), despertar planificador
    if (estado_planificador.hay_queries_ready && estado_planificador.hay_workers_disponibles) {
        log_debug(logger, "[ESTADO] Notificando trabajo disponible: queries ready + workers disponibles");
        pthread_cond_signal(&estado_planificador.cond_trabajo_disponible);
    } else {
        log_debug(logger, "[ESTADO] Query ready notificada, pero falta workers disponibles");
    }

    pthread_mutex_unlock(&estado_planificador.mutex_estado);
}

/**
 * @brief Notifica al planificador que hay workers disponibles
 *
 * Evalúa el estado actual y notifica al planificador si hay trabajo disponible.
 * Esta función debe llamarse cada vez que un worker queda disponible.
 */
void notificar_worker_disponible() {
    pthread_mutex_lock(&estado_planificador.mutex_estado);

    // Evaluar si realmente hay workers disponibles
    pthread_mutex_lock(&mutex_lista_workers);
    estado_planificador.hay_workers_disponibles = evaluar_hay_workers_disponibles();
    pthread_mutex_unlock(&mutex_lista_workers);

    // Si hay trabajo disponible (queries ready Y workers disponibles), despertar planificador
    if (estado_planificador.hay_queries_ready && estado_planificador.hay_workers_disponibles) {
        log_debug(logger, "[ESTADO] Notificando trabajo disponible: workers disponibles + queries ready");
        pthread_cond_signal(&estado_planificador.cond_trabajo_disponible);
    } else {
        log_debug(logger, "[ESTADO] Worker disponible notificado, pero falta queries ready");
    }

    pthread_mutex_unlock(&estado_planificador.mutex_estado);
}

// ==================== FUNCIONES DE PLANIFICACIÓN ====================

/**
 * @brief Inicializa el sistema de planificación del master
 *
 * Configura el estado del planificador, establece el algoritmo según la configuración,
 * crea el hilo planificador y el hilo de aging (si se usa algoritmo de prioridades).
 */
void inicializar_planificador() {
    // Inicializar estado del planificador
    pthread_mutex_init(&estado_planificador.mutex_estado, NULL);
    pthread_cond_init(&estado_planificador.cond_trabajo_disponible, NULL);
    estado_planificador.hay_queries_ready = false;
    estado_planificador.hay_workers_disponibles = false;
    estado_planificador.planificador_activo = true;

    aging_activo = true;

    // Establecer el algoritmo de planificación según configuración
    if (string_equals_ignore_case(master_config->algoritmo_planificacion, "FIFO")) {
        algoritmo_planificacion_func = obtener_query_fifo;
        log_debug(logger, "Algoritmo de planificación configurado: FIFO");
    }
    else if (string_equals_ignore_case(master_config->algoritmo_planificacion, "PRIORIDADES")) {
        algoritmo_planificacion_func = obtener_query_prioridades;
        log_debug(logger, "Algoritmo de planificación configurado: PRIORIDADES");
    }
    else {
        log_warning(logger, "Algoritmo de planificación '%s' no reconocido, usando FIFO por defecto",
                   master_config->algoritmo_planificacion);
        algoritmo_planificacion_func = obtener_query_fifo;
    }

    // Crear hilo planificador
    pthread_create(&hilo_planificador, NULL, hilo_planificacion, NULL);

    // Crear hilo de aging si usamos algoritmo de prioridades
    if (string_equals_ignore_case(master_config->algoritmo_planificacion, "PRIORIDADES")) {
        pthread_create(&hilo_aging_thread, NULL, hilo_aging, NULL);
        log_debug(logger, "Hilo de aging inicializado para algoritmo de prioridades");
    }

    log_debug(logger, "Planificador inicializado y hilo de planificación creado");
}

/**
 * @brief Finaliza el sistema de planificación del master
 *
 * Detiene los hilos de planificación y aging, libera recursos y destruye variables de condición.
 */
void finalizar_planificador() {
    // Cambiar estado para terminar hilos
    pthread_mutex_lock(&estado_planificador.mutex_estado);
    estado_planificador.planificador_activo = false;
    aging_activo = false;

    // Despertar al hilo planificador para que termine
    pthread_cond_signal(&estado_planificador.cond_trabajo_disponible);
    pthread_mutex_unlock(&estado_planificador.mutex_estado);

    // Esperar que termine el hilo planificador
    pthread_join(hilo_planificador, NULL);

    // Esperar que termine el hilo de aging si existe
    if (string_equals_ignore_case(master_config->algoritmo_planificacion, "PRIORIDADES")) {
        pthread_join(hilo_aging_thread, NULL);
    }

    // Destruir variables de sincronización
    pthread_mutex_destroy(&estado_planificador.mutex_estado);
    pthread_cond_destroy(&estado_planificador.cond_trabajo_disponible);

    log_debug(logger, "Planificador finalizado");
}

/**
 * @brief Hilo principal de planificación de queries (NUEVA IMPLEMENTACIÓN LIMPIA)
 * @param arg Parámetro no utilizado (NULL)
 * @return NULL cuando el hilo termina
 *
 */
void* hilo_planificacion(void* arg) {
    log_debug(logger, "Hilo de planificación iniciado (versión refactorizada)");

    while (true) {
        pthread_mutex_lock(&estado_planificador.mutex_estado);

        // Esperar hasta que haya trabajo disponible O el planificador deje de estar activo
        while (estado_planificador.planificador_activo &&
               !(estado_planificador.hay_queries_ready && estado_planificador.hay_workers_disponibles)) {

            log_debug(logger, "[PLANIFICADOR] Esperando trabajo disponible... (queries ready: %s, workers disponibles: %s)",
                     estado_planificador.hay_queries_ready ? "SÍ" : "NO",
                     estado_planificador.hay_workers_disponibles ? "SÍ" : "NO");

        // pthread_cond_wait(): libera el mutex, se duerme, y cuando lo despiertan retoma el mutex
        pthread_cond_wait(&estado_planificador.cond_trabajo_disponible, &estado_planificador.mutex_estado);

        // IMPORTANTE: Reevaluar estado después de despertar para evitar race conditions
        // Los valores cached pueden estar desactualizados
        pthread_mutex_lock(&mutex_lista_querys);
        estado_planificador.hay_queries_ready = evaluar_hay_queries_ready();
        pthread_mutex_unlock(&mutex_lista_querys);

        pthread_mutex_lock(&mutex_lista_workers);
        estado_planificador.hay_workers_disponibles = evaluar_hay_workers_disponibles();
        pthread_mutex_unlock(&mutex_lista_workers);

        log_debug(logger, "[PLANIFICADOR] Estado reevaluado después de despertar - Queries ready: %s, Workers disponibles: %s",
                 estado_planificador.hay_queries_ready ? "SÍ" : "NO",
                 estado_planificador.hay_workers_disponibles ? "SÍ" : "NO");
    }

    // Si el planificador no está activo, terminar
    if (!estado_planificador.planificador_activo) {
        pthread_mutex_unlock(&estado_planificador.mutex_estado);
        break;
    }

    // Hay trabajo disponible para procesar
    log_debug(logger, "[PLANIFICADOR] ¡Trabajo disponible detectado! Procesando asignación...");

    // Liberar el mutex del estado mientras procesamos (para no bloquear notificaciones)
    pthread_mutex_unlock(&estado_planificador.mutex_estado);

    // Procesar asignación de query a worker
    procesar_asignacion_query_worker();
    }

    log_debug(logger, "Hilo de planificación terminado");
    return NULL;
}

/**
 * @brief Procesa una asignación de query a worker
 */
static void procesar_asignacion_query_worker() {
    // Obtener la siguiente query según el algoritmo configurado
    t_query_conectada* query = obtener_siguiente_query_ready();
    if (query == NULL) {
        log_debug(logger, "[PLANIFICADOR] No hay queries READY disponibles");
        // Actualizar estado: ya no hay queries ready
        pthread_mutex_lock(&estado_planificador.mutex_estado);
        estado_planificador.hay_queries_ready = false;
        pthread_mutex_unlock(&estado_planificador.mutex_estado);
        return;
    }

    // Obtener un worker disponible
    t_worker_conectado* worker = obtener_worker_disponible();
    if (worker == NULL) {
        log_warning(logger, "[PLANIFICADOR] No hay workers disponibles (race condition)");
        // Actualizar estado: ya no hay workers disponibles
        pthread_mutex_lock(&estado_planificador.mutex_estado);
        estado_planificador.hay_workers_disponibles = false;
        pthread_mutex_unlock(&estado_planificador.mutex_estado);
        return;
    }

    log_debug(logger, "[PLANIFICADOR] Query seleccionada: %d (prioridad %d) -> Worker %d",
             query->query_id, query->prioridad, worker->worker_numero);

    // Realizar la asignación
    asignar_query_a_worker(query, worker);
    enviar_query_a_worker(worker, query);

    log_debug(logger, "Query %d asignada y enviada a Worker %d por planificador",
             query->query_id, worker->worker_numero);

    // Actualizar estado después de la asignación
    pthread_mutex_lock(&estado_planificador.mutex_estado);

    pthread_mutex_lock(&mutex_lista_querys);
    estado_planificador.hay_queries_ready = evaluar_hay_queries_ready();
    pthread_mutex_unlock(&mutex_lista_querys);

    pthread_mutex_lock(&mutex_lista_workers);
    estado_planificador.hay_workers_disponibles = evaluar_hay_workers_disponibles();
    pthread_mutex_unlock(&mutex_lista_workers);

    pthread_mutex_unlock(&estado_planificador.mutex_estado);
}

/**
 * @brief Cambia el estado de una query de forma thread-safe (ACTUALIZADO)
 * @param query Puntero a la query cuyo estado se va a cambiar
 * @param nuevo_estado Nuevo estado para la query (READY, EXEC, EXIT)
 *
 * Actualiza el estado de la query con protección de mutex, registra el tiempo
 * de llegada a READY para aging, y notifica al planificador cuando es necesario.
 */
void cambiar_estado_query(t_query_conectada* query, t_query_estado nuevo_estado) {
    if (query == NULL) {
        log_error(logger, "Intento de cambiar estado a query NULL");
        return;
    }

    pthread_mutex_lock(&mutex_lista_querys);

    t_query_estado estado_anterior = query->estado;
    query->estado = nuevo_estado;

    // Si la query pasa a READY, marcar tiempo para aging
    if (nuevo_estado == QUERY_READY) {
        query->tiempo_llegada_ready = time(NULL);
    }

    log_debug(logger, "Query %d cambió de estado: %s -> %s",
              query->query_id, estados_query_to_string(estado_anterior), estados_query_to_string(nuevo_estado));

    pthread_mutex_unlock(&mutex_lista_querys);

    // Notificar al planificador cuando una query pasa a READY
    if (nuevo_estado == QUERY_READY) {
        notificar_query_ready();
    }
}

/**
 * @brief Obtiene la siguiente query en estado READY según el algoritmo configurado
 * @return Puntero a la query seleccionada o NULL si no hay queries en READY
 *
 * Utiliza el algoritmo de planificación configurado (FIFO o PRIORIDADES)
 * para seleccionar la próxima query a ejecutar.
 */
t_query_conectada* obtener_siguiente_query_ready() {
    pthread_mutex_lock(&mutex_lista_querys);

    t_query_conectada* query_seleccionada = algoritmo_planificacion_func();

    pthread_mutex_unlock(&mutex_lista_querys);
    return query_seleccionada;
}

/**
 * @brief Implementa el algoritmo de planificación FIFO
 * @return Puntero a la primera query en estado READY o NULL si no hay ninguna
 *
 * Selecciona la primera query en estado READY según el orden de llegada.
 * Requiere que el mutex de queries esté tomado antes de llamar a esta función.
 */
t_query_conectada* obtener_query_fifo() {
    for (int i = 0; i < list_size(lista_querys_conectadas); i++) {
        t_query_conectada* query = list_get(lista_querys_conectadas, i);
        if (query->estado == QUERY_READY) {
            log_debug(logger, "FIFO: Seleccionada Query %d (llegó primero en estado READY)", query->query_id);
            return query;
        }
    }

    return NULL;
}

/**
 * @brief Implementa el algoritmo de planificación por prioridades
 * @return Puntero a la query con mayor prioridad en estado READY o NULL si no hay ninguna
 *
 * Selecciona la query con menor número de prioridad (0 = más alta).
 * En caso de empate, usa FIFO como criterio de desempate.
 * Requiere que el mutex de queries esté tomado antes de llamar a esta función.
 */
t_query_conectada* obtener_query_prioridades() {
    t_query_conectada* query_seleccionada = NULL;
    int mejor_prioridad = INT_MAX;

    for (int i = 0; i < list_size(lista_querys_conectadas); i++) {
        t_query_conectada* query = list_get(lista_querys_conectadas, i);
        if (query->estado == QUERY_READY && query->prioridad < mejor_prioridad) {
            mejor_prioridad = query->prioridad;
            query_seleccionada = query;
        }
    }

    if (query_seleccionada != NULL) {
        log_debug(logger, "PRIORIDADES: Seleccionada Query %d con prioridad %d",
                 query_seleccionada->query_id, query_seleccionada->prioridad);
    }

    return query_seleccionada;
}

/**
 * @brief Obtiene un worker disponible de la lista de workers conectados
 * @return Puntero al primer worker disponible o NULL si no hay ninguno
 *
 * Busca de forma thread-safe un worker que esté marcado como disponible.
 */
t_worker_conectado* obtener_worker_disponible() {
    pthread_mutex_lock(&mutex_lista_workers);

    bool _es_worker_disponible(void* elemento) {
        t_worker_conectado* worker = (t_worker_conectado*)elemento;
        return worker->disponible;
    }

    t_worker_conectado* worker = list_find(lista_workers_conectados, _es_worker_disponible);

    pthread_mutex_unlock(&mutex_lista_workers);
    return worker;
}

/**
 * @brief Marca un worker como disponible y notifica al planificador
 * @param worker_socket_fd Socket file descriptor del worker a marcar como disponible
 *
 * Busca el worker por su socket, lo marca como disponible y envía una señal
 * al semáforo para notificar al planificador que hay un worker libre.
 */
void marcar_worker_disponible(int worker_socket_fd) {
    pthread_mutex_lock(&mutex_lista_workers);

    bool _es_worker_buscado(void* elemento) {
        t_worker_conectado* worker = (t_worker_conectado*)elemento;
        return worker->socket_fd == worker_socket_fd;
    }

    t_worker_conectado* worker = list_find(lista_workers_conectados, _es_worker_buscado);

    if (worker != NULL && !worker->disponible) {
        worker->disponible = true;
        log_debug(logger, "Worker %d marcado como DISPONIBLE", worker->worker_numero);
    }

    pthread_mutex_unlock(&mutex_lista_workers);

    // Notificar al planificador cuando un worker pasa a disponible
    if (worker != NULL && worker->disponible) {
        notificar_worker_disponible();
    }
}

/**
 * @brief Marca un worker como ocupado
 * @param worker_socket_fd Socket file descriptor del worker a marcar como ocupado
 *
 * Busca el worker por su socket y lo marca como no disponible.
 */
void marcar_worker_ocupado(int worker_socket_fd) {
    pthread_mutex_lock(&mutex_lista_workers);

    bool _es_worker_buscado(void* elemento) {
        t_worker_conectado* worker = (t_worker_conectado*)elemento;
        return worker->socket_fd == worker_socket_fd;
    }

    t_worker_conectado* worker = list_find(lista_workers_conectados, _es_worker_buscado);
    if (worker != NULL) {
        worker->disponible = false;
        log_debug(logger, "Worker %d marcado como OCUPADO", worker->worker_numero);
    }

    pthread_mutex_unlock(&mutex_lista_workers);
}

// ==================== FUNCIONES DE PRIORIDADES Y DESALOJO ====================

/**
 * @brief Determina si una nueva query requiere desalojar una query en ejecución
 * @param query_nueva Puntero a la nueva query que llega al sistema
 * @return true si se requiere desalojo, false en caso contrario
 *
 * Verifica en orden:
 * 1. Si hay workers disponibles (no requiere desalojo)
 * 2. Si hay queries de mayor prioridad esperando en READY (no requiere desalojo)
 * 3. Si hay queries de menor prioridad ejecutándose (sí requiere desalojo)
 */
bool requiere_desalojo(t_query_conectada* query_nueva) {
    // Verificar si hay workers disponibles primero
    pthread_mutex_lock(&mutex_lista_workers);

    bool hay_worker_disponible = false;
    for (int i = 0; i < list_size(lista_workers_conectados); i++) {
        t_worker_conectado* worker = list_get(lista_workers_conectados, i);
        if (worker->disponible) {
            hay_worker_disponible = true;
            break;
        }
    }

    pthread_mutex_unlock(&mutex_lista_workers);

    // Si hay workers disponibles, no necesitamos desalojar
    if (hay_worker_disponible) {
        return false;
    }

    // No hay workers disponibles, verificar si podemos desalojar
    pthread_mutex_lock(&mutex_lista_querys);

    // Primero verificar si hay queries de mayor prioridad esperando en READY
    for (int i = 0; i < list_size(lista_querys_conectadas); i++) {
        t_query_conectada* query_ready = list_get(lista_querys_conectadas, i);
        if (query_ready->estado == QUERY_READY &&
            query_ready->prioridad < query_nueva->prioridad) {
            pthread_mutex_unlock(&mutex_lista_querys);
            return false; // Hay queries más importantes esperando
        }
    }

    // Si no hay queries de mayor prioridad esperando, verificar queries ejecutándose
    for (int i = 0; i < list_size(lista_querys_conectadas); i++) {
        t_query_conectada* query_ejecutando = list_get(lista_querys_conectadas, i);
        if (query_ejecutando->estado == QUERY_EXEC &&
            query_nueva->prioridad < query_ejecutando->prioridad) {
            pthread_mutex_unlock(&mutex_lista_querys);
            return true; // Hay una query de menor prioridad ejecutando
        }
    }

    pthread_mutex_unlock(&mutex_lista_querys);
    return false;
}

/**
 * @brief Encuentra la query con menor prioridad que esté ejecutándose
 * @return Puntero a la query con menor prioridad en EXEC o NULL si no hay ninguna
 *
 * Busca entre todas las queries en estado EXEC y retorna la que tiene
 * el número de prioridad más alto (menor prioridad).
 */
t_query_conectada* obtener_query_menor_prioridad_ejecutando() {
    pthread_mutex_lock(&mutex_lista_querys);

    t_query_conectada* query_menor_prioridad = NULL;
    int peor_prioridad = -1;

    for (int i = 0; i < list_size(lista_querys_conectadas); i++) {
        t_query_conectada* query = list_get(lista_querys_conectadas, i);
        if (query->estado == QUERY_EXEC) {
            if (query->prioridad > peor_prioridad) {
                peor_prioridad = query->prioridad;
                query_menor_prioridad = query;
            }
        }
    }

    pthread_mutex_unlock(&mutex_lista_querys);
    return query_menor_prioridad;
}

/**
 * @brief Desaloja una query en ejecución y la vuelve a estado READY
 * @param query_a_desalojar Puntero a la query que debe ser desalojada
 *
 * Inicia el proceso de desalojo enviando WORKER_DESALOJAR al worker correspondiente.
 * El desalojo se completa asincrónicamente cuando llega WORKER_PC_RESPONSE.
 */
void desalojar_query(t_query_conectada* query_a_desalojar) {
    log_debug(logger, "Desalojando Query %d (prioridad %d) para liberar Worker",
             query_a_desalojar->query_id, query_a_desalojar->prioridad);

    // Buscar qué worker estaba ejecutando esta query
    pthread_mutex_lock(&mutex_asignaciones);
    t_query_worker_asignacion* asignacion_activa = NULL;

    for (int i = 0; i < list_size(lista_asignaciones); i++) {
        t_query_worker_asignacion* asignacion = list_get(lista_asignaciones, i);
        if (asignacion->query_id == query_a_desalojar->query_id) {
            asignacion_activa = asignacion;
            break;
        }
    }

    if (asignacion_activa == NULL) {
        log_error(logger, "No se encontró asignación activa para Query %d", query_a_desalojar->query_id);
        pthread_mutex_unlock(&mutex_asignaciones);
        return;
    }

    // Enviar WORKER_DESALOJAR al worker para solicitar PC
    t_worker_desalojar_request desalojar_request = {
        .query_id = query_a_desalojar->query_id
    };

    char* payload;
    size_t payload_size;
    serialize_worker_desalojar_request(&desalojar_request, &payload, &payload_size);

    t_packet* packet_desalojar = create_packet(WORKER_DESALOJAR,
                                           payload_size,
                                           payload,
                                           NULL);

    log_debug(logger, "Enviando WORKER_DESALOJAR para Query %d al Worker %d",
             query_a_desalojar->query_id, asignacion_activa->worker_numero);

    if (!send_packet(asignacion_activa->worker_socket_fd, packet_desalojar)) {
        log_error(logger, "Error enviando WORKER_DESALOJAR para Query %d", query_a_desalojar->query_id);
        destroy_packet(packet_desalojar);
        free(payload);
        pthread_mutex_unlock(&mutex_asignaciones);
        return;
    }
    destroy_packet(packet_desalojar);
    free(payload);

    // Cambiar estado a DESALOJANDO (esperaremos respuesta asíncronamente)
    cambiar_estado_query(query_a_desalojar, QUERY_DESALOJANDO);

    log_debug(logger, "Query %d marcada para desalojo - esperando PC del Worker %d",
             query_a_desalojar->query_id, asignacion_activa->worker_numero);

    pthread_mutex_unlock(&mutex_asignaciones);
}

/**
 * @brief Completa el desalojo de una query cuando llega WORKER_PC_RESPONSE
 * @param query_id ID de la query desalojada
 * @param program_counter PC recibido del worker
 * @param worker_socket_fd Socket del worker que envió la respuesta
 *
 * Esta función completa el proceso de desalojo iniciado por desalojar_query().
 * Guarda el PC, libera el worker y marca la query como lista para reasignación.
 */
void completar_desalojo_query(int query_id, int program_counter, int worker_socket_fd) {
    log_debug(logger, "Completando desalojo de Query %d con PC %d", query_id, program_counter);

    pthread_mutex_lock(&mutex_lista_querys);

    // Buscar la query en estado DESALOJANDO
    t_query_conectada* query_desalojada = buscar_query_por_id_y_estado(query_id, QUERY_DESALOJANDO);

    if (query_desalojada == NULL) {
        // Verificar si la query existe pero en otro estado
        t_query_conectada* query_cualquier_estado = buscar_query_por_id_y_estado(query_id, -1);
        if (query_cualquier_estado != NULL) {
            log_debug(logger, "Query %d ya no está en estado DESALOJANDO (estado actual: %s) - probablemente terminó antes del desalojo",
                     query_id, estados_query_to_string(query_cualquier_estado->estado));
        } else {
            log_error(logger, "No se encontró Query %d en estado DESALOJANDO", query_id);
        }
        pthread_mutex_unlock(&mutex_lista_querys);
        return;
    }

    // Guardar PC antes de cambiar estado
    query_desalojada->program_counter = program_counter;

    pthread_mutex_unlock(&mutex_lista_querys);

    // Cambiar estado a READY usando la función thread-safe que notifica al planificador
    cambiar_estado_query(query_desalojada, QUERY_READY);

    // Liberar worker y remover asignación
    pthread_mutex_lock(&mutex_asignaciones);

    for (int i = 0; i < list_size(lista_asignaciones); i++) {
        t_query_worker_asignacion* asignacion = list_get(lista_asignaciones, i);
        if (asignacion->query_id == query_id) {
            // Marcar worker como disponible - recibimos confirmación del worker
            marcar_worker_disponible(asignacion->worker_socket_fd);
            log_debug(logger, "Worker %d liberado tras confirmación de desalojo de Query %d",
                     asignacion->worker_numero, query_id);

            // Remover asignación
            list_remove(lista_asignaciones, i);
            free(asignacion->archivo_query);
            free(asignacion);
            break;
        }
    }

    pthread_mutex_unlock(&mutex_asignaciones);

    log_debug(logger, "Query %d desalojada exitosamente. PC guardado: %d", query_id, program_counter);

    // NOTA: cambiar_estado_query() ya notificó al planificador,
    // esta llamada es redundante pero asegura que el planificador sea despertado
    notificar_query_ready();
    log_debug(logger, "[PLANIFICADOR] Notificado trabajo disponible tras completar desalojo de Query %d", query_id);
}

// ==================== FUNCIONES DE AGING ====================

/**
 * @brief Hilo que aplica aging periódicamente a las queries en estado READY
 * @param arg Parámetro no utilizado (NULL)
 * @return NULL cuando el hilo termina
 *
 * Ejecuta un bucle que aplica aging cada tiempo_aging milisegundos
 * hasta que aging_activo sea false.
 */
// TODO: REPLANIFICAR CUANDO SE APLIQUE AGING
void* hilo_aging(void* arg) {
    log_debug(logger, "Hilo de aging iniciado");

    while (aging_activo) {
        // Dormir por el intervalo configurado
        usleep(master_config->tiempo_aging * 1000); // tiempo_aging en ms

        if (!aging_activo) break;

        aplicar_aging();
    }

    log_debug(logger, "Hilo de aging terminado");
    return NULL;
}

/**
 * @brief Aplica aging a todas las queries en estado READY
 *
 * Reduce en 1 la prioridad de cada query que ha estado en READY por al menos 1 segundo.
 * El aging solo se aplica a queries con prioridad > 0.
 */
void aplicar_aging() {
    pthread_mutex_lock(&mutex_lista_querys);

    time_t tiempo_actual = time(NULL);
    int queries_envejecidas = 0;

    for (int i = 0; i < list_size(lista_querys_conectadas); i++) {
        t_query_conectada* query = list_get(lista_querys_conectadas, i);

        if (query->estado == QUERY_READY && query->prioridad > 0) {
            // Calcular tiempo en READY (en segundos)
            time_t tiempo_en_ready = tiempo_actual - query->tiempo_llegada_ready;

            // Aplicar aging si ha pasado suficiente tiempo
            // Cada segundo reduce la prioridad en 1
            if (tiempo_en_ready >= 1) {
                int prioridad_anterior = query->prioridad;
                int nueva_prioridad = query->prioridad - 1;
                if (nueva_prioridad >= 0) {
                    query->prioridad = nueva_prioridad;
                    queries_envejecidas++;

                    // LOG OBLIGATORIO: Cambio de prioridad de Query
                    log_info(logger, "##%d Cambio de prioridad: %d - %d",
                             query->query_id, prioridad_anterior, nueva_prioridad);
                }
            }
        }
    }

    if (queries_envejecidas > 0) {
        log_debug(logger, "Aging aplicado a %d queries", queries_envejecidas);
    }

    pthread_mutex_unlock(&mutex_lista_querys);
}

// ==================== FUNCIONES AUXILIARES DE CONVERSIÓN ====================

/**
 * @brief Convierte un estado de query a string legible
 * @param estado Estado de query a convertir
 * @return String representando el estado
 *
 * Utilizado para logging y debugging del sistema de planificación.
 */
char* estados_query_to_string(t_query_estado estado) {
    switch (estado) {
        case QUERY_READY:
            return "READY";
        case QUERY_EXEC:
            return "EXEC";
        case QUERY_EXIT:
            return "EXIT";
        case QUERY_DESALOJANDO:
            return "DESALOJANDO";
        default:
            return "UNKNOWN";
    }
}
