#ifndef STORAGE_FILESYSTEM_H
#define STORAGE_FILESYSTEM_H

#include <stdint.h>
#include <stdbool.h>
#include <commons/collections/dictionary.h>
#include <commons/bitarray.h>
#include <commons/collections/list.h>

// Enumeración para el estado de un File:Tag
typedef enum {
    WORK_IN_PROGRESS,
    COMMITED
} tag_estado_t;

// Estructura para metadata de un File:Tag
typedef struct {
    int tamaño;                 // Tamaño total del File:Tag
    tag_estado_t estado;        // Estado: WORK_IN_PROGRESS o COMMITED
    t_list* blocks;             // Lista ordenada de números de bloques físicos
} tag_metadata_t;

// Estructura del superblock
typedef struct {
    int fs_size;        // Tamaño total del FS en bytes
    int block_size;     // Tamaño de cada bloque en bytes
    int total_blocks;   // Número total de bloques
} superblock_t;

// Estructura para el bitmap con mmap
typedef struct {
    t_bitarray* bitarray;     // Bitarray
    void* mapped_memory;      // Memoria mapeada del archivo
    int fd;                   // File descriptor del archivo
    size_t file_size;         // Tamaño del archivo mapeado
    int total_blocks;         // Número total de bloques
} bitmap_t;

// Estructura para entrada del índice de hash
typedef struct {
    char* hash_md5;     // Hash MD5 del bloque (32 chars + null terminator)
    int block_number;   // Número del bloque físico
} hash_entry_t;

// Estructura para el índice de hash de bloques
typedef struct {
    t_dictionary* hash_to_block;    // hash -> block_number
    t_dictionary* block_to_hash;    // block_number -> hash
} hash_index_t;

// Variables globales del FS
extern superblock_t* fs_superblock;
extern bitmap_t* fs_bitmap;
extern hash_index_t* fs_hash_index;

// Funciones para manejo del superblock
superblock_t* crear_superblock(int fs_size, int block_size);
void liberar_superblock(superblock_t* superblock);
bool cargar_superblock_desde_archivo(const char* path);
bool guardar_superblock_en_archivo(const char* path);

// Funciones para manejo del bitmap
bitmap_t* crear_bitmap(int total_blocks);
void liberar_bitmap(bitmap_t* bitmap);
bool cargar_bitmap_desde_archivo(const char* path);
bool guardar_bitmap_en_archivo(const char* path);
bool marcar_bloque_ocupado(int query_id, int block_number);
bool marcar_bloque_libre(int query_id, int block_number);
bool esta_bloque_ocupado(int block_number);
int buscar_bloque_libre();

// Funciones para manejo del índice de hash
hash_index_t* crear_hash_index();
void liberar_hash_index(hash_index_t* index);
bool cargar_hash_index_desde_archivo(const char* path);
bool guardar_hash_index_en_archivo(const char* path);
void agregar_hash_entry(const char* hash, int block_number);
int buscar_bloque_por_hash(const char* hash);
char* buscar_hash_por_bloque(int block_number);
void eliminar_hash_entry(int block_number);

// Funciones auxiliares para manejo de bloques con hash MD5
char* calcular_hash_md5(const void* data, size_t size);
int buscar_o_crear_bloque_por_contenido(int query_id, const void* data, size_t size);
bool verificar_integridad_bloque(int block_number, const void* data, size_t size);

// Funciones para manejo de bloques físicos (archivos)
char* obtener_path_bloque_fisico(int block_number);
bool crear_bloque_fisico(int block_number);
bool escribir_bloque_fisico(int block_number, const void* data, size_t size);
bool leer_bloque_fisico(int block_number, void* buffer, size_t size);
bool eliminar_bloque_fisico(int block_number);
bool existe_bloque_fisico(int block_number);
bool liberar_bloque_completo(int block_number);

// Funciones para manejo de Files y Tags
char* obtener_path_file(const char* filename);
char* obtener_path_tag(const char* filename, const char* tagname);
char* obtener_path_metadata(const char* filename, const char* tagname);
char* obtener_path_logical_blocks(const char* filename, const char* tagname);
char* obtener_path_logical_block(const char* filename, const char* tagname, int block_index);

bool crear_file(const char* filename);
bool crear_tag(const char* filename, const char* tagname);
bool eliminar_file(const char* filename);
bool eliminar_tag(const char* filename, const char* tagname);
bool existe_file(const char* filename);
bool existe_tag(const char* filename, const char* tagname);

bool copiar_tag(const char* archivo_origen, const char* tag_origen, const char* archivo_destino, const char* tag_destino);

bool commit_tag(const char* filename, const char* tagname);

// Funciones para manejo de metadata
tag_metadata_t* crear_tag_metadata(int tamaño, tag_estado_t estado);
void liberar_tag_metadata(tag_metadata_t* metadata);
bool cargar_tag_metadata(const char* filename, const char* tagname, tag_metadata_t** metadata);
bool guardar_tag_metadata(const char* filename, const char* tagname, tag_metadata_t* metadata);
char* tag_estado_to_string(tag_estado_t estado);
tag_estado_t string_to_tag_estado(const char* estado_str);

// Funciones para manejo de bloques lógicos (hard links)
bool crear_hard_link_bloque(int query_id, const char* filename, const char* tagname, int block_index, int physical_block);
bool eliminar_hard_link_bloque(int query_id, const char* filename, const char* tagname, int block_index);
bool agregar_bloque_a_tag(const char* filename, const char* tagname, int physical_block);

bool escribir_bloque_logico(int query_id, const char* filename, const char* tagname, int block_index, const void* data, size_t size);
bool leer_bloque_logico(int query_id, const char* filename, const char* tagname, int block_index, void* buffer, size_t buffer_size);

// Funciones para truncate
bool truncar_archivo(const char* filename, const char* tagname, int nuevo_tamaño);
bool reducir_tamaño_archivo(const char* filename, const char* tagname, tag_metadata_t* metadata, int nuevo_tamaño);
bool aumentar_tamaño_archivo(const char* filename, const char* tagname, tag_metadata_t* metadata, int nuevo_tamaño);
int contar_referencias_bloque_fisico(int physical_block);

// Función para eliminar tags
bool eliminar_tag(const char* filename, const char* tagname);

#endif // STORAGE_FILESYSTEM_H
