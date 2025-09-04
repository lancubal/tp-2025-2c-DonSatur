#ifndef MASTER_CONEXION_H
#define MASTER_CONEXION_H

#include "master_config.h"
#include <utils/module_tads.h>

#include <stdint.h>
#include <string.h>
#include <inttypes.h>
#include <commons/log.h>
#include <pthread.h>
#include <sockets/server.h>
#include "sockets/protocol.h"
#include "sockets/client.h"
#include <semaphore.h>
#include <commons/collections/list.h>

// Estructura para almacenar información de una query conectada
typedef struct {
    int socket_fd;
    char* archivo_query;
    int prioridad;
    int query_id;
} t_query_conectada;

// Estructura para almacenar información de un worker conectado
typedef struct {
    int socket_fd;
    char* worker_id;
    int worker_numero;
} t_worker_conectado;

// Variables globales para manejar las querys conectadas
extern t_list* lista_querys_conectadas;
extern pthread_mutex_t mutex_lista_querys;
extern int next_query_id;

// Variables globales para manejar los workers conectados
extern t_list* lista_workers_conectados;
extern pthread_mutex_t mutex_lista_workers;
extern int next_worker_numero;

// Funciones para manejar la lista de querys
void inicializar_lista_querys();
void agregar_query_conectada(int socket_fd, char* archivo_query, int prioridad);
void remover_query_conectada(int socket_fd);
void liberar_lista_querys();
t_query_conectada* buscar_query_por_socket(int socket_fd);

// Funciones para manejar la lista de workers
void inicializar_lista_workers();
void agregar_worker_conectado(int socket_fd, char* worker_id);
void remover_worker_conectado(int socket_fd);
void liberar_lista_workers();
t_worker_conectado* buscar_worker_por_socket(int socket_fd);

void iniciarConexiones();
int server_escuchar(char* server_name);
void procesar_conexion(void* void_args);
void fin_conexion();

#endif // MASTER_CONEXION_H
