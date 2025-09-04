#ifndef CLIENT_H
#define CLIENT_H

#include<unistd.h>
#include<netdb.h>
#include <pthread.h>
#include <errno.h>
#include <utils/logger.h>
#include <string.h>
typedef struct {
    int memoriaSocket;
    int kernelSocket;
    int socketCPU;
    int interruptSocket;
    int dispatchSocket;
} socketsT;

int connectToServer(char*, char*);
void disconnectClient(int);
extern socketsT* sockets;

#endif //CLIENT_H
