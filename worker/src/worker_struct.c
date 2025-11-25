#include "worker_struct.h"

char* espacio_usuario = NULL; // PREGUNTAR XQ CHAR ----------------------------------------------------------------
t_list* filesTags_memoria = NULL;
t_list* lista_marcos_fisicos_control = NULL;
t_bitarray* bitmap_frames;
size_t cantidad_frames = 0;
pthread_mutex_t mutex_fileTags_memoria = PTHREAD_MUTEX_INITIALIZER; // PREGUNTAR GPT

// INICIALIZAR MEMORIA
void inicializar_memoria(){
    filesTags_memoria = list_create();
    lista_marcos_fisicos_control = list_create();
    inicializar_bitmap_frames();
    for(int i = 0; i < cantidad_frames; i++) {
        marco_fisico_control_t* marco_control = malloc(sizeof(marco_fisico_control_t));
        marco_control->file = NULL;
        marco_control->tag = NULL;
        marco_control->entrada_asociada = NULL;
        list_add(lista_marcos_fisicos_control, marco_control);
    } 
    espacio_usuario = malloc(worker_config->tam_memoria); // le asigno al esp usuario el esp q viene de config
    //NO DEBERIAMOS PONER UN CONTROL? ----------------------------------------------------------------------------------------------
    memset(espacio_usuario, 0, worker_config->tam_memoria);
    //al espacio asignado usuario inicializo todos sus bytes en 0
    /*memset recorre todos los bytes del bloque (en este caso, worker_config->tam_memoria bytes) 
    y los pone a 0.
    Esto asegura que la memoria esté “limpia”, sin valores basura, 
    antes de usarla para almacenar datos del usuario.*/
}

void finalizar_memoria(){
    log_info(logger, "Sincronizando páginas modificadas antes de finalizar Worker");
    sincronizar_todas_las_paginas_modificadas(); // TENGO Q PROGRAMARLO ------ JUAN -------
    //Antes de liberar la memoria, revisa todas las páginas que fueron modificadas en memoria
    /*Evitar pérdida de datos - asegura que lo que hay en memoria refleje lo que hay en disco.
      Mantener coherencia entre memoria y almacenamiento - asegura que lo que hay en memoria refleje lo que hay en disco.
      Evitar errores en ejecuciones futuras - Si cargas el mismo archivo otra vez y los cambios previos no se guardaron → puedes tener datos inconsistentes o corruptos.
      Sistemas multiproceso - Si otro proceso o hilo accede al mismo archivo, sincronizar asegura que vea los cambios correctos antes de que la memoria se libere
    */
    list_destroy_and_destroy_elements(filesTags_memoria, free);
    list_destroy_and_destroy_elements(lista_marcos_fisicos_control, free);
    free(espacio_usuario);
    bitarray_destroy(bitmap_frames);
}

/*
typedef struct {
    char *bitarray;     // el buffer que vos le disaste (el calloc)
    size_t size;        // tamaño del buffer en bytes
    bit_numbering_mode_t mode; // LSB_FIRST o MSB_FIRST
} t_bitarray;
*/

void inicializar_bitmap_frames(){
cantidad_frames = worker_config->tam_memoria / storage_block_size; // tam_memo esta tmb en bytes
size_t bytes_bitmap = (cantidad_frames + 7)/ 8; // cant de bytes q ocupa mi bit_map
bitmap_frames = bitarray_create_with_mode(//inicializa todo el bit array en 0
    calloc(bytes_bitmap, 1),/*reservo la cantidad de bytes que precisa mi bit map. Reserva bytes_bitmap bytes.
                            Inicializa todo en 0 → todos los frames libres.
                            Esa memoria es el buffer físico donde se guardan los bits.*/
    bytes_bitmap,
    LSB_FIRST);
}

// 1 LLEGA UN PROCESO Y TENGO Q BUSCAR EN MP ESPACIO

int contar_frames_libres(){
    int libres = 0;
    for (int i = 0; i < cantidad_frames; i++){
        if(!bitarray_test_bit(bitmap_frames, i))
            libres++;
    }
    return libres;
}

int* reservar_frames_libres(int cantidad){ // simpre pedimos solo 1 es necesario cantidad? ---------------------------------------
    if(cantidad > contar_frames_libres()) //PREFUNTAR POR ESTE CAMBIO --------------------------------------------
        return NULL;
    
    int* frame_asignados = malloc(sizeof(int) * cantidad);
    int encontrado = 0;
    for (int i = 0; i < cantidad_frames; i++){
        if(!bitarray_test_bit(bitmap_frames, i)){
            bitarray_set_bit(bitmap_frames, i); //cambia mis bits de 0 a 1
            frame_asignados[encontrados++] = i;
        }
    }
    return frame_asignados;
}

void liberar_frames_reservados(int* frames_a_liberar, int cantidad) {
    if (frames_a_liberar == NULL || cantidad == 0)
        return;

    for (int i = 0; i < cantidad; i++) {
        int frame_a_liberar = frames_a_liberar[i];
        bitarray_clean_bit(bitmap_frames, frame_a_liberar);
    }
}

direccion_fisica_t* traducir_direccion(fileTag_memoria_t* fileTag, int direccion_logica){
    log_debug(logger, "[TRADUCIR DIRECCION] Traduciendo dirección lógica %d para %s:%s", 
    direccion_logica, fileTag->file, fileTag->tag);

    direccion_fisica_t* direccion_fisica_fileTag = malloc(sizeof(direccion_fisica_t));
     //NO DEBERIAMOS PONER UN CONTROL? ----------------------------------------------------------------------------------------------
     //direccion_fisica_fileTag != NULL
    
    // 1. Calculo pag virtual y desplazamiento
    int nro_pagina_virtual = direccion_logica / storage_block_size;
    int desplazamiento = direccion_logica % storage_block_size;

    //2. Valido Q no haya PF
    if(nro_pagina_virtual >= (fileTag->tamanio / storage_block_size)){ // >= xq si tengo 10 pags y el indice de mipv es 10 significa PF, xq tendría pags del 0 al 9 y 10 es pf
        log_error(logger, "[TRADUCIR DIRECCION] Acceso fuera de rango para %s:%s. Dirección lógica %d. Nro. Pagina: %d",
                  fileTag->file, fileTag->tag, direccion_logica, nro_pagina_virtual);
        direccion_fisica_fileTag->nro_frame = -1; // VER PARA CAMBIAR DIRECTAMENTE X UN LOG_ERROR -----------------------------------------------------------------------------------------
        return direccion_fisica_fileTag;
    }

    // 3. Obtener la entrada de página y preparar el resultado
    tabla_pagina_t* entrada = &fileTag->tabla_de_paginas[nro_pagina_virtual]; 
    //xq &fileTag & → obtiene la dirección de esa entrada, devolviendo un tabla_pagina_t*
    //Qué pasaría si no pusieras &
    //Esto modifica solo la copia local (entrada).
    //La TDP original dentro de fileTag no se ve afectada → cambios perdidos.
    direccion_fisica_fileTag->entrada_pagina = entrada;
    direccion_fisica_fileTag->desplazamiento = desplazamiento;

    //4. Verificar Presencia
    if(!entrada->bit_de_Presencia){
        log_debug(logger, "[TRADUCIR DIRECCION] Page Fault detectado para %s:%s, Página %d",
                    fileTag->file, fileTag->tag, nro_pagina_virtual);

        // Llama al manejador para resolver el fallo.
        int frame_asignado = manejar_page_fault(fileTag, entrada);
        
        // El manejador se encarga de que la página ya esté en memoria.
        direccion_fisica_fileTag->nro_frame = frame_asignado;

        entrada->bit_de_Presencia = true; //agregue
        actualizar_bits_TDP(entrada); // no se actualizaba la tdp antes de retornar la DF

        return direccion_fisica_fileTag;
    } 

    // 5. Traducción Final y Actualización de Bits
    direccion_fisica_fileTag->nro_frame = entrada->frame;

    // Actualizar Bit de Uso y el timestamp para LRU/CLOCK-M
    actualizar_TDP_para_algoritmo(entrada);

    return direccion_fisica_fileTag;
}

void actualizar_bits_TDP (tabla_pagina_t* TDP){
    TDP->ultima_referencia = time(NULL);
    TDP->bit_de_Uso = true;
}

int manejar_page_fault (fileTag_memoria_t* fileTag, tabla_pagina_t* entrada){
    
    int frame_asignado;

    if(contar_frames_libres() != 0){
        int* frame_asignado_ptr = reservar_frames_libres(1);
        frame_asignado = frame_asignado_ptr[0];
        free(frame_asignado_ptr);
    } else {
        marco_fisico_control_t* marco_victima = NULL;
        switch (worker_config->algoritmo_reemplazo){
        case LRU:
            log_debug(logger, "[PAGE FAULT] Memoria llena. Iniciando reemplazo LRU.");
            frame_victima = elegir_victima_lru(); // El frame físico a reutilizar
            break;
         
        case CLOCK_MODIFICADO:
            log_debug(logger, "[PAGE FAULT] Memoria llena. Iniciando reemplazo CLOCK MODIFICADO.");
            marco_victima = elegir_victima_clock_modificado();
            break;
        }

        frame_asignado = frame_victima->entrada_asociada->frame;

        // 1.1. IMPACTAR A STORAGE si la víctima estaba MODIFICADA (Dirty Bit = 1)
        tabla_pagina_t* entrada_victima = frame_victima->entrada_asociada;
        if(entrada_victima->bit_de_Modificacion){
            log_debug(logger, "[PAGE FAULT] La página víctima estaba modificada. Escribiendo en Storage.");

            // Escribir la página modificada al Storage
            if (!escribir_pagina_modificada_storage(marco_victima)) {
                log_error(logger, "[PAGE FAULT] Error al escribir página modificada al Storage");
                return -1; // Error crítico
            }
        }

        entrada_victima->bit_de_Presencia = false;
        entrada_victima->bit_de_Uso = false; // con lru quedaría siempre en 1
        entrada_victima->frame = -1;
    }

    return frame_asignado;
}

marco_fisico_control_t* elegir_victima_lru(){
    marco_fisico_control_t* frame_victima = NULL;
    time_t min_tiempo;

    for (int i = 0; i < cantidad_frames; i++){
        marco_fisico_control_t* marco = list_get(lista_marcos_fisicos_control, i);
        
        if(marco->entrada_asociada != NULL){
            time_t referencia_marco = marco->entrada_asociada->ultima_referencia;
        
            if(i == 0 || min_tiempo > referencia_marco){
                min_tiempo = referencia_marco;
                frame_victima = marco;
            }
        }
    }
    
    return frame_victima;
}

bool escribir_pagina_modificada_storage(marco_fisico_control_t* marco_victima){

    if(!marco_victima || !marco_victima->entrada_asociada){
        log_error(logger, "[ESCRIBIR PAGINA] Marco víctima inválido");
        return false;
    }
}