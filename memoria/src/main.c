#include <memoria_config.h>
#include <memoria_instrucciones.h>
#include <memoria_estructuras.h>
#include <memoria_swap.h>
#include <memoria_conexion.h>
#include <utils/config.h>
#include <utils/logger.h>
#include <pthread.h>
#include <stdlib.h>
#include <commons/collections/list.h>

// Variables globales
t_log * logger = NULL; // Logger global para el módulo de memoria
memoria_config_t * memoria_config = NULL; // Configuración de memoria
void* espacio_usuario = NULL; // Espacio de memoria destinado al usuario
swapfile_t* swapfile = NULL; // Estructura para manejar el archivo SWAP
t_list* procesos_en_memoria = NULL; // Lista global de procesos en memoria
t_list* instrucciones_en_memoria = NULL; // Lista global de instrucciones en memoria
socketsT* sockets = NULL;
pthread_mutex_t mutex_instrucciones_en_memoria = PTHREAD_MUTEX_INITIALIZER; // Mutex para proteger el acceso a instrucciones_en_memoria
pthread_mutex_t mutex_procesos_en_memoria = PTHREAD_MUTEX_INITIALIZER; // Mutex para proteger el acceso a procesos_en_memoria

int main(void) {
    // Cargar la configuracion
    memoria_config = cargar_configuracion_memoria("memoria.config");

    // Iniciar el logger
    t_log_level log_level = log_level_from_string(memoria_config->log_level);
    logger = crear_logger_con_nivel(log_level);
    log_debug(logger, "Iniciando módulo de memoria");
    log_debug(logger, "Configuración memoria cargada correctamente");

    instrucciones_en_memoria = list_create();
    inicializar_memoria_usuario();

    iniciarConexiones();

    while(server_escuchar("Servidor Memoria"));

    log_debug(logger, "Finalizando módulo de memoria");
    fin_conexion();
}
