#ifndef MASTER_CONEXION_H
#define MASTER_CONEXION_H

#include "master_config.h"
#include "master_planificacion.h"

#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <inttypes.h>
#include <commons/log.h>
#include <pthread.h>
#include <sockets/server.h>
#include "sockets/protocol.h"
#include "sockets/client.h"
#include <semaphore.h>
#include <commons/collections/list.h>
#include <utils/module_tads.h>
#include <sys/select.h>
#include <sys/time.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>



// Variables globales para manejar las querys conectadas
extern t_list* lista_querys_conectadas;
extern pthread_mutex_t mutex_lista_querys;
extern int next_query_id;

// Variables globales para manejar los workers conectados
extern t_list* lista_workers_conectados;
extern pthread_mutex_t mutex_lista_workers;
extern int next_worker_numero;

// Variables globales para manejar las asignaciones query-worker
extern t_list* lista_asignaciones;
extern pthread_mutex_t mutex_asignaciones;

// Funciones para manejar la lista de querys
void inicializar_lista_querys();
t_query_conectada* agregar_query_conectada(int socket_fd, char* archivo_query, int prioridad);
void remover_query_conectada(int socket_fd);
void liberar_lista_querys();
t_query_conectada* buscar_query_por_socket(int socket_fd);

// Funciones para manejar la lista de workers
void inicializar_lista_workers();
void agregar_worker_conectado_sin_notificar(int socket_fd, char* worker_id);
void remover_worker_conectado(int socket_fd);
void liberar_lista_workers();
t_worker_conectado* buscar_worker_por_socket(int socket_fd);
void marcar_worker_disponible(int worker_socket_fd);
void marcar_worker_ocupado(int worker_socket_fd);

// Funciones para manejar asignaciones query-worker
void inicializar_asignaciones();
void asignar_query_a_worker(t_query_conectada* query, t_worker_conectado* worker);
void remover_asignacion_por_query(int query_id);
void remover_asignacion_por_worker(int worker_numero);
t_query_worker_asignacion* buscar_asignacion_por_worker(int worker_socket_fd);
t_query_worker_asignacion* buscar_asignacion_por_query(int query_socket_fd);
void liberar_asignaciones();

// Funciones para gestión de queries y reenvío de mensajes
void procesar_query_y_asignar_worker(t_query_conectada* query);
void enviar_query_a_worker(t_worker_conectado* worker, t_query_conectada* query);
void reenviar_mensaje_a_query(int worker_socket_fd, t_packet* mensaje);

// Funciones para manejo de desconexiones
void manejar_desconexion_cliente(int cliente_socket);
void manejar_desconexion_worker(int worker_socket_fd);
void manejar_cancelacion_query(t_query_conectada* query);
void notificar_desalojo_worker(int worker_socket_fd, t_query_conectada* query);
void notificar_error_query(int query_socket_fd, char* mensaje_error);

void iniciarConexiones();
int server_escuchar(char* server_name);
void procesar_conexion(void* void_args);
void fin_conexion();

#endif // MASTER_CONEXION_H
