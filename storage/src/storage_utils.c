#include "storage_utils.h"
#include <commons/string.h>
#include <commons/log.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/types.h>

void inicializar_estructuras_fs() {
    // Logger de ejemplo (puedes moverlo a global si lo usas en más funciones)
    t_log* logger = log_create("fs.log", "FS", true, LOG_LEVEL_INFO);

    // Obtiene el path raíz desde la configuración
    const char* root = storage_config->punto_montaje;

    // Paths de archivos y directorios requeridos usando commons/string
    char* superblock_path = string_from_format("%s/superblock.config", root);
    char* bitmap_path = string_from_format("%s/bitmap.bin", root);
    char* hashindex_path = string_from_format("%s/blocks_hash_index.config", root);
    char* physical_blocks_dir = string_from_format("%s/physical_blocks", root);
    char* files_dir = string_from_format("%s/files", root);

    if (!superblock_path || !bitmap_path || !hashindex_path || !physical_blocks_dir || !files_dir) {
        log_error(logger, "Error al asignar memoria para los paths");
        exit(EXIT_FAILURE);
    }

    // Crear directorio raíz si no existe
    #ifdef _WIN32
        _mkdir(root);
    #else
        mkdir(root, 0777);
    #endif

    // Crear archivos nativos si no existen
    FILE* f;
    f = fopen(superblock_path, "a"); if (f) fclose(f);
    f = fopen(bitmap_path, "a"); if (f) fclose(f);
    f = fopen(hashindex_path, "a"); if (f) fclose(f);

    // Crear directorios nativos si no existen
    // Crear directorios nativos si no existen, sin usar macros
    int status;

#ifdef _WIN32
    status = _mkdir(physical_blocks_dir);
    if (status != 0 && errno != EEXIST) {
        log_error(logger, "No se pudo crear el directorio %s", physical_blocks_dir);
        exit(EXIT_FAILURE);
    }
    status = _mkdir(files_dir);
    if (status != 0 && errno != EEXIST) {
        log_error(logger, "No se pudo crear el directorio %s", files_dir);
        exit(EXIT_FAILURE);
    }
#else
    status = mkdir(physical_blocks_dir, 0777);
    if (status != 0 && errno != EEXIST) {
        log_error(logger, "No se pudo crear el directorio %s", physical_blocks_dir);
        exit(EXIT_FAILURE);
    }
    status = mkdir(files_dir, 0777);
    if (status != 0 && errno != EEXIST) {
        log_error(logger, "No se pudo crear el directorio %s", files_dir);
        exit(EXIT_FAILURE);
    }
#endif

    // Liberar memoria
    free(superblock_path);
    free(bitmap_path);
    free(hashindex_path);
    free(physical_blocks_dir);
    free(files_dir);

    log_info(logger, "Estructuras FS inicializadas correctamente");
    log_destroy(logger);
}

void cargar_estructuras_fs() {
    // TODO: Implementar carga de estructuras existentes del File System
    printf("[STUB] Cargando estructuras existentes del FS...\n");
}