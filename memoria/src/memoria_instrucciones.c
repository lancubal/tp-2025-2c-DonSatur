#include "memoria_instrucciones.h"

instrucciones_t* cargar_instrucciones(char* path, int PID) {
    char full_path[256];
    snprintf(full_path, sizeof(full_path), "./pruebas/%s", path);
    FILE* file = fopen(full_path, "r");
    if (!file) {
        perror("Error al abrir el archivo de instrucciones");
        return NULL;
    }

    instrucciones_t* instrucciones = malloc(sizeof(instrucciones_t));
    instrucciones->PID = PID;
    instrucciones->instrucciones = list_create();

    char line[256];
    while (fgets(line, sizeof(line), file)) {
        instruccion_t* instruccion = malloc(sizeof(instruccion_t));
        char* operacion = strtok(line, " ");
        char* argumento = strtok(NULL, "\n");

        instruccion->operacion = strdup(operacion);
        instruccion->argumento = argumento ? strdup(argumento) : NULL;

        list_add(instrucciones->instrucciones, instruccion);
    }

    fclose(file);

    pthread_mutex_lock(&mutex_instrucciones_en_memoria);
    list_add(instrucciones_en_memoria, instrucciones);
    pthread_mutex_unlock(&mutex_instrucciones_en_memoria);

    log_debug(logger, "Instrucciones cargadas para PID %d desde %s", PID, full_path);

    return instrucciones;
}

instrucciones_t* buscar_instrucciones_por_PID(int PID) {
    bool _mismo_PID(void* elem) {
        return ((instrucciones_t*)elem)->PID == PID;
    }
    pthread_mutex_lock(&mutex_instrucciones_en_memoria);
    if (instrucciones_en_memoria == NULL) {
        pthread_mutex_unlock(&mutex_instrucciones_en_memoria);
        log_debug(logger, "No hay instrucciones en memoria");
        return NULL;
    }
    if (list_is_empty(instrucciones_en_memoria)) {
        pthread_mutex_unlock(&mutex_instrucciones_en_memoria);
        log_debug(logger, "La lista de instrucciones en memoria está vacía");
        return NULL;
    }
    instrucciones_t* result = (instrucciones_t*)list_find(instrucciones_en_memoria, _mismo_PID);
    pthread_mutex_unlock(&mutex_instrucciones_en_memoria);
    if (!result) {
        log_debug(logger, "No se encontraron instrucciones para PID %d", PID);
        return NULL;
    }
    return result;
}

instruccion_t* obtener_instruccion(int PID, int pc) {
    instrucciones_t* instrucciones = buscar_instrucciones_por_PID(PID);
    if (!instrucciones) {
        log_debug(logger, "No se encontraron instrucciones para PID %d", PID);
        return NULL;
    }
    if (pc < 0 || pc >= list_size(instrucciones->instrucciones)) return NULL;
    return (instruccion_t*)list_get(instrucciones->instrucciones, pc);
}

void liberar_instruccion(void* elemento) {
    instruccion_t* instruccion = (instruccion_t*) elemento;
    if (instruccion) {
        if (instruccion->operacion) {
            free(instruccion->operacion);
        }
        if (instruccion->argumento) {
            free(instruccion->argumento);
        }
        free(instruccion);
    }
}

void liberar_instrucciones_por_PID(int PID) {
    log_debug(logger, "Liberando instrucciones para PID %d", PID);
    bool _mismo_PID(void* elem) {
        return ((instrucciones_t*)elem)->PID == PID;
    }
    pthread_mutex_lock(&mutex_instrucciones_en_memoria);
    instrucciones_t* instrucciones = list_remove_by_condition(instrucciones_en_memoria, _mismo_PID);
    pthread_mutex_unlock(&mutex_instrucciones_en_memoria);
    if (!instrucciones) return;



    list_destroy_and_destroy_elements(instrucciones->instrucciones, liberar_instruccion);
    free(instrucciones);
}

void liberar_instrucciones(instrucciones_t* instrucciones) {
    log_debug(logger, "Liberando instrucciones para PID %d", instrucciones->PID);
    if (!instrucciones) return;

    list_destroy_and_destroy_elements(instrucciones->instrucciones, liberar_instruccion);
    free(instrucciones);
}

void log_instruccion(void* elemento) {
    instruccion_t* instruccion = (instruccion_t*) elemento;
    log_debug(logger, "Operación: %s, Argumento: %s",
             instruccion->operacion,
             instruccion->argumento ? instruccion->argumento : "NULL");
}
