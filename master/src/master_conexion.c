#include "master_conexion.h"

typedef struct
{
    int fd;
    char *server_name;
} t_procesar_conexion_args;

int masterSocket = -1;

// Variables globales para manejar las querys conectadas
t_list* lista_querys_conectadas = NULL;
pthread_mutex_t mutex_lista_querys = PTHREAD_MUTEX_INITIALIZER;
int next_query_id = 1;

// Variables globales para manejar los workers conectados
t_list* lista_workers_conectados = NULL;
pthread_mutex_t mutex_lista_workers = PTHREAD_MUTEX_INITIALIZER;
int next_worker_numero = 1;

// Funciones para manejar la lista de querys
void inicializar_lista_querys() {
    lista_querys_conectadas = list_create();
}

void agregar_query_conectada(int socket_fd, char* archivo_query, int prioridad) {
    pthread_mutex_lock(&mutex_lista_querys);

    t_query_conectada* nueva_query = malloc(sizeof(t_query_conectada));
    nueva_query->socket_fd = socket_fd;
    nueva_query->archivo_query = string_duplicate(archivo_query);
    nueva_query->prioridad = prioridad;
    nueva_query->query_id = next_query_id++;

    list_add(lista_querys_conectadas, nueva_query);

    log_debug(logger, "Query agregada - ID: %d, Socket: %d, Archivo: %s, Prioridad: %d",
             nueva_query->query_id, socket_fd, archivo_query, prioridad);

    pthread_mutex_unlock(&mutex_lista_querys);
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

// Funciones para manejar la lista de workers
void inicializar_lista_workers() {
    lista_workers_conectados = list_create();
}

void agregar_worker_conectado(int socket_fd, char* worker_id) {
    pthread_mutex_lock(&mutex_lista_workers);

    t_worker_conectado* nuevo_worker = malloc(sizeof(t_worker_conectado));
    nuevo_worker->socket_fd = socket_fd;
    nuevo_worker->worker_id = string_duplicate(worker_id);
    nuevo_worker->worker_numero = next_worker_numero++;

    list_add(lista_workers_conectados, nuevo_worker);

    log_debug(logger, "Worker agregado - Número: %d, Socket: %d, ID: %s",
             nuevo_worker->worker_numero, socket_fd, worker_id);

    pthread_mutex_unlock(&mutex_lista_workers);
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

void iniciarConexiones()
{
    inicializar_lista_querys();
    inicializar_lista_workers();
    masterSocket = iniciarServerProceso(master_config->puerto_escucha, "Master");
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
        case WORKER_HANDSHAKE:
        {
            char* id = strdup((char*)packet->payload);
            log_debug(logger, "WORKER HANDSHAKE '%s' conectando en socket: %d", id, cliente_socket);

            // Agregar el worker a la lista de workers conectados
            agregar_worker_conectado(cliente_socket, id);

            free(id);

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
        case QUERY_HANDSHAKE:
        {
            t_query_info* query_info = malloc(sizeof(t_query_info));
            deserialize_query_info((char*)packet->payload, packet->payload_size, query_info);
            log_debug(logger, "QUERY '%s' con prioridad %d conectando en socket: %d", query_info->archivo_query, query_info->prioridad, cliente_socket);

            // Agregar la query a la lista de querys conectadas
            agregar_query_conectada(cliente_socket, query_info->archivo_query, query_info->prioridad);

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
        // Errores
        case ERROR_OP:
            log_debug(logger, "Cliente desconectado de %s...", server_name);
            remover_query_conectada(cliente_socket);
            remover_worker_conectado(cliente_socket);
            return;
        default:
            log_error(logger, "Algo anduvo mal en el server de %s", server_name);
            log_debug(logger, "Cop: %d", packet->op_code);
            remover_query_conectada(cliente_socket);
            remover_worker_conectado(cliente_socket);
            return;
        }

        // Liberar el paquete recibido
        free(packet->payload);
        free(packet);
    }

    log_debug(logger, "El cliente se desconecto de %s server", server_name);
    remover_query_conectada(cliente_socket);
    remover_worker_conectado(cliente_socket);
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
    int cliente_socket = esperar_cliente(server_name, masterSocket);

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

/**
 * @brief Finaliza todas las conexiones y libera los recursos utilizados.
 *
 * Esta función se encarga de desconectar el socket de servidor de la Memoria
 * y liberar los recursos utilizados por el logger.
 */
void fin_conexion()
{
    liberar_lista_querys();
    liberar_lista_workers();
    disconnectServer(masterSocket);
    log_debug(logger, "Terminado el Servidor Master");
    return;
}
