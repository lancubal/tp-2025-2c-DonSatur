#include "worker_estruc.h"

t_bitarray* bitmap_frames; //Manipulación de un bloque de memoria a nivel de bits.
size_t cantidad_frames = 0;

// Funcion de busqueda de fileTag en lista global 
filesTags_memoria_t* buscar_fileTag(int PID) {
    bool verificar_mismo_PID(void * ptr) {
        filesTags_memoria_t* fileTag = (filesTags_memoria_t*)ptr;
        return fileTag->PID == PID;
    }
    // pthread_mutex_lock(&mutex_procesos_en_memoria); -- Mutex para proteger el acceso a procesos_en_memoria
    filesTags_memoria_t* resultado = (filesTags_memoria_t*)list_find(filesTags_memoria, verificar_mismo_PID);
    //pthread_mutex_unlock(&mutex_procesos_en_memoria);
    return resultado;
}

/*
Como el size de los marcos son todos iguales necesitmas un bitmap.
Este se encarga de administrarlos diciendo si esta libre u ocupado 

=>  Inicializa el bitmap de frames de memoria principal.
    Calcula la cantidad de fram  según el tamaño de memoria y de página,
    y crea el bitmap con todos los frames libres.
*/

void inicializar_bitmap_frames() {
    cantidad_frames = worker_config->tam_memoria / worker_config->tam_pagina;
    size_t bytes_bitmap = (cantidad_frames + 7) / 8; // ver
    bitmap_frames = bitrray_crate_with_mode(calloc(bytes_bitmap, 1), bytes_bitmap, LSB_FIRST); //Crea y devuelve un puntero a una estructura t_bitarray.
}

int contar_frames_libres() {
    int libres = 0;
    for(int i = 0, i < cantidad_frames; i++)
        if(!bitarray_test_bit(bitmap_frames, i)) libres++; //Devuelve el valor del bit de la posicion indicada.
    return libres;
}

reservar_frames_libres(int cantidad) {
    int* frames = malloc(sizeof(int) * cantidad);
    int encontrados = 0;
    for(int i = 0; i < cantidad_frames; i++) {
            if (!bitarray_test_bit(bitmap_frames, i)) { // valida si el bit esta libre
                bitarray_set_bit(bitmap_frames, i); //Setea el valor del bit de la posicion indicada.
                frames[encontrados++] = i;
            }
    }

    if(encontrados < cantidad) { // validacion de si no hay suficientes
        for(int j = 0, j < encontrados; ++j) {
            bitarray_clean_bit(bitmap_frames, frames[j]); //Limpia el valor del bit de la posicion indicada.
        }
        free (frames);
        return NULL;
    }
    return frames;
}

/**
 * Descompone una dirección virtual en los índices de cada nivel de la tabla de páginas
 * y el desplazamiento dentro de la página.
 *
 * @param direccion             Dirección virtual a descomponer (número decimal).
 * @param niveles               Cantidad de niveles de la tabla de páginas.
 * @param entradas_por_tabla    Cantidad de entradas por tabla en cada nivel.
 * @param bits_desplazamiento   Cantidad de bits usados para el desplazamiento dentro de la página.
 * @return                      Estructura direccion_virtual_t con el array de entradas por nivel y el desplazamiento.
 */
direccion_virtual_t descomponer_direccion(size_t direccion, int niveles, int entradas_por_tabla, int bits_desplazamiento) {
    direccion_virtual_t dv;
    dv.entradas = malloc(sizeof(int) * niveles);

    // La dirección de página virtual es la dirección dividida por el tamaño de página
    size_t pagina_virtual = direccion / worker_config->tam_pagina;
    
    // El desplazamiento es el resto de dividir por el tamaño de página
    dv.desplazamiento = direccion % worker_config->tam_pagina;
    
    // Calcular el tamaño de página para el desplazamiento
    int tam_pagina = 1 << bits_desplazamiento; 

    // Descomponer la página virtual en índices de cada nivel
    for (int i = niveles - 1; i >= 0; i--) {
        dv.entradas[i] = pagina_virtual % entradas_por_tabla;
        pagina_virtual /= entradas_por_tabla;
    }

    return dv;
}

void liberar_frames_reservados(int* frames_a_liberar, size_t cantidad) {
    
    if (frames_a_liberar == NULL || cantidad == 0) 
        return;

    // Recorremos el array de índices de marcos que debemos liberar
    for (size_t i = 0; i < cantidad; i++) {
        int indice_frame = frames_a_liberar[i];
    
        bitarray_clean_bit(bitmap_frames, indice_frame); // pone 0 en los 
    }

}
    
//inicializando filetag en memoria
filesTags_memoria* inicializar_filetag(int PID, size_t cant_Pag) {
    
    fileTags_memoria_t* fileTag = malloc(sizeof(fileTags_memoria_t));
    fileTag->PID = PID;
    fileTag->cantidad_de_paginas = cant_Pag;

    //necesitamos reservar los marcos para estas paginas
    int* frames = reservar_frames_libres(cant_Pag);

    if(!frames) { // valido si frames esta en null
        log_error(logger, "No hay suficientes frames libres para el proceso con PID %d", PID);
        return NULL;
    }

    //Asignar e inicializar la Tabla de Páginas (UN SOLO NIVEL)
    fileTag->tabla_de_paginas = malloc(cant_Pag * sizeof(tabla_pagina_t));
    if (fileTag->tabla_de_paginas == NULL) {

        log_error(logger, "Error al asignar Tabla de Pagina para el PID %d", PID);

        //Liberar los marcos reservados que ya no se usarán
        liberar_frames_reservados(frames, cant_Pag); 

        free(fileTag);
        free(frames);

        return NULL;
    }

     //Llenar la Tabla de Páginas
    for (size_t i = 0; i < cant_Pag; i++) {
        // El índice i es el Número de Página Virtual (Vp)

        // Asigna el marco físico garantizado como libre por reservar_frames_libres()
        fileTag->tabla_de_paginas[i].frame = frames[i]; 

        // Inicializa el Bit de Presencia en 1 (Carga Completa)
        fileTag->tabla_de_paginas[i].bitDePresencia = 1; 
    }
   
    //Limpieza
    free(frames);
    return fileTag;
}


  







