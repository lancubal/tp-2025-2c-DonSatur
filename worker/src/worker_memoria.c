#include "worker_memoria.h"

// Variable global de memoria
t_memoria_interna* memoria_interna = NULL;

// ==================== FUNCIONES PRINCIPALES ====================

void inicializar_memoria() {
    // TODO: Implementar inicialización completa de memoria
    // Por ahora solo creamos la estructura básica
    memoria_interna = malloc(sizeof(t_memoria_interna)); // Preguntar si esto esta bien, no sería worker_config->tam_memoria o similar

    log_info(logger, "Memoria interna inicializada (MOCK)");
}

void finalizar_memoria() {
    if (memoria_interna == NULL) return;

    log_debug(logger, "Finalizando memoria interna (MOCK)...");

    // TODO: Implementar liberación completa de memoria
    free(memoria_interna);
    memoria_interna = NULL;

    log_debug(logger, "Memoria interna finalizada (MOCK)");
}

// ==================== OPERACIONES DE MEMORIA (MOCKS) ====================

bool escribir_en_memoria(char* archivo, char* tag, int direccion_base, char* datos, int bytes) {
    // TODO: Implementar escritura real en memoria interna
    log_debug(logger, "MOCK - Escribiendo en memoria: %s:%s base:%d bytes:%d datos:'%s'",
             archivo, tag, direccion_base, bytes, datos);

    // Simular éxito por ahora
    return true;
}

char* leer_de_memoria(char* archivo, char* tag, int direccion_base, int bytes) {
    // TODO: Implementar lectura real de memoria interna
    log_debug(logger, "MOCK - Leyendo de memoria: %s:%s base:%d bytes:%d",
             archivo, tag, direccion_base, bytes);

    // Simular datos por ahora
    char* datos_simulados = malloc(bytes + 1);
    snprintf(datos_simulados, bytes + 1, "datos_mock_%s_%d", archivo, direccion_base);

    return datos_simulados;
}

bool cargar_datos_desde_storage(char* archivo, char* tag, int direccion_base, int bytes) {
    // TODO: Implementar carga real desde Storage
    log_debug(logger, "MOCK - Cargando desde Storage: %s:%s base:%d bytes:%d",
             archivo, tag, direccion_base, bytes);

    // Simular éxito por ahora
    return true;
}

bool sincronizar_con_storage(char* archivo, char* tag) {
    // TODO: Implementar sincronización real con Storage
    log_debug(logger, "MOCK - Sincronizando con Storage: %s:%s", archivo, tag);

    // Simular éxito por ahora
    return true;
}

// ==================== FUNCIONES DE GESTIÓN (MOCKS) ====================

void mostrar_estado_memoria() {
    // TODO: Implementar estado real de memoria
    log_debug(logger, "=== ESTADO DE MEMORIA INTERNA (MOCK) ===");
    log_debug(logger, "Memoria inicializada: %s", memoria_interna ? "SÍ" : "NO");
    log_debug(logger, "TODO: Implementar métricas detalladas");
    log_debug(logger, "=======================================");
}

bool hay_espacio_disponible(int bytes_requeridos) {
    // TODO: Implementar verificación real de espacio
    log_debug(logger, "MOCK - Verificando espacio para %d bytes", bytes_requeridos);

    // Simular que siempre hay espacio por ahora
    return true;
}

void limpiar_cache_memoria() {
    // TODO: Implementar limpieza real de cache
    log_debug(logger, "MOCK - Limpiando cache de memoria");
}
