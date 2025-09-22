#include "worker_estruc.h"

// Funcion de busqueda de fileTag en lista global 
filesTags_en_memoria_t* buscar_fileTag(int PID) {
    bool verificar_mismo_PID(void * ptr) {
        filesTags_en_memoria_t* fileTag = (filesTags_en_memoria_t*)ptr;
        return fileTag->PID == PID;
    }
    // pthread_mutex_lock(&mutex_procesos_en_memoria); -- Mutex para proteger el acceso a procesos_en_memoria
    filesTags_en_memoria_t* resultado = (filesTags_en_memoria_t*)list_find(filesTags_en_memoria, verificar_mismo_PID );
    //pthread_mutex_unlock(&mutex_procesos_en_memoria);
    return resultado;
}

