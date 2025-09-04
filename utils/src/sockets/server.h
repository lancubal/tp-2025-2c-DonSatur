#ifndef SERVER_H
#define SERVER_H

#include<unistd.h>
#include<netdb.h>
#include <pthread.h>
#include <errno.h>
#include <utils/logger.h>
#include <string.h>

#define PUERTO "4444"

int startServer(char*);
int esperar_cliente(const char* , int );
int iniciarServerProceso(char*, char*);
void disconnectServer(int);

#endif //SERVER_H
