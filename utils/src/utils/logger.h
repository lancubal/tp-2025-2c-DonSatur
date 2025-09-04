#ifndef LOGGER_H_
#define LOGGER_H_

#include <stdlib.h>
#include <stdio.h>
#include <commons/log.h>

extern t_log* logger;

t_log * crear_logger(void);
t_log* crear_logger_con_nombre(const char* nombre_archivo);
t_log* crear_logger_con_nivel(t_log_level log_level);
t_log* crear_logger_con_nombre_y_nivel(const char* nombre_archivo, t_log_level log_level);

#endif // LOGGER_H_
