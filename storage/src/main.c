#include "storage_config.h"
#include "storage_conexion.h"
#include "storage_utils.h"
#include "storage_filesystem.h"
#include "storage_errors.h"
#include <utils/config.h>
#include <utils/logger.h>
#include <pthread.h>
#include <stdlib.h>
#include <commons/collections/list.h>
#include <string.h>

// Variables globales
t_log *logger = NULL;
storage_config_t *storage_config = NULL;

// Función para imprimir el resultado de una prueba
void imprimir_resultado_prueba(const char* operacion, storage_error_t resultado, storage_error_t esperado) {
    const char* resultado_str = storage_get_error_message(resultado);
    const char* esperado_str = storage_get_error_message(esperado);

    if (resultado == esperado) {
        log_info(logger, "PRUEBA %s: %s (ESPERADO)", operacion, resultado_str);
    } else {
        log_error(logger, "PRUEBA %s: %s (ESPERADO: %s)", operacion, resultado_str, esperado_str);
    }
}

// Función para ejecutar todas las pruebas del módulo storage
void ejecutar_pruebas_storage() {
    log_info(logger, "========================================");
    log_info(logger, "INICIANDO PRUEBAS DEL MÓDULO STORAGE");
    log_info(logger, "========================================");

    storage_error_t resultado;
    char* datos_output = NULL;

    // ======== PRUEBAS DE OPERACIONES EXITOSAS ========
    log_info(logger, "\n--- PRUEBAS DE OPERACIONES EXITOSAS ---");

    // 1. Crear file exitoso
    resultado = manejar_storage_create(1, "archivo1", "tag1");
    imprimir_resultado_prueba("CREATE archivo1:tag1", resultado, STORAGE_SUCCESS);

    // 2. Crear otro file y tag
    resultado = manejar_storage_create(2, "archivo2", "tag1");
    imprimir_resultado_prueba("CREATE archivo2:tag1", resultado, STORAGE_SUCCESS);

    resultado = manejar_storage_create(3, "archivo1", "tag2");
    imprimir_resultado_prueba("CREATE archivo1:tag2", resultado, STORAGE_SUCCESS);

    // 3. Escribir datos en bloques (primero necesitamos truncar para asignar espacio)
    resultado = manejar_storage_truncate(4, "archivo1", "tag1", 256);
    imprimir_resultado_prueba("TRUNCATE archivo1:tag1 size=256 (preparar)", resultado, STORAGE_SUCCESS);

    resultado = manejar_storage_write(5, "archivo1", "tag1", 0, "Hola mundo desde el primer bloque");
    imprimir_resultado_prueba("WRITE archivo1:tag1 bloque=0", resultado, STORAGE_SUCCESS);

    resultado = manejar_storage_write(6, "archivo1", "tag1", 1, "Segundo bloque de datos");
    imprimir_resultado_prueba("WRITE archivo1:tag1 bloque=1", resultado, STORAGE_SUCCESS);

    resultado = manejar_storage_truncate(7, "archivo2", "tag1", 80);
    imprimir_resultado_prueba("TRUNCATE archivo2:tag1 size=80 (preparar)", resultado, STORAGE_SUCCESS);

    resultado = manejar_storage_write(8, "archivo2", "tag1", 0, "Datos del archivo 2");
    imprimir_resultado_prueba("WRITE archivo2:tag1 bloque=0", resultado, STORAGE_SUCCESS);

    // 4. Leer datos de bloques
    resultado = manejar_storage_read(9, "archivo1", "tag1", 0, &datos_output);
    imprimir_resultado_prueba("READ archivo1:tag1 bloque=0", resultado, STORAGE_SUCCESS);
    if (datos_output) {
        log_info(logger, "Datos leídos del bloque 0: %.32s...", datos_output);
        free(datos_output);
        datos_output = NULL;
    }

    resultado = manejar_storage_read(10, "archivo2", "tag1", 0, &datos_output);
    imprimir_resultado_prueba("READ archivo2:tag1 bloque=0", resultado, STORAGE_SUCCESS);
    if (datos_output) {
        log_info(logger, "Datos leídos del bloque 0: %.32s...", datos_output);
        free(datos_output);
        datos_output = NULL;
    }    // 5. Truncar archivo (reducir tamaño)
    resultado = manejar_storage_truncate(11, "archivo1", "tag1", 50);
    imprimir_resultado_prueba("TRUNCATE archivo1:tag1 size=50", resultado, STORAGE_SUCCESS);

    // 6. Truncar archivo (aumentar tamaño)
    resultado = manejar_storage_truncate(12, "archivo2", "tag1", 128);
    imprimir_resultado_prueba("TRUNCATE archivo2:tag1 size=128", resultado, STORAGE_SUCCESS);

    // 7. Taggear (copiar tag)
    resultado = manejar_storage_tag(13, "archivo1", "tag1", "archivo3", "tag1");
    imprimir_resultado_prueba("TAG archivo1:tag1 -> archivo3:tag1", resultado, STORAGE_SUCCESS);

    // 8. Commit tag
    resultado = manejar_storage_commit(14, "archivo1", "tag1");
    imprimir_resultado_prueba("COMMIT archivo1:tag1", resultado, STORAGE_SUCCESS);

    resultado = manejar_storage_commit(15, "archivo2", "tag1");
    imprimir_resultado_prueba("COMMIT archivo2:tag1", resultado, STORAGE_SUCCESS);

    resultado = manejar_storage_commit(16, "archivo3", "tag1");
    imprimir_resultado_prueba("COMMIT archivo3:tag1", resultado, STORAGE_SUCCESS);

    // ======== PRUEBAS DE ERRORES ========
    log_info(logger, "\n--- PRUEBAS DE MANEJO DE ERRORES ---");

    // 1. File/Tag inexistente
    resultado = manejar_storage_read(17, "archivo_inexistente", "tag1", 0, &datos_output);
    imprimir_resultado_prueba("READ archivo_inexistente:tag1", resultado, STORAGE_ERROR_FILE_TAG_INEXISTENTE);

    resultado = manejar_storage_read(18, "archivo1", "tag_inexistente", 0, &datos_output);
    imprimir_resultado_prueba("READ archivo1:tag_inexistente", resultado, STORAGE_ERROR_FILE_TAG_INEXISTENTE);

    resultado = manejar_storage_write(19, "archivo_inexistente", "tag1", 0, "datos");
    imprimir_resultado_prueba("WRITE archivo_inexistente:tag1", resultado, STORAGE_ERROR_FILE_TAG_INEXISTENTE);

    resultado = manejar_storage_truncate(20, "archivo_inexistente", "tag1", 100);
    imprimir_resultado_prueba("TRUNCATE archivo_inexistente:tag1", resultado, STORAGE_ERROR_FILE_TAG_INEXISTENTE);

    resultado = manejar_storage_commit(21, "archivo_inexistente", "tag1");
    imprimir_resultado_prueba("COMMIT archivo_inexistente:tag1", resultado, STORAGE_ERROR_FILE_TAG_INEXISTENTE);

    resultado = manejar_storage_delete(22, "archivo_inexistente", "tag1");
    imprimir_resultado_prueba("DELETE archivo_inexistente:tag1", resultado, STORAGE_ERROR_FILE_TAG_INEXISTENTE);

    // 2. File/Tag preexistente
    resultado = manejar_storage_create(23, "archivo1", "tag1");
    imprimir_resultado_prueba("CREATE archivo1:tag1 (ya existe)", resultado, STORAGE_ERROR_FILE_TAG_PREEXISTENTE);

    // 3. Escritura no permitida (tag commitado)
    resultado = manejar_storage_write(24, "archivo1", "tag1", 0, "intento escribir en tag commitado");
    imprimir_resultado_prueba("WRITE en tag commitado", resultado, STORAGE_ERROR_ESCRITURA_NO_PERMITIDA);

    resultado = manejar_storage_truncate(25, "archivo1", "tag1", 200);
    imprimir_resultado_prueba("TRUNCATE en tag commitado", resultado, STORAGE_ERROR_ESCRITURA_NO_PERMITIDA);

    // 4. Lectura/Escritura fuera de límite
    resultado = manejar_storage_read(26, "archivo1", "tag2", 10, &datos_output);
    imprimir_resultado_prueba("READ bloque fuera de límite", resultado, STORAGE_ERROR_LECTURA_FUERA_LIMITE);

    // 5. Taggear desde/hacia archivo inexistente
    resultado = manejar_storage_tag(27, "archivo_inexistente", "tag1", "archivo4", "tag1");
    imprimir_resultado_prueba("TAG desde archivo inexistente", resultado, STORAGE_ERROR_FILE_TAG_INEXISTENTE);

    resultado = manejar_storage_tag(28, "archivo1", "tag_inexistente", "archivo4", "tag1");
    imprimir_resultado_prueba("TAG desde tag inexistente", resultado, STORAGE_ERROR_FILE_TAG_INEXISTENTE);

    // 6. Pruebas adicionales con archivo1:tag2 (sin commitear)
    resultado = manejar_storage_truncate(29, "archivo1", "tag2", 50);
    imprimir_resultado_prueba("TRUNCATE archivo1:tag2 size=50 (preparar)", resultado, STORAGE_SUCCESS);

    resultado = manejar_storage_write(30, "archivo1", "tag2", 0, "Datos en tag2 sin commitear");
    imprimir_resultado_prueba("WRITE archivo1:tag2 (WIP)", resultado, STORAGE_SUCCESS);

    resultado = manejar_storage_read(31, "archivo1", "tag2", 0, &datos_output);
    imprimir_resultado_prueba("READ archivo1:tag2 bloque=0 (WIP)", resultado, STORAGE_SUCCESS);
    if (datos_output) {
        log_info(logger, "Datos leídos del bloque 0: %.32s...", datos_output);
        free(datos_output);
        datos_output = NULL;
    }

    // 7. Eliminar tags
    resultado = manejar_storage_delete(32, "archivo1", "tag2");
    imprimir_resultado_prueba("DELETE archivo1:tag2", resultado, STORAGE_SUCCESS);

    resultado = manejar_storage_delete(33, "archivo2", "tag1");
    imprimir_resultado_prueba("DELETE archivo2:tag1", resultado, STORAGE_SUCCESS);

    resultado = manejar_storage_delete(34, "archivo3", "tag1");
    imprimir_resultado_prueba("DELETE archivo3:tag1", resultado, STORAGE_SUCCESS);

    // 8. Intentar eliminar tag ya eliminado
    resultado = manejar_storage_delete(35, "archivo1", "tag2");
    imprimir_resultado_prueba("DELETE tag ya eliminado", resultado, STORAGE_ERROR_FILE_TAG_INEXISTENTE);

    // ======== PRUEBAS DE DEDUPLICACIÓN ========
    log_info(logger, "\n--- PRUEBAS DE DEDUPLICACIÓN ---");

    // Crear nuevo archivo y escribir los mismos datos para probar deduplicación
    resultado = manejar_storage_create(36, "archivo_dedup", "tag1");
    imprimir_resultado_prueba("CREATE archivo_dedup:tag1", resultado, STORAGE_SUCCESS);

    resultado = manejar_storage_truncate(37, "archivo_dedup", "tag1", 64);
    imprimir_resultado_prueba("TRUNCATE archivo_dedup:tag1 size=64", resultado, STORAGE_SUCCESS);

    resultado = manejar_storage_write(38, "archivo_dedup", "tag1", 0, "Datos repetidos para deduplicacion");
    imprimir_resultado_prueba("WRITE datos repetidos", resultado, STORAGE_SUCCESS);

    resultado = manejar_storage_create(39, "archivo_dedup2", "tag1");
    imprimir_resultado_prueba("CREATE archivo_dedup2:tag1", resultado, STORAGE_SUCCESS);

    resultado = manejar_storage_truncate(40, "archivo_dedup2", "tag1", 64);
    imprimir_resultado_prueba("TRUNCATE archivo_dedup2:tag1 size=64", resultado, STORAGE_SUCCESS);

    resultado = manejar_storage_write(41, "archivo_dedup2", "tag1", 0, "Datos repetidos para deduplicacion");
    imprimir_resultado_prueba("WRITE mismos datos (dedup)", resultado, STORAGE_SUCCESS);

    // ======== PRUEBAS ESPECÍFICAS PARA LECTURA/ESCRITURA POR BLOQUES ========
    log_info(logger, "\n--- PRUEBAS DE LECTURA/ESCRITURA POR BLOQUES ---");

    // Crear archivo para pruebas por bloques
    resultado = manejar_storage_create(42, "archivo_bloques", "tag1");
    imprimir_resultado_prueba("CREATE archivo_bloques:tag1", resultado, STORAGE_SUCCESS);

    // Truncar para tener múltiples bloques (300 bytes = 3 bloques aprox)
    resultado = manejar_storage_truncate(43, "archivo_bloques", "tag1", 300);
    imprimir_resultado_prueba("TRUNCATE archivo_bloques:tag1 size=300", resultado, STORAGE_SUCCESS);

    // Escribir datos en diferentes bloques
    resultado = manejar_storage_write(44, "archivo_bloques", "tag1", 0, "Datos del bloque 0");
    imprimir_resultado_prueba("WRITE archivo_bloques:tag1 bloque=0", resultado, STORAGE_SUCCESS);

    resultado = manejar_storage_write(45, "archivo_bloques", "tag1", 1, "Datos del bloque 1");
    imprimir_resultado_prueba("WRITE archivo_bloques:tag1 bloque=1", resultado, STORAGE_SUCCESS);

    resultado = manejar_storage_write(46, "archivo_bloques", "tag1", 2, "Datos del bloque 2");
    imprimir_resultado_prueba("WRITE archivo_bloques:tag1 bloque=2", resultado, STORAGE_SUCCESS);

    // Leer cada bloque para verificar
    resultado = manejar_storage_read(47, "archivo_bloques", "tag1", 0, &datos_output);
    imprimir_resultado_prueba("READ archivo_bloques:tag1 bloque=0", resultado, STORAGE_SUCCESS);
    if (resultado == STORAGE_SUCCESS && datos_output) {
        log_info(logger, "Contenido bloque 0: '%.20s...'", datos_output);
        free(datos_output);
        datos_output = NULL;
    }

    resultado = manejar_storage_read(48, "archivo_bloques", "tag1", 1, &datos_output);
    imprimir_resultado_prueba("READ archivo_bloques:tag1 bloque=1", resultado, STORAGE_SUCCESS);
    if (resultado == STORAGE_SUCCESS && datos_output) {
        log_info(logger, "Contenido bloque 1: '%.20s...'", datos_output);
        free(datos_output);
        datos_output = NULL;
    }

    resultado = manejar_storage_read(49, "archivo_bloques", "tag1", 2, &datos_output);
    imprimir_resultado_prueba("READ archivo_bloques:tag1 bloque=2", resultado, STORAGE_SUCCESS);
    if (resultado == STORAGE_SUCCESS && datos_output) {
        log_info(logger, "Contenido bloque 2: '%.20s...'", datos_output);
        free(datos_output);
        datos_output = NULL;
    }

    // Prueba de error: bloque fuera de límite
    resultado = manejar_storage_read(50, "archivo_bloques", "tag1", 10, &datos_output);
    imprimir_resultado_prueba("READ bloque fuera de límite", resultado, STORAGE_ERROR_LECTURA_FUERA_LIMITE);

    resultado = manejar_storage_write(51, "archivo_bloques", "tag1", 10, "dato inválido");
    imprimir_resultado_prueba("WRITE bloque fuera de límite", resultado, STORAGE_ERROR_ESCRITURA_FUERA_LIMITE);

    log_info(logger, "========================================");
    log_info(logger, "PRUEBAS COMPLETADAS");
    log_info(logger, "========================================");
}

// PARA QUE FUNCIONE EL MODULO STORAGE TIENE QUE EXISTIR EL DIRECTORIO DE MONTAJE Y EL ARCHIVO superblock.config
int main(int argc, char* argv[])
{
    // Verificar parámetros
    if (argc != 2) {
        printf("Uso: %s <archivo_configuracion>\n", argv[0]);
        printf("Ejemplo: %s storage.config\n", argv[0]);
        exit(EXIT_FAILURE);
    }

    // Cargar la configuracion
    storage_config = cargar_configuracion_storage(argv[1]);

    // Iniciar el logger
    t_log_level log_level = log_level_from_string(storage_config->log_level);
    logger = crear_logger_con_nombre_y_nivel("storage.log", log_level);
    log_info(logger, "Iniciando módulo storage");
    log_info(logger, "Configuración storage cargada correctamente");

    // Inicializar o cargar estructuras del FS según fresh_start
    if (storage_config->fresh_start) {
        log_info(logger, "Inicializando File System (FRESH_START)");
        inicializar_estructuras_fs();
    } else {
        log_info(logger, "Cargando estructuras existentes del File System");
        cargar_estructuras_fs();
    }

    log_info(logger, "Estructuras FS inicializadas correctamente");

    // Inicializar sistema de FileTag locks
    inicializar_sistema_locks();

    // Iniciar servidor y aceptar conexiones
    iniciarConexiones();
    while(server_escuchar("Servidor Storage"));


    // EJECUTAR PRUEBAS COMPLETAS DEL MÓDULO STORAGE
    //ejecutar_pruebas_storage();

    log_info(logger, "Finalizando módulo storage");

    // Liberar estructuras del FS
    liberar_estructuras_fs();

    fin_conexion();

    return 0;
}
