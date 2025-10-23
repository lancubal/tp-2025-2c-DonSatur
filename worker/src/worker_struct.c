#include "worker_estruc.h"

t_bitarray* bitmap_frames;                    //Manipulación de un bloque de memoria a nivel de bits.
extern marco_fisico_control_t* array_marcos_control; //control de marcos fisicos
size_t cantidad_frames = 0;
size_t TAMANIO_PAGINA_MOCK = 64;

// Funcion de busqueda de fileTag en lista global 
filesTags_memoria_t* buscar_fileTag(int PID) {
    bool verificar_mismo_PID(void * ptr) {
        filesTags_memoria_t* fileTag = (filesTags_memoria_t*)ptr;
        return fileTag->PID == PID;
    }
    //pthread_mutex_lock(&mutex_procesos_en_memoria); -- acomodarlo 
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
    array_marcos_control = calloc(cantidad_frames, sizeof(marco_fisico_control_t));
    log_info(logger, "Memoria física inicializada. Frames disponibles: %zu.", cantidad_frames);
}

int contar_frames_libres() {
    int libres = 0;
    for(int i = 0; i < cantidad_frames; i++)
        if(!bitarray_test_bit(bitmap_frames, i)) libres++; //Devuelve el valor del bit de la posicion indicada.
    return libres;
}

int* reservar_frames_libres(int cantidad) {
    int* frames = malloc(sizeof(int) * cantidad);
    int encontrados = 0;
    for(int i = 0; i < cantidad_frames && encontrados < cantidad; i++) {
        if (!bitarray_test_bit(bitmap_frames, i)) {         // valida si el bit esta libre
            bitarray_set_bit(bitmap_frames, i);             //Setea el valor del bit de la posicion indicada.
            frames[encontrados++] = i;
        }
    }

    if(encontrados < cantidad) {                            // validacion de si no hay suficientes
        for(int j = 0; j < encontrados; ++j) {
            bitarray_clean_bit(bitmap_frames, frames[j]);   //Limpia el valor del bit de la posicion indicada.
        }
        free (frames);
        return NULL;
    }
    return frames;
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
filesTags_memoria* inicializar_filetag(int PID, size_t tamanio_filetag_bytes) {
    
    //no reservamos mas frames, ES A DEMANDA

    fileTags_memoria_t* fileTag = malloc(sizeof(fileTags_memoria_t));
    if(fileTag == NULL){
        return NULL;
    }

    fileTag->PID = PID;
    fileTag->tamanio = tamanio_filetag_bytes;

    size_t tam_pagina = TAMANIO_PAGINA_MOCK;
    size_t cant_Pag = ceil((double)tamanio_filetag_bytes / tam_pagina);

    //Asignar e inicializar la Tabla de Páginas (UN SOLO NIVEL)
    fileTag->tabla_de_paginas = malloc(cant_Pag * sizeof(tabla_pagina_t));
    if (fileTag->tabla_de_paginas == NULL) {
        log_error(logger, "Error al asignar Tabla de Pagina para el PID %d", PID);
        free(fileTag);
        return NULL;
    }

     //Llenar la Tabla de Páginas, deben estar todas ausentes pues es a demanda 
    for (size_t i = 0; i < cant_Pag; i++) {
        tabla_pagina_t* entrada = &fileTag->tabla_de_paginas[i];

        entrada->frame = -1;                 // No asignado
        entrada->bitDePresencia = false;     // AUSENTE
        entrada->bitDeModificacion = false;  // Limpio
        entrada->bitDeUso = false;           // No usado
        entrada->ultima_referencia = 0;      // Nunca accedida
        entrada->numero_pagina_virtual = i;  // El índice 'i' es el nro de página/bloque lógico
    }
   
    //Limpieza
    log_info(logger, "FileTag con PID %d inicializado exitosamente.", PID);

    return fileTag;
}


/*
Esta función toma la dirección lógica (offset dentro del FileTag) y la convierte en la ubicación física 
(número de marco y desplazamiento), además de manejar el Page Fault.
*/

direccion_fisica_t traducir_direccion(int PID, int direccion_logica) {
    direccion_fisica_t resultado;
    
    // ** MOCKEAMOS el tamanio de página obtenido del Handshake con Storage **
    size_t tam_pagina = TAMANIO_PAGINA_MOCK; 
    
    // 1. Calcular Número de Página Virtual (Vp) y Desplazamiento
    int nro_pagina_virtual = direccion_logica / tam_pagina;
    int desplazamiento = direccion_logica % tam_pagina;

    // 2. Buscar FileTag y su Tabla de Páginas
    filesTags_memoria_t* fileTag = buscar_fileTag(PID);

    if (fileTag == NULL) {
        log_error(logger, "PID %d (File:Tag) no encontrado en lista de procesos activos.", PID);
        resultado.nro_frame = -1;
        resultado.entrada_pagina = NULL;
        return resultado;
    }
    
    // Obtenemos la cantidad total de páginas que debería tener el FileTag (ES SOLO PARA PODER VAL)
    size_t cant_paginas = ceil((double)fileTag->tamanio / tam_pagina); // uso ceil para redondear hacia arriba
    
    // 3. Validar Acceso
    if (nro_pagina_virtual >= cant_paginas) {
        log_error(logger, "Acceso fuera de rango para PID %d. Dirección lógica %d. Nro. Pagina: %d", 
                  PID, direccion_logica, nro_pagina_virtual);
        resultado.nro_frame = -1;
        resultado.entrada_pagina = NULL;
        return resultado;
    }
    
    // Obtener la entrada de página y preparar el resultado
    tabla_pagina_t* entrada = &fileTag->tabla_de_paginas[nro_pagina_virtual];
    resultado.entrada_pagina = entrada;
    resultado.desplazamiento = desplazamiento;

    // 4. Verificar Presencia (Page Fault)
    
    if (!entrada->bitDePresencia) {
        log_warning(logger, "Page Fault detectado para PID %d, Página %d. Llamando a manejador.", PID, nro_pagina_virtual);
        
        // Llama al manejador para resolver el fallo.
        int frame_asignado = manejar_page_fault(PID, entrada); 
        
        // El manejador se encarga de que la página ya esté en memoria.
        // Solo resta obtener el resultado de la traducción con el frame_asignado
        resultado.nro_frame = frame_asignado;
        
        // El resto de los bits ya fueron actualizados por manejar_page_fault
        return resultado;
    }

    // 5. Traducción Final y Actualización de Bits
    int nro_frame = entrada->frame;
    resultado.nro_frame = nro_frame;

    // Actualizar Bit de Uso y el timestamp para LRU/CLOCK-M
    entrada->bitDeUso = true;
    entrada->ultima_referencia = time(NULL);

    // *La dirección física real es: espacio_usuario + (nro_frame * tam_pagina) + desplazamiento*
    
    return resultado;
}


// Retorna un puntero al marco de control de la página víctima (LRU)
marco_fisico_control_t* elegir_victima_lru() {
    marco_fisico_control_t* victima_candidata = NULL;
    time_t tiempo_mas_antiguo = LONG_MAX; // Inicializamos con un valor muy grande

    // Iteramos sobre todos los marcos físicos (índices 0 a cantidad_frames - 1)
    for (int i = 0; i < cantidad_frames; i++) {
        // Obtenemos el marco de control. 
        marco_fisico_control_t* marco_control = &array_marcos_control[i];
        
        // Verificamos si el marco está ocupado (asumimos que si entrada_asociada no es NULL, está ocupado)
        if (marco_control->entrada_asociada != NULL) {
            tabla_pagina_t* entrada = marco_control->entrada_asociada;

            // Comparamos el tiempo de última referencia
            if (entrada->ultima_referencia < tiempo_mas_antiguo) {
                tiempo_mas_antiguo = entrada->ultima_referencia;
                victima_candidata = marco_control;
            }
        }
    }
    
    // Si la memoria está llena, siempre debe retornar una víctima válida.
    return victima_candidata; 
}

// Resuelve el Page Fault. Retorna el índice del marco asignado (>= 0).
int manejar_page_fault(int PID, tabla_pagina_t* entrada_fallida) {
    int frame_asignado;
    
    // 1. OBTENER UN MARCO (Libre o Víctima)

    if (contar_frames_libres() > 0) {
        // Caso A: HAY marcos libres -> Asignar el primero libre
        log_info(logger, "Page Fault: Hay marcos libres. Asignando uno.");
        
        // reservamos 1 frame. La función nos devuelve el índice del frame reservado.
        int* frame_libre_ptr = reservar_frames_libres(1); 
        frame_asignado = frame_libre_ptr[0];
        free(frame_libre_ptr);
        
    } else {
        // Caso B: NO HAY marcos libres -> Elegir y reemplazar una víctima (LRU)
        log_warning(logger, "Page Fault: Memoria llena. Iniciando reemplazo LRU.");
        
        marco_fisico_control_t* marco_victima = elegir_victima_lru();
        frame_asignado = marco_victima->entrada_asociada->frame; // El frame físico a reutilizar
        
        // 1.1. IMPACTAR A STORAGE si la víctima estaba MODIFICADA (Dirty Bit = 1)
        tabla_pagina_t* entrada_victima = marco_victima->entrada_asociada;

        if (entrada_victima->bitDeModificacion) {
            log_warning(logger, "Víctima sucia (PID %d, Pág %d). Impactando a Storage...", 
                        marco_victima->PID_propietario, marco_victima->numero_pagina_virtual);
            
            // ** MOCK - INTERACCIÓN CON STORAGE (Persistencia) 
        }

        // 1.2. LIBERAR el marco en la tabla de la víctima (actualizar su tabla)
        entrada_victima->bitDePresencia = false;
        entrada_victima->frame = -1; // Desvinculamos el marco
        // 1.3. El bitmap_frames NO se toca, ya que el marco sigue OCUPADO (por la nueva página).
    }
    
    // 2. CARGAR LA NUEVA PÁGINA (desde Storage)

    // ** MOCK - INTERACCIÓN CON STORAGE (Carga) **
    log_info(logger, "Cargando página (PID %d, Pág %d) de Storage al Frame %d.", 
             PID, entrada_fallida->numero_pagina_virtual, frame_asignado);
            
    // 3. ACTUALIZAR LAS ESTRUCTURAS DE CONTROL DE LA NUEVA PÁGINA
    
    // 3.1. Actualizar la ENTRADA DE TABLA de la nueva página (la que falló)
    entrada_fallida->frame = frame_asignado;
    entrada_fallida->bitDePresencia = true;
    entrada_fallida->bitDeUso = true;                   // Se acaba de usar
    entrada_fallida->bitDeModificacion = false;         // Se carga limpia
    entrada_fallida->ultima_referencia = time(NULL);    // Actualizar timestamp LRU
    
    // 3.2. Actualizar el control del MARCO FÍSICO
    marco_fisico_control_t* marco_control = &array_marcos_control[frame_asignado];
    marco_control->PID_propietario = PID;
    marco_control->numero_pagina_virtual = entrada_fallida->numero_pagina_virtual;
    marco_control->entrada_asociada = entrada_fallida;

    return frame_asignado;
}





  







