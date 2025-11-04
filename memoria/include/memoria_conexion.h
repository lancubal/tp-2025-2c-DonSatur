#ifndef MEMORIA_CONEXION_H
#define MEMORIA_CONEXION_H

#include "memoria_config.h"
#include "memoria_instrucciones.h"
#include "memoria_estructuras.h"
#include <utils/cliente_servidor.h>
#include <utils/protocol.h>
#include <utils/cliente_servidor.h>
#include <utils/module_tads.h>

extern char* instrucciones[];

void iniciarConexiones();
int server_escuchar(char* server_name);
void procesar_conexion(void* void_args);
void fin_conexion();
// void cerrar_memoria_sig(sig_t s);

#endif //MEMORIA_CONEXION_H
