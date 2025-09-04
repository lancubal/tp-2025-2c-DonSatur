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
    int query_id; // ID único para identificar la query
} t_query_conectada;

// Variables globales para manejar las querys conectadas
extern t_list* lista_querys_conectadas;
extern pthread_mutex_t mutex_lista_querys;
extern int next_query_id;

// Funciones para manejar la lista de querys
void inicializar_lista_querys();
void agregar_query_conectada(int socket_fd, char* archivo_query, int prioridad);
void remover_query_conectada(int socket_fd);
void liberar_lista_querys();
t_query_conectada* buscar_query_por_socket(int socket_fd);

void iniciarConexiones();
int server_escuchar(char* server_name);
void procesar_conexion(void* void_args);
void fin_conexion();

#endif // MASTER_CONEXION_H
