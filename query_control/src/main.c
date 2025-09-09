#include <query_config.h>
#include "query_conexion.h"
#include <utils/config.h>
#include <utils/logger.h>
#include <pthread.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <commons/collections/list.h>

// Variables globales
t_log *logger = NULL;
query_config_t *query_config = NULL;
char *archivo_query = NULL;
int prioridad = 0;

// Función auxiliar para inicializar el logger
void inicializar_logger(char* archivo_query, t_log_level log_level) {
    char* nombre_archivo = string_new();
    char* nombre_logger = string_new();

    // Extraer solo el nombre del archivo sin la ruta
    char* nombre_query_solo = strrchr(archivo_query, '/');
    if (nombre_query_solo != NULL) {
        nombre_query_solo++; // Saltar la barra '/'
    } else {
        nombre_query_solo = archivo_query; // No hay barra, usar el nombre completo
    }

    string_append(&nombre_logger, "QueryControl-");
    string_append(&nombre_logger, nombre_query_solo);

    // Crear ruta completa del archivo de log en el directorio actual
    string_append(&nombre_archivo, nombre_logger);
    string_append(&nombre_archivo, ".log");

    logger = log_create(nombre_archivo, nombre_logger, true, log_level);

    free(nombre_archivo);
    free(nombre_logger);
}

int main(int argc, char *argv[])
{
    // Verificar que se hayan pasado los parámetros correctos
    if (argc != 4) {
        printf("Uso: %s [archivo_config] [archivo_query] [prioridad]\n", argv[0]);
        printf("Ejemplo: %s query.config unaQuery 5\n", argv[0]);
        exit(EXIT_FAILURE);
    }

    // Obtener los parámetros de línea de comandos
    char *archivo_config = argv[1];
    archivo_query = argv[2];
    prioridad = atoi(argv[3]);

    // Validar que la prioridad sea un número válido >= 0
    if (prioridad < 0) {
        printf("Error: La prioridad debe ser un número mayor o igual a 0\n");
        exit(EXIT_FAILURE);
    }

    // Cargar la configuracion
    query_config = cargar_configuracion_query(archivo_config);
    if (query_config == NULL) {
        printf("Error: No se pudo cargar la configuración desde %s\n", archivo_config);
        exit(EXIT_FAILURE);
    }

    // Iniciar el logger
    char log_filename[64];
    snprintf(log_filename, sizeof(log_filename), "worker_%s.log", archivo_query);
    t_log_level log_level = log_level_from_string(query_config->log_level);
    logger = crear_logger_con_nombre_y_nivel(log_filename, log_level);

    log_info(logger, "=== INICIANDO QUERY CONTROL ===");
    log_debug(logger, "Archivo de configuración: %s", archivo_config);
    log_debug(logger, "Archivo de query: %s", archivo_query);
    log_debug(logger, "Prioridad: %d", prioridad);
    log_debug(logger, "Master: %s:%s", query_config->ip_master, query_config->puerto_master);
    log_debug(logger, "Configuración Query Control cargada correctamente");

    iniciarConexiones();

    log_info(logger, "=== FINALIZANDO QUERY CONTROL ===");
    fin_conexion();

    // Liberar recursos
    liberar_configuracion_query(query_config);

    return 0;
}
