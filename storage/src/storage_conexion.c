#include "storage_conexion.h"

typedef struct
{
    int fd;
    char *server_name;
} t_procesar_conexion_args;

int storageSocket = -1;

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
        case STORAGE_CREATE:
        {
            log_debug(logger, "Recibido STORAGE_CREATE");
            sleep(5); // Simular 5 segundos de procesamiento

            // Respuesta mock exitosa
            t_packet* response = create_packet(OK, 0, NULL, NULL);
            send_packet(cliente_socket, response);
            destroy_packet(response);
            break;
        }
        case STORAGE_TRUNCATE:
        {
            log_debug(logger, "Recibido STORAGE_TRUNCATE");
            sleep(5); // Simular 5 segundos de procesamiento

            // Respuesta mock exitosa
            t_packet* response = create_packet(OK, 0, NULL, NULL);
            send_packet(cliente_socket, response);
            destroy_packet(response);
            break;
        }
        case STORAGE_WRITE:
        {
            log_debug(logger, "Recibido STORAGE_WRITE");
            sleep(5); // Simular 5 segundos de procesamiento

            // Respuesta mock exitosa
            t_packet* response = create_packet(OK, 0, NULL, NULL);
            send_packet(cliente_socket, response);
            destroy_packet(response);
            break;
        }
        case STORAGE_READ:
        {
            log_debug(logger, "Recibido STORAGE_READ");
            sleep(5); // Simular 5 segundos de procesamiento

            // Respuesta mock con datos
            char* mock_data = "DATOS_MOCK_DEL_ARCHIVO";
            size_t data_len = strlen(mock_data);
            t_packet* response = create_packet(OK, data_len, mock_data, NULL);
            send_packet(cliente_socket, response);
            destroy_packet(response);
            break;
        }
        case STORAGE_TAG:
        {
            log_debug(logger, "Recibido STORAGE_TAG");
            sleep(5); // Simular 5 segundos de procesamiento

            // Respuesta mock exitosa
            t_packet* response = create_packet(OK, 0, NULL, NULL);
            send_packet(cliente_socket, response);
            destroy_packet(response);
            break;
        }
        case STORAGE_COMMIT:
        {
            log_debug(logger, "Recibido STORAGE_COMMIT");
            sleep(5); // Simular 5 segundos de procesamiento

            // Respuesta mock exitosa
            t_packet* response = create_packet(OK, 0, NULL, NULL);
            send_packet(cliente_socket, response);
            destroy_packet(response);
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
            sleep(5); // Simular 5 segundos de procesamiento

            // Respuesta mock exitosa
            t_packet* response = create_packet(OK, 0, NULL, NULL);
            send_packet(cliente_socket, response);
            destroy_packet(response);
            break;
        }
        // Errores
        case ERROR_OP:
            log_debug(logger, "Cliente desconectado de %s...", server_name);
            return;
        default:
            log_error(logger, "Algo anduvo mal en el server de %s", server_name);
            log_debug(logger, "Cop: %d", packet->op_code);
            return;
        }
    }

    log_debug(logger, "El cliente se desconecto de %s server", server_name);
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
