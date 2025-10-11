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
    for(int i = 0, i < cantidad_frames: i++)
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

//inicializando filetag en memoria
filesTags_memoria* inicializar_filetag(int PID,size_t size) {
    // obtenemos las paginas necesarias para el filetag
    int paginas_necesarias = (size +  worker_config->tam_memoria -1) / worker_config ->tam_pagina;
    // necesitamos reservar los marcos para estas paginas
    int* frames = reservar_frames_libres(paginas_necesarias);
    if(!frames) { // valido si frames esta en null
        log_error(logger, "No hay suficientes frames libres para el proceso con PID %d", PID);
        return NULL;
    }
}
