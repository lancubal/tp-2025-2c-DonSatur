#include "storage_conexion.h"

typedef struct
{
    int fd;
    char *server_name;
} t_procesar_conexion_args;

int storageSocket = -1;

// Variables globales para manejo de Workers
int workers_conectados = 0;
pthread_mutex_t workers_mutex = PTHREAD_MUTEX_INITIALIZER;

// Función para manejar la creación de archivos
storage_error_t manejar_storage_create(int query_id, const char* archivo, const char* tag) {
    if (!archivo || !tag) {
        storage_log_error(logger, STORAGE_ERROR_PARAMETROS_INVALIDOS, "archivo o tag nulos en CREATE");
        return STORAGE_ERROR_PARAMETROS_INVALIDOS;
    }

    log_debug(logger, "[MANEJAR STORAGE CREATE] Creando %s:%s", archivo, tag);

    // Verificar si el archivo ya existe
    if (existe_file(archivo)) {
        log_debug(logger, "[MANEJAR STORAGE CREATE] El archivo '%s' ya existe", archivo);

        // Verificar si el tag ya existe
        if (existe_tag(archivo, tag)) {
            storage_log_error(logger, STORAGE_ERROR_FILE_TAG_PREEXISTENTE,
                            string_from_format("El tag %s:%s ya existe", archivo, tag));
            return STORAGE_ERROR_FILE_TAG_PREEXISTENTE;
        }
    }

    // Crear el tag (esto creará el file automáticamente si no existe)
    if (!crear_tag(archivo, tag)) {
        storage_log_error(logger, STORAGE_ERROR_FILESYSTEM_ERROR,
                        string_from_format("Error al crear tag %s:%s", archivo, tag));
        return STORAGE_ERROR_FILESYSTEM_ERROR;
    }

    // Crear metadata inicial
    tag_metadata_t* metadata = crear_tag_metadata(0, WORK_IN_PROGRESS);
    if (!metadata) {
        storage_log_error(logger, STORAGE_ERROR_MEMORIA_INSUFICIENTE,
                        string_from_format("Error al crear metadata para %s:%s", archivo, tag));
        return STORAGE_ERROR_MEMORIA_INSUFICIENTE;
    }

    // Guardar metadata
    if (!guardar_tag_metadata(archivo, tag, metadata)) {
        storage_log_error(logger, STORAGE_ERROR_FILESYSTEM_ERROR,
                        string_from_format("Error al guardar metadata para %s:%s", archivo, tag));
        liberar_tag_metadata(metadata);
        return STORAGE_ERROR_FILESYSTEM_ERROR;
    }

    liberar_tag_metadata(metadata);

    // Log obligatorio de File Creado
    log_info(logger, "##%d - File Creado %s:%s", query_id, archivo, tag);

    log_debug(logger, "[MANEJAR STORAGE CREATE] %s:%s creado exitosamente", archivo, tag);
    return STORAGE_SUCCESS;
}

// Función para manejar el truncado de archivos
storage_error_t manejar_storage_truncate(int query_id, const char* archivo, const char* tag, int tamaño) {
    if (!archivo || !tag || tamaño < 0) {
        storage_log_error(logger, STORAGE_ERROR_PARAMETROS_INVALIDOS, "parámetros inválidos en TRUNCATE");
        return STORAGE_ERROR_PARAMETROS_INVALIDOS;
    }

    log_debug(logger, "[MANEJAR STORAGE TRUNCATE] Truncando %s:%s a %d bytes", archivo, tag, tamaño);

    // Verificar que el tag existe
    if (!existe_tag(archivo, tag)) {
        storage_log_error(logger, STORAGE_ERROR_FILE_TAG_INEXISTENTE,
                        string_from_format("El tag %s:%s no existe", archivo, tag));
        return STORAGE_ERROR_FILE_TAG_INEXISTENTE;
    }

    // Verificar que el tag no esté en estado COMMITED
    tag_metadata_t* metadata = NULL;
    if (!cargar_tag_metadata(archivo, tag, &metadata)) {
        storage_log_error(logger, STORAGE_ERROR_FILESYSTEM_ERROR,
                        string_from_format("Error al cargar metadata de %s:%s", archivo, tag));
        return STORAGE_ERROR_FILESYSTEM_ERROR;
    }

    if (metadata->estado == COMMITED) {
        storage_log_error(logger, STORAGE_ERROR_ESCRITURA_NO_PERMITIDA,
                        string_from_format("No se puede truncar %s:%s: estado COMMITED", archivo, tag));
        liberar_tag_metadata(metadata);
        return STORAGE_ERROR_ESCRITURA_NO_PERMITIDA;
    }

    liberar_tag_metadata(metadata);

    // Ejecutar la operación de truncate
    if (!truncar_archivo(archivo, tag, tamaño)) {
        storage_log_error(logger, STORAGE_ERROR_FILESYSTEM_ERROR,
                        string_from_format("Error al truncar %s:%s a %d bytes", archivo, tag, tamaño));
        return STORAGE_ERROR_FILESYSTEM_ERROR;
    }

    // Log obligatorio de File Truncado
    log_info(logger, "##%d - File truncado %s:%s - Tamaño: %d", query_id, archivo, tag, tamaño);

    log_debug(logger, "[MANEJAR STORAGE TRUNCATE] %s:%s truncado exitosamente a %d bytes", archivo, tag, tamaño);
    return STORAGE_SUCCESS;
}

// Manejar operación STORAGE_TAG: copiar tag origen -> tag destino
storage_error_t manejar_storage_tag(int query_id, const char* archivo_origen, const char* tag_origen, const char* archivo_destino, const char* tag_destino) {
    if (!archivo_origen || !tag_origen || !archivo_destino || !tag_destino) {
        storage_log_error(logger, STORAGE_ERROR_PARAMETROS_INVALIDOS, "parámetros nulos en TAG");
        return STORAGE_ERROR_PARAMETROS_INVALIDOS;
    }

    log_debug(logger, "[MANEJAR STORAGE TAG] Copiando %s:%s -> %s:%s", archivo_origen, tag_origen, archivo_destino, tag_destino);

    // Verificar existencia origen
    if (!existe_tag(archivo_origen, tag_origen)) {
        storage_log_error(logger, STORAGE_ERROR_FILE_TAG_INEXISTENTE,
                        string_from_format("Tag origen %s:%s no existe", archivo_origen, tag_origen));
        return STORAGE_ERROR_FILE_TAG_INEXISTENTE;
    }

    // Verificar que el tag destino no exista ya
    if (existe_tag(archivo_destino, tag_destino)) {
        storage_log_error(logger, STORAGE_ERROR_FILE_TAG_PREEXISTENTE,
                        string_from_format("Tag destino %s:%s ya existe", archivo_destino, tag_destino));
        return STORAGE_ERROR_FILE_TAG_PREEXISTENTE;
    }

    bool success = copiar_tag(archivo_origen, tag_origen, archivo_destino, tag_destino);

    if (success) {
        // Log obligatorio de Tag creado
        log_info(logger, "##%d - Tag Creado %s:%s", query_id, archivo_destino, tag_destino);

        log_debug(logger, "[MANEJAR STORAGE TAG] Copiado exitosamente %s:%s -> %s:%s", archivo_origen, tag_origen, archivo_destino, tag_destino);
        return STORAGE_SUCCESS;
    } else {
        storage_log_error(logger, STORAGE_ERROR_FILESYSTEM_ERROR,
                        string_from_format("Error al copiar %s:%s -> %s:%s", archivo_origen, tag_origen, archivo_destino, tag_destino));
        return STORAGE_ERROR_FILESYSTEM_ERROR;
    }
}

storage_error_t manejar_storage_write(int query_id, const char* archivo, const char* tag, int direccion_base, const char* datos) {
    if (!archivo || !tag || !datos) {
        storage_log_error(logger, STORAGE_ERROR_PARAMETROS_INVALIDOS, "parámetros nulos en WRITE");
        return STORAGE_ERROR_PARAMETROS_INVALIDOS;
    }

    log_debug(logger, "[MANEJAR STORAGE WRITE] Escribiendo en %s:%s base:%d datos:'%s'",
             archivo, tag, direccion_base, datos);

    // Verificar que el tag existe
    if (!existe_tag(archivo, tag)) {
        storage_log_error(logger, STORAGE_ERROR_FILE_TAG_INEXISTENTE,
                        string_from_format("Tag %s:%s no existe", archivo, tag));
        return STORAGE_ERROR_FILE_TAG_INEXISTENTE;
    }

    // Verificar que el tag no esté en estado COMMITED
    tag_metadata_t* metadata = NULL;
    if (!cargar_tag_metadata(archivo, tag, &metadata)) {
        storage_log_error(logger, STORAGE_ERROR_FILESYSTEM_ERROR,
                        string_from_format("Error al cargar metadata de %s:%s", archivo, tag));
        return STORAGE_ERROR_FILESYSTEM_ERROR;
    }

    if (metadata->estado == COMMITED) {
        storage_log_error(logger, STORAGE_ERROR_ESCRITURA_NO_PERMITIDA,
                        string_from_format("No se puede escribir en %s:%s: estado COMMITED", archivo, tag));
        liberar_tag_metadata(metadata);
        return STORAGE_ERROR_ESCRITURA_NO_PERMITIDA;
    }

    // Verificar límites de escritura
    int datos_len = strlen(datos);
    if (direccion_base < 0 || direccion_base + datos_len > metadata->tamaño) {
        storage_log_error(logger, STORAGE_ERROR_ESCRITURA_FUERA_LIMITE,
                        string_from_format("Escritura fuera de límites en %s:%s (base:%d, datos_len:%d, tamaño:%d)",
                                         archivo, tag, direccion_base, datos_len, metadata->tamaño));
        liberar_tag_metadata(metadata);
        return STORAGE_ERROR_ESCRITURA_FUERA_LIMITE;
    }

    // Calcular el bloque lógico y desplazamiento basado en direccion_base
    extern superblock_t* fs_superblock;
    if (!fs_superblock) {
        storage_log_error(logger, STORAGE_ERROR_FILESYSTEM_ERROR, "Superblock no inicializado");
        liberar_tag_metadata(metadata);
        return STORAGE_ERROR_FILESYSTEM_ERROR;
    }

    int block_size = fs_superblock->block_size;
    int block_index = direccion_base / block_size;
    int offset_en_bloque = direccion_base % block_size;

    log_debug(logger, "[MANEJAR STORAGE WRITE] Dirección %d -> bloque %d, offset %d (tamaño bloque: %d)",
             direccion_base, block_index, offset_en_bloque, block_size);

    // Por simplicidad, vamos a escribir el contenido completo en el bloque
    // En una implementación más completa, se manejaría el offset dentro del bloque

    // Verificar que los datos caben en el bloque
    if (offset_en_bloque + datos_len > block_size) {
        storage_log_error(logger, STORAGE_ERROR_ESCRITURA_FUERA_LIMITE,
                        string_from_format("Datos no caben en el bloque (offset:%d + len:%d > block_size:%d)",
                                         offset_en_bloque, datos_len, block_size));
        liberar_tag_metadata(metadata);
        return STORAGE_ERROR_ESCRITURA_FUERA_LIMITE;
    }

    // Crear un buffer del tamaño del bloque e inicializarlo
    char* buffer_bloque = calloc(block_size, 1);
    if (!buffer_bloque) {
        storage_log_error(logger, STORAGE_ERROR_MEMORIA_INSUFICIENTE, "Error al asignar memoria para buffer write");
        liberar_tag_metadata(metadata);
        return STORAGE_ERROR_MEMORIA_INSUFICIENTE;
    }

    // Si hay offset, primero leer el contenido actual del bloque
    if (offset_en_bloque > 0) {
        // Intentar leer el contenido actual del bloque
        char* bloque_path = obtener_path_logical_block(archivo, tag, block_index);
        if (bloque_path && access(bloque_path, F_OK) == 0) {
            // El bloque existe, leer su contenido actual
            if (block_index < list_size(metadata->blocks)) {
                int* physical_block_ptr = list_get(metadata->blocks, block_index);
                if (physical_block_ptr) {
                    leer_bloque_fisico(*physical_block_ptr, buffer_bloque, block_size);
                }
            }
        }
        free(bloque_path);
    }

    // Copiar los nuevos datos en la posición correcta del buffer
    memcpy(buffer_bloque + offset_en_bloque, datos, datos_len);

    // Escribir el bloque completo
    bool success = escribir_bloque_logico(query_id, archivo, tag, block_index, buffer_bloque, block_size);

    if (success) {
        log_debug(logger, "[MANEJAR STORAGE WRITE] Escritura exitosa en %s:%s bloque %d", archivo, tag, block_index);
        free(buffer_bloque);
        liberar_tag_metadata(metadata);
        return STORAGE_SUCCESS;
    } else {
        storage_log_error(logger, STORAGE_ERROR_FILESYSTEM_ERROR,
                        string_from_format("Error al escribir en %s:%s bloque %d", archivo, tag, block_index));
        free(buffer_bloque);
        liberar_tag_metadata(metadata);
        return STORAGE_ERROR_FILESYSTEM_ERROR;
    }
}

storage_error_t manejar_storage_read(int query_id, const char* archivo, const char* tag, int direccion_base, int tamaño, char** datos_output) {
    if (!archivo || !tag || !datos_output) {
        storage_log_error(logger, STORAGE_ERROR_PARAMETROS_INVALIDOS, "parámetros nulos en READ");
        return STORAGE_ERROR_PARAMETROS_INVALIDOS;
    }

    *datos_output = NULL;

    log_debug(logger, "[MANEJAR STORAGE READ] Leyendo %s:%s base:%d tamaño:%d", archivo, tag, direccion_base, tamaño);

    // Verificar que el archivo:tag existe
    if (!existe_tag(archivo, tag)) {
        storage_log_error(logger, STORAGE_ERROR_FILE_TAG_INEXISTENTE,
                        string_from_format("El archivo:tag %s:%s no existe", archivo, tag));
        return STORAGE_ERROR_FILE_TAG_INEXISTENTE;
    }

    // Obtener información del superblock
    extern superblock_t* fs_superblock;
    if (!fs_superblock) {
        storage_log_error(logger, STORAGE_ERROR_FILESYSTEM_ERROR, "Superblock no inicializado");
        return STORAGE_ERROR_FILESYSTEM_ERROR;
    }

    // Verificar límites del archivo
    tag_metadata_t* metadata = NULL;
    if (!cargar_tag_metadata(archivo, tag, &metadata)) {
        storage_log_error(logger, STORAGE_ERROR_FILESYSTEM_ERROR,
                        string_from_format("Error al cargar metadata de %s:%s", archivo, tag));
        return STORAGE_ERROR_FILESYSTEM_ERROR;
    }

    if (direccion_base < 0 || tamaño <= 0 || direccion_base + tamaño > metadata->tamaño) {
        storage_log_error(logger, STORAGE_ERROR_LECTURA_FUERA_LIMITE,
                        string_from_format("Lectura fuera de límites en %s:%s (base:%d, tamaño:%d, tamaño_archivo:%d)",
                                         archivo, tag, direccion_base, tamaño, metadata->tamaño));
        liberar_tag_metadata(metadata);
        return STORAGE_ERROR_LECTURA_FUERA_LIMITE;
    }

    int block_size = fs_superblock->block_size;
    int bloque_inicial = direccion_base / block_size;
    int offset_inicial = direccion_base % block_size;
    int bloques_necesarios = (offset_inicial + tamaño + block_size - 1) / block_size;

    log_debug(logger, "[MANEJAR STORAGE READ] Lectura desde bloque %d, offset %d, %d bloques necesarios",
             bloque_inicial, offset_inicial, bloques_necesarios);

    // Crear buffer para almacenar todos los datos leídos
    char* buffer_resultado = malloc(tamaño + 1);  // +1 para null terminator
    if (!buffer_resultado) {
        storage_log_error(logger, STORAGE_ERROR_MEMORIA_INSUFICIENTE, "Error al asignar memoria para resultado READ");
        liberar_tag_metadata(metadata);
        return STORAGE_ERROR_MEMORIA_INSUFICIENTE;
    }

    // Buffer temporal para leer bloques individuales
    char* buffer_bloque = malloc(block_size);
    if (!buffer_bloque) {
        storage_log_error(logger, STORAGE_ERROR_MEMORIA_INSUFICIENTE, "Error al asignar memoria para buffer de bloque");
        free(buffer_resultado);
        liberar_tag_metadata(metadata);
        return STORAGE_ERROR_MEMORIA_INSUFICIENTE;
    }

    int bytes_leidos = 0;
    bool lectura_exitosa = true;

    // Leer los bloques necesarios
    for (int i = 0; i < bloques_necesarios && lectura_exitosa; i++) {
        int bloque_actual = bloque_inicial + i;

        // Leer el bloque completo
        if (leer_bloque_logico(query_id, archivo, tag, bloque_actual, buffer_bloque, block_size)) {
            // Determinar cuántos bytes copiar de este bloque
            int offset_en_bloque = (i == 0) ? offset_inicial : 0;
            int bytes_a_copiar = block_size - offset_en_bloque;

            // No superar el tamaño solicitado
            if (bytes_leidos + bytes_a_copiar > tamaño) {
                bytes_a_copiar = tamaño - bytes_leidos;
            }

            // Copiar los datos al buffer resultado
            memcpy(buffer_resultado + bytes_leidos, buffer_bloque + offset_en_bloque, bytes_a_copiar);
            bytes_leidos += bytes_a_copiar;

            log_debug(logger, "[MANEJAR STORAGE READ] Bloque %d leído: %d bytes copiados", bloque_actual, bytes_a_copiar);
        } else {
            log_error(logger, "[MANEJAR STORAGE READ] Error al leer bloque %d", bloque_actual);
            lectura_exitosa = false;
        }
    }

    free(buffer_bloque);
    liberar_tag_metadata(metadata);

    if (lectura_exitosa) {
        buffer_resultado[bytes_leidos] = '\0';  // Null terminator
        log_debug(logger, "[MANEJAR STORAGE READ] Lectura exitosa: %d bytes leídos", bytes_leidos);
        *datos_output = buffer_resultado;
        return STORAGE_SUCCESS;
    } else {
        free(buffer_resultado);
        storage_log_error(logger, STORAGE_ERROR_FILESYSTEM_ERROR, "Error durante la lectura de bloques");
        return STORAGE_ERROR_FILESYSTEM_ERROR;
    }
}

storage_error_t manejar_storage_commit(int query_id, const char* archivo, const char* tag) {
    if (!archivo || !tag) {
        storage_log_error(logger, STORAGE_ERROR_PARAMETROS_INVALIDOS, "parámetros nulos en COMMIT");
        return STORAGE_ERROR_PARAMETROS_INVALIDOS;
    }

    log_debug(logger, "[MANEJAR STORAGE COMMIT] Confirmando %s:%s", archivo, tag);

    // Verificar que el tag existe
    if (!existe_tag(archivo, tag)) {
        storage_log_error(logger, STORAGE_ERROR_FILE_TAG_INEXISTENTE,
                        string_from_format("Tag %s:%s no existe", archivo, tag));
        return STORAGE_ERROR_FILE_TAG_INEXISTENTE;
    }

    bool success = commit_tag(archivo, tag);

    if (success) {
        // Log obligatorio de Commit de Tag
        log_info(logger, "##%d - Tag Commiteado %s:%s", query_id, archivo, tag);

        log_debug(logger, "[MANEJAR STORAGE COMMIT] %s:%s confirmado exitosamente", archivo, tag);
        return STORAGE_SUCCESS;
    } else {
        storage_log_error(logger, STORAGE_ERROR_FILESYSTEM_ERROR,
                        string_from_format("Error al confirmar %s:%s", archivo, tag));
        return STORAGE_ERROR_FILESYSTEM_ERROR;
    }
}

storage_error_t manejar_storage_delete(int query_id, const char* archivo, const char* tag) {
    if (!archivo || !tag) {
        storage_log_error(logger, STORAGE_ERROR_PARAMETROS_INVALIDOS, "archivo o tag nulos en DELETE");
        return STORAGE_ERROR_PARAMETROS_INVALIDOS;
    }

    log_debug(logger, "[MANEJAR STORAGE DELETE] Eliminando %s:%s", archivo, tag);

    // Verificar que el tag existe
    if (!existe_tag(archivo, tag)) {
        storage_log_error(logger, STORAGE_ERROR_FILE_TAG_INEXISTENTE,
                        string_from_format("Tag %s:%s no existe", archivo, tag));
        return STORAGE_ERROR_FILE_TAG_INEXISTENTE;
    }

    bool success = eliminar_tag(archivo, tag);

    if (success) {
        // Log obligatorio de Tag Eliminado
        log_info(logger, "##%d - Tag Eliminado %s:%s", query_id, archivo, tag);

        log_debug(logger, "[MANEJAR STORAGE DELETE] %s:%s eliminado exitosamente", archivo, tag);
        return STORAGE_SUCCESS;
    } else {
        storage_log_error(logger, STORAGE_ERROR_FILESYSTEM_ERROR,
                        string_from_format("Error al eliminar %s:%s", archivo, tag));
        return STORAGE_ERROR_FILESYSTEM_ERROR;
    }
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

            // Ejecutar la operación con logs obligatorios
            storage_error_t create_error = manejar_storage_create(create_request.query_id, create_request.archivo, create_request.tag);

            // Preparar respuesta
            if (create_error == STORAGE_SUCCESS) {
                t_packet* response = create_packet(OK, 0, NULL, NULL);
                send_packet(cliente_socket, response);
                destroy_packet(response);
            } else {
                // Error en la creación - enviar error específico al Worker
                storage_send_error_response(cliente_socket, create_error);
                log_warning(logger, "[STORAGE CREATE] Query finalizada con error %d para %s:%s",
                          create_error, create_request.archivo, create_request.tag);
            }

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
            storage_error_t truncate_error = manejar_storage_truncate(truncate_request.query_id, truncate_request.archivo, truncate_request.tag, truncate_request.tamaño);

            // Preparar respuesta
            if (truncate_error == STORAGE_SUCCESS) {
                t_packet* response = create_packet(OK, 0, NULL, NULL);
                send_packet(cliente_socket, response);
                destroy_packet(response);
            } else {
                log_warning(logger, "[STORAGE TRUNCATE] Query finalizada con error %d para %s:%s",
                          truncate_error, truncate_request.archivo, truncate_request.tag);
                storage_send_error_response(cliente_socket, truncate_error);
            }

            // Liberar memoria de la deserialización
            if (truncate_request.archivo) free(truncate_request.archivo);
            if (truncate_request.tag) free(truncate_request.tag);

            break;
        }
        case STORAGE_WRITE:
        {
            log_debug(logger, "Recibido STORAGE_WRITE");

            // Deserializar la estructura t_storage_write
            t_storage_write write_request;
            deserialize_storage_write(packet->payload, packet->payload_size, &write_request);

            // Ejecutar la operación
            storage_error_t write_error = manejar_storage_write(write_request.query_id, write_request.archivo, write_request.tag,
                                                              write_request.direccion_base, write_request.datos);

            // Enviar respuesta
            if (write_error == STORAGE_SUCCESS) {
                t_packet* response = create_packet(OK, 0, NULL, NULL);
                send_packet(cliente_socket, response);
                destroy_packet(response);
            } else {
                // Error en la escritura - enviar error específico al Worker
                storage_send_error_response(cliente_socket, write_error);
                log_warning(logger, "[STORAGE WRITE] Query finalizada con error %d para %s:%s",
                          write_error, write_request.archivo, write_request.tag);
            }

            // Liberar memoria
            if (write_request.archivo) free(write_request.archivo);
            if (write_request.tag) free(write_request.tag);
            if (write_request.datos) free(write_request.datos);

            break;
        }
        case STORAGE_READ:
        {
            log_debug(logger, "Recibido STORAGE_READ");

            // Deserializar la estructura t_storage_read
            t_storage_read read_request;
            deserialize_storage_read(packet->payload, packet->payload_size, &read_request);

            // Ejecutar la operación de lectura con archivo y tag separados
            char* datos_leidos = NULL;
            storage_error_t read_error = manejar_storage_read(read_request.query_id, read_request.archivo, read_request.tag, read_request.direccion_base, read_request.tamaño, &datos_leidos);

            // Enviar respuesta
            if (read_error == STORAGE_SUCCESS && datos_leidos) {
                size_t data_len = strlen(datos_leidos);
                t_packet* response = create_packet(OK, data_len, datos_leidos, NULL);
                send_packet(cliente_socket, response);
                destroy_packet(response);
                free(datos_leidos);
            } else {
                // Error en la lectura - enviar error específico al Worker
                storage_send_error_response(cliente_socket, read_error);
                log_warning(logger, "[STORAGE READ] Query finalizada con error %d para %s:%s",
                          read_error, read_request.archivo, read_request.tag);
            }

            // Liberar memoria
            if (read_request.archivo) free(read_request.archivo);
            if (read_request.tag) free(read_request.tag);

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
            storage_error_t tag_error = manejar_storage_tag(tag_request.query_id, tag_request.archivo_origen, tag_request.tag_origen, tag_request.archivo_destino, tag_request.tag_destino);

            // Preparar respuesta
            if (tag_error == STORAGE_SUCCESS) {
                t_packet* response = create_packet(OK, 0, NULL, NULL);
                send_packet(cliente_socket, response);
                destroy_packet(response);
            } else {
                log_warning(logger, "[STORAGE TAG] Query finalizada con error %d para %s:%s -> %s:%s",
                          tag_error, tag_request.archivo_origen, tag_request.tag_origen,
                          tag_request.archivo_destino, tag_request.tag_destino);
                storage_send_error_response(cliente_socket, tag_error);
            }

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
            storage_error_t commit_error = manejar_storage_commit(commit_request.query_id, commit_request.archivo, commit_request.tag);

            // Preparar respuesta
            if (commit_error == STORAGE_SUCCESS) {
                t_packet* response = create_packet(OK, 0, NULL, NULL);
                send_packet(cliente_socket, response);
                destroy_packet(response);
            } else {
                log_warning(logger, "[STORAGE COMMIT] Query finalizada con error %d para %s:%s",
                          commit_error, commit_request.archivo, commit_request.tag);
                storage_send_error_response(cliente_socket, commit_error);
            }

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

            // Deserializar los datos recibidos
            t_storage_file_op delete_request;
            deserialize_storage_file_op((char*)packet->payload, packet->payload_size, &delete_request);

            // Aplicar retardo de operación configurado
            usleep(storage_config->retardo_operacion * 1000);

            // Ejecutar la operación
            storage_error_t delete_error = manejar_storage_delete(delete_request.query_id, delete_request.archivo, delete_request.tag);

            // Preparar respuesta
            if (delete_error == STORAGE_SUCCESS) {
                t_packet* response = create_packet(OK, 0, NULL, NULL);
                send_packet(cliente_socket, response);
                destroy_packet(response);
            } else {
                // Error en la eliminación - enviar error específico al Worker
                storage_send_error_response(cliente_socket, delete_error);
                log_warning(logger, "[STORAGE DELETE] Query finalizada con error %d para %s:%s",
                          delete_error, delete_request.archivo, delete_request.tag);
            }

            // Liberar memoria de la deserialización
            if (delete_request.archivo) free(delete_request.archivo);
            if (delete_request.tag) free(delete_request.tag);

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

// Funciones para manejo de Workers
void worker_conectado(int worker_id) {
    pthread_mutex_lock(&workers_mutex);
    workers_conectados++;
    int cantidad = workers_conectados;
    pthread_mutex_unlock(&workers_mutex);

    log_info(logger, "##Se conecta el Worker %d - Cantidad de Workers: %d", worker_id, cantidad);
}

void worker_desconectado(int worker_id) {
    pthread_mutex_lock(&workers_mutex);
    workers_conectados--;
    int cantidad = workers_conectados;
    pthread_mutex_unlock(&workers_mutex);

    log_info(logger, "##Se desconecta el Worker %d - Cantidad de Workers: %d", worker_id, cantidad);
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
