#include "storage_config.h"
#include "storage_conexion.h"
#include "storage_utils.h"
#include "storage_filesystem.h"
#include "storage_errors.h"
#include <utils/config.h>
#include <utils/logger.h>
#include <pthread.h>
#include <stdlib.h>
#include <commons/collections/list.h>
#include <string.h>

// Variables globales
t_log *logger = NULL;
storage_config_t *storage_config = NULL;

// PARA QUE FUNCIONE EL MODULO STORAGE TIENE QUE EXISTIR EL DIRECTORIO DE MONTAJE Y EL ARCHIVO superblock.config
int main(int argc, char* argv[])
{
    // Verificar parámetros
    if (argc != 2) {
        printf("Uso: %s <archivo_configuracion>\n", argv[0]);
        printf("Ejemplo: %s storage.config\n", argv[0]);
        exit(EXIT_FAILURE);
    }

    // Cargar la configuracion
    storage_config = cargar_configuracion_storage(argv[1]);

    // Iniciar el logger
    t_log_level log_level = log_level_from_string(storage_config->log_level);
    logger = crear_logger_con_nombre_y_nivel("storage.log", log_level);
    log_debug(logger, "Iniciando módulo storage");
    log_debug(logger, "Configuración storage cargada correctamente");

    // Inicializar o cargar estructuras del FS según fresh_start
    if (storage_config->fresh_start) {
        log_debug(logger, "Inicializando File System (FRESH_START)");
        inicializar_estructuras_fs();
    } else {
        log_debug(logger, "Cargando estructuras existentes del File System");
        cargar_estructuras_fs();
    }

    log_info(logger, "Estructuras FS inicializadas correctamente");


    // Iniciar servidor y aceptar conexiones
    iniciarConexiones();
    while(server_escuchar("Servidor Storage"));


    // EJECUTAR PRUEBAS COMPLETAS DEL MÓDULO STORAGE
    //ejecutar_pruebas_storage();

    log_info(logger, "Finalizando módulo storage");

    // Liberar estructuras del FS
    liberar_estructuras_fs();

    fin_conexion();

    return 0;
}
