#ifndef STORAGE_CONEXION_H
#define STORAGE_CONEXION_H

#include "storage_config.h"
#include "storage_filesystem.h"
#include "storage_errors.h"
#include <utils/module_tads.h>

#include <stdint.h>
#include <string.h>
#include <inttypes.h>
#include <commons/log.h>
#include <pthread.h>
#include <sockets/server.h>
#include "sockets/protocol.h"
#include "sockets/client.h"
#include <semaphore.h>
#include <unistd.h>
#include <dirent.h>
#include <sys/stat.h>

/**
 * @brief Inicializa las conexiones del servidor Storage
 *
 * Configura el servidor para aceptar conexiones de Workers.
 * Inicializa las estructuras necesarias para el manejo de conexiones
 * y prepara el servidor para escuchar en el puerto configurado.
 */
void iniciarConexiones();

/**
 * Función que mantiene el servidor en escucha continua,
 * aceptando nuevas conexiones de Workers y creando hilos
 * para procesarlas.
 */
int server_escuchar(char* server_name);

/**
 * Función ejecutada en un hilo separado para cada Worker conectado.
 * Maneja la recepción y procesamiento de peticiones del Worker,
 * enviando las respuestas correspondientes.
 */
void procesar_conexion(void* void_args);

/**
 * Cierra todas las conexiones activas, libera recursos de red
 * y limpia las estructuras de datos relacionadas con conexiones.
 */
void fin_conexion();

/**
 * @brief Contador de Workers actualmente conectados
 */
extern int workers_conectados;

/**
 * @brief Mutex para sincronización de acceso a workers_conectados
 */
extern pthread_mutex_t workers_mutex;

/**
 * @brief Registra la conexión de un nuevo Worker
 */
// Funciones para manejo de Workers
void worker_conectado(int worker_id);

/**
 * @brief Registra la desconexión de un Worker
 */
void worker_desconectado(int worker_id);

/**
 * @brief Maneja la operación CREATE para crear un nuevo File:Tag
 *
 * @param query_id ID único de la consulta
 * @param archivo Nombre del archivo a crear
 * @param tag Nombre del tag a crear
 * @return storage_error_t Código de error (STORAGE_SUCCESS si es exitoso)
 *
 * Crea un nuevo archivo con el tag especificado en estado WORK_IN_PROGRESS.
 * Si el archivo ya existe, solo crea el nuevo tag.
 */
storage_error_t manejar_storage_create(int query_id, const char* archivo, const char* tag);

/**
 * @brief Maneja la operación TRUNCATE para cambiar el tamaño de un File:Tag
 *
 * @param query_id ID único de la consulta
 * @param archivo Nombre del archivo a truncar
 * @param tag Nombre del tag a truncar
 * @param tamaño Nuevo tamaño en bytes para el File:Tag
 * @return storage_error_t Código de error (STORAGE_SUCCESS si es exitoso)
 *
 * Modifica el tamaño del File:Tag especificado. Puede aumentar o reducir
 * el tamaño, asignando o liberando bloques según sea necesario.
 * Solo permite truncar File:Tags en estado WORK_IN_PROGRESS.
 */
storage_error_t manejar_storage_truncate(int query_id, const char* archivo, const char* tag, int tamaño);

/**
 * @brief Maneja la operación WRITE para escribir un bloque completo en un File:Tag
 *
 * @param query_id ID único de la consulta
 * @param archivo Nombre del archivo donde escribir
 * @param tag Nombre del tag donde escribir
 * @param numero_bloque Número del bloque lógico donde escribir
 * @param datos Datos a escribir
 * @return storage_error_t Código de error (STORAGE_SUCCESS si es exitoso)
 *
 * Escribe un bloque completo (BLOCK_SIZE bytes) en la posición especificada del File:Tag.
 * Implementa copy-on-write cuando hay múltiples referencias a un bloque.
 * Solo permite escribir en File:Tags en estado WORK_IN_PROGRESS.
 * Los datos deben tener exactamente BLOCK_SIZE bytes.
 */
storage_error_t manejar_storage_write(int query_id, const char* archivo, const char* tag, int numero_bloque, const char* datos);

/**
 * @brief Maneja la operación READ para leer un bloque completo de un File:Tag
 *
 * @param query_id ID único de la consulta
 * @param archivo Nombre del archivo a leer
 * @param tag Nombre del tag a leer
 * @param numero_bloque Número del bloque lógico a leer
 * @param datos_output Puntero donde se almacenarán los datos leídos
 * @return storage_error_t Código de error (STORAGE_SUCCESS si es exitoso)
 *
 * Lee un bloque completo del File:Tag especificado.
 * Puede leer File:Tags en cualquier estado (WORK_IN_PROGRESS o COMMITED).
 */
storage_error_t manejar_storage_read(int query_id, const char* archivo, const char* tag, int numero_bloque, char** datos_output);

/**
 * @brief Maneja la operación TAG para copiar un File:Tag a otro destino
 *
 * @param query_id ID único de la consulta
 * @param archivo_origen Nombre del archivo origen
 * @param tag_origen Nombre del tag origen
 * @param archivo_destino Nombre del archivo destino
 * @param tag_destino Nombre del tag destino
 * @return storage_error_t Código de error (STORAGE_SUCCESS si es exitoso)
 *
 * Copia un File:Tag existente a un nuevo destino, creando hard links
 * a los mismos bloques físicos para implementar deduplicación.
 * El File:Tag destino se crea en estado WORK_IN_PROGRESS.
 */
storage_error_t manejar_storage_tag(int query_id, const char* archivo_origen, const char* tag_origen, const char* archivo_destino, const char* tag_destino);

/**
 * @brief Maneja la operación COMMIT para confirmar un File:Tag
 *
 * @param query_id ID único de la consulta
 * @param archivo Nombre del archivo a commitear
 * @param tag Nombre del tag a commitear
 * @return storage_error_t Código de error (STORAGE_SUCCESS si es exitoso)
 *
 * Cambia el estado de un File:Tag de WORK_IN_PROGRESS a COMMITED.
 * Agrega los hashes de todos los bloques al índice para permitir deduplicación.
 * Una vez commiteado, el File:Tag se vuelve de solo lectura.
 */
storage_error_t manejar_storage_commit(int query_id, const char* archivo, const char* tag);

/**
 * @brief Maneja la operación DELETE para eliminar un File:Tag
 *
 * @param query_id ID único de la consulta
 * @param archivo Nombre del archivo del tag a eliminar
 * @param tag Nombre del tag a eliminar
 * @return storage_error_t Código de error (STORAGE_SUCCESS si es exitoso)
 *
 * Elimina un File:Tag del sistema, liberando sus bloques físicos
 * si no tienen más referencias (hard links).
 * Puede eliminar File:Tags en cualquier estado.
 */
storage_error_t manejar_storage_delete(int query_id, const char* archivo, const char* tag);

// ==================== FUNCIONES DE MANEJO DE LOCKS ====================

/**
 * @brief Inicializa el sistema de FileTag locks
 */
void inicializar_sistema_locks();

/**
 * @brief Intenta adquirir un lock sobre un FileTag
 * @param query_id ID de la query que solicita el lock
 * @param archivo Nombre del archivo
 * @param tag Nombre del tag
 * @param client_socket Socket del cliente para notificaciones
 * @return true si se adquirió el lock, false si ya está ocupado
 */
bool adquirir_filetag_lock(int query_id, const char* archivo, const char* tag, int client_socket, int worker_id);

/**
 * @brief Libera un lock sobre un FileTag
 * @param query_id ID de la query que posee el lock
 * @param archivo Nombre del archivo
 * @param tag Nombre del tag
 * @return true si se liberó el lock, false si hubo error
 */
bool liberar_filetag_lock(int query_id, const char* archivo, const char* tag);

/**
 * @brief Libera todos los locks poseídos por una query específica
 * @param query_id ID de la query cuyos locks se liberarán
 */
void liberar_locks_de_query(int query_id);

/**
 * @brief Verifica si una query tiene permisos para acceder a un FileTag
 * @param query_id ID de la query
 * @param archivo Nombre del archivo
 * @param tag Nombre del tag
 * @return true si la query tiene el lock, false caso contrario
 */
bool verificar_permisos_filetag(int query_id, const char* archivo, const char* tag);



#endif // STORAGE_CONEXION_H
