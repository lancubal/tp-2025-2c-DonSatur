#include <worker_config.h>
#include "worker_conexion.h"
#include "ciclo_de_instruccion.h"
#include "worker_struct.h"
#include <utils/config.h>
#include <utils/logger.h>
#include <pthread.h>
#include <stdlib.h>
#include <stdio.h>
#include <commons/collections/list.h>

// Variables globales
t_log *logger = NULL;
worker_config_t *worker_config = NULL;
char *worker_id = NULL;
t_worker_query_execution* query_actual = NULL;

int main(int argc, char *argv[])
{
    // Verificar que se hayan pasado los parámetros correctos
    if (argc != 3) {
        printf("Uso: %s [archivo_config] [ID Worker]\n", argv[0]);
        printf("Ejemplo: %s worker.config WORKER_01\n", argv[0]);
        exit(EXIT_FAILURE);
    }

    // Obtener los parámetros de línea de comandos
    char *archivo_config = argv[1];
    worker_id = argv[2];

    // Cargar la configuracion
    worker_config = cargar_configuracion_worker(archivo_config);
    if (worker_config == NULL) {
        printf("Error: No se pudo cargar la configuración desde %s\n", archivo_config);
        exit(EXIT_FAILURE);
    }

    // Iniciar el logger
    char log_filename[64];
    snprintf(log_filename, sizeof(log_filename), "worker_%s.log", worker_id);
    t_log_level log_level = log_level_from_string(worker_config->log_level);
    logger = crear_logger_con_nombre_y_nivel(log_filename, log_level);

    log_info(logger, "=== INICIANDO WORKER %s ===", worker_id);
    log_debug(logger, "Archivo de configuración: %s", archivo_config);
    log_debug(logger, "Worker ID: %s", worker_id);
    log_debug(logger, "Master: %s:%s", worker_config->ip_master, worker_config->puerto_master);
    log_debug(logger, "Storage: %s:%s", worker_config->ip_storage, worker_config->puerto_storage);
    log_debug(logger, "Tamaño de memoria: %d KB", worker_config->tam_memoria);
    log_debug(logger, "Retardo de memoria: %d ms", worker_config->retardo_memoria);
    log_debug(logger, "Algoritmo de reemplazo: %s", worker_config->algoritmo_reemplazo);
    log_debug(logger, "Path queries: %s", worker_config->path_queries);

    // Primero iniciar conexiones con Storage y Master para obtener el block_size
    iniciarConexiones();

    // Después inicializar memoria interna
    inicializar_memoria();

    // Finalmente iniciar los threads y procesar queries
    iniciarThreads();

    log_info(logger, "=== FINALIZANDO WORKER %s ===", worker_id);

    // Finalizar componentes
    finalizar_memoria();
    fin_conexion();

    // Liberar recursos
    liberar_configuracion_worker(worker_config);
    log_destroy(logger);

    /* // Pruebas básicas de crear, escribir y leer file tags en memoria
    log_info(logger, "=== PRUEBAS: crear, escribir y leer file tags ===");

    // --- PRUEBAS CON MÚLTIPLES FILETAGS ---
    char *file_path1 = "testfile";
    char *file_tag1 = "testtag";
    filesTag_memoria_t* ft1 = inicializar_filetag(file_path1, file_tag1, 100);

    char *file_path2 = "datafile";
    char *file_tag2 = "datatag";
    filesTag_memoria_t* ft2 = inicializar_filetag(file_path2, file_tag2, 200);

    char *file_path3 = "logfile";
    char *file_tag3 = "logtag";
    filesTag_memoria_t* ft3 = inicializar_filetag(file_path3, file_tag3, 128);

    filesTag_memoria_t* filetags[] = {ft1, ft2, ft3};
    char* payloads[] = {
        "LINEA_1\nLINEA_2\nLINEA_3\nLINEA_4\n",
        "DATA_A\nDATA_B\nDATA_C\n",
        "LOG_A\nLOG_B\n"
    };
    int num_filetags = 3;

    for (int i = 0; i < num_filetags; i++) {
        if (filetags[i] == NULL) {
            log_error(logger, "FALLO: inicializar_filetag #%d", i+1);
            continue;
        } else {
            log_info(logger, "OK: inicializar_filetag #%d (%s, %s)", i+1, filetags[i]->file, filetags[i]->tag);
        }
        mostrar_estado_bitmap();
        mostrar_filetags_en_memoria();
        mostrar_tabla_paginas_filetag(filetags[i]);

        // Escritura inicial
        size_t len = strlen(payloads[i]);
        escribir(filetags[i], 0, payloads[i], len);
        log_info(logger, "OK: escribir_file_tag #%d (%s, offset=0, %zu bytes)", i+1, filetags[i]->file, len);

        mostrar_estado_bitmap();
        mostrar_filetags_en_memoria();
        mostrar_tabla_paginas_filetag(filetags[i]);

        // Lectura
        char buf[64] = {0};
        leer(filetags[i], 0, buf, sizeof(buf) - 1);
        log_info(logger, "OK: lectura #%d (%zu bytes):\n%s", i+1, len, buf);
        mostrar_estado_bitmap();
        mostrar_filetags_en_memoria();
        mostrar_tabla_paginas_filetag(filetags[i]);
    }

    log_info(logger, "=== FIN PRUEBAS FILE TAGS ===");

    // Finalización de componentes y liberación de recursos
    finalizar_memoria();
    liberar_configuracion_worker(worker_config);
    log_info(logger, "=== FINALIZANDO WORKER %s ===", worker_id);
    log_destroy(logger); */

    return 0;
}
