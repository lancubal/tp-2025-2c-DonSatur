#include "storage_filesystem.h"
#include "storage_config.h"
#include <commons/string.h>
#include <commons/log.h>
#include <commons/crypto.h>
#include <commons/config.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <dirent.h>

// Variables globales del FS
superblock_t* fs_superblock = NULL;
bitmap_t* fs_bitmap = NULL;
hash_index_t* fs_hash_index = NULL;

// ========== FUNCIONES DEL SUPERBLOCK ==========

superblock_t* crear_superblock(int fs_size, int block_size) {
    superblock_t* superblock = malloc(sizeof(superblock_t));
    if (!superblock) return NULL;

    superblock->fs_size = fs_size;
    superblock->block_size = block_size;
    superblock->total_blocks = fs_size / block_size;

    return superblock;
}

void liberar_superblock(superblock_t* superblock) {
    if (superblock) {
        free(superblock);
    }
}

bool cargar_superblock_desde_archivo(const char* path) {
    FILE* file = fopen(path, "r");
    if (!file) return false;

    int fs_size, block_size;
    if (fscanf(file, "FS_SIZE=%d\nBLOCK_SIZE=%d\n", &fs_size, &block_size) != 2) {
        fclose(file);
        return false;
    }

    fclose(file);

    // Liberar superblock anterior si existe
    if (fs_superblock) {
        liberar_superblock(fs_superblock);
    }

    fs_superblock = crear_superblock(fs_size, block_size);
    return fs_superblock != NULL;
}

// ========== FUNCIONES DEL BITMAP ==========

bitmap_t* crear_bitmap(int total_blocks) {
    bitmap_t* bitmap = malloc(sizeof(bitmap_t));
    if (!bitmap) return NULL;

    bitmap->total_blocks = total_blocks;
    bitmap->file_size = (total_blocks + 7) / 8; // Redondear hacia arriba
    bitmap->fd = -1;
    bitmap->mapped_memory = NULL;

    // Crear buffer en memoria para el bitarray (inicializado en ceros)
    void* buffer = calloc(bitmap->file_size, 1);
    if (!buffer) {
        free(bitmap);
        return NULL;
    }

    // Crear bitarray usando el buffer
    bitmap->bitarray = bitarray_create_with_mode(buffer, bitmap->file_size, LSB_FIRST);
    if (!bitmap->bitarray) {
        free(buffer);
        free(bitmap);
        return NULL;
    }

    bitmap->mapped_memory = buffer; // Guardar referencia para liberarlo después

    return bitmap;
}

void liberar_bitmap(bitmap_t* bitmap) {
    if (bitmap) {
        if (bitmap->bitarray) {
            bitarray_destroy(bitmap->bitarray);
        }
        if (bitmap->mapped_memory && bitmap->mapped_memory != MAP_FAILED) {
            munmap(bitmap->mapped_memory, bitmap->file_size);
        }
        if (bitmap->fd >= 0) {
            close(bitmap->fd);
        }
        free(bitmap);
    }
}

bool cargar_bitmap_desde_archivo(const char* path) {
    // Abrir archivo existente
    int fd = open(path, O_RDWR);
    if (fd == -1) return false;

    // Obtener tamaño del archivo
    struct stat file_stat;
    if (fstat(fd, &file_stat) == -1) {
        close(fd);
        return false;
    }

    size_t file_size = file_stat.st_size;
    if (file_size <= 0) {
        close(fd);
        return false;
    }

    // Mapear archivo en memoria
    void* mapped_memory = mmap(NULL, file_size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (mapped_memory == MAP_FAILED) {
        close(fd);
        return false;
    }

    // Liberar bitmap anterior si existe
    if (fs_bitmap) {
        liberar_bitmap(fs_bitmap);
    }

    fs_bitmap = malloc(sizeof(bitmap_t));
    if (!fs_bitmap) {
        munmap(mapped_memory, file_size);
        close(fd);
        return false;
    }

    fs_bitmap->fd = fd;
    fs_bitmap->mapped_memory = mapped_memory;
    fs_bitmap->file_size = file_size;
    fs_bitmap->total_blocks = file_size * 8;

    // Crear bitarray usando la memoria mapeada
    fs_bitmap->bitarray = bitarray_create_with_mode(mapped_memory, file_size, LSB_FIRST);
    if (!fs_bitmap->bitarray) {
        munmap(mapped_memory, file_size);
        close(fd);
        free(fs_bitmap);
        fs_bitmap = NULL;
        return false;
    }

    return true;
}

bool guardar_bitmap_en_archivo(const char* path) {
    if (!fs_bitmap || !fs_bitmap->bitarray) return false;

    // Si ya está mapeado con archivo (fd >= 0), sincronizar cambios
    if (fs_bitmap->fd >= 0 && fs_bitmap->mapped_memory && fs_bitmap->mapped_memory != MAP_FAILED) {
        return msync(fs_bitmap->mapped_memory, fs_bitmap->file_size, MS_SYNC) == 0;
    }

    // Caso: bitmap en memoria, necesitamos escribirlo a archivo
    FILE* file = fopen(path, "wb");
    if (!file) return false;

    // Escribir el contenido del bitarray al archivo
    // El bitarray internamente usa un buffer que podemos obtener
    void* bitmap_data = fs_bitmap->bitarray->bitarray; // Buffer interno del bitarray
    size_t written = fwrite(bitmap_data, 1, fs_bitmap->file_size, file);
    fclose(file);

    return written == fs_bitmap->file_size;
}

bool marcar_bloque_ocupado(int query_id, int block_number) {
    if (!fs_bitmap || !fs_bitmap->bitarray || block_number < 0 || block_number >= fs_bitmap->total_blocks) {
        return false;
    }

    bitarray_set_bit(fs_bitmap->bitarray, block_number);

    // Sincronizar cambios si está mapeado
    if (fs_bitmap->mapped_memory && fs_bitmap->mapped_memory != MAP_FAILED) {
        msync(fs_bitmap->mapped_memory, fs_bitmap->file_size, MS_ASYNC);
    }

    // Log obligatorio
    log_info(logger, "##%d - Bloque Físico Reservado - Número de Bloque: %d", query_id, block_number);

    return true;
}

bool marcar_bloque_libre(int query_id, int block_number) {
    if (!fs_bitmap || !fs_bitmap->bitarray || block_number < 0 || block_number >= fs_bitmap->total_blocks) {
        return false;
    }

    bitarray_clean_bit(fs_bitmap->bitarray, block_number);

    // Sincronizar cambios si está mapeado
    if (fs_bitmap->mapped_memory && fs_bitmap->mapped_memory != MAP_FAILED) {
        msync(fs_bitmap->mapped_memory, fs_bitmap->file_size, MS_ASYNC);
    }

    // Log obligatorio
    log_info(logger, "##%d - Bloque Físico Liberado - Número de Bloque: %d", query_id, block_number);

    return true;
}

bool esta_bloque_ocupado(int block_number) {
    if (!fs_bitmap || !fs_bitmap->bitarray || block_number < 0 || block_number >= fs_bitmap->total_blocks) {
        return false;
    }

    return bitarray_test_bit(fs_bitmap->bitarray, block_number);
}

int buscar_bloque_libre() {
    if (!fs_bitmap || !fs_bitmap->bitarray) {
        log_error(logger, "[BUSCAR BLOQUE LIBRE] Bitmap no inicializado");
        return -1;
    }

    log_debug(logger, "[BUSCAR BLOQUE LIBRE] Buscando entre %d bloques", fs_bitmap->total_blocks);

    for (int i = 0; i < fs_bitmap->total_blocks; i++) {
        if (!bitarray_test_bit(fs_bitmap->bitarray, i)) {
            log_debug(logger, "[BUSCAR BLOQUE LIBRE] Bloque libre encontrado: %d", i);
            return i;
        }
    }

    log_error(logger, "[BUSCAR BLOQUE LIBRE] No hay bloques libres");
    return -1; // No hay bloques libres
}

// ========== FUNCIONES DEL ÍNDICE DE HASH ==========

hash_index_t* crear_hash_index() {
    hash_index_t* index = malloc(sizeof(hash_index_t));
    if (!index) return NULL;

    index->hash_to_block = dictionary_create();
    index->block_to_hash = dictionary_create();

    if (!index->hash_to_block || !index->block_to_hash) {
        if (index->hash_to_block) dictionary_destroy(index->hash_to_block);
        if (index->block_to_hash) dictionary_destroy(index->block_to_hash);
        free(index);
        return NULL;
    }

    return index;
}

void liberar_hash_index(hash_index_t* index) {
    if (index) {
        if (index->hash_to_block) {
            dictionary_destroy_and_destroy_elements(index->hash_to_block, free);
        }
        if (index->block_to_hash) {
            dictionary_destroy_and_destroy_elements(index->block_to_hash, free);
        }
        free(index);
    }
}

bool cargar_hash_index_desde_archivo(const char* path) {
    FILE* file = fopen(path, "r");
    if (!file) return false;

    // Liberar índice anterior si existe
    if (fs_hash_index) {
        liberar_hash_index(fs_hash_index);
    }

    fs_hash_index = crear_hash_index();
    if (!fs_hash_index) {
        fclose(file);
        return false;
    }

    char line[256];
    while (fgets(line, sizeof(line), file)) {
        // Remover salto de línea
        line[strcspn(line, "\n")] = 0;

        // Formato esperado: "hash=blockXXXX"
        char* equals = strchr(line, '=');
        if (equals && strlen(line) > 0) {
            *equals = '\0';
            char* hash_md5 = line;
            char* block_name = equals + 1;

            // Extraer número de bloque de "blockXXXX"
            if (strncmp(block_name, "block", 5) == 0) {
                int block_number = atoi(block_name + 5);
                agregar_hash_entry(hash_md5, block_number);
            }
        }
    }

    fclose(file);
    return true;
}

bool guardar_hash_index_en_archivo(const char* path) {
    if (!fs_hash_index) return false;

    FILE* file = fopen(path, "w");
    if (!file) return false;

    // Iterar sobre todas las entradas hash->block y guardarlas
    void escribir_entrada(char* hash, void* block_ptr) {
        int block_number = *(int*)block_ptr;
        fprintf(file, "%s=block%04d\n", hash, block_number);
    }

    dictionary_iterator(fs_hash_index->hash_to_block, escribir_entrada);

    fclose(file);
    return true;
}

void agregar_hash_entry(const char* hash, int block_number) {
    if (!fs_hash_index || !hash) return;

    char* hash_copy = strdup(hash);
    int* block_ptr = malloc(sizeof(int));
    *block_ptr = block_number;

    char* block_str = string_from_format("%d", block_number);
    char* hash_copy2 = strdup(hash);

    dictionary_put(fs_hash_index->hash_to_block, hash_copy, block_ptr);
    dictionary_put(fs_hash_index->block_to_hash, block_str, hash_copy2);

    free(block_str);
}

int buscar_bloque_por_hash(const char* hash) {
    if (!fs_hash_index || !hash) return -1;

    int* block_ptr = dictionary_get(fs_hash_index->hash_to_block, (char*)hash);
    return block_ptr ? *block_ptr : -1;
}

char* buscar_hash_por_bloque(int block_number) {
    if (!fs_hash_index) return NULL;

    char* block_str = string_from_format("%d", block_number);
    char* hash = dictionary_get(fs_hash_index->block_to_hash, block_str);
    free(block_str);

    return hash ? strdup(hash) : NULL;
}

void eliminar_hash_entry(int block_number) {
    if (!fs_hash_index) return;

    char* block_str = string_from_format("%d", block_number);
    char* hash = dictionary_get(fs_hash_index->block_to_hash, block_str);

    if (hash) {
        dictionary_remove(fs_hash_index->hash_to_block, hash);
        dictionary_remove(fs_hash_index->block_to_hash, block_str);
    }

    free(block_str);
}

// ========== FUNCIONES AUXILIARES PARA MANEJO DE BLOQUES CON HASH ==========

char* calcular_hash_md5(const void* data, size_t size) {
    if (!data || size == 0) return NULL;

    // Usar la función crypto_md5 de commons
    return crypto_md5((char*)data, size);
}

int buscar_o_crear_bloque_por_contenido(int query_id, const void* data, size_t size) {
    if (!data || size == 0) {
        log_error(logger, "[BUSCAR O CREAR BLOQUE] Datos inválidos");
        return -1;
    }

    // Calcular hash del contenido
    char* hash = calcular_hash_md5(data, size);
    if (!hash) {
        log_error(logger, "[BUSCAR O CREAR BLOQUE] Error al calcular hash MD5");
        return -1;
    }

    log_debug(logger, "[BUSCAR O CREAR BLOQUE] Hash calculado: %s", hash);

    // Buscar si ya existe un bloque con este hash
    int existing_block = buscar_bloque_por_hash(hash);
    if (existing_block != -1) {
        log_debug(logger, "[BUSCAR O CREAR BLOQUE] Bloque existente encontrado: %d", existing_block);
        // Log obligatorio de deduplicación
        log_info(logger, "##%d - Bloque deduplicado - Hash: %s", query_id, hash);
        free(hash);
        return existing_block; // Reutilizar bloque existente (deduplicación)
    }

    // No existe, buscar un bloque libre
    int new_block = buscar_bloque_libre();
    if (new_block == -1) {
        log_error(logger, "[BUSCAR O CREAR BLOQUE] No hay bloques libres disponibles");
        free(hash);
        return -1; // No hay bloques libres
    }

    log_debug(logger, "[BUSCAR O CREAR BLOQUE] Bloque libre encontrado: %d", new_block);

    // Escribir el contenido al archivo físico
    if (!escribir_bloque_fisico(new_block, data, size)) {
        log_error(logger, "[BUSCAR O CREAR BLOQUE] Error al escribir bloque físico %d", new_block);
        free(hash);
        return -1; // Error al escribir
    }

    // Marcar el bloque como ocupado y agregar al índice de hash
    marcar_bloque_ocupado(query_id, new_block);
    agregar_hash_entry(hash, new_block);

    log_debug(logger, "[BUSCAR O CREAR BLOQUE] Bloque %d creado exitosamente", new_block);

    free(hash);
    return new_block;
}
bool verificar_integridad_bloque(int block_number, const void* data, size_t size) {
    if (!data || size == 0) return false;

    // Obtener el hash almacenado para este bloque
    char* stored_hash = buscar_hash_por_bloque(block_number);
    if (!stored_hash) return false;

    // Calcular hash del contenido actual
    char* current_hash = calcular_hash_md5(data, size);
    if (!current_hash) {
        free(stored_hash);
        return false;
    }

    // Comparar hashes
    bool integrity_ok = strcmp(stored_hash, current_hash) == 0;

    free(stored_hash);
    free(current_hash);

    return integrity_ok;
}

// ========== FUNCIONES PARA MANEJO DE BLOQUES FÍSICOS ==========

char* obtener_path_bloque_fisico(int block_number) {
    if (!fs_superblock || block_number < 0) return NULL;

    // Obtener el directorio raíz desde la configuración (necesitamos acceso a storage_config)
    extern storage_config_t* storage_config;
    if (!storage_config) return NULL;

    return string_from_format("%s/physical_blocks/block%04d.dat",
                             storage_config->punto_montaje, block_number);
}

bool crear_bloque_fisico(int block_number) {
    if (!fs_superblock || block_number < 0) return false;

    char* path = obtener_path_bloque_fisico(block_number);
    if (!path) return false;

    FILE* file = fopen(path, "wb");
    if (!file) {
        free(path);
        return false;
    }

    // Crear archivo del tamaño de bloque definido en superbloque
    char* zero_data = calloc(fs_superblock->block_size, 1);
    if (!zero_data) {
        fclose(file);
        free(path);
        return false;
    }

    size_t written = fwrite(zero_data, 1, fs_superblock->block_size, file);
    bool success = (written == fs_superblock->block_size);

    free(zero_data);
    fclose(file);
    free(path);

    return success;
}

bool escribir_bloque_fisico(int block_number, const void* data, size_t size) {
    if (!fs_superblock || !data || block_number < 0) return false;

    // Verificar que el tamaño no exceda el tamaño de bloque
    if (size > fs_superblock->block_size) return false;

    char* path = obtener_path_bloque_fisico(block_number);
    if (!path) return false;

    FILE* file = fopen(path, "r+b");
    if (!file) {
        // Si no existe, crearlo primero
        if (!crear_bloque_fisico(block_number)) {
            free(path);
            return false;
        }
        file = fopen(path, "r+b");
        if (!file) {
            free(path);
            return false;
        }
    }

    // Simular retardo por acceso a bloque (configurado en ms)
    if (storage_config) usleep(storage_config->retardo_acceso_bloque * 1000);

    // Escribir los datos al inicio del archivo
    size_t written = fwrite(data, 1, size, file);

    // Si el tamaño es menor que el bloque, rellenar con ceros
    if (size < fs_superblock->block_size) {
        char* padding = calloc(fs_superblock->block_size - size, 1);
        if (padding) {
            fwrite(padding, 1, fs_superblock->block_size - size, file);
            free(padding);
        }
    }

    fclose(file);
    free(path);

    return written == size;
}

bool leer_bloque_fisico(int block_number, void* buffer, size_t size) {
    if (!fs_superblock || !buffer || block_number < 0) return false;

    // Simular retardo por acceso a bloque (configurado en ms)
    if (storage_config) usleep(storage_config->retardo_acceso_bloque * 1000);

    // Verificar que el tamaño no exceda el tamaño de bloque
    if (size > fs_superblock->block_size) return false;

    char* path = obtener_path_bloque_fisico(block_number);
    if (!path) return false;

    FILE* file = fopen(path, "rb");
    if (!file) {
        free(path);
        return false;
    }

    size_t read_bytes = fread(buffer, 1, size, file);
    fclose(file);
    free(path);

    return read_bytes == size;
}

bool eliminar_bloque_fisico(int block_number) {
    if (block_number < 0) return false;

    char* path = obtener_path_bloque_fisico(block_number);
    if (!path) return false;

    log_debug(logger, "[LIMPIEZA BLOQUE] === LIMPIANDO Y ELIMINANDO BLOQUE FÍSICO %d ===", block_number);

    // Limpiar el contenido del bloque antes de eliminarlo (escribir ceros)
    char* buffer_limpio = calloc(fs_superblock->block_size, sizeof(char));
    if (buffer_limpio) {
        bool limpieza_ok = escribir_bloque_fisico(block_number, buffer_limpio, fs_superblock->block_size);
        free(buffer_limpio);
        if (limpieza_ok) {
            log_debug(logger, "[LIMPIEZA BLOQUE] ✓ Bloque físico %d limpiado (%d bytes escritos a cero)",
                     block_number, fs_superblock->block_size);
        } else {
            log_warning(logger, "[LIMPIEZA BLOQUE] × Error al limpiar bloque %d", block_number);
        }
    } else {
        log_error(logger, "[LIMPIEZA BLOQUE] × Error al alocar memoria para limpiar bloque %d", block_number);
    }

    bool success = (remove(path) == 0);
    if (success) {
        log_debug(logger, "[LIMPIEZA BLOQUE] ✓ Archivo del bloque %d eliminado: %s", block_number, path);
    } else {
        log_warning(logger, "[LIMPIEZA BLOQUE] × Error al eliminar archivo del bloque %d: %s (errno: %d)", block_number, path, errno);
    }

    free(path);

    return success;
}

bool existe_bloque_fisico(int block_number) {
    if (block_number < 0) return false;

    char* path = obtener_path_bloque_fisico(block_number);
    if (!path) return false;

    bool exists = (access(path, F_OK) == 0);
    free(path);

    return exists;
}

bool liberar_bloque_completo(int block_number) {
    if (block_number < 0) return false;

    // Marcar bloque como libre en bitmap
    if (!marcar_bloque_libre(-1, block_number)) {
        return false;
    }

    // Eliminar entrada del índice de hash
    eliminar_hash_entry(block_number);

    // Eliminar archivo físico
    eliminar_bloque_fisico(block_number);

    return true;
}

// ========== FUNCIONES PARA MANEJO DE FILES Y TAGS ==========

char* obtener_path_file(const char* filename) {
    extern storage_config_t* storage_config;
    if (!storage_config || !filename) return NULL;

    return string_from_format("%s/files/%s", storage_config->punto_montaje, filename);
}

char* obtener_path_tag(const char* filename, const char* tagname) {
    if (!filename || !tagname) return NULL;

    char* file_path = obtener_path_file(filename);
    if (!file_path) return NULL;

    char* tag_path = string_from_format("%s/%s", file_path, tagname);
    free(file_path);

    return tag_path;
}

char* obtener_path_metadata(const char* filename, const char* tagname) {
    if (!filename || !tagname) return NULL;

    char* tag_path = obtener_path_tag(filename, tagname);
    if (!tag_path) return NULL;

    char* metadata_path = string_from_format("%s/metadata.config", tag_path);
    free(tag_path);

    return metadata_path;
}

char* obtener_path_logical_blocks(const char* filename, const char* tagname) {
    if (!filename || !tagname) return NULL;

    char* tag_path = obtener_path_tag(filename, tagname);
    if (!tag_path) return NULL;

    char* logical_blocks_path = string_from_format("%s/logical_blocks", tag_path);
    free(tag_path);

    return logical_blocks_path;
}

char* obtener_path_logical_block(const char* filename, const char* tagname, int block_index) {
    if (!filename || !tagname || block_index < 0) return NULL;

    char* logical_blocks_path = obtener_path_logical_blocks(filename, tagname);
    if (!logical_blocks_path) return NULL;

    char* logical_block_path = string_from_format("%s/%06d.dat", logical_blocks_path, block_index);
    free(logical_blocks_path);

    return logical_block_path;
}

bool crear_file(const char* filename) {
    if (!filename) return false;

    char* file_path = obtener_path_file(filename);
    if (!file_path) return false;

    bool success = (mkdir(file_path, 0777) == 0 || errno == EEXIST);
    free(file_path);

    return success;
}

bool crear_tag(const char* filename, const char* tagname) {
    if (!filename || !tagname) return false;

    // Crear directorio del file si no existe
    if (!crear_file(filename)) return false;

    // Crear directorio del tag
    char* tag_path = obtener_path_tag(filename, tagname);
    if (!tag_path) return false;

    bool success = (mkdir(tag_path, 0777) == 0 || errno == EEXIST);

    if (success) {
        // Crear directorio logical_blocks
        char* logical_blocks_path = obtener_path_logical_blocks(filename, tagname);
        if (logical_blocks_path) {
            mkdir(logical_blocks_path, 0777);
            free(logical_blocks_path);
        }
    }

    free(tag_path);
    return success;
}

bool eliminar_file(const char* filename) {
    if (!filename) return false;

    char* file_path = obtener_path_file(filename);
    if (!file_path) return false;

    // TODO: Implementar eliminación recursiva de directorio
    // Por ahora solo intentamos eliminar el directorio vacío
    bool success = (rmdir(file_path) == 0);
    free(file_path);

    return success;
}

bool existe_file(const char* filename) {
    if (!filename) return false;

    char* file_path = obtener_path_file(filename);
    if (!file_path) return false;

    struct stat st;
    bool exists = (stat(file_path, &st) == 0 && S_ISDIR(st.st_mode));
    free(file_path);

    return exists;
}

bool existe_tag(const char* filename, const char* tagname) {
    if (!filename || !tagname) return false;

    char* tag_path = obtener_path_tag(filename, tagname);
    if (!tag_path) return false;

    struct stat st;
    bool exists = (stat(tag_path, &st) == 0 && S_ISDIR(st.st_mode));
    free(tag_path);

    return exists;
}

bool copiar_tag(const char* archivo_origen, const char* tag_origen, const char* archivo_destino, const char* tag_destino) {
    if (!archivo_origen || !tag_origen || !archivo_destino || !tag_destino) {
        log_error(logger, "[COPIAR TAG] Parámetros inválidos");
        return false;
    }

    // Verificar que la tag origen exista
    if (!existe_tag(archivo_origen, tag_origen)) {
        log_error(logger, "[COPIAR TAG] Tag origen %s:%s no existe", archivo_origen, tag_origen);
        return false;
    }

    // Cargar metadata de origen
    tag_metadata_t* meta_origen = NULL;
    if (!cargar_tag_metadata(archivo_origen, tag_origen, &meta_origen)) {
        log_error(logger, "[COPIAR TAG] No se pudo cargar metadata de origen %s:%s", archivo_origen, tag_origen);
        return false;
    }

    // Crear tag destino (directorios)
    if (!crear_tag(archivo_destino, tag_destino)) {
        log_error(logger, "[COPIAR TAG] No se pudo crear directorio destino %s:%s", archivo_destino, tag_destino);
        liberar_tag_metadata(meta_origen);
        return false;
    }

    // Preparar metadata destino en WORK_IN_PROGRESS
    tag_metadata_t* meta_dest = crear_tag_metadata(0, WORK_IN_PROGRESS);
    if (!meta_dest) {
        log_error(logger, "[COPIAR TAG] Falló crear metadata destino en memoria");
        liberar_tag_metadata(meta_origen);
        return false;
    }

    // Copiar bloques lógicos creando hard links hacia los mismos bloques físicos
    int bloques_origen = list_size(meta_origen->blocks);
    for (int i = 0; i < bloques_origen; i++) {
        int* physical_ptr = list_get(meta_origen->blocks, i);
        if (!physical_ptr) {
            log_warning(logger, "[COPIAR TAG] Bloque origen %d es NULL, se omite", i);
            continue;
        }

        int physical_block = *physical_ptr;

        // Agregar el número de bloque a metadata destino
        int* new_block_num = malloc(sizeof(int));
        *new_block_num = physical_block;
        list_add(meta_dest->blocks, new_block_num);

        // Crear hard link en destino (logical block index es la posición actual)
        if (!crear_hard_link_bloque(-1, archivo_destino, tag_destino, i, physical_block)) {
            log_error(logger, "[COPIAR TAG] Error al crear hard link para bloque lógico %d -> físico %d", i, physical_block);

            // Rollback: eliminar los hard links creados hasta ahora
            for (int j = 0; j <= i; j++) {
                // intentar eliminar si existe
                char* lb_path = obtener_path_logical_block(archivo_destino, tag_destino, j);
                if (lb_path) {
                    unlink(lb_path);
                    free(lb_path);
                }
            }

            liberar_tag_metadata(meta_dest);
            // Intentar eliminar el directorio de la tag destino (puede fallar si no está vacío)
            char* tag_path = obtener_path_tag(archivo_destino, tag_destino);
            if (tag_path) {
                // No hacemos eliminación recursiva robusta aquí
                rmdir(tag_path);
                free(tag_path);
            }

            liberar_tag_metadata(meta_origen);
            return false;
        }
    }

    // Ajustar tamaño destino igual al tamaño de origen
    meta_dest->tamaño = meta_origen->tamaño;

    // Guardar metadata destino en disco
    if (!guardar_tag_metadata(archivo_destino, tag_destino, meta_dest)) {
        log_error(logger, "[COPIAR TAG] Error al guardar metadata destino %s:%s", archivo_destino, tag_destino);

        // Rollback: eliminar hard links creados
        int bloques_dest = list_size(meta_dest->blocks);
        for (int j = 0; j < bloques_dest; j++) {
            char* lb_path = obtener_path_logical_block(archivo_destino, tag_destino, j);
            if (lb_path) {
                unlink(lb_path);
                free(lb_path);
            }
        }

        liberar_tag_metadata(meta_dest);
        char* tag_path = obtener_path_tag(archivo_destino, tag_destino);
        if (tag_path) {
            rmdir(tag_path);
            free(tag_path);
        }

        liberar_tag_metadata(meta_origen);
        return false;
    }

    log_debug(logger, "[COPIAR TAG] Copiado %s:%s -> %s:%s con %d bloques", archivo_origen, tag_origen, archivo_destino, tag_destino, list_size(meta_dest->blocks));

    // Liberar metadatas
    liberar_tag_metadata(meta_origen);
    liberar_tag_metadata(meta_dest);

    return true;
}

// ========== FUNCIONES PARA MANEJO DE METADATA ==========

tag_metadata_t* crear_tag_metadata(int tamaño, tag_estado_t estado) {
    tag_metadata_t* metadata = malloc(sizeof(tag_metadata_t));
    if (!metadata) return NULL;

    metadata->tamaño = tamaño;
    metadata->estado = estado;
    metadata->blocks = list_create();

    if (!metadata->blocks) {
        free(metadata);
        return NULL;
    }

    return metadata;
}

void liberar_tag_metadata(tag_metadata_t* metadata) {
    if (metadata) {
        if (metadata->blocks) {
            list_destroy_and_destroy_elements(metadata->blocks, free);
        }
        free(metadata);
    }
}

char* tag_estado_to_string(tag_estado_t estado) {
    switch (estado) {
        case WORK_IN_PROGRESS:
            return strdup("WORK_IN_PROGRESS");
        case COMMITED:
            return strdup("COMMITED");
        default:
            return strdup("WORK_IN_PROGRESS");
    }
}

tag_estado_t string_to_tag_estado(const char* estado_str) {
    if (!estado_str) return WORK_IN_PROGRESS;

    if (strcmp(estado_str, "COMMITED") == 0) {
        return COMMITED;
    }

    return WORK_IN_PROGRESS;
}

bool cargar_tag_metadata(const char* filename, const char* tagname, tag_metadata_t** metadata) {
    if (!filename || !tagname || !metadata) return false;

    char* metadata_path = obtener_path_metadata(filename, tagname);
    if (!metadata_path) return false;

    t_config* config = config_create(metadata_path);
    if (!config) {
        free(metadata_path);
        return false;
    }

    // Leer valores del archivo
    if (!config_has_property(config, "TAMAÑO") ||
        !config_has_property(config, "ESTADO") ||
        !config_has_property(config, "BLOCKS")) {
        config_destroy(config);
        free(metadata_path);
        return false;
    }

    int tamaño = config_get_int_value(config, "TAMAÑO");
    char* estado_str = config_get_string_value(config, "ESTADO");
    char** blocks_array = config_get_array_value(config, "BLOCKS");

    tag_estado_t estado = string_to_tag_estado(estado_str);

    // Crear metadata
    *metadata = crear_tag_metadata(tamaño, estado);
    if (!*metadata) {
        config_destroy(config);
        free(metadata_path);
        return false;
    }

    // Cargar lista de bloques
    if (blocks_array) {
        for (int i = 0; blocks_array[i] != NULL; i++) {
            int* block_num = malloc(sizeof(int));
            *block_num = atoi(blocks_array[i]);
            list_add((*metadata)->blocks, block_num);
        }
    }

    config_destroy(config);
    free(metadata_path);

    return true;
}

bool guardar_tag_metadata(const char* filename, const char* tagname, tag_metadata_t* metadata) {
    if (!filename || !tagname || !metadata) return false;

    char* metadata_path = obtener_path_metadata(filename, tagname);
    if (!metadata_path) return false;

    FILE* file = fopen(metadata_path, "w");
    if (!file) {
        free(metadata_path);
        return false;
    }

    // Escribir TAMAÑO
    fprintf(file, "TAMAÑO=%d\n", metadata->tamaño);

    // Escribir ESTADO
    char* estado_str = tag_estado_to_string(metadata->estado);
    fprintf(file, "ESTADO=%s\n", estado_str);
    free(estado_str);

    // Escribir BLOCKS
    fprintf(file, "BLOCKS=[");
    int blocks_count = list_size(metadata->blocks);
    for (int i = 0; i < blocks_count; i++) {
        int* block_num = list_get(metadata->blocks, i);
        fprintf(file, "%d", *block_num);
        if (i < blocks_count - 1) {
            fprintf(file, ",");
        }
    }
    fprintf(file, "]\n");

    fclose(file);
    free(metadata_path);

    return true;
}

// ========== FUNCIONES PARA MANEJO DE BLOQUES LÓGICOS (HARD LINKS) ==========

bool crear_hard_link_bloque(int query_id, const char* filename, const char* tagname, int block_index, int physical_block) {
    if (!filename || !tagname || block_index < 0 || physical_block < 0) return false;

    // Obtener paths
    char* physical_block_path = obtener_path_bloque_fisico(physical_block);
    char* logical_block_path = obtener_path_logical_block(filename, tagname, block_index);

    if (!physical_block_path || !logical_block_path) {
        if (physical_block_path) free(physical_block_path);
        if (logical_block_path) free(logical_block_path);
        return false;
    }

    // Verificar que el bloque físico existe
    if (!existe_bloque_fisico(physical_block)) {
        free(physical_block_path);
        free(logical_block_path);
        return false;
    }

    // Crear hard link usando link()
    bool success = (link(physical_block_path, logical_block_path) == 0);

    if (success) {
        // Log obligatorio
        log_info(logger, "##%d - %s:%s Se agregó el hard link del bloque lógico %d al bloque físico %d", query_id, filename, tagname, block_index, physical_block);
    }

    free(physical_block_path);
    free(logical_block_path);

    return success;
}

bool eliminar_hard_link_bloque(int query_id, const char* filename, const char* tagname, int block_index) {
    if (!filename || !tagname || block_index < 0) return false;

    char* logical_block_path = obtener_path_logical_block(filename, tagname, block_index);
    if (!logical_block_path) return false;

    // Obtener el número del bloque físico antes de eliminar el enlace
    struct stat stat_info;
    int physical_block = -1;
    if (stat(logical_block_path, &stat_info) == 0) {
        // Extraer número de bloque del inode o del nombre del archivo
        char* path_bloque_fisico = realpath(logical_block_path, NULL);
        if (path_bloque_fisico) {
            // Extraer número del final del path (ej: "/path/to/blocks/123" -> 123)
            char* last_slash = strrchr(path_bloque_fisico, '/');
            if (last_slash && last_slash[1]) {
                physical_block = atoi(last_slash + 1);
            }
            free(path_bloque_fisico);
        }
    }

    bool success = (unlink(logical_block_path) == 0);

    if (success && physical_block >= 0) {
        // Log obligatorio de hard link eliminado
        log_info(logger, "##%d - %s:%s Se eliminó el hard link del bloque lógico %d al bloque físico %d", query_id, filename, tagname, block_index, physical_block);
    }

    free(logical_block_path);

    return success;
}

bool agregar_bloque_a_tag(const char* filename, const char* tagname, int physical_block) {
    if (!filename || !tagname || physical_block < 0) return false;

    // Cargar metadata actual
    tag_metadata_t* metadata;
    if (!cargar_tag_metadata(filename, tagname, &metadata)) {
        // ERROR: El tag debe existir previamente (creado con CREATE)
        log_error(logger, "[AGREGAR BLOQUE] No se puede agregar bloque a %s:%s - El tag no existe. Debe crearse primero con CREATE",
                 filename, tagname);
        return false;
    }

    // Agregar bloque a la lista
    int* block_num = malloc(sizeof(int));
    *block_num = physical_block;
    list_add(metadata->blocks, block_num);

    // Obtener índice del nuevo bloque (posición en la lista)
    int block_index = list_size(metadata->blocks) - 1;

    // Crear hard link
    bool link_success = crear_hard_link_bloque(-1, filename, tagname, block_index, physical_block);

    if (link_success) {
        // Actualizar tamaño si es necesario
        if (fs_superblock) {
            metadata->tamaño = list_size(metadata->blocks) * fs_superblock->block_size;
        }

        // Guardar metadata actualizada
        bool save_success = guardar_tag_metadata(filename, tagname, metadata);
        liberar_tag_metadata(metadata);

        return save_success;
    } else {
        // Si falló el hard link, remover el bloque de la lista
        list_remove_and_destroy_element(metadata->blocks, block_index, free);
        liberar_tag_metadata(metadata);

        return false;
    }
}

// Función para contar cuántas referencias tiene un bloque físico
int contar_referencias_bloque_fisico(int physical_block) {
    if (physical_block < 0) return 0;

    char* physical_block_path = obtener_path_bloque_fisico(physical_block);
    if (!physical_block_path) return 0;

    struct stat st;
    if (stat(physical_block_path, &st) == 0) {
        free(physical_block_path);
        return st.st_nlink;
    }

    free(physical_block_path);
    return 0;
}

// Función para reducir el tamaño de un archivo eliminando bloques del final
bool reducir_tamaño_archivo(const char* filename, const char* tagname, tag_metadata_t* metadata, int nuevo_tamaño) {
    if (!metadata || nuevo_tamaño < 0) return false;

    int block_size = fs_superblock ? fs_superblock->block_size : 1024;
    int bloques_necesarios = (nuevo_tamaño + block_size - 1) / block_size;
    int bloques_actuales = list_size(metadata->blocks);

    // Eliminar bloques desde el final
    for (int i = bloques_actuales - 1; i >= bloques_necesarios; i--) {
        // Obtener el bloque físico al que apunta este bloque lógico
        int* physical_block_ptr = (int*)list_get(metadata->blocks, i);
        if (!physical_block_ptr) continue;

        int physical_block = *physical_block_ptr;

        // Eliminar el hard link
        if (!eliminar_hard_link_bloque(-1, filename, tagname, i)) {
            log_warning(logger, "[REDUCIR TAMAÑO ARCHIVO] No se pudo eliminar hard link del bloque lógico %d", i);
            continue;
        }

        // Verificar si este bloque físico tiene más referencias
        int referencias = contar_referencias_bloque_fisico(physical_block);

        log_debug(logger, "[LIBERACIÓN BLOQUE] Bloque físico %d: %d referencias restantes", physical_block, referencias);

        // Si solo tiene 1 referencia (el archivo físico original), marcar como libre
        if (referencias <= 1) {
            log_debug(logger, "[LIBERACIÓN BLOQUE] ✓ Bloque físico %d será LIBERADO (sin más referencias)", physical_block);
            marcar_bloque_libre(-1, physical_block);
            eliminar_bloque_fisico(physical_block);
            eliminar_hash_entry(physical_block);
            log_debug(logger, "[LIBERACIÓN BLOQUE] ✓ Bloque físico %d liberado completamente: bitmap actualizado, archivo eliminado y limpiado con ceros, hash removido", physical_block);
        } else {
            log_debug(logger, "[LIBERACIÓN BLOQUE] × Bloque físico %d NO se libera (todavía tiene %d referencias)", physical_block, referencias);
        }

        // Remover de la lista de metadata
        list_remove_and_destroy_element(metadata->blocks, i, free);
    }

    return true;
}

// Función para aumentar el tamaño de un archivo agregando bloques que apuntan al bloque 0
bool aumentar_tamaño_archivo(const char* filename, const char* tagname, tag_metadata_t* metadata, int nuevo_tamaño) {
    if (!metadata || nuevo_tamaño < 0) return false;

    int block_size = fs_superblock ? fs_superblock->block_size : 1024;
    int bloques_necesarios = (nuevo_tamaño + block_size - 1) / block_size;
    int bloques_actuales = list_size(metadata->blocks);

    // Verificar que el bloque físico 0 existe
    if (!existe_bloque_fisico(0)) {
        log_error(logger, "[AUMENTAR TAMAÑO ARCHIVO] El bloque físico 0 no existe");
        return false;
    }

    // LOG: Mostrar contenido del bloque físico 0 antes de crear hard links
    char buffer_bloque0[block_size];
    if (leer_bloque_fisico(0, buffer_bloque0, block_size)) {
        char hex_preview[65] = {0};
        int bytes_to_show = block_size < 16 ? block_size : 16;
        for (int b = 0; b < bytes_to_show; b++) {
            sprintf(hex_preview + (b * 2), "%02x", (unsigned char)buffer_bloque0[b]);
        }
        log_debug(logger, "[TRUNCATE INIT] Bloque físico 0 contenido actual (hex): %s", hex_preview);
    }

    // Agregar bloques lógicos apuntando al bloque físico 0
    for (int i = bloques_actuales; i < bloques_necesarios; i++) {
        // Agregar bloque a la lista
        int* block_num = malloc(sizeof(int));
        *block_num = 0; // Todos los nuevos bloques apuntan al bloque físico 0
        list_add(metadata->blocks, block_num);

        // Crear hard link
        if (!crear_hard_link_bloque(-1, filename, tagname, i, 0)) {
            log_error(logger, "[AUMENTAR TAMAÑO ARCHIVO] Error al crear hard link para bloque lógico %d", i);
            // Remover el bloque que acabamos de agregar
            list_remove_and_destroy_element(metadata->blocks, list_size(metadata->blocks) - 1, free);
            return false;
        }

        log_debug(logger, "[AUMENTAR TAMAÑO ARCHIVO] Creado bloque lógico %d apuntando al bloque físico 0", i);
    }

    return true;
}

// Función principal para truncar un archivo
bool truncar_archivo(const char* filename, const char* tagname, int nuevo_tamaño) {
    if (!filename || !tagname || nuevo_tamaño < 0) {
        log_error(logger, "[TRUNCAR ARCHIVO] Parámetros inválidos");
        return false;
    }

    // Verificar que el tag existe
    if (!existe_tag(filename, tagname)) {
        log_error(logger, "[TRUNCAR ARCHIVO] El tag %s:%s no existe", filename, tagname);
        return false;
    }

    // Cargar metadata actual
    tag_metadata_t* metadata;
    if (!cargar_tag_metadata(filename, tagname, &metadata)) {
        log_error(logger, "[TRUNCAR ARCHIVO] Error al cargar metadata de %s:%s", filename, tagname);
        return false;
    }

    int tamaño_actual = metadata->tamaño;
    log_debug(logger, "[TRUNCAR ARCHIVO] %s:%s de %d bytes a %d bytes", filename, tagname, tamaño_actual, nuevo_tamaño);

    bool success = true;

    if (nuevo_tamaño < tamaño_actual) {
        // Reducir tamaño
        success = reducir_tamaño_archivo(filename, tagname, metadata, nuevo_tamaño);
    } else if (nuevo_tamaño > tamaño_actual) {
        // Aumentar tamaño
        success = aumentar_tamaño_archivo(filename, tagname, metadata, nuevo_tamaño);
    }
    // Si nuevo_tamaño == tamaño_actual, no hacer nada

    if (success) {
        // Actualizar metadata
        metadata->tamaño = nuevo_tamaño;

        // Guardar metadata actualizada
        success = guardar_tag_metadata(filename, tagname, metadata);

        if (success) {
            log_debug(logger, "[TRUNCAR ARCHIVO] %s:%s truncado exitosamente a %d bytes", filename, tagname, nuevo_tamaño);
        } else {
            log_error(logger, "[TRUNCAR ARCHIVO] Error al guardar metadata actualizada de %s:%s", filename, tagname);
        }
    } else {
        log_error(logger, "[TRUNCAR ARCHIVO] Error al truncar %s:%s", filename, tagname);
    }

    liberar_tag_metadata(metadata);
    return success;
}

bool commit_tag(int query_id, const char* filename, const char* tagname) {
    if (!filename || !tagname) {
        log_error(logger, "[COMMIT TAG] Parámetros inválidos");
        return false;
    }

    // Verificar que el tag existe
    if (!existe_tag(filename, tagname)) {
        log_error(logger, "[COMMIT TAG] Tag %s:%s no existe", filename, tagname);
        return false;
    }

    // Cargar metadata actual
    tag_metadata_t* metadata;
    if (!cargar_tag_metadata(filename, tagname, &metadata)) {
        log_error(logger, "[COMMIT TAG] Error al cargar metadata de %s:%s", filename, tagname);
        return false;
    }

    // Si ya está COMMITED, no hacer nada
    if (metadata->estado == COMMITED) {
        log_debug(logger, "[COMMIT TAG] %s:%s ya está en estado COMMITED", filename, tagname);
        liberar_tag_metadata(metadata);
        return true;
    }

    log_debug(logger, "[COMMIT TAG] Iniciando commit de %s:%s con %d bloques", filename, tagname, list_size(metadata->blocks));
    log_debug(logger, "[VALIDACIÓN COMMIT] === ESTADO ANTES DEL COMMIT ===");

    // Mostrar estado de bloques antes del commit
    int bloques_count = list_size(metadata->blocks);
    for (int j = 0; j < bloques_count; j++) {
        int* blk_ptr = list_get(metadata->blocks, j);
        if (blk_ptr) {
            int refs = contar_referencias_bloque_fisico(*blk_ptr);
            log_debug(logger, "[VALIDACIÓN COMMIT] Bloque lógico %d -> Bloque físico %d (Referencias: %d)",
                     j, *blk_ptr, refs);
        }
    }
    log_debug(logger, "[VALIDACIÓN COMMIT] =====================================");

    // Por cada bloque lógico, aplicar deduplicación
    for (int i = 0; i < bloques_count; i++) {
        int* physical_block_ptr = list_get(metadata->blocks, i);
        if (!physical_block_ptr) continue;

        int physical_block_actual = *physical_block_ptr;

        // Leer contenido del bloque físico actual
        char buffer[fs_superblock->block_size];
        if (!leer_bloque_fisico(physical_block_actual, buffer, fs_superblock->block_size)) {
            log_warning(logger, "[COMMIT TAG] No se pudo leer bloque físico %d", physical_block_actual);
            continue;
        }

        // LOG: Mostrar contenido del bloque en hexadecimal (primeros 16 bytes o todo si es menor)
        char hex_preview[65] = {0}; // 16 bytes * 2 hex chars + espacios + null terminator
        int bytes_to_show = fs_superblock->block_size < 16 ? fs_superblock->block_size : 16;
        for (int b = 0; b < bytes_to_show; b++) {
            sprintf(hex_preview + (b * 2), "%02x", (unsigned char)buffer[b]);
        }
        log_debug(logger, "[COMMIT DEDUP] Bloque lógico %d -> Bloque físico %d, contenido (hex): %s",
                 i, physical_block_actual, hex_preview);

        // Calcular hash del contenido
        char* contenido_hash = calcular_hash_md5(buffer, fs_superblock->block_size);
        if (!contenido_hash) {
            log_warning(logger, "[COMMIT TAG] Error al calcular hash del bloque %d", physical_block_actual);
            continue;
        }

        log_debug(logger, "[COMMIT DEDUP] Bloque lógico %d hash calculado: %.16s...", i, contenido_hash);

        log_debug(logger, "[COMMIT DEDUP] Bloque lógico %d hash calculado: %.16s...", i, contenido_hash);

        // Buscar si ya existe un bloque con este hash
        int bloque_existente = buscar_bloque_por_hash(contenido_hash);

        if (bloque_existente != -1 && bloque_existente != physical_block_actual) {
            log_debug(logger, "[COMMIT DEDUP] ✓ DEDUPLICACIÓN DETECTADA: Bloque físico %d duplica contenido del bloque %d (hash: %.8s...)",
                     physical_block_actual, bloque_existente, contenido_hash);
            log_debug(logger, "[COMMIT TAG] Deduplicación: bloque %d -> bloque %d (hash: %.8s...)",
                     physical_block_actual, bloque_existente, contenido_hash);

            // Contar referencias antes de la deduplicación
            int refs_antiguo = contar_referencias_bloque_fisico(physical_block_actual);
            int refs_nuevo = contar_referencias_bloque_fisico(bloque_existente);
            log_debug(logger, "[VALIDACIÓN DEDUP] Bloque antiguo %d tiene %d referencias, bloque nuevo %d tiene %d referencias",
                     physical_block_actual, refs_antiguo, bloque_existente, refs_nuevo);

            // Eliminar hard link actual
            if (eliminar_hard_link_bloque(-1, filename, tagname, i)) {
                // Verificar si el bloque anterior puede liberarse después de eliminar el hard link
                int referencias_antiguo = contar_referencias_bloque_fisico(physical_block_actual);
                log_debug(logger, "[LIBERACIÓN BLOQUE DEDUP] Bloque físico %d: %d referencias restantes después de eliminar hard link",
                         physical_block_actual, referencias_antiguo);

                // Crear nuevo hard link al bloque existente
                if (crear_hard_link_bloque(-1, filename, tagname, i, bloque_existente)) {
                    // LOG OBLIGATORIO: Deduplicación de Bloque
                    log_info(logger, "##%d - %s:%s Bloque Lógico %d se reasigna de %d a %d",
                            query_id, filename, tagname, i, physical_block_actual, bloque_existente);

                    // Actualizar la metadata
                    *physical_block_ptr = bloque_existente;

                    // Liberar el bloque físico si quedó sin referencias después de la deduplicación
                    if (referencias_antiguo <= 1) {
                        log_debug(logger, "[LIBERACIÓN BLOQUE DEDUP] Bloque físico %d será LIBERADO por deduplicación (sin más referencias)",
                                 physical_block_actual);
                        marcar_bloque_libre(-1, physical_block_actual);
                        eliminar_bloque_fisico(physical_block_actual);
                        eliminar_hash_entry(physical_block_actual);
                        log_debug(logger, "[LIBERACIÓN BLOQUE DEDUP] Bloque físico %d liberado completamente", physical_block_actual);
                    } else {
                        log_debug(logger, "[LIBERACIÓN BLOQUE DEDUP] × Bloque físico %d NO se libera (todavía tiene %d referencias)",
                                 physical_block_actual, referencias_antiguo);
                    }
                } else {
                    log_warning(logger, "[COMMIT TAG] Error al crear hard link a bloque existente %d", bloque_existente);
                    // Revertir: volver a crear el hard link original
                    crear_hard_link_bloque(-1, filename, tagname, i, physical_block_actual);
                }
            } else {
                log_warning(logger, "[COMMIT TAG] Error al eliminar hard link del bloque %d", physical_block_actual);
            }
        } else if (bloque_existente == -1) {
            // No existe duplicado, agregar hash al índice
            agregar_hash_entry(contenido_hash, physical_block_actual);
            log_debug(logger, "[COMMIT DEDUP] × NO hay duplicado para bloque físico %d - agregando hash %.8s... al índice",
                     physical_block_actual, contenido_hash);
            log_debug(logger, "[COMMIT TAG] Hash agregado al índice: bloque %d (hash: %.8s...)",
                     physical_block_actual, contenido_hash);
        } else {
            // bloque_existente == physical_block_actual
            log_debug(logger, "[COMMIT DEDUP] = Bloque físico %d ya está en el índice de hash (no requiere acción)",
                     physical_block_actual);
        }
        // Si bloque_existente == physical_block_actual, el bloque ya está en el índice

        free(contenido_hash);
    }

    // Mostrar estado final después de la deduplicación
    log_debug(logger, "[VALIDACIÓN COMMIT] === ESTADO DESPUÉS DEL COMMIT ===");
    for (int j = 0; j < bloques_count; j++) {
        int* blk_ptr = list_get(metadata->blocks, j);
        if (blk_ptr) {
            int refs = contar_referencias_bloque_fisico(*blk_ptr);
            log_debug(logger, "[VALIDACIÓN COMMIT] Bloque lógico %d -> Bloque físico %d (Referencias: %d)",
                     j, *blk_ptr, refs);
        }
    }
    log_debug(logger, "[VALIDACIÓN COMMIT] ======================================");

    // Cambiar estado a COMMITED
    metadata->estado = COMMITED;

    // Guardar metadata actualizada
    bool success = guardar_tag_metadata(filename, tagname, metadata);

    if (success) {
        // Sincronizar el índice de hash en disco
        extern storage_config_t* storage_config;
        char* hashindex_path = string_from_format("%s/blocks_hash_index.config", storage_config->punto_montaje);
        if (hashindex_path) {
            guardar_hash_index_en_archivo(hashindex_path);
            free(hashindex_path);
        }

        log_debug(logger, "[COMMIT TAG] %s:%s confirmado exitosamente", filename, tagname);
    } else {
        log_error(logger, "[COMMIT TAG] Error al guardar metadata de %s:%s", filename, tagname);
    }

    liberar_tag_metadata(metadata);
    return success;
}

// ==================== FUNCIONES DE ESCRITURA DE BLOQUE ====================

/**
 * @brief Escribe contenido en un bloque lógico específico de un File:Tag
 * @param filename Nombre del archivo
 * @param tagname Nombre del tag
 * @param block_index Índice del bloque lógico a escribir
 * @param data Datos a escribir
 * @param size Tamaño de los datos
 * @return true si la escritura fue exitosa, false en caso contrario
 */
bool escribir_bloque_logico(int query_id, const char* filename, const char* tagname, int block_index, const void* data, size_t size) {
    if (!filename || !tagname || !data || block_index < 0) {
        log_error(logger, "[ESCRIBIR BLOQUE] Parámetros inválidos");
        return false;
    }

    log_debug(logger, "[ESCRIBIR BLOQUE] Escribiendo en %s:%s bloque %d (%zu bytes)",
             filename, tagname, block_index, size);

    // Verificar que el tag existe
    if (!existe_tag(filename, tagname)) {
        log_error(logger, "[ESCRIBIR BLOQUE] El tag %s:%s no existe", filename, tagname);
        return false;
    }

    // Cargar metadata del tag
    tag_metadata_t* metadata = NULL;
    if (!cargar_tag_metadata(filename, tagname, &metadata)) {
        log_error(logger, "[ESCRIBIR BLOQUE] Error al cargar metadata de %s:%s", filename, tagname);
        return false;
    }

    // Verificar que el tag no esté en estado COMMITED
    if (metadata->estado == COMMITED) {
        log_error(logger, "[ESCRIBIR BLOQUE] No se puede escribir en %s:%s: estado COMMITED", filename, tagname);
        liberar_tag_metadata(metadata);
        return false;
    }

    // Verificar que el bloque lógico esté asignado
    if (block_index >= list_size(metadata->blocks)) {
        log_error(logger, "[ESCRIBIR BLOQUE] Bloque lógico %d no asignado en %s:%s (total: %d bloques)",
                 block_index, filename, tagname, list_size(metadata->blocks));
        liberar_tag_metadata(metadata);
        return false;
    }

    // Obtener el bloque físico actual asignado al bloque lógico
    int* physical_block_ptr = list_get(metadata->blocks, block_index);
    if (!physical_block_ptr) {
        log_error(logger, "[ESCRIBIR BLOQUE] Error al obtener bloque físico para bloque lógico %d", block_index);
        liberar_tag_metadata(metadata);
        return false;
    }
    int physical_block_actual = *physical_block_ptr;

    log_debug(logger, "[ESCRIBIR BLOQUE] Bloque lógico %d apunta a bloque físico %d", block_index, physical_block_actual);

    // Contar cuántas referencias tiene el bloque físico actual
    int referencias = contar_referencias_bloque_fisico(physical_block_actual);
    log_debug(logger, "[ESCRIBIR BLOQUE] Bloque físico %d tiene %d referencias", physical_block_actual, referencias);

    int bloque_a_escribir = physical_block_actual;

    // Si el bloque físico tiene más de una referencia, hacer copy-on-write
    if (referencias > 1) {
        log_debug(logger, "[ESCRIBIR BLOQUE] Copy-on-write necesario (múltiples referencias)");

        // Buscar un bloque físico libre que no tenga referencias activas
        // Iteramos directamente sobre el bitmap en lugar de llamar buscar_bloque_libre() repetidamente
        int nuevo_bloque = -1;

        if (!fs_bitmap || !fs_bitmap->bitarray) {
            log_error(logger, "[ESCRIBIR BLOQUE] Bitmap no inicializado");
            liberar_tag_metadata(metadata);
            return false;
        }

        for (int i = 0; i < fs_bitmap->total_blocks; i++) {
            // Verificar que esté libre en el bitmap
            if (bitarray_test_bit(fs_bitmap->bitarray, i)) {
                continue; // Está ocupado según bitmap
            }

            // Verificar que no sea el mismo bloque actual
            if (i == physical_block_actual) {
                log_debug(logger, "[ESCRIBIR BLOQUE COW] Bloque %d es el actual, omitiendo", i);
                continue;
            }

            // Verificar que realmente no tenga hard links activos
            int refs_candidato = contar_referencias_bloque_fisico(i);
            if (refs_candidato > 0) {
                log_warning(logger, "[ESCRIBIR BLOQUE COW] Bloque %d marcado libre en bitmap pero tiene %d referencias activas, omitiendo",
                           i, refs_candidato);
                continue;
            }

            // Este bloque es válido
            nuevo_bloque = i;
            log_debug(logger, "[ESCRIBIR BLOQUE] Bloque libre seleccionado para COW: %d (actual: %d)", nuevo_bloque, physical_block_actual);
            break;
        }

        if (nuevo_bloque < 0) {
            log_error(logger, "[ESCRIBIR BLOQUE] No hay bloques físicos libres disponibles sin referencias activas");
            liberar_tag_metadata(metadata);
            return false;
        }

        // Marcar el nuevo bloque como ocupado
        if (!marcar_bloque_ocupado(query_id, nuevo_bloque)) {
            log_error(logger, "[ESCRIBIR BLOQUE] Error al marcar bloque %d como ocupado", nuevo_bloque);
            liberar_tag_metadata(metadata);
            return false;
        }

        // Crear el archivo del nuevo bloque físico
        if (!crear_bloque_fisico(nuevo_bloque)) {
            log_error(logger, "[ESCRIBIR BLOQUE] Error al crear bloque físico %d", nuevo_bloque);
            marcar_bloque_libre(-1, nuevo_bloque);
            liberar_tag_metadata(metadata);
            return false;
        }

        // Eliminar el hard link al bloque anterior
        if (!eliminar_hard_link_bloque(-1, filename, tagname, block_index)) {
            log_error(logger, "[ESCRIBIR BLOQUE] Error al eliminar hard link al bloque anterior");
            eliminar_bloque_fisico(nuevo_bloque);
            marcar_bloque_libre(-1, nuevo_bloque);
            liberar_tag_metadata(metadata);
            return false;
        }

        // Verificar si el bloque anterior puede liberarse después del COW
        int referencias_antiguo = contar_referencias_bloque_fisico(physical_block_actual);
        log_debug(logger, "[LIBERACIÓN BLOQUE COW] Bloque físico %d: %d referencias restantes después de eliminar hard link",
                 physical_block_actual, referencias_antiguo);

        if (referencias_antiguo <= 1) {
            log_debug(logger, "[LIBERACIÓN BLOQUE COW] ✓ Bloque físico %d será LIBERADO por COW (sin más referencias)", physical_block_actual);
            marcar_bloque_libre(-1, physical_block_actual);
            eliminar_bloque_fisico(physical_block_actual);
            eliminar_hash_entry(physical_block_actual);
            log_debug(logger, "[LIBERACIÓN BLOQUE COW] ✓ Bloque físico %d liberado completamente", physical_block_actual);
        } else {
            log_debug(logger, "[LIBERACIÓN BLOQUE COW] × Bloque físico %d NO se libera (todavía tiene %d referencias)",
                     physical_block_actual, referencias_antiguo);
        }

        // Crear hard link al nuevo bloque
        if (!crear_hard_link_bloque(-1, filename, tagname, block_index, nuevo_bloque)) {
            log_error(logger, "[ESCRIBIR BLOQUE] Error al crear hard link al nuevo bloque %d", nuevo_bloque);
            // Revertir: restaurar hard link anterior
            crear_hard_link_bloque(-1, filename, tagname, block_index, physical_block_actual);
            eliminar_bloque_fisico(nuevo_bloque);
            marcar_bloque_libre(-1, nuevo_bloque);
            liberar_tag_metadata(metadata);
            return false;
        }

        // Actualizar la lista de bloques en memoria
        int* nuevo_bloque_ptr = malloc(sizeof(int));
        *nuevo_bloque_ptr = nuevo_bloque;
        list_replace(metadata->blocks, block_index, nuevo_bloque_ptr);

        bloque_a_escribir = nuevo_bloque;
        log_debug(logger, "[ESCRIBIR BLOQUE] Copy-on-write completado: bloque lógico %d ahora apunta a bloque físico %d",
                 block_index, nuevo_bloque);
        log_debug(logger, "[ESCRIBIR BLOQUE COW] Bloque físico ANTERIOR: %d, bloque físico NUEVO: %d, escribir en: %d",
                physical_block_actual, nuevo_bloque, bloque_a_escribir);
    } else {
        log_debug(logger, "[ESCRIBIR BLOQUE] Escritura directa (única referencia)");
    }

    log_debug(logger, "[ESCRIBIR BLOQUE] ANTES DE ESCRIBIR: bloque_a_escribir=%d, physical_block_actual=%d, block_index=%d",
             bloque_a_escribir, physical_block_actual, block_index);

    // Escribir los datos en el bloque físico
    if (!escribir_bloque_fisico(bloque_a_escribir, data, size)) {
        log_error(logger, "[ESCRIBIR BLOQUE] Error al escribir datos en bloque físico %d", bloque_a_escribir);
        liberar_tag_metadata(metadata);
        return false;
    }

    log_debug(logger, "[ESCRIBIR BLOQUE] DESPUÉS DE ESCRIBIR: Se escribió en bloque físico %d", bloque_a_escribir);

    // Guardar metadata actualizada
    if (!guardar_tag_metadata(filename, tagname, metadata)) {
        log_error(logger, "[ESCRIBIR BLOQUE] Error al guardar metadata actualizada");
        liberar_tag_metadata(metadata);
        return false;
    }

    log_debug(logger, "[ESCRIBIR BLOQUE] Escritura exitosa en %s:%s bloque %d -> bloque físico %d",
             filename, tagname, block_index, bloque_a_escribir);

    // Log obligatorio
    log_info(logger, "##%d - Bloque Lógico Escrito %s:%s - Número de Bloque: %d", query_id, filename, tagname, block_index);

    liberar_tag_metadata(metadata);
    return true;
}

/**
 * @brief Lee el contenido de un bloque lógico específico de un File:Tag
 * @param filename Nombre del archivo
 * @param tagname Nombre del tag
 * @param block_index Índice del bloque lógico a leer
 * @param buffer Buffer donde almacenar los datos leídos
 * @param buffer_size Tamaño del buffer
 * @return true si la lectura fue exitosa, false en caso contrario
 */
bool leer_bloque_logico(int query_id, const char* filename, const char* tagname, int block_index, void* buffer, size_t buffer_size) {
    if (!filename || !tagname || !buffer || block_index < 0) {
        log_error(logger, "[LEER BLOQUE] Parámetros inválidos");
        return false;
    }

    log_debug(logger, "[LEER BLOQUE] Leyendo %s:%s bloque %d", filename, tagname, block_index);

    // Verificar que el tag existe
    if (!existe_tag(filename, tagname)) {
        log_error(logger, "[LEER BLOQUE] El tag %s:%s no existe", filename, tagname);
        return false;
    }

    // Cargar metadata del tag
    tag_metadata_t* metadata = NULL;
    if (!cargar_tag_metadata(filename, tagname, &metadata)) {
        log_error(logger, "[LEER BLOQUE] Error al cargar metadata de %s:%s", filename, tagname);
        return false;
    }

    // Verificar que el bloque lógico esté asignado
    if (block_index >= list_size(metadata->blocks)) {
        log_error(logger, "[LEER BLOQUE] Bloque lógico %d no asignado en %s:%s (total: %d bloques)",
                 block_index, filename, tagname, list_size(metadata->blocks));
        liberar_tag_metadata(metadata);
        return false;
    }

    // Obtener el bloque físico asignado al bloque lógico
    int* physical_block_ptr = list_get(metadata->blocks, block_index);
    if (!physical_block_ptr) {
        log_error(logger, "[LEER BLOQUE] Error al obtener bloque físico para bloque lógico %d", block_index);
        liberar_tag_metadata(metadata);
        return false;
    }
    int physical_block = *physical_block_ptr;

    log_debug(logger, "[LEER BLOQUE] Bloque lógico %d apunta a bloque físico %d", block_index, physical_block);

    // Verificar que el bloque físico existe
    if (!existe_bloque_fisico(physical_block)) {
        log_error(logger, "[LEER BLOQUE] Bloque físico %d no existe", physical_block);
        liberar_tag_metadata(metadata);
        return false;
    }

    // Obtener el tamaño del bloque del superblock
    extern superblock_t* fs_superblock;
    if (!fs_superblock) {
        log_error(logger, "[LEER BLOQUE] Superblock no inicializado");
        liberar_tag_metadata(metadata);
        return false;
    }
    int block_size = fs_superblock->block_size;

    // Verificar que el buffer es suficientemente grande
    if (buffer_size < block_size) {
        log_error(logger, "[LEER BLOQUE] Buffer insuficiente (necesario: %d, disponible: %zu)",
                 block_size, buffer_size);
        liberar_tag_metadata(metadata);
        return false;
    }

    // Leer el contenido del bloque físico
    if (!leer_bloque_fisico(physical_block, buffer, block_size)) {
        log_error(logger, "[LEER BLOQUE] Error al leer bloque físico %d", physical_block);
        liberar_tag_metadata(metadata);
        return false;
    }

    log_debug(logger, "[LEER BLOQUE] Lectura exitosa de %s:%s bloque %d desde bloque físico %d (%d bytes)",
             filename, tagname, block_index, physical_block, block_size);

    // Log obligatorio
    log_info(logger, "##%d - Bloque Lógico Leído %s:%s - Número de Bloque: %d", query_id, filename, tagname, block_index);

    liberar_tag_metadata(metadata);
    return true;
}

/**
 * @brief Elimina un tag específico, liberando los bloques físicos que no son referenciados por otros tags
 * @param filename Nombre del archivo
 * @param tagname Nombre del tag a eliminar
 * @return true si la eliminación fue exitosa, false en caso contrario
 */
bool eliminar_tag(const char* filename, const char* tagname) {
    if (!filename || !tagname) {
        log_error(logger, "[ELIMINAR TAG] Parámetros inválidos");
        return false;
    }

    log_debug(logger, "[ELIMINAR TAG] Eliminando %s:%s", filename, tagname);

    // Verificar que el tag existe
    if (!existe_tag(filename, tagname)) {
        log_error(logger, "[ELIMINAR TAG] El tag %s:%s no existe", filename, tagname);
        return false;
    }

    // Cargar metadata del tag antes de eliminarlo
    tag_metadata_t* metadata = NULL;
    if (!cargar_tag_metadata(filename, tagname, &metadata)) {
        log_error(logger, "[ELIMINAR TAG] Error al cargar metadata de %s:%s", filename, tagname);
        return false;
    }

    log_debug(logger, "[VALIDACIÓN DELETE] === ESTADO ANTES DE ELIMINAR %s:%s ===", filename, tagname);
    log_debug(logger, "[VALIDACIÓN DELETE] Total de bloques a procesar: %d", list_size(metadata->blocks));

    // Recorrer todos los bloques físicos referenciados por este tag
    int bloques_liberados = 0;
    for (int i = 0; i < list_size(metadata->blocks); i++) {
        int* physical_block_ptr = list_get(metadata->blocks, i);
        if (physical_block_ptr) {
            int physical_block = *physical_block_ptr;
            int refs_antes = contar_referencias_bloque_fisico(physical_block);

            log_debug(logger, "[ELIMINAR TAG] Procesando bloque físico %d", physical_block);
            log_debug(logger, "[VALIDACIÓN DELETE] Bloque físico %d tiene %d referencias antes de eliminar hard link",
                     physical_block, refs_antes);

            // Eliminar el hard link correspondiente a este bloque lógico
            if (!eliminar_hard_link_bloque(-1, filename, tagname, i)) {
                log_warning(logger, "[ELIMINAR TAG] Error al eliminar hard link para bloque lógico %d", i);
            }

            // Contar referencias restantes al bloque físico usando stat()
            int referencias = contar_referencias_bloque_fisico(physical_block);

            log_debug(logger, "[LIBERACIÓN BLOQUE] Bloque físico %d: %d refs -> %d refs (Diferencia: %d)",
                     physical_block, refs_antes, referencias, refs_antes - referencias);

            // Si no hay más referencias lógicas (<=1 significa solo archivo físico), marcar el bloque como libre
            if (referencias <= 1) {
                bloques_liberados++;
                log_debug(logger, "[LIBERACIÓN BLOQUE] ✓ Bloque físico %d será LIBERADO por DELETE (sin más referencias)", physical_block);
                if (fs_bitmap && fs_bitmap->bitarray) {
                    marcar_bloque_libre(-1, physical_block);
                    eliminar_bloque_fisico(physical_block);
                    eliminar_hash_entry(physical_block);
                    log_debug(logger, "[LIBERACIÓN BLOQUE] ✓ Bloque físico %d liberado completamente: bitmap actualizado, archivo eliminado y limpiado con ceros, hash removido", physical_block);
                } else {
                    log_error(logger, "[LIBERACIÓN BLOQUE] Error: bitmap no inicializado, no se puede liberar bloque %d", physical_block);
                }
            } else {
                log_debug(logger, "[LIBERACIÓN BLOQUE] × Bloque físico %d NO se libera (todavía tiene %d referencias)",
                         physical_block, referencias);
            }
        }
    }

    log_debug(logger, "[VALIDACIÓN DELETE] === RESUMEN ELIMINACIÓN %s:%s ===", filename, tagname);
    log_debug(logger, "[VALIDACIÓN DELETE] Total de bloques procesados: %d", list_size(metadata->blocks));
    log_debug(logger, "[VALIDACIÓN DELETE] Bloques físicos liberados: %d", bloques_liberados);
    log_debug(logger, "[VALIDACIÓN DELETE] ========================================");

    // Liberar metadata
    liberar_tag_metadata(metadata);

    // Eliminar el directorio del tag
    char* tag_path = obtener_path_tag(filename, tagname);
    if (!tag_path) {
        log_error(logger, "[ELIMINAR TAG] Error al obtener path del tag %s:%s", filename, tagname);
        return false;
    }

    log_debug(logger, "[ELIMINAR TAG] Eliminando directorio: %s", tag_path);

    // Eliminar archivos dentro del directorio del tag
    DIR* dir = opendir(tag_path);
    if (dir) {
        struct dirent* entry;
        while ((entry = readdir(dir)) != NULL) {
            if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
                continue;
            }

            char* file_path = string_from_format("%s/%s", tag_path, entry->d_name);
            if (remove(file_path) != 0) {
                log_warning(logger, "[ELIMINAR TAG] Error al eliminar archivo: %s", file_path);
            } else {
                log_debug(logger, "[ELIMINAR TAG] Archivo eliminado: %s", entry->d_name);
            }
            free(file_path);
        }
        closedir(dir);
    }

    // Eliminar el directorio del tag
    if (rmdir(tag_path) != 0) {
        log_error(logger, "[ELIMINAR TAG] Error al eliminar directorio del tag: %s", tag_path);
        free(tag_path);
        return false;
    }

    log_debug(logger, "[ELIMINAR TAG] Directorio del tag eliminado: %s", tag_path);
    free(tag_path);

    // Verificar si el directorio del archivo quedó vacío (sin otros tags)
    char* file_path = obtener_path_file(filename);
    if (file_path) {
        DIR* file_dir = opendir(file_path);
        if (file_dir) {
            bool directorio_vacio = true;
            struct dirent* entry;
            while ((entry = readdir(file_dir)) != NULL) {
                if (strcmp(entry->d_name, ".") != 0 && strcmp(entry->d_name, "..") != 0) {
                    directorio_vacio = false;
                    break;
                }
            }
            closedir(file_dir);

            // Si no hay más tags, eliminar también el directorio del archivo
            if (directorio_vacio) {
                if (rmdir(file_path) == 0) {
                    log_debug(logger, "[ELIMINAR TAG] Directorio del archivo eliminado: %s", file_path);
                } else {
                    log_warning(logger, "[ELIMINAR TAG] Error al eliminar directorio del archivo: %s", file_path);
                }
            }
        }
        free(file_path);
    }

    log_debug(logger, "[ELIMINAR TAG] Tag %s:%s eliminado exitosamente", filename, tagname);
    return true;
}
