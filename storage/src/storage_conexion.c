#include "storage_conexion.h"

typedef struct
{
    int fd;
    char *server_name;
} t_procesar_conexion_args;

int storageSocket = -1;

// Función para manejar la creación de archivos
bool manejar_storage_create(const char* archivo, const char* tag) {
    if (!archivo || !tag) {
        log_error(logger, "[MANEJAR STORAGE CREATE] Parámetros inválidos (archivo o tag nulos)");
        return false;
    }

    log_debug(logger, "[MANEJAR STORAGE CREATE] Creando %s:%s", archivo, tag);

    // Verificar si el archivo ya existe
    if (existe_file(archivo)) {
        log_debug(logger, "[MANEJAR STORAGE CREATE] El archivo '%s' ya existe", archivo);

        // Verificar si el tag ya existe
        if (existe_tag(archivo, tag)) {
            log_error(logger, "[MANEJAR STORAGE CREATE] El tag %s:%s ya existe", archivo, tag);
            return false;
        }
    }

    // Crear el tag (esto creará el file automáticamente si no existe)
    if (!crear_tag(archivo, tag)) {
        log_error(logger, "[MANEJAR STORAGE CREATE] Error al crear tag %s:%s", archivo, tag);
        return false;
    }

    // Crear metadata inicial
    tag_metadata_t* metadata = crear_tag_metadata(0, WORK_IN_PROGRESS);
    if (!metadata) {
        log_error(logger, "[MANEJAR STORAGE CREATE] Error al crear metadata para %s:%s", archivo, tag);
        return false;
    }

    // Guardar metadata
    if (!guardar_tag_metadata(archivo, tag, metadata)) {
        log_error(logger, "[MANEJAR STORAGE CREATE] Error al guardar metadata para %s:%s", archivo, tag);
        liberar_tag_metadata(metadata);
        return false;
    }

    liberar_tag_metadata(metadata);

    log_debug(logger, "[MANEJAR STORAGE CREATE] %s:%s creado exitosamente", archivo, tag);
    return true;
}

// Función para manejar el truncado de archivos
bool manejar_storage_truncate(const char* archivo, const char* tag, int tamaño) {
    if (!archivo || !tag || tamaño < 0) {
        log_error(logger, "[MANEJAR STORAGE TRUNCATE] Parámetros inválidos");
        return false;
    }

    log_debug(logger, "[MANEJAR STORAGE TRUNCATE] Truncando %s:%s a %d bytes", archivo, tag, tamaño);

    // Verificar que el tag existe
    if (!existe_tag(archivo, tag)) {
        log_error(logger, "[MANEJAR STORAGE TRUNCATE] El tag %s:%s no existe", archivo, tag);
        return false;
    }

    // Ejecutar la operación de truncate
    if (!truncar_archivo(archivo, tag, tamaño)) {
        log_error(logger, "[MANEJAR STORAGE TRUNCATE] Error al truncar %s:%s a %d bytes", archivo, tag, tamaño);
        return false;
    }

    log_debug(logger, "[MANEJAR STORAGE TRUNCATE] %s:%s truncado exitosamente a %d bytes", archivo, tag, tamaño);
    return true;
}

// Manejar operación STORAGE_TAG: copiar tag origen -> tag destino
bool manejar_storage_tag(const char* archivo_origen, const char* tag_origen, const char* archivo_destino, const char* tag_destino) {
    if (!archivo_origen || !tag_origen || !archivo_destino || !tag_destino) {
        log_error(logger, "[MANEJAR STORAGE TAG] Parámetros inválidos");
        return false;
    }

    log_debug(logger, "[MANEJAR STORAGE TAG] Copiando %s:%s -> %s:%s", archivo_origen, tag_origen, archivo_destino, tag_destino);

    // Verificar existencia origen
    if (!existe_tag(archivo_origen, tag_origen)) {
        log_error(logger, "[MANEJAR STORAGE TAG] Tag origen %s:%s no existe", archivo_origen, tag_origen);
        return false;
    }

    bool success = copiar_tag(archivo_origen, tag_origen, archivo_destino, tag_destino);

    if (success) {
        log_debug(logger, "[MANEJAR STORAGE TAG] Copiado exitosamente %s:%s -> %s:%s", archivo_origen, tag_origen, archivo_destino, tag_destino);
    } else {
        log_error(logger, "[MANEJAR STORAGE TAG] Error al copiar %s:%s -> %s:%s", archivo_origen, tag_origen, archivo_destino, tag_destino);
    }

    return success;
}

bool manejar_storage_commit(const char* archivo, const char* tag) {
    if (!archivo || !tag) {
        log_error(logger, "[MANEJAR STORAGE COMMIT] Parámetros inválidos");
        return false;
    }

    log_debug(logger, "[MANEJAR STORAGE COMMIT] Confirmando %s:%s", archivo, tag);

    // Verificar que el tag existe
    if (!existe_tag(archivo, tag)) {
        log_error(logger, "[MANEJAR STORAGE COMMIT] Tag %s:%s no existe", archivo, tag);
        return false;
    }

    bool success = commit_tag(archivo, tag);

    if (success) {
        log_debug(logger, "[MANEJAR STORAGE COMMIT] %s:%s confirmado exitosamente", archivo, tag);
    } else {
        log_error(logger, "[MANEJAR STORAGE COMMIT] Error al confirmar %s:%s", archivo, tag);
    }

    return success;
}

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

            // Deserializar los datos recibidos
            t_storage_create create_request;
            deserialize_storage_create((char*)packet->payload, packet->payload_size, &create_request);

            // Aplicar retardo de operación configurado
            usleep(storage_config->retardo_operacion * 1000); // retardo_operacion está en ms

            // Ejecutar la operación
            bool success = manejar_storage_create(create_request.archivo, create_request.tag);

            // Preparar respuesta
            OP_CODES response_code = success ? OK : ERROR_OP;
            t_packet* response = create_packet(response_code, 0, NULL, NULL);
            send_packet(cliente_socket, response);
            destroy_packet(response);

            // Liberar memoria de la deserialización
            if (create_request.archivo) free(create_request.archivo);
            if (create_request.tag) free(create_request.tag);

            break;
        }
        case STORAGE_TRUNCATE:
        {
            log_debug(logger, "Recibido STORAGE_TRUNCATE");

            // Deserializar los datos recibidos
            t_storage_truncate truncate_request;
            deserialize_storage_truncate((char*)packet->payload, packet->payload_size, &truncate_request);

            // Aplicar retardo de operación configurado
            usleep(storage_config->retardo_operacion * 1000); // retardo_operacion está en ms

            // Ejecutar la operación
            bool success = manejar_storage_truncate(truncate_request.archivo, truncate_request.tag, truncate_request.tamaño);

            // Preparar respuesta
            OP_CODES response_code = success ? OK : ERROR_OP;
            t_packet* response = create_packet(response_code, 0, NULL, NULL);
            send_packet(cliente_socket, response);
            destroy_packet(response);

            // Liberar memoria de la deserialización
            if (truncate_request.archivo) free(truncate_request.archivo);
            if (truncate_request.tag) free(truncate_request.tag);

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

            // Deserializar los datos recibidos
            t_storage_tag tag_request;
            deserialize_storage_tag((char*)packet->payload, packet->payload_size, &tag_request);

            // Aplicar retardo de operación configurado
            usleep(storage_config->retardo_operacion * 1000);

            // Ejecutar la operación
            bool success = manejar_storage_tag(tag_request.archivo_origen, tag_request.tag_origen, tag_request.archivo_destino, tag_request.tag_destino);

            // Preparar respuesta
            OP_CODES response_code = success ? OK : ERROR_OP;
            t_packet* response = create_packet(response_code, 0, NULL, NULL);
            send_packet(cliente_socket, response);
            destroy_packet(response);

            // Liberar memoria de la deserialización
            if (tag_request.archivo_origen) free(tag_request.archivo_origen);
            if (tag_request.tag_origen) free(tag_request.tag_origen);
            if (tag_request.archivo_destino) free(tag_request.archivo_destino);
            if (tag_request.tag_destino) free(tag_request.tag_destino);

            break;
        }
        case STORAGE_COMMIT:
        {
            log_debug(logger, "Recibido STORAGE_COMMIT");

            // Deserializar los datos recibidos
            t_storage_file_op commit_request;
            deserialize_storage_file_op((char*)packet->payload, packet->payload_size, &commit_request);

            // Aplicar retardo de operación configurado
            usleep(storage_config->retardo_operacion * 1000);

            // Ejecutar la operación
            bool success = manejar_storage_commit(commit_request.archivo, commit_request.tag);

            // Preparar respuesta
            OP_CODES response_code = success ? OK : ERROR_OP;
            t_packet* response = create_packet(response_code, 0, NULL, NULL);
            send_packet(cliente_socket, response);
            destroy_packet(response);

            // Liberar memoria de la deserialización
            if (commit_request.archivo) free(commit_request.archivo);
            if (commit_request.tag) free(commit_request.tag);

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
