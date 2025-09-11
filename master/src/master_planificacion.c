#include "master_planificacion.h"

// ==================== VARIABLES DE PLANIFICACIÓN ====================

// Semáforos para planificación
sem_t sem_queries_pendientes;
sem_t sem_workers_disponibles;

// Hilos planificador
pthread_t hilo_planificador;
pthread_t hilo_aging_thread;
bool planificador_activo = false;
bool aging_activo = false;

// Puntero a función del algoritmo de planificación
t_query_conectada* (*algoritmo_planificacion_func)(void) = NULL;

// ==================== FUNCIONES DE PLANIFICACIÓN ====================

/**
 * @brief Inicializa el sistema de planificación del master
 *
 * Configura los semáforos, establece el algoritmo de planificación según la configuración,
 * crea el hilo planificador y el hilo de aging (si se usa algoritmo de prioridades).
 */
void inicializar_planificador() {
    // Inicializar semáforos
    sem_init(&sem_queries_pendientes, 0, 0);
    sem_init(&sem_workers_disponibles, 0, 0);

    planificador_activo = true;
    aging_activo = true;

    // Establecer el algoritmo de planificación según configuración
    if (string_equals_ignore_case(master_config->algoritmo_planificacion, "FIFO")) {
        algoritmo_planificacion_func = obtener_query_fifo;
        log_info(logger, "Algoritmo de planificación configurado: FIFO");
    }
    else if (string_equals_ignore_case(master_config->algoritmo_planificacion, "PRIORIDADES")) {
        algoritmo_planificacion_func = obtener_query_prioridades;
        log_info(logger, "Algoritmo de planificación configurado: PRIORIDADES");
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
        log_info(logger, "Hilo de aging inicializado para algoritmo de prioridades");
    }

    log_info(logger, "Planificador inicializado y hilo de planificación creado");
}

/**
 * @brief Finaliza el sistema de planificación del master
 *
 * Detiene los hilos de planificación y aging, libera recursos y destruye semáforos.
 */
void finalizar_planificador() {
    planificador_activo = false;
    aging_activo = false;

    // Despertar al hilo planificador para que termine
    sem_post(&sem_queries_pendientes);
    sem_post(&sem_workers_disponibles);

    // Esperar que termine el hilo planificador
    pthread_join(hilo_planificador, NULL);

    // Esperar que termine el hilo de aging si existe
    if (string_equals_ignore_case(master_config->algoritmo_planificacion, "PRIORIDADES")) {
        pthread_join(hilo_aging_thread, NULL);
    }

    // Destruir semáforos
    sem_destroy(&sem_queries_pendientes);
    sem_destroy(&sem_workers_disponibles);

    log_info(logger, "Planificador finalizado");
}

/**
 * @brief Hilo principal de planificación de queries
 * @param arg Parámetro no utilizado (NULL)
 * @return NULL cuando el hilo termina
 *
 * Bucle principal que espera queries pendientes y workers disponibles,
 * luego asigna y envía queries a workers según el algoritmo configurado.
 */
void* hilo_planificacion(void* arg) {
    log_info(logger, "Hilo de planificación iniciado");

    while (planificador_activo) {
        // Esperar que haya queries pendientes
        log_debug(logger, "[PLANIFICADOR] Esperando queries pendientes...");
        sem_wait(&sem_queries_pendientes);

        if (!planificador_activo) break;
        log_debug(logger, "[PLANIFICADOR] Query pendiente recibida - buscando query READY");

        // Obtener la siguiente query en estado READY
        t_query_conectada* query = obtener_siguiente_query_ready();
        if (query == NULL) {
            // No hay queries en READY, continuar
            log_debug(logger, "[PLANIFICADOR] No hay queries en estado READY disponibles");
            continue;
        }

        log_debug(logger, "[PLANIFICADOR] Query seleccionada: %d (prioridad %d)", query->query_id, query->prioridad);

        // Esperar que haya workers disponibles
        log_debug(logger, "[PLANIFICADOR] Esperando workers disponibles...");
        log_trace(logger, "[TRACE] Planificador bloqueándose en sem_wait(sem_workers_disponibles)");
        sem_wait(&sem_workers_disponibles);
        log_trace(logger, "[TRACE] Planificador desbloqueado de sem_wait(sem_workers_disponibles)");
        if (!planificador_activo) break;

        log_debug(logger, "[PLANIFICADOR] Worker disponible recibido - buscando worker");

        // Obtener un worker disponible
        t_worker_conectado* worker = obtener_worker_disponible();
        if (worker == NULL) {
            // No hay workers disponibles, liberar el semáforo de query
            log_warning(logger, "[PLANIFICADOR] No se encontró worker disponible después de sem_wait");
            sem_post(&sem_queries_pendientes);
            continue;
        }

        log_debug(logger, "[PLANIFICADOR] Worker seleccionado: %d para Query %d", worker->worker_numero, query->query_id);

        // Asignar query al worker
        asignar_query_a_worker(query, worker);

        // Enviar la query al worker
        enviar_query_a_worker(worker, query);

        log_info(logger, "Query %d asignada y enviada a Worker %d por planificador",
                 query->query_id, worker->worker_numero);
    }

    log_info(logger, "Hilo de planificación terminado");
    return NULL;
}

/**
 * @brief Cambia el estado de una query de forma thread-safe
 * @param query Puntero a la query cuyo estado se va a cambiar
 * @param nuevo_estado Nuevo estado para la query (READY, EXEC, EXIT)
 *
 * Actualiza el estado de la query con protección de mutex y registra el tiempo
 * de llegada a READY para el algoritmo de aging.
 */
void cambiar_estado_query(t_query_conectada* query, t_query_estado nuevo_estado) {
    log_trace(logger, "[TRACE] Iniciando cambiar_estado_query - Query: %p, Nuevo estado: %d", query, nuevo_estado);

    if (query == NULL) {
        log_error(logger, "Intento de cambiar estado a query NULL");
        return;
    }

    log_trace(logger, "[TRACE] Query válida - ID: %d, Estado actual: %d", query->query_id, query->estado);

    pthread_mutex_lock(&mutex_lista_querys);
    log_trace(logger, "[TRACE] Mutex obtenido para cambio de estado");

    t_query_estado estado_anterior = query->estado;
    query->estado = nuevo_estado;

    // Si la query pasa a READY, marcar tiempo para aging
    if (nuevo_estado == QUERY_READY) {
        query->tiempo_llegada_ready = time(NULL);
        log_trace(logger, "[TRACE] Tiempo READY actualizado para Query %d", query->query_id);
    }

    log_debug(logger, "Query %d cambió de estado: %s -> %s",
              query->query_id, estados_query_to_string(estado_anterior), estados_query_to_string(nuevo_estado));

    pthread_mutex_unlock(&mutex_lista_querys);
    log_trace(logger, "[TRACE] Mutex liberado - cambio de estado completado para Query %d", query->query_id);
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
    // FIFO: Seleccionar la primera query en estado READY (orden de llegada)
    // La lista ya mantiene el orden de llegada, por lo que tomamos la primera

    for (int i = 0; i < list_size(lista_querys_conectadas); i++) {
        t_query_conectada* query = list_get(lista_querys_conectadas, i);
        if (query->estado == QUERY_READY) {
            log_debug(logger, "FIFO: Seleccionada Query %d (llegó primero en estado READY)", query->query_id);
            return query;
        }
    }

    return NULL; // No hay queries en estado READY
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
    // Prioridades: Seleccionar la query con menor número de prioridad (0 = más alta)
    // En caso de empate, usar FIFO

    t_query_conectada* query_seleccionada = NULL;
    int mejor_prioridad = INT_MAX;

    for (int i = 0; i < list_size(lista_querys_conectadas); i++) {
        t_query_conectada* query = list_get(lista_querys_conectadas, i);
        if (query->estado == QUERY_READY) {
            if (query->prioridad < mejor_prioridad) {
                mejor_prioridad = query->prioridad;
                query_seleccionada = query;
            }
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
    log_trace(logger, "[TRACE] Iniciando marcar_worker_disponible para socket %d", worker_socket_fd);

    pthread_mutex_lock(&mutex_lista_workers);
    log_trace(logger, "[TRACE] Mutex workers obtenido");

    bool _es_worker_buscado(void* elemento) {
        t_worker_conectado* worker = (t_worker_conectado*)elemento;
        return worker->socket_fd == worker_socket_fd;
    }

    t_worker_conectado* worker = list_find(lista_workers_conectados, _es_worker_buscado);
    log_trace(logger, "[TRACE] Worker encontrado: %p", worker);

    if (worker != NULL && !worker->disponible) {
        worker->disponible = true;
        log_debug(logger, "Worker %d marcado como DISPONIBLE", worker->worker_numero);
        log_trace(logger, "[TRACE] Enviando señal sem_workers_disponibles");

        // Notificar que hay un worker disponible
        sem_post(&sem_workers_disponibles);
        log_debug(logger, "[PLANIFICADOR] sem_workers_disponibles incrementado para Worker %d", worker->worker_numero);
    } else if (worker == NULL) {
        log_trace(logger, "[TRACE] Worker no encontrado para socket %d", worker_socket_fd);
    } else {
        log_trace(logger, "[TRACE] Worker %d ya estaba disponible", worker->worker_numero);
    }

    pthread_mutex_unlock(&mutex_lista_workers);
    log_trace(logger, "[TRACE] marcar_worker_disponible completado");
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
    log_trace(logger,"[DESALOJO] Requiere desalojo para Query %d (prioridad %d)",
              query_nueva->query_id, query_nueva->prioridad);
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
        log_trace(logger, "[DESALOJO] Hay workers disponibles, no se requiere desalojo");
        return false;
    }
    log_trace(logger, "[DESALOJO] No hay workers disponibles, verificando desalojo necesario");
    // No hay workers disponibles, verificar si podemos desalojar
    pthread_mutex_lock(&mutex_lista_querys);

    // Primero verificar si hay queries de mayor prioridad esperando en READY
    for (int i = 0; i < list_size(lista_querys_conectadas); i++) {
        t_query_conectada* query_ready = list_get(lista_querys_conectadas, i);
        if (query_ready->estado == QUERY_READY &&
            query_ready->prioridad < query_nueva->prioridad) {
            pthread_mutex_unlock(&mutex_lista_querys);
            log_trace(logger, "[DESALOJO] Hay queries de mayor prioridad esperando en READY, no se requiere desalojo");
            return false; // Hay queries más importantes esperando
        }
    }

    // Si no hay queries de mayor prioridad esperando, verificar queries ejecutándose
    for (int i = 0; i < list_size(lista_querys_conectadas); i++) {
        t_query_conectada* query_ejecutando = list_get(lista_querys_conectadas, i);
        if (query_ejecutando->estado == QUERY_EXEC &&
            query_nueva->prioridad < query_ejecutando->prioridad) {
            pthread_mutex_unlock(&mutex_lista_querys);
            log_trace(logger,"[DESALOJO] Hay desalojo");
            return true; // Hay una query de menor prioridad ejecutando
        }
    }

    pthread_mutex_unlock(&mutex_lista_querys);
    log_trace(logger,"[DESALOJO] No hay desalojo");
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
 * Cambia el estado de la query de EXEC a READY, libera el worker asignado,
 * actualiza el tiempo de llegada a READY para aging y remueve la asignación.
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

    // 1. Enviar WORKER_DESALOJAR al worker para solicitar PC
    t_worker_desalojar_request desalojar_request = {
        .query_id = query_a_desalojar->query_id
    };

    // Serializar manualmente el request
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

    // 2. Cambiar estado a DESALOJANDO (esperaremos respuesta asíncronamente)
    cambiar_estado_query(query_a_desalojar, QUERY_DESALOJANDO);

    // 3. NO liberar el worker inmediatamente - esperar confirmación del worker
    // El worker se liberará cuando llegue WORKER_PC_RESPONSE o WORKER_DESALOJO
    // marcar_worker_disponible(asignacion_activa->worker_socket_fd);

    log_info(logger, "Query %d marcada para desalojo - esperando PC del Worker %d",
             query_a_desalojar->query_id, asignacion_activa->worker_numero);

    pthread_mutex_unlock(&mutex_asignaciones);

    // NOTA: El desalojo se completará cuando llegue WORKER_PC_RESPONSE
    // en el hilo de comunicación con workers (master_conexion.c)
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
    log_trace(logger, "[TRACE] Iniciando completar_desalojo_query para Query %d", query_id);

    pthread_mutex_lock(&mutex_lista_querys);

    // Buscar la query en estado DESALOJANDO
    t_query_conectada* query_desalojada = NULL;
    for (int i = 0; i < list_size(lista_querys_conectadas); i++) {
        t_query_conectada* query = list_get(lista_querys_conectadas, i);
        if (query->query_id == query_id && query->estado == QUERY_DESALOJANDO) {
            query_desalojada = query;
            break;
        }
    }

    if (query_desalojada == NULL) {
        // Verificar si la query existe pero en otro estado (ej: ya terminó)
        for (int i = 0; i < list_size(lista_querys_conectadas); i++) {
            t_query_conectada* query = list_get(lista_querys_conectadas, i);
            if (query->query_id == query_id) {
                log_info(logger, "Query %d ya no está en estado DESALOJANDO (estado actual: %d) - probablemente terminó antes del desalojo",
                         query_id, query->estado);
                pthread_mutex_unlock(&mutex_lista_querys);
                return;
            }
        }
        log_error(logger, "No se encontró Query %d en estado DESALOJANDO", query_id);
        pthread_mutex_unlock(&mutex_lista_querys);
        return;
    }

    // Guardar PC
    query_desalojada->program_counter = program_counter;

    // Cambiar estado de DESALOJANDO a READY (directamente, ya tenemos el mutex)
    t_query_estado estado_anterior = query_desalojada->estado;
    query_desalojada->estado = QUERY_READY;
    query_desalojada->tiempo_llegada_ready = time(NULL); // Para aging

    log_debug(logger, "Query %d cambió de estado: %s -> %s",
              query_desalojada->query_id, estados_query_to_string(estado_anterior), estados_query_to_string(QUERY_READY));

    pthread_mutex_unlock(&mutex_lista_querys);

    // Liberar worker y remover asignación
    pthread_mutex_lock(&mutex_asignaciones);

    for (int i = 0; i < list_size(lista_asignaciones); i++) {
        t_query_worker_asignacion* asignacion = list_get(lista_asignaciones, i);
        if (asignacion->query_id == query_id) {
            // Ahora sí marcar worker como disponible - recibimos confirmación del worker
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

    log_info(logger, "Query %d desalojada exitosamente. PC guardado: %d", query_id, program_counter);
    log_trace(logger, "[TRACE] Completar desalojo - enviando sem_post queries_pendientes");

    // Despertar planificador para queries pendientes y workers disponibles
    sem_post(&sem_queries_pendientes);
    log_debug(logger, "[PLANIFICADOR] sem_queries_pendientes incrementado tras completar desalojo de Query %d", query_id);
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
void* hilo_aging(void* arg) {
    log_info(logger, "Hilo de aging iniciado");

    while (aging_activo) {
        // Dormir por el intervalo configurado
        usleep(master_config->tiempo_aging * 1000); // tiempo_aging en ms

        if (!aging_activo) break;

        aplicar_aging();
    }

    log_info(logger, "Hilo de aging terminado");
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
        log_info(logger, "Aging aplicado a %d queries", queries_envejecidas);
    }

    pthread_mutex_unlock(&mutex_lista_querys);
}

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
