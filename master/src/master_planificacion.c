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

void* hilo_planificacion(void* arg) {
    log_info(logger, "Hilo de planificación iniciado");

    while (planificador_activo) {
        // Esperar que haya queries pendientes
        sem_wait(&sem_queries_pendientes);

        if (!planificador_activo) break;

        // Esperar que haya workers disponibles
        sem_wait(&sem_workers_disponibles);

        if (!planificador_activo) break;

        // Obtener la siguiente query en estado READY
        t_query_conectada* query = obtener_siguiente_query_ready();
        if (query == NULL) {
            // No hay queries en READY, liberar el semáforo de worker
            sem_post(&sem_workers_disponibles);
            continue;
        }

        // Si usamos prioridades, verificar si necesitamos desalojar
        if (string_equals_ignore_case(master_config->algoritmo_planificacion, "PRIORIDADES")) {
            if (requiere_desalojo(query)) {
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
                                 query->query_id, query->prioridad, worker_id);
                        free(worker_id);
                    }

                    desalojar_query(query_a_desalojar);
                    // Ahora hay un worker disponible para la nueva query
                } else {
                    // No se pudo desalojar, liberar semáforos
                    sem_post(&sem_workers_disponibles);
                    continue;
                }
            }
        }

        // Obtener un worker disponible
        t_worker_conectado* worker = obtener_worker_disponible();
        if (worker == NULL) {
            // No hay workers disponibles, liberar el semáforo de query
            sem_post(&sem_queries_pendientes);
            continue;
        }

        // Asignar query al worker
        cambiar_estado_query(query, QUERY_EXEC);
        marcar_worker_ocupado(worker->socket_fd);
        asignar_query_a_worker(query, worker);

        // TODO: Enviar la query al worker según protocolo
        log_info(logger, "Query %d asignada a Worker %d por planificador",
                 query->query_id, worker->worker_numero);
    }

    log_info(logger, "Hilo de planificación terminado");
    return NULL;
}

void cambiar_estado_query(t_query_conectada* query, t_query_estado nuevo_estado) {
    pthread_mutex_lock(&mutex_lista_querys);

    t_query_estado estado_anterior = query->estado;
    query->estado = nuevo_estado;

    // Si la query pasa a READY, marcar tiempo para aging
    if (nuevo_estado == QUERY_READY) {
        query->tiempo_llegada_ready = time(NULL);
    }

    char* estados[] = {"READY", "EXEC", "EXIT"};
    log_debug(logger, "Query %d cambió de estado: %s -> %s",
              query->query_id, estados[estado_anterior], estados[nuevo_estado]);

    pthread_mutex_unlock(&mutex_lista_querys);
}

t_query_conectada* obtener_siguiente_query_ready() {
    pthread_mutex_lock(&mutex_lista_querys);

    t_query_conectada* query_seleccionada = algoritmo_planificacion_func();

    pthread_mutex_unlock(&mutex_lista_querys);
    return query_seleccionada;
}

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

        // Notificar que hay un worker disponible
        sem_post(&sem_workers_disponibles);
    }

    pthread_mutex_unlock(&mutex_lista_workers);
}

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

    for (int i = 0; i < list_size(lista_querys_conectadas); i++) {
        t_query_conectada* query_ejecutando = list_get(lista_querys_conectadas, i);
        if (query_ejecutando->estado == QUERY_EXEC &&
            query_nueva->prioridad < query_ejecutando->prioridad) {
            pthread_mutex_unlock(&mutex_lista_querys);
            return true; // Encontramos una query de menor prioridad ejecutando
        }
    }

    pthread_mutex_unlock(&mutex_lista_querys);
    return false;
}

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

void desalojar_query(t_query_conectada* query_a_desalojar) {
    log_debug(logger, "Desalojando Query %d (prioridad %d) para liberar Worker",
             query_a_desalojar->query_id, query_a_desalojar->prioridad);

    // TODO: Implementar comunicación con worker para obtener PC
    // Por ahora, simulamos el desalojo

    // Cambiar estado de EXEC a READY
    cambiar_estado_query(query_a_desalojar, QUERY_READY);
    query_a_desalojar->tiempo_llegada_ready = time(NULL); // Para aging

    // Buscar qué worker estaba ejecutando esta query y liberarlo
    pthread_mutex_lock(&mutex_asignaciones);

    for (int i = 0; i < list_size(lista_asignaciones); i++) {
        t_query_worker_asignacion* asignacion = list_get(lista_asignaciones, i);
        if (asignacion->query_id == query_a_desalojar->query_id) {
            // Marcar worker como disponible
            marcar_worker_disponible(asignacion->worker_socket_fd);

            // Remover asignación
            list_remove(lista_asignaciones, i);
            free(asignacion->archivo_query);
            free(asignacion);
            break;
        }
    }

    pthread_mutex_unlock(&mutex_asignaciones);

    log_debug(logger, "Query %d desalojada y vuelta a estado READY", query_a_desalojar->query_id);
}

// ==================== FUNCIONES DE AGING ====================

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
