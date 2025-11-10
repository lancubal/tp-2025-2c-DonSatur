#ifndef CICLO_DE_INSTRUCCION_H
#define CICLO_DE_INSTRUCCION_H

#include "worker_config.h"
#include "worker_struct.h"
#include "worker_conexion.h"
#include <utils/module_tads.h>
#include <utils/logger.h>

#include <stdint.h>
#include <string.h>
#include <inttypes.h>
#include <commons/log.h>
#include <commons/string.h>
#include <commons/collections/list.h>
#include <commons/collections/dictionary.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <time.h>
#include <sys/socket.h>
#include "sockets/protocol.h"

// Tipos de instrucciones
typedef enum {
    WAIT,
    CREATE,
    TRUNCATE,
    WRITE,
    READ_OP,
    TAG,
    COMMIT,
    FLUSH,
    DELETE,
    END
} t_tipo_instruccion;

// Estructura para tracking de locks por query
typedef struct {
    char* archivo;
    char* tag;
    int query_id;
    bool is_locked;
    time_t lock_acquired_time;
} t_query_lock_tracker;

// Estructura para representar una instrucción parseada
typedef struct {
    t_tipo_instruccion tipo;
    char* archivo;
    char* tag;
    char* archivo_destino;    // Para TAG
    char* tag_destino;        // Para TAG
    char* datos;              // Para WRITE
    int direccion_base;       // Para READ/WRITE
    int tamaño;              // Para READ/TRUNCATE
    int retardo;             // Para WAIT
} t_instruccion;

extern t_log* logger;
extern worker_config_t* worker_config;
extern int socketMaster; // Socket para comunicación con Master
extern int socketStorage; // Socket para comunicación con Storage
extern bool desalojo_pendiente;
extern bool cancelacion_pendiente;

t_instruccion* leer_siguiente_instruccion();
t_instruccion* parsear_instruccion(char* linea);
bool parsear_archivo_tag(char* archivo_tag, char** archivo, char** tag);

bool ejecutar_instruccion(t_instruccion* instruccion);

// ==================== IMPLEMENTACIÓN DE INSTRUCCIONES ====================
bool ejecutar_wait(t_instruccion* instruccion);
bool ejecutar_create(t_instruccion* instruccion);
bool ejecutar_truncate(t_instruccion* instruccion);
bool ejecutar_write(t_instruccion* instruccion);
bool ejecutar_read(t_instruccion* instruccion);
bool ejecutar_tag(t_instruccion* instruccion);
bool ejecutar_commit(t_instruccion* instruccion);
bool ejecutar_flush(t_instruccion* instruccion);
bool ejecutar_delete(t_instruccion* instruccion);
bool ejecutar_end(t_instruccion* instruccion);


void ciclo_de_instruccion(t_worker_query_execution* query);

// ==================== FUNCIONES AUXILIARES ====================

/**
 * @brief Parsea una cadena "ARCHIVO:TAG" en archivo y tag separados
 * @param archivo_tag Cadena en formato "ARCHIVO:TAG"
 * @param archivo Puntero donde almacenar el archivo (debe liberarse)
 * @param tag Puntero donde almacenar el tag (debe liberarse)
 * @return true si el parsing fue exitoso, false en caso contrario
 */
bool parsear_archivo_tag(char* archivo_tag, char** archivo, char** tag);

/**
 * @brief Crea una nueva estructura de instrucción
 * @return Puntero a la nueva instrucción (debe liberarse)
 */
t_instruccion* crear_instruccion(void);

/**
 * @brief Libera una estructura de instrucción
 * @param instruccion Instrucción a liberar
 */
void liberar_instruccion(t_instruccion* instruccion);

/**
 * @brief Obtiene el nombre de una instrucción según su tipo
 * @param tipo Tipo de instrucción
 * @return Nombre de la instrucción
 */
char* obtener_nombre_instruccion(t_tipo_instruccion tipo);

// ==================== COMUNICACIÓN CON STORAGE ====================

/**
 * @brief Solicita la creación de un archivo al Storage
 * @param archivo Nombre del archivo
 * @param tag Tag del archivo
 * @param query_id ID de la query actual
 * @return true si la operación fue exitosa
 */
bool solicitar_crear_archivo(char* archivo, char* tag, int query_id);

/**
 * @brief Solicita truncate de un archivo al Storage
 * @param archivo Nombre del archivo
 * @param tag Tag del archivo
 * @param tamaño Nuevo tamaño del archivo
 * @param query_id ID de la query actual
 * @return true si la operación fue exitosa
 */
bool solicitar_truncate_archivo(char* archivo, char* tag, int tamaño, int query_id);

/**
 * @brief Solicita datos de un archivo al Storage
 * @param archivo Nombre del archivo
 * @param direccion_base Dirección base de lectura
 * @param tamaño Cantidad de bytes a leer
 * @return Datos leídos (debe liberarse)
 */
char* solicitar_datos_storage(char* archivo, int direccion_base, int tamaño);

/**
 * @brief Notifica una escritura al Storage (por bloques)
 * @param archivo Nombre del archivo
 * @param tag Tag del archivo
 * @param numero_bloque Número del bloque donde escribir
 * @param datos Datos a escribir
 * @param query_id ID de la query actual
 * @return true si la operación fue exitosa
 */
bool notificar_escritura_storage(char* archivo, char* tag, int numero_bloque, char* datos, int query_id);

/**
 * @brief Solicita crear un tag de un archivo al Storage
 * @param archivo_origen Archivo origen
 * @param tag_origen Tag origen
 * @param archivo_destino Archivo destino
 * @param tag_destino Tag destino
 * @return true si la operación fue exitosa
 */
bool solicitar_tag_archivo(char* archivo_origen, char* tag_origen, char* archivo_destino, char* tag_destino);

/**
 * @brief Solicita commit de un archivo al Storage
 * @param archivo Nombre del archivo
 * @param tag Tag del archivo
 * @return true si la operación fue exitosa
 */
bool solicitar_commit_archivo(char* archivo, char* tag);

/**
 * @brief Solicita flush de un archivo al Storage
 * @param archivo Nombre del archivo
 * @param tag Tag del archivo
 * @return true si la operación fue exitosa
 */
bool solicitar_flush_archivo(char* archivo, char* tag);

/**
 * @brief Solicita eliminar un archivo al Storage
 * @param archivo Nombre del archivo
 * @param tag Tag del archivo
 * @return true si la operación fue exitosa
 */
bool solicitar_delete_archivo(char* archivo, char* tag);

/**
 * @brief Solicita datos específicos del Storage usando número de bloque
 * @param archivo Nombre del archivo del cual leer
 * @param tag Tag del archivo
 * @param numero_bloque Número del bloque a leer
 * @param query_id ID de la query actual
 * @return String con los datos leídos (debe liberarse)
 */
char* solicitar_datos_read_storage(char* archivo, char* tag, int numero_bloque, int query_id);

// ==================== FUNCIONES AUXILIARES PARA BLOQUES ====================

/**
 * @brief Convierte una dirección base a número de bloque (página)
 * @param direccion_base Dirección base en bytes
 * @param block_size Tamaño de bloque (128 bytes)
 * @return Número de bloque correspondiente
 */
int direccion_a_bloque(int direccion_base, int block_size);

/**
 * @brief Convierte un número de bloque a dirección base
 * @param numero_bloque Número del bloque
 * @param block_size Tamaño de bloque (128 bytes)
 * @return Dirección base en bytes
 */
int bloque_a_direccion(int numero_bloque, int block_size);

/**
 * @brief Obtiene el tamaño de bloque del storage (128 bytes)
 * @return Tamaño del bloque
 */
int obtener_block_size(void);

/**
 * @brief Notifica el fin de la query al Master
 * @return true si la operación fue exitosa
 */
bool notificar_end_query(void);

// ==================== COMUNICACIÓN CON MASTER ====================

/**
 * @brief Envía datos de una operación READ al Master
 * @param datos Datos a enviar
 * @param tamaño Tamaño de los datos
 * @return true si la operación fue exitosa
 */
bool enviar_datos_read_master(char* archivo, char* tag, char* datos, int tamaño);

bool notificar_desalojo_query(t_worker_query_execution* query);

// ==================== FUNCIONES DE FILETAG LOCKING ====================

/**
 * @brief Solicita un lock sobre un FileTag al Storage
 * @param archivo Nombre del archivo
 * @param tag Nombre del tag
 * @param query_id ID de la query que solicita el lock
 * @return true si se adquirió el lock, false caso contrario
 */
bool solicitar_lock_filetag(char* archivo, char* tag, int query_id);

/**
 * @brief Libera un lock sobre un FileTag al Storage
 * @param archivo Nombre del archivo
 * @param tag Nombre del tag
 * @param query_id ID de la query que posee el lock
 * @return true si se liberó el lock, false caso contrario
 */
bool liberar_lock_filetag(char* archivo, char* tag, int query_id);

// ==================== FUNCIONES DE FILETAG LOCKING AUTOMÁTICO ====================

/**
 * @brief Inicializa el sistema de tracking de locks
 */
void inicializar_lock_tracker();

/**
 * @brief Verifica si la query actual ya tiene lock sobre un FileTag
 * @param query_id ID de la query
 * @param archivo Nombre del archivo
 * @param tag Nombre del tag
 * @return true si la query posee el lock, false caso contrario
 */
bool query_tiene_lock(int query_id, const char* archivo, const char* tag);

/**
 * @brief Registra un lock adquirido en el tracker
 * @param query_id ID de la query
 * @param archivo Nombre del archivo
 * @param tag Nombre del tag
 */
void registrar_lock_tracker(int query_id, const char* archivo, const char* tag);

/**
 * @brief Limpia todos los locks de una query
 * @param query_id ID de la query a limpiar
 */
void limpiar_locks_query(int query_id);

/**
 * @brief Adquiere automáticamente un lock si es necesario
 * @param archivo Nombre del archivo
 * @param tag Nombre del tag
 * @param query_id ID de la query que necesita el lock
 * @return true si ya tenía o pudo adquirir el lock, false caso contrario
 */
bool auto_adquirir_lock_si_necesario(const char* archivo, const char* tag, int query_id);

/**
 * @brief Busca un lock en el tracker por archivo y tag
 * @param archivo Nombre del archivo
 * @param tag Nombre del tag
 * @param query_id ID de la query
 * @return Puntero al tracker o NULL si no existe
 */
t_query_lock_tracker* buscar_lock_tracker(const char* archivo, const char* tag, int query_id);

#endif // CICLO_DE_INSTRUCCION_H
