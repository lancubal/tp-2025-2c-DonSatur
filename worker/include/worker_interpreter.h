#ifndef WORKER_INTERPRETER_H
#define WORKER_INTERPRETER_H

#include "worker_config.h"
#include "worker_memoria.h"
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

// Estructura para el estado del intérprete
typedef struct {
    char* archivo_query_actual;
    FILE* archivo_abierto;
    int pc;
    bool ejecutando;
    t_list* lineas_cache; // Cache pequeño de líneas leídas
} t_interpreter_state;

// Variables globales del intérprete
extern t_interpreter_state* interpreter_state;
extern t_log* logger;
extern worker_config_t* worker_config;
extern int socketMaster; // Socket para comunicación con Master
extern int socketStorage; // Socket para comunicación con Storage

// ==================== FUNCIONES PRINCIPALES ====================
void inicializar_interpreter();
void finalizar_interpreter();

// ==================== GESTIÓN DE QUERIES ====================
bool cargar_archivo_query(char* path_archivo);
void cerrar_archivo_query();
t_instruccion* leer_siguiente_instruccion();
t_instruccion* parsear_instruccion(char* linea);
void ir_a_linea(int numero_linea);

// ==================== EJECUCIÓN DE QUERIES ====================
bool ejecutar_query_desde_archivo(char* path_archivo);
bool ejecutar_query_desde_pc(int pc_inicial);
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
 * @return true si la operación fue exitosa
 */
bool solicitar_crear_archivo(char* archivo, char* tag);

/**
 * @brief Solicita truncate de un archivo al Storage
 * @param archivo Nombre del archivo
 * @param tag Tag del archivo
 * @param tamaño Nuevo tamaño del archivo
 * @return true si la operación fue exitosa
 */
bool solicitar_truncate_archivo(char* archivo, char* tag, int tamaño);

/**
 * @brief Solicita datos de un archivo al Storage
 * @param archivo Nombre del archivo
 * @param direccion_base Dirección base de lectura
 * @param tamaño Cantidad de bytes a leer
 * @return Datos leídos (debe liberarse)
 */
char* solicitar_datos_storage(char* archivo, int direccion_base, int tamaño);

/**
 * @brief Notifica una escritura al Storage
 * @param archivo Nombre del archivo
 * @param tag Tag del archivo
 * @param direccion_base Dirección base de escritura
 * @param datos Datos a escribir
 * @return true si la operación fue exitosa
 */
bool notificar_escritura_storage(char* archivo, char* tag, int direccion_base, char* datos);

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
bool enviar_datos_read_master(char* datos, int tamaño);

// ==================== CONTROL DE EJECUCIÓN ====================
void pausar_ejecucion();
void reanudar_ejecucion();
void detener_ejecucion();
int obtener_pc_actual();
bool esta_ejecutando();

#endif // WORKER_INTERPRETER_H
