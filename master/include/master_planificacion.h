#ifndef MASTER_PLANIFICACION_H
#define MASTER_PLANIFICACION_H

#include "master_config.h"
#include <utils/module_tads.h>

#include <string.h>
#include <inttypes.h>
#include <commons/log.h>
#include <pthread.h>
#include <semaphore.h>
#include <commons/collections/list.h>
#include <stdbool.h>
#include <time.h>
#include <limits.h>
#include <unistd.h>
#include <sockets/protocol.h>

// Estados posibles de una query
typedef enum {
    QUERY_READY,    // En cola esperando ser asignada
    QUERY_EXEC,     // Ejecutándose en un worker
    QUERY_EXIT,      // Terminada o cancelada
    QUERY_DESALOJANDO // En proceso de desalojo (esperando PC)
} t_query_estado;

// Estructura para almacenar información de una query conectada
typedef struct {
    int socket_fd;
    char* archivo_query;
    int prioridad;
    int prioridad_inicial;     // Para aging: prioridad original
    int query_id;
    t_query_estado estado;
    int program_counter;       // PC para reanudar queries desalojadas
    time_t tiempo_llegada_ready; // Para aging: cuándo entró en READY
} t_query_conectada;

// Estructura para almacenar información de un worker conectado
typedef struct {
    int socket_fd;
    char* worker_id;
    int worker_numero;
    bool disponible;    // Indica si el worker está disponible para nueva asignación
} t_worker_conectado;

// Estructura para gestionar la asignación de queries a workers
typedef struct {
    int query_id;
    int worker_numero;
    int query_socket_fd;
    int worker_socket_fd;
    char* archivo_query; // Para referencia
} t_query_worker_asignacion;

// Variables externas (definidas en master_conexion.c)
extern t_list* lista_querys_conectadas;
extern pthread_mutex_t mutex_lista_querys;
extern t_list* lista_workers_conectados;
extern pthread_mutex_t mutex_lista_workers;
extern t_list* lista_asignaciones;
extern pthread_mutex_t mutex_asignaciones;

// Estado del planificador refactorizado
typedef struct {
    pthread_mutex_t mutex_estado;           // Protege todo el estado del planificador
    pthread_cond_t cond_trabajo_disponible; // Señala cuando hay trabajo que hacer
    bool hay_queries_ready;                 
    bool hay_workers_disponibles;
    bool planificador_activo;
} t_estado_planificador;

// Variables del planificador
extern t_estado_planificador estado_planificador;
extern pthread_t hilo_planificador;
extern pthread_t hilo_aging_thread;
extern bool aging_activo;

// Puntero a función del algoritmo de planificación
extern t_query_conectada* (*algoritmo_planificacion_func)(void);

// Funciones para planificación
void inicializar_planificador();
void finalizar_planificador();
void* hilo_planificacion(void* arg);
void* hilo_aging(void* arg);

// Funciones de gestión de estado
void cambiar_estado_query(t_query_conectada* query, t_query_estado nuevo_estado);
void notificar_query_ready();
void notificar_worker_disponible();
bool evaluar_hay_queries_ready();
bool evaluar_hay_workers_disponibles();

// Funciones de algoritmos de planificación
t_query_conectada* obtener_siguiente_query_ready();
t_query_conectada* obtener_query_fifo();
t_query_conectada* obtener_query_prioridades();
t_worker_conectado* obtener_worker_disponible();
void marcar_worker_disponible(int worker_socket_fd);
void marcar_worker_ocupado(int worker_socket_fd);

// Funciones específicas de prioridades y desalojo
bool requiere_desalojo(t_query_conectada* query_nueva);
t_query_conectada* obtener_query_menor_prioridad_ejecutando();
void desalojar_query(t_query_conectada* query_a_desalojar);
void completar_desalojo_query(int query_id, int program_counter, int worker_socket_fd);
void aplicar_aging();

// Funciones auxiliares para asignación
void asignar_query_a_worker(t_query_conectada* query, t_worker_conectado* worker);
t_query_conectada* buscar_query_por_socket(int socket_fd);
void enviar_query_a_worker(t_worker_conectado* worker, t_query_conectada* query);

char* estados_query_to_string(t_query_estado estado);

#endif // MASTER_PLANIFICACION_H
