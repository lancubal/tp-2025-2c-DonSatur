#include "storage_utils.h"
#include "storage_filesystem.h"
#include <commons/string.h>
#include <commons/log.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#include <errno.h>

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

    // Crear estructuras en memoria
    int fs_size = 1024; // TODO: Obtener de configuración
    int block_size = 64; // TODO: Obtener de configuración
    
    // Crear superblock en memoria
    fs_superblock = crear_superblock(fs_size, block_size);
    if (!fs_superblock) {
        log_error(logger, "Error al crear superblock en memoria");
        exit(EXIT_FAILURE);
    }
    
    // Guardar superblock en archivo
    if (!guardar_superblock_en_archivo(superblock_path)) {
        log_error(logger, "Error al guardar superblock.config");
        exit(EXIT_FAILURE);
    }
    log_info(logger, "Archivo superblock.config creado correctamente");

    // Crear bitmap en memoria
    fs_bitmap = crear_bitmap(fs_superblock->total_blocks);
    if (!fs_bitmap) {
        log_error(logger, "Error al crear bitmap en memoria");
        exit(EXIT_FAILURE);
    }
    
    // Guardar bitmap en archivo
    if (!guardar_bitmap_en_archivo(bitmap_path)) {
        log_error(logger, "Error al guardar bitmap.bin");
        exit(EXIT_FAILURE);
    }
    log_info(logger, "Archivo bitmap.bin creado con %d bloques (%d bytes)", 
             fs_bitmap->total_bits, fs_bitmap->size_bytes);

    // Crear índice de hash en memoria
    fs_hash_index = crear_hash_index();
    if (!fs_hash_index) {
        log_error(logger, "Error al crear índice de hash en memoria");
        exit(EXIT_FAILURE);
    }
    
    // Guardar índice de hash en archivo (vacío inicialmente)
    if (!guardar_hash_index_en_archivo(hashindex_path)) {
        log_error(logger, "Error al guardar blocks_hash_index.config");
        exit(EXIT_FAILURE);
    }
    log_info(logger, "Archivo blocks_hash_index.config creado correctamente");

    // Crear directorios nativos si no existen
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
    } else {
        log_info(logger, "Directorio physical_blocks creado correctamente");
    }
    
    status = mkdir(files_dir, 0777);
    if (status != 0 && errno != EEXIST) {
        log_error(logger, "No se pudo crear el directorio %s", files_dir);
        exit(EXIT_FAILURE);
    } else {
        log_info(logger, "Directorio files creado correctamente");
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
    // Obtiene el path raíz desde la configuración
    const char* root = storage_config->punto_montaje;

    // Paths de archivos y directorios requeridos
    char* superblock_path = string_from_format("%s/superblock.config", root);
    char* bitmap_path = string_from_format("%s/bitmap.bin", root);
    char* hashindex_path = string_from_format("%s/blocks_hash_index.config", root);
    char* physical_blocks_dir = string_from_format("%s/physical_blocks", root);
    char* files_dir = string_from_format("%s/files", root);

    if (!superblock_path || !bitmap_path || !hashindex_path || !physical_blocks_dir || !files_dir) {
        log_error(logger, "Error al asignar memoria para los paths");
        exit(EXIT_FAILURE);
    }

    // Verificar existencia del directorio raíz
    struct stat st;
    if (stat(root, &st) != 0 || !S_ISDIR(st.st_mode)) {
        log_error(logger, "El directorio raíz del FS no existe: %s", root);
        exit(EXIT_FAILURE);
    }

    // Verificar existencia de archivos requeridos
    if (access(superblock_path, F_OK) != 0) {
        log_error(logger, "Archivo superblock.config no encontrado: %s", superblock_path);
        exit(EXIT_FAILURE);
    }

    if (access(bitmap_path, F_OK) != 0) {
        log_error(logger, "Archivo bitmap.bin no encontrado: %s", bitmap_path);
        exit(EXIT_FAILURE);
    }

    if (access(hashindex_path, F_OK) != 0) {
        log_error(logger, "Archivo blocks_hash_index.config no encontrado: %s", hashindex_path);
        exit(EXIT_FAILURE);
    }

    // Verificar existencia de directorios requeridos
    if (stat(physical_blocks_dir, &st) != 0 || !S_ISDIR(st.st_mode)) {
        log_error(logger, "Directorio physical_blocks no encontrado: %s", physical_blocks_dir);
        exit(EXIT_FAILURE);
    }

    if (stat(files_dir, &st) != 0 || !S_ISDIR(st.st_mode)) {
        log_error(logger, "Directorio files no encontrado: %s", files_dir);
        exit(EXIT_FAILURE);
    }

    // Cargar superblock en memoria
    if (!cargar_superblock_desde_archivo(superblock_path)) {
        log_error(logger, "Error al cargar superblock desde archivo");
        exit(EXIT_FAILURE);
    }
    log_info(logger, "Superblock cargado: FS_SIZE=%d, BLOCK_SIZE=%d, TOTAL_BLOCKS=%d",
             fs_superblock->fs_size, fs_superblock->block_size, fs_superblock->total_blocks);

    // Cargar bitmap en memoria
    if (!cargar_bitmap_desde_archivo(bitmap_path)) {
        log_error(logger, "Error al cargar bitmap desde archivo");
        exit(EXIT_FAILURE);
    }
    log_info(logger, "Bitmap cargado: %d bloques (%d bytes)", 
             fs_bitmap->total_bits, fs_bitmap->size_bytes);

    // Cargar índice de hash en memoria
    if (!cargar_hash_index_desde_archivo(hashindex_path)) {
        log_error(logger, "Error al cargar índice de hash desde archivo");
        exit(EXIT_FAILURE);
    }
    log_info(logger, "Índice de hash cargado correctamente");

    // Liberar memoria
    free(superblock_path);
    free(bitmap_path);
    free(hashindex_path);
    free(physical_blocks_dir);
    free(files_dir);

    log_info(logger, "Estructuras FS cargadas correctamente desde: %s", root);
}

void liberar_estructuras_fs() {
    if (fs_superblock) {
        liberar_superblock(fs_superblock);
        fs_superblock = NULL;
    }
    
    if (fs_bitmap) {
        liberar_bitmap(fs_bitmap);
        fs_bitmap = NULL;
    }
    
    if (fs_hash_index) {
        liberar_hash_index(fs_hash_index);
        fs_hash_index = NULL;
    }
}