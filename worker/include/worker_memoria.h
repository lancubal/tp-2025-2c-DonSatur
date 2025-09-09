#ifndef WORKER_MEMORIA_H
#define WORKER_MEMORIA_H

#include "worker_config.h"
#include <utils/module_tads.h>

#include <stdint.h>
#include <string.h>
#include <inttypes.h>
#include <commons/log.h>
#include <commons/string.h>
#include <commons/collections/list.h>
#include <commons/collections/dictionary.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>

// ==================== ESTRUCTURAS ====================

// Estructura simplificada para gestionar la memoria interna
typedef struct {
    // TODO: Agregar campos completos cuando implementemos la memoria real
    bool inicializada;
} t_memoria_interna;

// Variables globales de memoria
extern t_memoria_interna* memoria_interna;

// ==================== FUNCIONES PRINCIPALES ====================

/**
 * @brief Inicializa el subsistema de memoria interna
 */
void inicializar_memoria();

/**
 * @brief Finaliza el subsistema de memoria interna
 */
void finalizar_memoria();

// ==================== OPERACIONES DE MEMORIA (MOCKS) ====================

/**
 * @brief Escribe datos en la memoria interna
 * @param archivo Nombre del archivo
 * @param tag Tag del archivo
 * @param direccion_base Dirección base donde escribir
 * @param datos Datos a escribir
 * @param bytes Cantidad de bytes a escribir
 * @return true si la operación fue exitosa
 */
bool escribir_en_memoria(char* archivo, char* tag, int direccion_base, char* datos, int bytes);

/**
 * @brief Lee datos de la memoria interna
 * @param archivo Nombre del archivo
 * @param tag Tag del archivo
 * @param direccion_base Dirección base desde donde leer
 * @param bytes Cantidad de bytes a leer
 * @return Datos leídos (debe liberarse) o NULL si error
 */
char* leer_de_memoria(char* archivo, char* tag, int direccion_base, int bytes);

/**
 * @brief Carga datos desde Storage a memoria interna
 * @param archivo Nombre del archivo
 * @param tag Tag del archivo
 * @param direccion_base Dirección base
 * @param bytes Cantidad de bytes
 * @return true si la operación fue exitosa
 */
bool cargar_datos_desde_storage(char* archivo, char* tag, int direccion_base, int bytes);

/**
 * @brief Sincroniza datos de memoria con Storage
 * @param archivo Nombre del archivo
 * @param tag Tag del archivo
 * @return true si la operación fue exitosa
 */
bool sincronizar_con_storage(char* archivo, char* tag);

// ==================== FUNCIONES DE GESTIÓN (MOCKS) ====================

/**
 * @brief Muestra el estado actual de la memoria
 */
void mostrar_estado_memoria();

/**
 * @brief Verifica si hay espacio disponible en memoria
 * @param bytes_requeridos Bytes que se necesitan
 * @return true si hay espacio suficiente
 */
bool hay_espacio_disponible(int bytes_requeridos);

/**
 * @brief Limpia el cache de memoria
 */
void limpiar_cache_memoria();

#endif // WORKER_MEMORIA_H
