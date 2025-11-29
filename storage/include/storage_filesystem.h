#ifndef STORAGE_FILESYSTEM_H
#define STORAGE_FILESYSTEM_H

#include <stdint.h>
#include <stdbool.h>
#include <commons/collections/dictionary.h>
#include <commons/bitarray.h>
#include <commons/collections/list.h>
#include <storage_config.h>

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
extern storage_config_t* storage_config;

/**
 * @brief Crea una nueva estructura de superblock
 *
 * @param fs_size Tamaño total del filesystem en bytes
 * @param block_size Tamaño de cada bloque en bytes
 * @return superblock_t* Puntero al superblock creado, NULL si hay error
 */
superblock_t* crear_superblock(int fs_size, int block_size);

/**
 * @brief Libera la memoria asociada a un superblock
 */
void liberar_superblock(superblock_t* superblock);

/**
 * @brief Carga el superblock desde un archivo en disco
 *
 * @param path Ruta al archivo del superblock
 * @return bool true si la carga fue exitosa, false en caso contrario
 *
 * Lee el archivo superblock.config y carga los valores en fs_superblock global.
 */
bool cargar_superblock_desde_archivo(const char* path);

/**
 * @brief Crea una nueva estructura de bitmap para manejo de bloques libres/ocupados
 *
 * @param total_blocks Número total de bloques a manejar en el bitmap
 * @return bitmap_t* Puntero al bitmap creado, NULL si hay error
 *
 * Crea e inicializa un bitmap con todos los bloques marcados como libres.
 * Usa memory mapping
 */
bitmap_t* crear_bitmap(int total_blocks);

/**
 * @brief Libera la memoria y recursos asociados a un bitmap
 *
 * Desmapea la memoria, cierra el file descriptor y libera todas las estructuras.
 */
void liberar_bitmap(bitmap_t* bitmap);

/**
 * @brief Carga el bitmap desde un archivo mapeado en memoria
 *
 * @param path Ruta al archivo del bitmap
 * @return bool true si la carga fue exitosa, false en caso contrario
 *
 * Mapea el archivo bitmap.bin en memoria y lo asocia con fs_bitmap global.
 * Si el archivo no existe, lo crea con todos los bloques libres.
 */
bool cargar_bitmap_desde_archivo(const char* path);

/**
 * @brief Guarda el bitmap actual en disco
 *
 * @param path Ruta donde guardar el archivo del bitmap
 * @return bool true si se guardó exitosamente, false en caso contrario
 *
 * Sincroniza el bitmap en memoria con el archivo en disco.
 * Usa msync para asegurar que los datos se escriban físicamente.
 */
bool guardar_bitmap_en_archivo(const char* path);

/**
 * @brief Marca un bloque como ocupado en el bitmap
 *
 * @param query_id ID de la consulta
 * @param block_number Número del bloque a marcar como ocupado
 * @return bool true si se marcó exitosamente, false en caso contrario
 *
 * Cambia el bit correspondiente al bloque en el bitmap a 1 (ocupado).
 */
bool marcar_bloque_ocupado(int query_id, int block_number);

/**
 * @brief Marca un bloque como libre en el bitmap
 *
 * @param query_id ID de la consulta
 * @param block_number Número del bloque a marcar como libre
 * @return bool true si se marcó exitosamente, false en caso contrario
 *
 * Cambia el bit correspondiente al bloque en el bitmap a 0 (libre).
 */
bool marcar_bloque_libre(int query_id, int block_number);

/**
 * @brief Verifica si un bloque está marcado como ocupado
 *
 * @param block_number Número del bloque a verificar
 * @return bool true si el bloque está ocupado, false si está libre
 *
 * Consulta el estado del bit correspondiente en el bitmap.
 */
bool esta_bloque_ocupado(int block_number);

/**
 * @brief Busca el primer bloque libre disponible en el filesystem
 *
 * @return int Número del primer bloque libre, -1 si no hay bloques disponibles
 *
 * Recorre el bitmap secuencialmente buscando el primer bit en 0.
 * No marca el bloque como ocupado, solo lo encuentra.
 */
int buscar_bloque_libre();

/**
 * @brief Crea una nueva estructura de índice de hash para deduplicación
 *
 * @return hash_index_t* Puntero al índice creado, NULL si hay error
 *
 * Inicializa los diccionarios bidireccionales para mapear hashes MD5
 * con números de bloques físicos, permitiendo deduplicación eficiente.
 */
hash_index_t* crear_hash_index();

/**
 * @brief Libera la memoria asociada al índice de hash
 *
 * @param index Puntero al índice de hash a liberar
 *
 * Libera todos los diccionarios y entradas de hash almacenadas.
 */
void liberar_hash_index(hash_index_t* index);

/**
 * @brief Carga el índice de hash desde un archivo en disco
 *
 * @param path Ruta al archivo del índice de hash
 * @return bool true si la carga fue exitosa, false en caso contrario
 *
 * Lee el archivo hash_index.bin y reconstruye los diccionarios bidireccionales.
 * Si el archivo no existe, crea un índice vacío.
 */
bool cargar_hash_index_desde_archivo(const char* path);

/**
 * @brief Guarda el índice de hash actual en disco
 *
 * @param path Ruta donde guardar el archivo del índice
 * @return bool true si se guardó exitosamente, false en caso contrario
 *
 * Serializa todas las entradas del índice en formato binario.
 */
bool guardar_hash_index_en_archivo(const char* path);

/**
 * @brief Agrega una nueva entrada al índice de hash
 *
 * @param hash Hash MD5 del contenido del bloque (string de 32 caracteres)
 * @param block_number Número del bloque físico asociado
 *
 * Crea una relación bidireccional hash <-> block_number en los diccionarios.
 * Permite encontrar bloques por contenido para deduplicación.
 */
void agregar_hash_entry(const char* hash, int block_number);

/**
 * @brief Busca un bloque físico por su hash MD5
 *
 * @param hash Hash MD5 a buscar (string de 32 caracteres)
 * @return int Número del bloque físico, -1 si no se encuentra
 *
 * Permite implementar deduplicación encontrando bloques con contenido idéntico.
 */
int buscar_bloque_por_hash(const char* hash);

/**
 * @brief Busca el hash MD5 asociado a un bloque físico
 *
 * @param block_number Número del bloque físico
 * @return char* Hash MD5 del bloque, NULL si no se encuentra
 *
 * El string devuelto debe ser liberado por el caller.
 */
char* buscar_hash_por_bloque(int block_number);

/**
 * @brief Elimina una entrada del índice de hash
 *
 * @param block_number Número del bloque físico cuya entrada eliminar
 *
 * Remueve la relación bidireccional del bloque en ambos diccionarios.
 * Usado cuando se libera un bloque físico completamente.
 */
void eliminar_hash_entry(int block_number);

/**
 * @brief Calcula el hash MD5 de un bloque de datos
 *
 * @param data Puntero a los datos para calcular el hash
 * @param size Tamaño de los datos en bytes
 * @return char* String con el hash
 *
 * Utiliza la librería crypto de commons para calcular el hash.
 */
char* calcular_hash_md5(const void* data, size_t size);

/**
 * @brief Busca un bloque existente con el contenido dado o crea uno nuevo
 *
 * @param query_id ID de la consulta
 * @param data Datos del bloque
 * @param size Tamaño de los datos
 * @return int Número del bloque físico (existente o nuevo), -1 si hay error
 *
 * Implementa deduplicación: si existe un bloque con el mismo contenido,
 * devuelve su número. Si no existe, crea un nuevo bloque y lo agrega al índice.
 */
// NO SE ESTA USANDO, SERIVIRIA PARA DEDUPLICAR DURANTE LA ESCRITURA
int buscar_o_crear_bloque_por_contenido(int query_id, const void* data, size_t size);

/**
 * @brief Verifica la integridad de un bloque comparando su hash
 *
 * @param block_number Número del bloque físico a verificar
 * @param data Datos esperados del bloque
 * @param size Tamaño de los datos
 * @return bool true si el hash coincide, false en caso contrario
 *
 * Calcula el hash del contenido actual del bloque y lo compara
 * con el hash esperado para detectar corrupción de datos.
 */
// NO SE ESTA USANDO, PERMITE VERIFICAR INTEGRIDAD DE BLOQUES
bool verificar_integridad_bloque(int block_number, const void* data, size_t size);

/**
 * @brief Obtiene la ruta completa de un archivo de bloque físico
 *
 * @param block_number Número del bloque físico
 * @return char* Ruta completa al archivo del bloque, debe ser liberada por el caller
 *
 * Construye la ruta: {MOUNT_DIR}/blocks/{block_number}.bin
 * Usado para operaciones de I/O sobre bloques físicos individuales.
 */
char* obtener_path_bloque_fisico(int block_number);

/**
 * @brief Crea un nuevo archivo de bloque físico en el filesystem
 *
 * @param block_number Número del bloque físico a crear
 * @return bool true si se creó exitosamente, false en caso contrario
 *
 * Crea el archivo {MOUNT_DIR}/blocks/{block_number}.bin inicializado con ceros.
 * No marca el bloque como ocupado en el bitmap (debe hacerse por separado).
 */
bool crear_bloque_fisico(int block_number);

/**
 * @brief Escribe datos en un bloque físico
 *
 * @param block_number Número del bloque físico donde escribir
 * @param data Datos a escribir
 * @param size Tamaño de los datos en bytes
 * @return bool true si se escribió exitosamente, false en caso contrario
 *
 * Sobrescribe completamente el contenido del archivo del bloque.
 * Si el bloque no existe, lo crea automáticamente.
 */
bool escribir_bloque_fisico(int block_number, const void* data, size_t size);

/**
 * @brief Lee datos de un bloque físico
 *
 * @param block_number Número del bloque físico a leer
 * @param buffer Buffer donde almacenar los datos leídos
 * @param size Tamaño máximo a leer en bytes
 * @return bool true si se leyó exitosamente, false en caso contrario
 *
 * Lee el contenido completo del archivo del bloque en el buffer proporcionado.
 */
bool leer_bloque_fisico(int block_number, void* buffer, size_t size);

/**
 * @brief Elimina físicamente un archivo de bloque del filesystem
 *
 * @param block_number Número del bloque físico a eliminar
 * @return bool true si se eliminó exitosamente, false en caso contrario
 *
 * Borra el archivo {MOUNT_DIR}/blocks/{block_number}.bin del disco.
 * No actualiza el bitmap (debe hacerse por separado).
 */
bool eliminar_bloque_fisico(int block_number);

/**
 * @brief Verifica si existe un archivo de bloque físico
 *
 * @param block_number Número del bloque físico a verificar
 * @return bool true si el archivo existe, false en caso contrario
 *
 * Comprueba la existencia del archivo sin abrirlo.
 */
bool existe_bloque_fisico(int block_number);

/**
 * @brief Libera completamente un bloque físico del sistema
 *
 * @param block_number Número del bloque físico a liberar
 * @return bool true si se liberó exitosamente, false en caso contrario
 *
 * Operación completa que: elimina el archivo físico, actualiza el bitmap,
 * y remueve la entrada del índice de hash.
 * Solo debe llamarse cuando no hay más referencias al bloque.
 */
bool liberar_bloque_completo(int block_number);

/**
 * @brief Obtiene la ruta del directorio de un archivo
 *
 * @param filename Nombre del archivo
 * @return char* Ruta completa al directorio: {MOUNT_DIR}/files/{filename}
 */
char* obtener_path_file(const char* filename);

/**
 * @brief Obtiene la ruta del directorio de un tag específico
 *
 * @param filename Nombre del archivo
 * @param tagname Nombre del tag
 * @return char* Ruta completa: {MOUNT_DIR}/files/{filename}/{tagname}
 */
char* obtener_path_tag(const char* filename, const char* tagname);

/**
 * @brief Obtiene la ruta del archivo de metadata de un tag
 *
 * @param filename Nombre del archivo
 * @param tagname Nombre del tag
 * @return char* Ruta completa: {MOUNT_DIR}/files/{filename}/{tagname}/metadata.bin
 */
char* obtener_path_metadata(const char* filename, const char* tagname);

/**
 * @brief Obtiene la ruta del directorio de bloques lógicos de un tag
 *
 * @param filename Nombre del archivo
 * @param tagname Nombre del tag
 * @return char* Ruta completa: {MOUNT_DIR}/files/{filename}/{tagname}/logical_blocks
 */
char* obtener_path_logical_blocks(const char* filename, const char* tagname);

/**
 * @brief Obtiene la ruta de un bloque lógico específico (hard link)
 *
 * @param filename Nombre del archivo
 * @param tagname Nombre del tag
 * @param block_index Índice del bloque lógico
 * @return char* Ruta completa al hard link del bloque lógico
 */
char* obtener_path_logical_block(const char* filename, const char* tagname, int block_index);

/**
 * @brief Crea la estructura de directorios para un nuevo archivo
 *
 * @param filename Nombre del archivo a crear
 * @return bool true si se creó exitosamente, false en caso contrario
 *
 * Crea el directorio {MOUNT_DIR}/files/{filename} con los permisos adecuados.
 */
bool crear_file(const char* filename);

/**
 * @brief Crea un nuevo tag dentro de un archivo existente
 *
 * @param filename Nombre del archivo (debe existir)
 * @param tagname Nombre del tag a crear
 * @return bool true si se creó exitosamente, false en caso contrario
 *
 * Crea la estructura completa: directorio del tag, metadata inicial
 * y directorio de bloques lógicos. El tag se crea en estado WORK_IN_PROGRESS.
 */
bool crear_tag(const char* filename, const char* tagname);

/**
 * @brief Elimina completamente un archivo y todos sus tags
 *
 * @param filename Nombre del archivo a eliminar
 * @return bool true si se eliminó exitosamente, false en caso contrario
 *
 * Operación destructiva que elimina todos los tags del archivo,
 * libera sus bloques físicos y remueve toda la estructura de directorios.
 */
bool eliminar_file(const char* filename);

/**
 * @brief Elimina un tag específico de un archivo
 *
 * @param filename Nombre del archivo
 * @param tagname Nombre del tag a eliminar
 * @return bool true si se eliminó exitosamente, false en caso contrario
 *
 * Libera todos los bloques físicos del tag,
 * elimina su metadata y remueve la estructura de directorios.
 */
bool eliminar_tag(const char* filename, const char* tagname);

/**
 * @brief Verifica si existe un archivo en el filesystem
 *
 * @param filename Nombre del archivo a verificar
 * @return bool true si el archivo existe, false en caso contrario
 *
 * Comprueba la existencia del directorio del archivo.
 */
bool existe_file(const char* filename);

/**
 * @brief Verifica si existe un tag específico en un archivo
 *
 * @param filename Nombre del archivo
 * @param tagname Nombre del tag a verificar
 * @return bool true si el tag existe, false en caso contrario
 *
 * Comprueba la existencia del directorio del tag y su archivo de metadata.
 */
bool existe_tag(const char* filename, const char* tagname);

/**
 * @brief Copia un tag existente a un nuevo destino (OPERACION TAG)
 *
 * @param archivo_origen Nombre del archivo origen
 * @param tag_origen Nombre del tag origen
 * @param archivo_destino Nombre del archivo destino
 * @param tag_destino Nombre del tag destino
 * @return bool true si se copió exitosamente, false en caso contrario
 *
 * Implementa deduplicación creando hard links a los mismos bloques físicos.
 * El tag destino se crea en estado WORK_IN_PROGRESS con la misma estructura
 * de bloques que el origen, pero referencias independientes.
 */
bool copiar_tag(const char* archivo_origen, const char* tag_origen, const char* archivo_destino, const char* tag_destino);

/**
 * @brief Cambia el estado de un tag a COMMITED (OPERACION COMMIT)
 *
 * @param filename Nombre del archivo
 * @param tagname Nombre del tag a commitear
 * @return bool true si se commiteó exitosamente, false en caso contrario
 *
 * Cambia el estado de WORK_IN_PROGRESS a COMMITED y agrega todos los
 * hashes de los bloques al índice para permitir deduplicación futura.
 * Un tag commiteado se vuelve de solo lectura.
 */
bool commit_tag(int query_id, const char* filename, const char* tagname);

/**
 * @brief Crea una nueva estructura de metadata para un tag
 *
 * @param tamaño Tamaño inicial del tag en bytes
 * @param estado Estado inicial del tag (WORK_IN_PROGRESS o COMMITED)
 * @return tag_metadata_t* Puntero a la metadata creada, NULL si hay error
 *
 * Inicializa la metadata con una lista vacía de bloques.
 * La lista de bloques debe poblarse según el tamaño especificado.
 */
tag_metadata_t* crear_tag_metadata(int tamaño, tag_estado_t estado);

/**
 * @brief Libera la memoria asociada a una estructura de metadata
 *
 * @param metadata Puntero a la metadata a liberar
 *
 * Libera la lista de bloques y la estructura principal.
 */
void liberar_tag_metadata(tag_metadata_t* metadata);

/**
 * @brief Carga la metadata de un tag desde su archivo en disco
 *
 * @param filename Nombre del archivo
 * @param tagname Nombre del tag
 * @param metadata Puntero donde almacenar la metadata cargada
 * @return bool true si se cargó exitosamente, false en caso contrario
 *
 * Lee el archivo metadata.bin del tag y reconstruye la estructura
 * con el tamaño, estado y lista de bloques físicos.
 */
bool cargar_tag_metadata(const char* filename, const char* tagname, tag_metadata_t** metadata);

/**
 * @brief Guarda la metadata de un tag en su archivo correspondiente
 *
 * @param filename Nombre del archivo
 * @param tagname Nombre del tag
 * @param metadata Metadata a guardar
 * @return bool true si se guardó exitosamente, false en caso contrario
 *
 * Serializa la metadata (tamaño, estado, lista de bloques)
 */
bool guardar_tag_metadata(const char* filename, const char* tagname, tag_metadata_t* metadata);

/**
 * @brief Convierte un estado de tag a su representación string
 *
 * @param estado Estado del tag
 * @return char* String representando el estado ("WORK_IN_PROGRESS" o "COMMITED")
 *
 * Usado para serialización y logging.
 */
char* tag_estado_to_string(tag_estado_t estado);

/**
 * @brief Convierte un string a estado de tag
 *
 * @param estado_str String del estado
 * @return tag_estado_t Estado correspondiente
 *
 * Usado para deserialización. Retorna WORK_IN_PROGRESS si el string no es válido.
 */
tag_estado_t string_to_tag_estado(const char* estado_str);

/**
 * @brief Crea un hard link entre un bloque lógico y un bloque físico
 *
 * @param query_id ID de la consulta
 * @param filename Nombre del archivo
 * @param tagname Nombre del tag
 * @param block_index Índice del bloque lógico
 * @param physical_block Número del bloque físico a enlazar
 * @return bool true si se creó exitosamente, false en caso contrario
 *
 * Crea un hard link en {logical_blocks}/{block_index} apuntando al bloque físico.
 */
bool crear_hard_link_bloque(int query_id, const char* filename, const char* tagname, int block_index, int physical_block);

/**
 * @brief Elimina un hard link de un bloque lógico
 *
 * @param query_id ID de la consulta
 * @param filename Nombre del archivo
 * @param tagname Nombre del tag
 * @param block_index Índice del bloque lógico a desenlazar
 * @return bool true si se eliminó exitosamente, false en caso contrario
 *
 * Elimina el hard link y reduce el contador de referencias del bloque físico.
 * Si el bloque no tiene más referencias, lo libera completamente.
 */
bool eliminar_hard_link_bloque(int query_id, const char* filename, const char* tagname, int block_index);

/**
 * @brief Agrega un bloque físico al final de la lista de bloques de un tag
 *
 * @param filename Nombre del archivo
 * @param tagname Nombre del tag
 * @param physical_block Número del bloque físico a agregar
 * @return bool true si se agregó exitosamente, false en caso contrario
 *
 * Función auxiliar para operaciones de truncate que aumentan el tamaño.
 * Actualiza la metadata del tag agregando el bloque a la lista.
 */
bool agregar_bloque_a_tag(const char* filename, const char* tagname, int physical_block);

/**
 * @brief Escribe datos en un bloque lógico específico de un tag
 *
 * @param query_id ID de la consulta
 * @param filename Nombre del archivo
 * @param tagname Nombre del tag
 * @param block_index Índice del bloque lógico donde escribir
 * @param data Datos a escribir
 * @param size Tamaño de los datos en bytes
 * @return bool true si se escribió exitosamente, false en caso contrario
 *
 * Implementa copy-on-write: si el bloque físico tiene múltiples referencias,
 * crea una copia antes de escribir.
 */
bool escribir_bloque_logico(int query_id, const char* filename, const char* tagname, int block_index, const void* data, size_t size);

/**
 * @brief Lee datos de un bloque lógico específico de un tag
 *
 * @param query_id ID de la consulta
 * @param filename Nombre del archivo
 * @param tagname Nombre del tag
 * @param block_index Índice del bloque lógico a leer
 * @param buffer Buffer donde almacenar los datos leídos
 * @param buffer_size Tamaño del buffer en bytes
 * @return bool true si se leyó exitosamente, false en caso contrario
 *
 * Lee el contenido completo del bloque físico asociado al bloque lógico.
 */
bool leer_bloque_logico(int query_id, const char* filename, const char* tagname, int block_index, void* buffer, size_t buffer_size);

/**
 * @brief Cambia el tamaño de un File:Tag (operación TRUNCATE)
 *
 * @param filename Nombre del archivo
 * @param tagname Nombre del tag
 * @param nuevo_tamaño Nuevo tamaño en bytes para el File:Tag
 * @return bool true si se truncó exitosamente, false en caso contrario
 *
 * Puede aumentar o reducir el tamaño del File:Tag. Si se aumenta,
 * asigna nuevos bloques. Si se reduce, libera bloques innecesarios.
 * Solo funciona con tags en estado WORK_IN_PROGRESS.
 */
bool truncar_archivo(const char* filename, const char* tagname, int nuevo_tamaño);

/**
 * @brief Reduce el tamaño de un File:Tag liberando bloques sobrantes
 *
 * @param filename Nombre del archivo
 * @param tagname Nombre del tag
 * @param metadata Metadata actual del tag
 * @param nuevo_tamaño Nuevo tamaño en bytes (menor al actual)
 * @return bool true si se redujo exitosamente, false en caso contrario
 *
 * Función auxiliar que elimina los bloques lógicos que exceden el nuevo tamaño
 * y libera los bloques físicos si no tienen más referencias.
 */
bool reducir_tamaño_archivo(const char* filename, const char* tagname, tag_metadata_t* metadata, int nuevo_tamaño);

/**
 * @brief Aumenta el tamaño de un File:Tag asignando nuevos bloques
 *
 * @param filename Nombre del archivo
 * @param tagname Nombre del tag
 * @param metadata Metadata actual del tag
 * @param nuevo_tamaño Nuevo tamaño en bytes (mayor al actual)
 * @return bool true si se aumentó exitosamente, false en caso contrario
 *
 * Función auxiliar que asigna y enlaza nuevos bloques físicos para alcanzar
 * el nuevo tamaño. Los bloques se inicializan con ceros.
 */
bool aumentar_tamaño_archivo(const char* filename, const char* tagname, tag_metadata_t* metadata, int nuevo_tamaño);

/**
 * @brief Cuenta cuántas referencias (hard links) tiene un bloque físico
 *
 * @param physical_block Número del bloque físico
 * @return int Número de referencias al bloque, 0 si no tiene referencias
 *
 * Función auxiliar para determinar si un bloque puede ser liberado.
 * Un bloque con 0 referencias puede eliminarse completamente del sistema.
 */
int contar_referencias_bloque_fisico(int physical_block);

/**
 * @brief Elimina un tag específico de un archivo
 *
 * @param filename Nombre del archivo
 * @param tagname Nombre del tag a eliminar
 * @return bool true si se eliminó exitosamente, false en caso contrario
 *
 * Operación DELETE que libera todos los bloques físicos del tag
 * (considerando referencias de otros tags), elimina su metadata
 * y remueve toda la estructura de directorios del tag.
 */
bool eliminar_tag(const char* filename, const char* tagname);

#endif // STORAGE_FILESYSTEM_H
