#ifndef MEMORIA_SERVER_H
#define MEMORIA_SERVER_H

#include <memoria_config.h>
#include <utils/logger.h>
#include <utils/cliente_servidor.h>
#include <pthread.h>
#include <stdlib.h>
#include <stdio.h>

void iniciar_servidor_memoria();
void * atender_cliente_memoria(void * cliente_socket);

#endif // MEMORIA_SERVER_H
