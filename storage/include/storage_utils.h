#ifndef STORAGE_UTILS_H
#define STORAGE_UTILS_H

#include "storage_filesystem.h"
#include "storage_filesystem.h"
#include "storage_config.h"
#include <commons/string.h>
#include "utils/logger.h"
#include <commons/log.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#include <errno.h>
#include <dirent.h>

// Firmas de funciones para inicializar/cargar estructuras del FS
void inicializar_estructuras_fs();
void cargar_estructuras_fs();
void liberar_estructuras_fs();

#endif // STORAGE_UTILS_H
