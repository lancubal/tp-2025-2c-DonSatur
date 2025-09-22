#include "memoria_conexion.h"

typedef struct
{
    int fd;
    char *server_name;
} t_procesar_conexion_args;

void iniciarConexiones()
{
    // Iniciamos el servidor de Memoria utilizando la IP y el puerto especificados en la configuración de la Memoria.
    sockets = malloc(sizeof(socketsT));
    sockets->memoriaSocket = iniciarServerProceso(memoria_config->puerto_escucha, "Memoria");
    return;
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
            case CONSULTAR_ESPACIO:
            {
                // Deserializar la solicitud de espacio
                req_consultar_espacio_t req;
                deserialize_consultar_espacio_req(packet->payload, &req);
                log_debug(logger, "CONSULTAR_ESPACIO recibido: tamaño solicitado %d", req.size);

                // Calcular frames requeridos
                int frames_requeridos = (req.size + memoria_config->tam_pagina - 1) / memoria_config->tam_pagina;
                log_trace(logger, "[CONSULTAR_ESPACIO] Tamaño solicitado: %d, Frames requeridos: %d", req.size, frames_requeridos);
                int libres = contar_frames_libres();
                log_trace(logger, "[CONSULTAR_ESPACIO] Frames requeridos: %d, frames libres: %d", frames_requeridos, libres);

                if (libres >= frames_requeridos) {
                    send_packet(cliente_socket, create_packet(MEMORIA_ESPACIO_OK, 0, NULL, NULL));
                    log_debug(logger, "CONSULTAR_ESPACIO: hay espacio disponible");
                } else {
                    send_packet(cliente_socket, create_packet(MEMORIA_ERROR, 0, NULL, NULL));
                    log_debug(logger, "CONSULTAR_ESPACIO: NO hay espacio disponible");
                }
                break;
            }

        case FETCH:
        {
            t_fetch_instruction_req *fetch_req = malloc(sizeof(t_fetch_instruction_req));
            deserialize_fetch_instruction_req(packet->payload, fetch_req);
            log_debug(logger, "Recibido FETCH para PID: %d, PC: %d", fetch_req->PID, fetch_req->PC);

            // INCREMENTAR MÉTRICA DE INSTRUCCIONES SOLICITADAS
            proceso_memoria_t* proceso = buscar_proceso(fetch_req->PID);
            if (proceso && proceso->metricas) {
                proceso->metricas->instrucciones_solicitadas++;
            }

            instruccion_t *instruccion = obtener_instruccion(fetch_req->PID, fetch_req->PC);

            if (instruccion != NULL) {
                // Log mínimo obligatorio: Obtener instrucción
                log_info(logger, "## PID: %d - Obtener instrucción: %d - Instrucción: %s %s",
                         fetch_req->PID, fetch_req->PC, instruccion->operacion,
                         instruccion->argumento ? instruccion->argumento : "");

                // Enviar la instrucción serializada
                send_packet(cliente_socket, create_packet(INSTRUCTION, 0, instruccion, serialize_instruccion));
            } else {
                log_error(logger, "No se encontró instrucción para PID %d, PC %d", fetch_req->PID, fetch_req->PC);
                send_packet(cliente_socket, create_packet(MEMORIA_ERROR, 0, NULL, NULL));
            }

            // Liberar memoria
            free(fetch_req);
            free(packet->payload);
            free(packet);
            break;
        }
        case NEW_PROCESS:
        {
            // Recibir una solicitud de nuevo proceso
            req_new_process_t *req = malloc(sizeof(req_new_process_t));
            deserialize_req_new_process(packet->payload, req);
            log_debug(logger, "Recibido nuevo proceso: PID %d, tamaño %zu, pseudocódigo %s",
                     req->PID, req->size, req->pseudocodigo);
            // Inicializar el proceso en memoria
            proceso_memoria_t *proceso = inicializar_proceso(req->PID, req->size);
            if (proceso == NULL)
            {
                log_error(logger, "Error al inicializar el proceso con PID %d", req->PID);
                free(req);
                free(packet);
                send_packet(cliente_socket, create_packet(MEMORIA_ERROR, 0, NULL, NULL));
                continue;
            }
            // Cargar las instrucciones del proceso
            instrucciones_t *instrucciones = cargar_instrucciones(req->pseudocodigo, req->PID);
            if (instrucciones == NULL)
            {
                log_error(logger, "Error al cargar las instrucciones del proceso con PID %d", req->PID);
                free(proceso);
                free(req);
                free(packet);
                send_packet(cliente_socket, create_packet(MEMORIA_ERROR, 0, NULL, NULL));
                continue;
            }

            // Log mínimo obligatorio: Creación de Proceso
            log_info(logger, "## PID: %d - Proceso Creado - Tamaño: %zu", req->PID, req->size);

            send_packet(cliente_socket, create_packet(MEMORIA_NEW_OK, 0 , NULL, NULL));
            break;
        }
        case SUSPEND_PROCESS:
        {
            // Recibir solicitud con PID y suspender el proceso
            req_pid_t req;
            deserialize_pid_req(packet->payload, &req);
            log_debug(logger, "Suspendiendo proceso con PID: %d", req.PID);

            if (suspender_proceso_por_PID(req.PID)) {
                log_debug(logger, "Proceso con PID %d suspendido exitosamente", req.PID);
                send_packet(cliente_socket, create_packet(MEMORIA_SWAP_OK, 0, NULL, NULL));
            } else {
                log_warning(logger, "Error al suspender proceso con PID %d - proceso no encontrado", req.PID);
                send_packet(cliente_socket, create_packet(MEMORIA_ERROR, 0, NULL, NULL));
            }

            break;
        }
        case RESUME_PROCESS:
        {
            // Recibir solicitud con PID y reanudar el proceso
            req_pid_t req;
            deserialize_pid_req(packet->payload, &req);
            log_debug(logger, "Reanudando proceso con PID: %d", req.PID);

            bool resumption_exitosa = desuspender_proceso_por_PID(req.PID);

            if (resumption_exitosa) {
                log_debug(logger, "Proceso con PID %d reanudado exitosamente", req.PID);
                send_packet(cliente_socket, create_packet(MEMORIA_UNSWAP_OK, 0, NULL, NULL));
            } else {
                log_warning(logger, "Error al reanudar proceso con PID %d - proceso no encontrado o memoria insuficiente", req.PID);
                send_packet(cliente_socket, create_packet(MEMORIA_ERROR, 0, NULL, NULL));
            }

            break;
        }
        case END_PROCESS:
        {
            // Recibir solicitud con PID y finalizar el proceso
            req_pid_t req;
            deserialize_pid_req(packet->payload, &req);
            log_debug(logger, "Finalizando proceso con PID: %d", req.PID);

            finalizar_proceso_por_PID(req.PID);
            send_packet(cliente_socket, create_packet(MEMORIA_FINALIZADO_OK, 0, NULL, NULL));
            log_debug(logger, "Proceso con PID %d finalizado", req.PID);
            break;
        }
        // GET_FRAME
        case GET_FRAME:
        {
            t_direccion_fisica_req* req = malloc(sizeof(t_direccion_fisica_req));
            deserialize_direccion_fisica_req(packet->payload, req, memoria_config->cantidad_niveles);

            log_debug(logger, "GET_FRAME: PID %d", req->PID);



            proceso_memoria_t* proceso = buscar_proceso(req->PID);
            if (!proceso) {
                log_error(logger, "GET_FRAME: Proceso con PID %d no encontrado", req->PID);
                send_packet(cliente_socket, create_packet(MEMORIA_ERROR, 0, NULL, NULL));
                free_direccion_fisica_req(req);
                break;
            }

            // INCREMENTAR MÉTRICA DE ACCESOS A TABLAS DE PÁGINAS
            // Se incrementa por la cantidad de niveles que se recorren
            if (proceso->metricas) {
                proceso->metricas->accesos_tablas_paginas += memoria_config->cantidad_niveles;
            }

            tabla_pagina_t* tabla_actual = proceso->tabla_raiz;
            int frame = -1;

            for (int nivel = 0; nivel < memoria_config->cantidad_niveles - 1; nivel++) {
                unsigned int entrada = req->entrada_nivel[nivel];

                if (entrada >= memoria_config->entradas_por_tabla) {
                    log_error(logger, "GET_FRAME: Entrada %u fuera de rango en nivel %d para PID %d",
                             entrada, nivel, req->PID);
                    send_packet(cliente_socket, create_packet(MEMORIA_ERROR, 0, NULL, NULL));
                    free_direccion_fisica_req(req);
                    goto end_case;
                }

                if (tabla_actual->entradas[entrada] == NULL) {
                    log_error(logger, "GET_FRAME: Entrada %u es NULL en nivel %d para PID %d",
                             entrada, nivel, req->PID);
                    send_packet(cliente_socket, create_packet(MEMORIA_ERROR, 0, NULL, NULL));
                    free_direccion_fisica_req(req);
                    goto end_case;
                }

                tabla_actual = (tabla_pagina_t*)tabla_actual->entradas[entrada];
            }

            // Ultimo nivel
            if (tabla_actual) {
                unsigned int entrada_final = req->entrada_nivel[memoria_config->cantidad_niveles - 1];

                if (entrada_final < memoria_config->entradas_por_tabla &&
                    tabla_actual->entradas[entrada_final] != NULL) {

                    pagina_t* pagina = (pagina_t*)tabla_actual->entradas[entrada_final];
                    frame = pagina->frame;

                    //TODO: Cambiar a solo devolver el frame
                    t_direccion_fisica direccion_fisica;
                    direccion_fisica.frame = frame;
                    direccion_fisica.desplazamiento = 0;

                    send_packet(cliente_socket, create_packet(FRAME_RESPONSE, sizeof(t_direccion_fisica), &direccion_fisica, serialize_direccion_fisica));
                    log_debug(logger, "GET_FRAME: Enviado frame %d para PID %d", frame, req->PID);
                } else {
                    log_error(logger, "GET_FRAME: Entrada final %u inválida o NULL para PID %d",
                             entrada_final, req->PID);
                    send_packet(cliente_socket, create_packet(MEMORIA_ERROR, 0, NULL, NULL));
                }
            }

            free_direccion_fisica_req(req);
            end_case:
            break;
        }
        // READ
        case READ:
        {
            t_read_cpu_req *req = malloc(sizeof(t_read_cpu_req));
            deserialize_read_cpu_req(packet->payload, req);

            proceso_memoria_t *proceso = buscar_proceso(req->PID);
            if (proceso == NULL)
            {
                log_error(logger, "READ: Proceso con PID %d no encontrado", req->PID);
                free(req);
                send_packet(cliente_socket, create_packet(MEMORIA_ERROR, 0, NULL, NULL));
                break;
            }

            // INCREMENTAR MÉTRICA DE LECTURAS DE MEMORIA
            if (proceso->metricas) {
                proceso->metricas->lecturas_memoria++;
            }

            // Leer el espacio de usuario
            void *buffer = malloc(req->cantidad + 1); // +1 para el terminador nulo
            if (!read_espacio_usuario(req->frame, req->desplazamiento, buffer, req->cantidad))
            {
                log_error(logger, "READ: Error al leer espacio de usuario para PID %d", req->PID);
                free(buffer);
                free(req);
                send_packet(cliente_socket, create_packet(MEMORIA_ERROR, 0, NULL, NULL));
                break;
            }

            // Asegurar que el buffer esté terminado en nulo
            ((char *)buffer)[req->cantidad] = '\0';

            // Log mínimo obligatorio: Lectura en espacio de usuario
            size_t direccion_fisica = req->frame * memoria_config->tam_pagina + req->desplazamiento;
            log_info(logger, "## PID: %d - Lectura - Dir. Física: %zu - Tamaño: %zu", req->PID, direccion_fisica, req->cantidad);

            // Enviar el buffer leído
            send_packet(cliente_socket, create_packet(READ_RESPONSE, req->cantidad + 1, buffer, NULL));
            log_debug(logger, "READ: Enviado %zu bytes leídos para PID %d", req->cantidad, req->PID);

            free(buffer);
            free(req);
            break;
        }

        // WRITE
        case WRITE:
        {
            t_write_req req;
            deserialize_write_req(packet->payload, &req);

            proceso_memoria_t *proceso = buscar_proceso(req.PID);

            // INCREMENTAR MÉTRICA DE ESCRITURAS DE MEMORIA
            if (proceso && proceso->metricas) {
                proceso->metricas->escrituras_memoria++;
            }

            // Log mínimo obligatorio: Escritura en espacio de usuario
            size_t direccion_fisica = req.frame * memoria_config->tam_pagina + req.desplazamiento;
            log_info(logger, "## PID: %d - Escritura - Dir. Física: %zu - Tamaño: %zu", req.PID, direccion_fisica, req.cantidad);

            bool ok = false;
            if (proceso && write_espacio_usuario(req.frame, req.desplazamiento, req.buffer, req.cantidad))
                ok = true;
            send_packet(cliente_socket, create_packet(WRITE_RES, sizeof(bool), &ok, NULL));
            free(req.buffer);
            break;
        }

        // READ_FRAME: Leo un frame completo
        case READ_FRAME:
        {
            t_read_frame_req req;
            deserialize_read_frame_req(packet->payload, &req);
            log_debug(logger, "READ_FRAME: PID %d, frame %d", req.PID, req.frame);
            proceso_memoria_t *proceso = buscar_proceso(req.PID);
            if (proceso == NULL)
            {
                log_error(logger, "READ_FRAME: Proceso con PID %d no encontrado", req.PID);
                send_packet(cliente_socket, create_packet(MEMORIA_ERROR, 0, NULL, NULL));
                free(packet->payload);
                free(packet);
                break;
            }

            // INCREMENTAR MÉTRICA DE LECTURAS DE MEMORIA
            if (proceso->metricas) {
                proceso->metricas->lecturas_memoria++;
            }

            // Leer el frame completo
            void *buffer = malloc(memoria_config->tam_pagina);
            if (!read_espacio_usuario(req.frame, 0, buffer, memoria_config->tam_pagina))
            {
                log_error(logger, "READ_FRAME: Error al leer el frame %d para PID %d", req.frame, req.PID);
                free(buffer);
                send_packet(cliente_socket, create_packet(MEMORIA_ERROR, 0, NULL, NULL));
                free(packet->payload);
                free(packet);
                break;
            }


            // Enviar el frame leído
            send_packet(cliente_socket, create_packet(READ_RESPONSE, memoria_config->tam_pagina, buffer, NULL));
            log_debug(logger, "READ_FRAME: Enviado frame %d para PID %d", req.frame, req.PID);
            free(buffer);
            free(packet->payload);
            free(packet);
            break;
        }

        // WRITE_FRAME
        case WRITE_FRAME:
        {
            t_write_frame_req req;
            deserialize_write_frame_req(packet->payload, &req);

            log_debug(logger, "WRITE_FRAME recibido: PID %d, frame %d, cantidad %zu",
                     req.PID, req.frame, req.cantidad);

            actualizar_pagina_completa(req.frame, req.buffer);

            // Incrementar métrica de escrituras en memoria
            proceso_memoria_t* proceso = buscar_proceso(req.PID);
            if (proceso != NULL && proceso->metricas != NULL) {
                proceso->metricas->escrituras_memoria++;
            }

            bool ok = true;
            send_packet(cliente_socket, create_packet(WRITE_FRAME, sizeof(bool), &ok, NULL));
            free(req.buffer);
            break;
        }
        case MEMORY_CONFIG_REQUEST:
        {
            // Enviar la configuración de memoria al cliente
            t_mem_conf_res *res = malloc(sizeof(t_mem_conf_res));
            res->tam_pagina = memoria_config->tam_pagina;
            res->cantidad_niveles = memoria_config->cantidad_niveles;
            res->cant_entradas_tabla = memoria_config->entradas_por_tabla;
            size_t payload_size;
            char *payload;
            serialize_mem_conf_res(res, &payload, &payload_size);
            send_packet(cliente_socket, create_packet(MEMORY_CONFIG_RESPONSE, payload_size, payload, NULL));
            free(payload);
            free(res);
            break;
        }
        case SYS_DUMP_MEMORY:
        {
            t_dump_memory_req* req = malloc(sizeof(t_dump_memory_req));
            deserialize_dump_memory_req(packet->payload, req);

            // Log mínimo obligatorio: Memory Dump
            log_info(logger, "## PID: %d - Memory Dump solicitado", req->PID);

            if (memory_dump_proceso_por_PID(req->PID)) {
                log_debug(logger, "Dump de memoria creado exitosamente para PID %d", req->PID);
                send_packet(cliente_socket, create_packet(MEMORIA_OK, 0, NULL, NULL));
            } else {
                log_error(logger, "Error al crear dump de memoria para PID %d", req->PID);
                send_packet(cliente_socket, create_packet(MEMORIA_ERROR, 0, NULL, NULL));
            }

            free(req);
            free(packet);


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
    int cliente_socket = esperar_cliente(server_name, sockets->memoriaSocket);

    // Si se estableció una nueva conexión, creamos un nuevo hilo para procesarla
    if (cliente_socket != -1)
    {
        // Log mínimo obligatorio: Conexión de Kernel
        log_info(logger, "## Kernel Conectado - FD del socket: %d", cliente_socket);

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
    disconnectServer(sockets->memoriaSocket);
    log_debug(logger, "Terminado el Servidor Memoria");
    //log_destroy(logger);
    return;
}
