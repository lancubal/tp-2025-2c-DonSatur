#include "logger.h"

t_log* crear_logger(void){
    t_log* nuevo_logger = log_create("tp.log", "client", 1, LOG_LEVEL_INFO);
    return nuevo_logger;
}

t_log* crear_logger_con_nombre(const char* nombre_archivo) {
    t_log* nuevo_logger = log_create((char*)nombre_archivo, "client", 1, LOG_LEVEL_INFO);
    if (!nuevo_logger) {
        fprintf(stderr, "Error al crear el logger: %s\n", nombre_archivo);
        exit(EXIT_FAILURE);
    }
    return nuevo_logger;
}

t_log* crear_logger_con_nivel(t_log_level log_level) {
    t_log* nuevo_logger = log_create("tp.log", "client", 1, log_level);
    if (!nuevo_logger) {
        fprintf(stderr, "Error al crear el logger\n");
        exit(EXIT_FAILURE);
    }
    return nuevo_logger;
}

t_log* crear_logger_con_nombre_y_nivel(const char* nombre_archivo, t_log_level log_level) {
    t_log* nuevo_logger = log_create((char*)nombre_archivo, "client", 1, log_level);
    if (!nuevo_logger) {
        fprintf(stderr, "Error al crear el logger: %s\n", nombre_archivo);
        exit(EXIT_FAILURE);
    }
    return nuevo_logger;
}
