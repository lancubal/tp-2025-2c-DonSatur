#ifndef WORKER_STRUCT_H
#define WORKER_STRUCT_H

#include <commons/collections/list.h>
#include <commons/bitarray.h>
#include <utils/logger.h>
#include <stdlib.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>
#include <math.h>
#include <stdbool.h>
#include <string.h>
#include <pthread.h>
#include <semaphore.h>
#include "worker_config.h"
#include "worker_conexion.h"

typedef struct {
    int frame;                      // marco en donde se encuentra la pagina
    bool bit_de_Presencia;          // 1 si esta en memoria
    bool bit_de_Modificacion;       // 1 si fue escrita/modificada
    bool bit_de_Uso;                // 1 si fue recientemente accedida
    uint64_t ultima_referencia;     // contador de accesos para LRU (mayor = más reciente)
    int numero_de_pagina_virtual;
} tabla_pagina_t;

// Representacion de un proceso en memoria
typedef struct {
    char* file;                        //nombre del archivo asociado
    char* tag;                         //tag del archivo asociado
    size_t tamanio;                     //tamanio de filetag en bytes
    tabla_pagina_t* tabla_de_paginas;   //Puntero al espacio asignado en memoria
} filesTag_memoria_t;

// Estructura para devolver los resultados de la traducción
typedef struct {
    int nro_frame;
    int desplazamiento;
    tabla_pagina_t* entrada_pagina;   // Contexto de la página virtual
} direccion_fisica_t;

typedef struct {
    char* file;
    char* tag;
    tabla_pagina_t* entrada_asociada; // Puntero a la entrada de tabla de página del FileTag.
} marco_fisico_control_t;

// Helper para obtener query_id de forma segura (protección contra race conditions)
int get_current_query_id();

// Mutex para proteger estructuras de memoria compartidas
extern pthread_mutex_t mutex_fileTags_memoria;      // Protege filesTags_memoria
extern pthread_mutex_t mutex_bitmap_frames;         // Protege bitmap_frames
extern pthread_mutex_t mutex_marcos_control;        // Protege lista_marcos_fisicos_control
extern pthread_mutex_t mutex_espacio_usuario;       // Protege espacio_usuario

// Variables globales de estructuras de memoria
extern t_list* filesTags_memoria;                   // Lista de FileTags cargados en memoria
extern t_list* lista_marcos_fisicos_control;        // Lista de control de marcos físicos
extern t_bitarray* bitmap_frames;                   // Bitmap de frames ocupados/libres
extern void* espacio_usuario;                       // Espacio de memoria del usuario

/**
 * @brief Inicializa el subsistema de memoria interna
 */
void inicializar_memoria();

/**
 * @brief Finaliza el subsistema de memoria interna
 */
void finalizar_memoria();


/*
    * @brief Inicializa el bitmap de frames de memoria
*/
void inicializar_bitmap_frames();

/*
    * @brief Cuenta la cantidad de frames libres en memoria
    * @return Cantidad de frames libres
*/
int contar_frames_libres();

/*
    * @brief Reserva una cantidad específica de frames libres en memoria
    * @param cantidad Cantidad de frames a reservar
    * @return Array con los índices de los frames reservados, NULL si no hay suficientes frames libres
*/
int* reservar_frames_libres(int cantidad);

/*
    * @brief Libera los frames reservados en memoria
    * @param frames_a_liberar Array con los índices de los frames a liberar
    * @param cantidad Cantidad de frames a liberar
*/
void liberar_frames_reservados(int* frames_a_liberar, size_t cantidad);

/*
    * @brief Inicializa un nuevo FileTag en memoria
    * @param file Nombre del archivo
    * @param tag Nombre del tag
    * @param tamanio_filetag_bytes Tamaño del FileTag en bytes
    * @return Puntero al FileTag inicializado, NULL si hubo error
*/
filesTag_memoria_t* inicializar_filetag(char* file, char* tag, size_t tamanio_filetag_bytes);

/*
    * @brief Redimensiona un FileTag existente en memoria (para TRUNCATE)
    * @param fileTag FileTag a redimensionar
    * @param nuevo_tamanio Nuevo tamaño en bytes
    * @return true si fue exitoso, false en caso contrario
*/
bool redimensionar_filetag(filesTag_memoria_t* fileTag, size_t nuevo_tamanio);

/*
    * @brief Busca un FileTag en la lista de filesTags_memoria por su file y tag
    * @param file Nombre del archivo
    * @param tag Nombre del tag
    * @return Puntero al FileTag si se encuentra, NULL si no existe
*/
filesTag_memoria_t* buscar_fileTag(char* file, char* tag);

/*
    * @brief Traduce una dirección lógica a física, manejando Page Faults si es necesario
    * @param fileTag Puntero al FileTag en memoria
    * @param direccion_logica Dirección lógica (offset dentro del FileTag)
    * @return Estructura con número de marco físico, desplazamiento y entrada de página
*/
direccion_fisica_t* traducir_direccion(filesTag_memoria_t* fileTag, int direccion_logica);

/*
    * @brief Elige una víctima para reemplazo usando el algoritmo LRU
    * @return Puntero al marco de control de la página víctima
*/
marco_fisico_control_t* elegir_victima_lru();

/*
    * @brief Elige una víctima para reemplazo usando el algoritmo CLOCK-M (Clock Modificado)
    * @return Puntero al marco de control de la página víctima
*/
marco_fisico_control_t* elegir_victima_clock_m();

/*
    * @brief Trae una página desde Storage a memoria, manejando el Page Fault
    * @param fileTag Puntero al FileTag en memoria
    * @param entrada_fallida Puntero a la entrada de página que causó el fallo
    * @return Índice del marco asignado (>= 0)
*/
int manejar_page_fault(filesTag_memoria_t* fileTag, tabla_pagina_t* entrada_fallida);

/*
    * @brief Carga una página desde Storage a un marco específico en memoria
    * @param fileTag Puntero al FileTag en memoria
    * @param entrada Puntero a la entrada de página a cargar
    * @param frame_asignado Índice del marco físico donde cargar la página
    * @return true si la operación fue exitosa, false en caso contrario
*/
bool cargar_pagina_desde_storage(filesTag_memoria_t* fileTag, tabla_pagina_t* entrada, int frame_asignado);

/*
    * @brief Escribe una página modificada de memoria al Storage
    * @param marco_victima Marco físico que contiene la página modificada a escribir
    * @return true si la operación fue exitosa, false en caso contrario
*/
bool escribir_pagina_modificada_storage(marco_fisico_control_t* marco_victima);

/*
    * @brief Sincroniza todas las páginas modificadas de un FileTag específico al Storage
    * @param file Nombre del archivo
    * @param tag Nombre del tag
*/
void sincronizar_paginas_modificadas(char* file, char* tag);

/*
    * @brief Sincroniza todas las páginas modificadas de todos los FileTags en memoria al Storage
*/
void sincronizar_todas_las_paginas_modificadas();

/*
    * @brief Limpia los bits de modificación de todas las páginas de un FileTag después de un COMMIT
    * @param file Nombre del archivo
    * @param tag Nombre del tag
    *
    * Esta función debe llamarse después de un COMMIT exitoso para asegurar que las páginas
    * que fueron deduplicadas en el Storage no mantengan el bit M=1 en memoria del worker
*/
void limpiar_bits_modificacion_filetag(char* file, char* tag);

/*
    * @brief Lee datos de un FileTag en memoria
    * @param fileTag Puntero al FileTag en memoria
    * @param direccion_base Dirección base desde donde leer
    * @param buffer Buffer donde almacenar los datos leídos
    * @param bytes Cantidad de bytes a leer
    * @return true si la lectura fue exitosa, false en caso contrario
*/
bool leer(filesTag_memoria_t* fileTag, int direccion_base, char* buffer, int bytes);

/*
    * @brief Escribe datos en un FileTag en memoria
    * @param fileTag Puntero al FileTag en memoria
    * @param direccion_base Dirección base desde donde escribir
    * @param datos Datos a escribir
    * @param bytes Cantidad de bytes a escribir
    * @return true si la escritura fue exitosa, false en caso contrario
*/
bool escribir(filesTag_memoria_t* fileTag, int direccion_base, char* datos, int bytes);

// ==================== FUNCIONES DE DIAGNÓSTICO ====================

/**
 * @brief Muestra todos los FileTags cargados en memoria
 */
void mostrar_filetags_en_memoria();

/**
 * @brief Muestra la tabla de páginas y el estado de cada registro para un FileTag
 * @param ft Puntero al FileTag
 */
void mostrar_tabla_paginas_filetag(filesTag_memoria_t* ft);

/**
 * @brief Muestra el estado del bitmap de frames
 */
void mostrar_estado_bitmap();

#endif
