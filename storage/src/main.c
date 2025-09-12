#include "storage_config.h"
#include "storage_conexion.h"
#include <utils/config.h>
#include <utils/logger.h>
#include <pthread.h>
#include <stdlib.h>
#include <commons/collections/list.h>

// Variables globales
t_log *logger = NULL;
storage_config_t *storage_config = NULL;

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
    logger = crear_logger_con_nivel(log_level);
    log_debug(logger, "Iniciando módulo storage");
    log_debug(logger, "Configuración storage cargada correctamente");

    iniciarConexiones();

    while(server_escuchar("Servidor Storage"));

    log_debug(logger, "Finalizando módulo storage");
    fin_conexion();
}
