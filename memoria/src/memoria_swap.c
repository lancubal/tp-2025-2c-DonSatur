#include "memoria_swap.h"

/**
 * Inicializa la estructura swapfile como una lista vacía.
 * Esta lista almacenará punteros a swap_proc_t, que contienen el PID y la cantidad de páginas
 * de cada proceso actualmente suspendido en SWAP.
 *
 * @return swapfile_t*  Puntero a la lista creada.
 */
swapfile_t* inicializar_swapfile() {
    return list_create();
}

bool comparar_offset_base(void* a, void* b) {
    swap_proc_t* pa = (swap_proc_t*)a;
    swap_proc_t* pb = (swap_proc_t*)b;
    return pa->offset_base < pb->offset_base;
}

/**
 * Agrega un proceso a la lista de procesos en SWAP.
 * Guarda el PID y el tamaño del proceso suspendido (en bytes).
 *
 * @param PID               PID del proceso a agregar.
 * @param tamanio_proceso   Tamaño del proceso en bytes.
 */
void agregar_proceso_swap(int PID, size_t tamanio_proceso, metricas_proceso_t* metricas) {
    size_t tam_pagina = memoria_config->tam_pagina;
    size_t paginas = (tamanio_proceso + tam_pagina - 1) / tam_pagina;

    // Ordenar la lista swapfile por offset_base
    list_sort(swapfile, comparar_offset_base);

    size_t offset = 0;
    for (int i = 0; i <= list_size(swapfile); i++) {
        size_t inicio_hueco, fin_hueco;
        if (i == list_size(swapfile)) {
            // Último hueco: desde el final del último proceso hasta "infinito"
            inicio_hueco = offset;
            swap_proc_t* nuevo = malloc(sizeof(swap_proc_t));
            nuevo->PID = PID;
            nuevo->size = tamanio_proceso;
            nuevo->offset_base = inicio_hueco;
            nuevo->accesos_tablas_paginas = metricas ? metricas->accesos_tablas_paginas : 0;
            nuevo->instrucciones_solicitadas = metricas ? metricas->instrucciones_solicitadas : 0;
            nuevo->bajadas_a_swap = metricas ? metricas->bajadas_a_swap : 0;
            nuevo->subidas_a_memoria = metricas ? metricas->subidas_a_memoria : 0;
            nuevo->lecturas_memoria = metricas ? metricas->lecturas_memoria : 0;
            nuevo->escrituras_memoria = metricas ? metricas->escrituras_memoria : 0;
            list_add_in_index(swapfile, i, nuevo);
            return;
        } else {
            swap_proc_t* entry = list_get(swapfile, i);
            inicio_hueco = offset;
            fin_hueco = entry->offset_base;
            size_t paginas_libres = (fin_hueco - inicio_hueco) / tam_pagina;
            if (paginas_libres >= paginas) {
                // Encontramos hueco suficiente
                swap_proc_t* nuevo = malloc(sizeof(swap_proc_t));
                nuevo->PID = PID;
                nuevo->size = tamanio_proceso;
                nuevo->offset_base = inicio_hueco;
                nuevo->accesos_tablas_paginas = metricas ? metricas->accesos_tablas_paginas : 0;
                nuevo->instrucciones_solicitadas = metricas ? metricas->instrucciones_solicitadas : 0;
                nuevo->bajadas_a_swap = metricas ? metricas->bajadas_a_swap : 0;
                nuevo->subidas_a_memoria = metricas ? metricas->subidas_a_memoria : 0;
                nuevo->lecturas_memoria = metricas ? metricas->lecturas_memoria : 0;
                nuevo->escrituras_memoria = metricas ? metricas->escrituras_memoria : 0;
                list_add_in_index(swapfile, i, nuevo);
                return;
            }
            offset = entry->offset_base + ((entry->size + tam_pagina - 1) / tam_pagina) * tam_pagina;
        }
    }
    log_error(logger, "Error al cargar proceso a SWAP PID=%d", PID);
}

/**
 * Quita un proceso de la lista de procesos en SWAP.
 * Libera la memoria asociada al registro del proceso.
 *
 * @param PID      PID del proceso a quitar.
 */
metricas_proceso_t* quitar_proceso_swap(int PID) {
    bool _mismo_PID(void* ptr) { return ((swap_proc_t*)ptr)->PID == PID; }
    swap_proc_t* entry = list_remove_by_condition(swapfile, _mismo_PID);
    if (entry) {
        metricas_proceso_t* metricas = malloc(sizeof(metricas_proceso_t));
        metricas->PID = entry->PID;
        metricas->accesos_tablas_paginas = entry->accesos_tablas_paginas;
        metricas->instrucciones_solicitadas = entry->instrucciones_solicitadas;
        metricas->bajadas_a_swap = entry->bajadas_a_swap;
        metricas->subidas_a_memoria = entry->subidas_a_memoria;
        metricas->lecturas_memoria = entry->lecturas_memoria;
        metricas->escrituras_memoria = entry->escrituras_memoria;
        free(entry);
        return metricas;
    }
    return NULL;
}

/**
 * Libera toda la estructura swapfile y la memoria de los registros de procesos suspendidos.
 * Debe llamarse al finalizar el módulo de memoria para evitar fugas de memoria.
 */
void liberar_swapfile() {
    void liberar_PID(void* ptr) { free(ptr); }
    list_destroy_and_destroy_elements(swapfile, liberar_PID);
}

/**
 * Escribe una página de un proceso en el archivo SWAP.
 * Calcula el offset correcto para que las páginas de distintos procesos no se mezclen.
 *
 * @param swap_file      Archivo SWAP abierto en modo escritura.
 * @param PID            PID del proceso.
 * @param pagina         Puntero a los datos de la página a escribir.
 * @param numero_pagina  Número de página dentro del proceso.
 */
void escribir_pagina_swap(FILE* swap_file, int PID, void* pagina, int numero_pagina) {
    size_t offset = calcular_offset_swap(PID, numero_pagina);
    fseek(swap_file, offset, SEEK_SET);
    fwrite(pagina, 1, memoria_config->tam_pagina, swap_file);
    //loggear_bytes_swap(pagina, PID, numero_pagina, offset, "ESCRIBIR");
}

/**
 * Lee una página de un proceso desde el archivo SWAP.
 * Calcula el offset correcto para que las páginas de distintos procesos no se mezclen.
 *
 * @param swap_file      Archivo SWAP abierto en modo lectura.
 * @param PID            PID del proceso.
 * @param buffer         Puntero al buffer donde se almacenarán los datos leídos.
 * @param numero_pagina  Número de página dentro del proceso.
 */
void leer_pagina_swap(FILE* swap_file, int PID, void* buffer, int numero_pagina) {
    size_t offset = calcular_offset_swap(PID, numero_pagina);
    fseek(swap_file, offset, SEEK_SET);
    size_t leidos = fread(buffer, 1, memoria_config->tam_pagina, swap_file);
    if (leidos != memoria_config->tam_pagina) {
        // Manejar error de lectura si es necesario
        log_warning(logger, "Se esperaban %d bytes pero se leyeron %zu bytes de swap", memoria_config->tam_pagina, leidos);
    }
    //loggear_bytes_swap(buffer, PID, numero_pagina, offset, "LEER");
}

/**
 * Calcula el offset (en bytes) dentro del archivo SWAP donde debe leerse o escribirse
 * una página de un proceso específico. El offset se determina sumando la cantidad de páginas
 * de todos los procesos que están antes en la lista swapfile, más el número de página dentro del proceso.
 *
 * @param PID            PID del proceso.
 * @param numero_pagina  Número de página dentro del proceso.
 * @return               Offset en bytes dentro del archivo SWAP.
 */
size_t calcular_offset_swap(int PID, int numero_pagina) {
    for (int i = 0; i < list_size(swapfile); i++) {
        swap_proc_t* entry = list_get(swapfile, i);
        if (entry->PID == PID)
            return entry->offset_base + numero_pagina * memoria_config->tam_pagina;
    }
    return 0; // Error: no encontrado
}

void loggear_bytes_swap(const void* buffer, int PID, int numero_pagina, size_t offset, const char* contexto) {
    char bytes_str[64] = {0};
    char ascii_str[32] = {0};
    const unsigned char* bytes = (const unsigned char*)buffer;
    for (int i = 0; i < 20; i++) {
        char byte[4];
        snprintf(byte, sizeof(byte), "%02X ", bytes[i]);
        strcat(bytes_str, byte);
        ascii_str[i] = (bytes[i] >= 32 && bytes[i] <= 126) ? bytes[i] : '.';
    }
    ascii_str[20] = '\0';
    log_debug(logger, "[%s][SWAP] PID=%d Pagina=%d Offset=%zu Bytes[0-19]: %s | ASCII: %s",
        contexto, PID, numero_pagina, offset, bytes_str, ascii_str);
}
