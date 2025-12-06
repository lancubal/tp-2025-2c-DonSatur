#include "storage_utils.h"

// Función auxiliar para eliminar recursivamente un directorio
bool eliminar_directorio_recursivo(const char* path) {
    if (!path) return false;

    DIR* dir = opendir(path);
    if (!dir) {
        // Si no existe, consideramos que es exitoso
        return true;
    }

    struct dirent* entry;
    bool success = true;

    while ((entry = readdir(dir)) != NULL) {
        // Saltar . y ..
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
            continue;
        }

        char* full_path = string_from_format("%s/%s", path, entry->d_name);
        if (!full_path) {
            success = false;
            continue;
        }

        struct stat st;
        if (stat(full_path, &st) == 0) {
            if (S_ISDIR(st.st_mode)) {
                // Es un directorio, eliminar recursivamente
                if (!eliminar_directorio_recursivo(full_path)) {
                    success = false;
                }
            } else {
                // Es un archivo, eliminarlo
                if (remove(full_path) != 0) {
                    log_warning(logger, "No se pudo eliminar archivo: %s", full_path);
                    success = false;
                }
            }
        }

        free(full_path);
    }

    closedir(dir);

    // Eliminar el directorio vacío
    if (rmdir(path) != 0) {
        log_warning(logger, "No se pudo eliminar directorio: %s", path);
        success = false;
    }

    return success;
}

// Función auxiliar para limpiar todo el directorio del FS excepto superblock.config
bool limpiar_directorio_fs(const char* root_path) {
    if (!root_path) return false;

    DIR* dir = opendir(root_path);
    if (!dir) {
        // Si no existe, crear el directorio
        return mkdir(root_path, 0777) == 0;
    }

    struct dirent* entry;
    bool success = true;

    log_debug(logger, "Limpiando directorio: %s", root_path);

    while ((entry = readdir(dir)) != NULL) {
        // Saltar . y ..
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
            continue;
        }

        // PRESERVAR superblock.config
        if (strcmp(entry->d_name, "superblock.config") == 0) {
            log_debug(logger, "Preservando: %s", entry->d_name);
            continue;
        }

        char* full_path = string_from_format("%s/%s", root_path, entry->d_name);
        if (!full_path) {
            success = false;
            continue;
        }

        struct stat st;
        if (stat(full_path, &st) == 0) {
            if (S_ISDIR(st.st_mode)) {
                // Es un directorio, eliminar recursivamente
                if (eliminar_directorio_recursivo(full_path)) {
                    log_debug(logger, "Directorio eliminado: %s", entry->d_name);
                } else {
                    log_warning(logger, "Error al eliminar directorio: %s", entry->d_name);
                    success = false;
                }
            } else {
                // Es un archivo, eliminarlo
                if (remove(full_path) == 0) {
                    log_debug(logger, "Archivo eliminado: %s", entry->d_name);
                } else {
                    log_warning(logger, "Error al eliminar archivo: %s", entry->d_name);
                    success = false;
                }
            }
        }

        free(full_path);
    }

    closedir(dir);
    return success;
}

void inicializar_estructuras_fs() {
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

    log_debug(logger, "Iniciando formateo del FS (FRESH_START=TRUE)");

    // PASO 1: Limpiar completamente el directorio del FS (excepto superblock.config)
    log_debug(logger, "Limpiando directorio del FS (preservando superblock.config)");

    if (!limpiar_directorio_fs(root)) {
        log_warning(logger, "Hubo problemas al limpiar el directorio del FS, continuando...");
    }

    // PASO 2: Crear directorio raíz si no existe
    mkdir(root, 0777);

    // PASO 3: Crear estructuras en memoria a partir del superblock.config
    // Verificar que existe superblock.config
    if (access(superblock_path, F_OK) != 0) {
        log_error(logger, "Archivo superblock.config no encontrado. Es requerido para FRESH_START.");
        exit(EXIT_FAILURE);
    }

    // Cargar superblock desde archivo
    if (!cargar_superblock_desde_archivo(superblock_path)) {
        log_error(logger, "Error al cargar superblock.config");
        exit(EXIT_FAILURE);
    }
    log_debug(logger, "Superblock cargado: FS_SIZE=%d, BLOCK_SIZE=%d, TOTAL_BLOCKS=%d",
             fs_superblock->fs_size, fs_superblock->block_size, fs_superblock->total_blocks);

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
    log_debug(logger, "Archivo bitmap.bin creado con %d bloques (%zu bytes)",
             fs_bitmap->total_blocks, fs_bitmap->file_size);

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
    log_debug(logger, "Archivo blocks_hash_index.config creado correctamente");

    // Crear directorios nativos si no existen
    int status;

    status = mkdir(physical_blocks_dir, 0777);
    if (status != 0 && errno != EEXIST) {
        log_error(logger, "No se pudo crear el directorio %s", physical_blocks_dir);
        exit(EXIT_FAILURE);
    } else {
        log_debug(logger, "Directorio physical_blocks creado correctamente");
    }

    status = mkdir(files_dir, 0777);
    if (status != 0 && errno != EEXIST) {
        log_error(logger, "No se pudo crear el directorio %s", files_dir);
        exit(EXIT_FAILURE);
    } else {
        log_debug(logger, "Directorio files creado correctamente");
    }

    // PASO 4: Crear archivo inicial "initial_file" con tag "BASE"
    log_debug(logger, "Creando archivo inicial: initial_file:BASE");

    // Crear directorio del file y tag
    if (!crear_file("initial_file")) {
        log_error(logger, "Error al crear directorio para initial_file");
        exit(EXIT_FAILURE);
    }

    if (!crear_tag("initial_file", "BASE")) {
        log_error(logger, "Error al crear tag BASE para initial_file");
        exit(EXIT_FAILURE);
    }

    // Crear y guardar metadata inicial para el tag BASE
    tag_metadata_t* metadata_inicial = crear_tag_metadata(0, WORK_IN_PROGRESS);
    if (!metadata_inicial) {
        log_error(logger, "Error al crear metadata inicial para tag BASE");
        exit(EXIT_FAILURE);
    }

    if (!guardar_tag_metadata("initial_file", "BASE", metadata_inicial)) {
        log_error(logger, "Error al guardar metadata inicial para tag BASE");
        liberar_tag_metadata(metadata_inicial);
        exit(EXIT_FAILURE);
    }

    liberar_tag_metadata(metadata_inicial);

    // Crear contenido con ceros para bloques iniciales
    char* block_content = malloc(fs_superblock->block_size);
    if (!block_content) {
        log_error(logger, "Error al asignar memoria para contenido del bloque inicial");
        exit(EXIT_FAILURE);
    }

    memset(block_content, '0', fs_superblock->block_size);

    // Escribir el bloque físico 0 para initial_file
    if (!escribir_bloque_fisico(0, block_content, fs_superblock->block_size)) {
        log_error(logger, "Error al escribir bloque físico 0");
        free(block_content);
        exit(EXIT_FAILURE);
    }

    // Marcar bloque 0 como ocupado
    marcar_bloque_ocupado(0, 0);

    // Guardar bitmap actualizado en disco
    if (!guardar_bitmap_en_archivo(bitmap_path)) {
        log_error(logger, "Error al guardar bitmap actualizado después de marcar bloque 0");
        free(block_content);
        exit(EXIT_FAILURE);
    }

    // Agregar bloque al tag
    if (!agregar_bloque_a_tag("initial_file", "BASE", 0)) {
        log_error(logger, "Error al agregar bloque 0 al tag BASE");
        free(block_content);
        exit(EXIT_FAILURE);
    }

    char* hash_bloque_0 = calcular_hash_md5(block_content, fs_superblock->block_size);
    if (!hash_bloque_0) {
        log_warning(logger, "[INIT] No se pudo calcular hash del bloque 0");
    }

    // Actualizar metadata del tag como COMMITED
    tag_metadata_t* metadata;
    if (cargar_tag_metadata("initial_file", "BASE", &metadata)) {
        metadata->estado = COMMITED;
        guardar_tag_metadata("initial_file", "BASE", metadata);
        liberar_tag_metadata(metadata);
    }

    free(block_content);
    log_debug(logger, "Archivo inicial initial_file:BASE creado correctamente");

    // ========== CARGAR ESTRUCTURAS EN MEMORIA ==========

    // Verificar que este cargado el superblock
    if (!fs_superblock) {
        log_error(logger, "Error: superblock no está cargado en memoria");
        exit(EXIT_FAILURE);
    }

    // Cargar bitmap en memoria
    if (!cargar_bitmap_desde_archivo(bitmap_path)) {
        log_error(logger, "Error al cargar bitmap en memoria después de crearlo");
        exit(EXIT_FAILURE);
    }

    // Cargar índice de hash en memoria
    if (!cargar_hash_index_desde_archivo(hashindex_path)) {
        log_error(logger, "Error al cargar índice de hash en memoria después de crearlo");
        exit(EXIT_FAILURE);
    }

    // Agregar hash del bloque 0 al índice
    if (hash_bloque_0) {
        log_debug(logger, "[INIT] Agregando hash del bloque físico 0 (initial_file:BASE) al índice: %.16s...", hash_bloque_0);
        agregar_hash_entry(hash_bloque_0, 0);

        // Guardar el índice actualizado en disco
        if (!guardar_hash_index_en_archivo(hashindex_path)) {
            log_error(logger, "Error al guardar índice de hash actualizado después de agregar bloque 0");
        } else {
            log_debug(logger, "[INIT] Índice de hash guardado con hash del bloque 0");
        }

        free(hash_bloque_0);
    }

    log_debug(logger, "Estructuras FS cargadas en memoria correctamente");

    // Liberar memoria
    free(superblock_path);
    free(bitmap_path);
    free(hashindex_path);
    free(physical_blocks_dir);
    free(files_dir);

    log_debug(logger, "Estructuras FS inicializadas correctamente");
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
    log_debug(logger, "Superblock cargado: FS_SIZE=%d, BLOCK_SIZE=%d, TOTAL_BLOCKS=%d",
             fs_superblock->fs_size, fs_superblock->block_size, fs_superblock->total_blocks);

    // Cargar bitmap en memoria
    if (!cargar_bitmap_desde_archivo(bitmap_path)) {
        log_error(logger, "Error al cargar bitmap desde archivo");
        exit(EXIT_FAILURE);
    }
    log_debug(logger, "Bitmap cargado: %d bloques (%zu bytes)",
             fs_bitmap->total_blocks, fs_bitmap->file_size);

    // Cargar índice de hash en memoria
    if (!cargar_hash_index_desde_archivo(hashindex_path)) {
        log_error(logger, "Error al cargar índice de hash desde archivo");
        exit(EXIT_FAILURE);
    }
    log_debug(logger, "Índice de hash cargado correctamente");

    // Liberar memoria
    free(superblock_path);
    free(bitmap_path);
    free(hashindex_path);
    free(physical_blocks_dir);
    free(files_dir);

    log_debug(logger, "Estructuras FS cargadas correctamente desde: %s", root);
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
