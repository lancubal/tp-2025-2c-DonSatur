#!/bin/bash

# ========================================
# Prueba de Storage - TP Master of Files
# ========================================
# Prueba filesystem distribuido con deduplicación
# Basado en el documento de pruebas de la cátedra

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BASE_DIR="$(dirname "$SCRIPT_DIR")"

echo "========================================"
echo "PRUEBA DE STORAGE - TP 2025 2C"
echo "========================================"
echo "Esta prueba ejecuta:"
echo "1. 4 queries de Storage (STORAGE_1 a STORAGE_4)"
echo "2. Validación del estado del FS"
echo "3. Query adicional (STORAGE_5)"
echo "4. Validación final del FS"
echo "========================================"

# Detectar terminal disponible
if command -v gnome-terminal >/dev/null 2>&1; then
    TERMINAL="gnome-terminal"
elif command -v xterm >/dev/null 2>&1; then
    TERMINAL="xterm"
elif command -v konsole >/dev/null 2>&1; then
    TERMINAL="konsole"
else
    echo "ERROR: No se encontró un terminal gráfico disponible"
    exit 1
fi

# Función para lanzar procesos en terminal
launch_in_terminal() {
    local title="$1"
    local command="$2"

    case $TERMINAL in
        "gnome-terminal")
            gnome-terminal --title="$title" -- bash -c "$command; echo 'Presiona Enter para cerrar...'; read" &
            ;;
        "xterm")
            xterm -title "$title" -e bash -c "$command; echo 'Presiona Enter para cerrar...'; read" &
            ;;
        "konsole")
            konsole --title "$title" -e bash -c "$command; echo 'Presiona Enter para cerrar...'; read" &
            ;;
    esac
}

# Función para configurar archivos de configuración
setup_configs() {
    echo "Configurando sistema para prueba de Storage"

    # Master config
    cat > "$BASE_DIR/master/master.config" << EOF
PUERTO_ESCUCHA=9001
ALGORITMO_PLANIFICACION=PRIORIDADES
TIEMPO_AGING=0
LOG_LEVEL=INFO
EOF

    # Storage config
    cat > "$BASE_DIR/storage/storage.config" << EOF
PUERTO_ESCUCHA=9002
FRESH_START=FALSE
PUNTO_MONTAJE=/home/utnso/storage
RETARDO_OPERACION=500
RETARDO_ACCESO_BLOQUE=500
LOG_LEVEL=INFO
EOF

    # Worker config
    cat > "$BASE_DIR/worker/worker.config" << EOF
IP_MASTER=127.0.0.1
PUERTO_MASTER=9001
IP_STORAGE=127.0.0.1
PUERTO_STORAGE=9002
TAM_MEMORIA=128
RETARDO_MEMORIA=250
ALGORITMO_REEMPLAZO=LRU
PATH_QUERIES=$BASE_DIR
LOG_LEVEL=INFO
EOF

    # Query control config
    cat > "$BASE_DIR/query_control/query.config" << EOF
IP_MASTER=127.0.0.1
PUERTO_MASTER=9001
LOG_LEVEL=INFO
EOF

    # Superblock config
    mkdir -p "/home/utnso/storage"
    cat > "/home/utnso/storage/superblock.config" << EOF
FS_SIZE=4096
BLOCK_SIZE=16
EOF
}

# Función para compilar
compile_system() {
    echo "Compilando el sistema..."
    cd "$BASE_DIR"
    if ! ./build.sh > /dev/null 2>&1; then
        echo "ERROR: Error en compilación"
        exit 1
    fi
    echo "Sistema compilado exitosamente"
}

# Función para preparar directorios necesarios
prepare_directories() {
    echo "Preparando directorios de logs..."

    # Crear directorios de logs para cada módulo
    mkdir -p "$BASE_DIR/master/logs"
    mkdir -p "$BASE_DIR/storage/logs"
    mkdir -p "$BASE_DIR/worker/logs"
    mkdir -p "$BASE_DIR/query_control/logs"

    # Crear directorio para logs de queries (el sistema usa worker_PATH_QUERIES)
    mkdir -p "$BASE_DIR/worker_pruebas_catedra"

    # Crear punto de montaje de storage si no existe
    mkdir -p "/home/utnso/storage"

    echo "Directorios preparados exitosamente"
}

# Función para lanzar el sistema base
launch_system() {
    echo "Lanzando sistema base..."

    # Storage
    echo "  -> Lanzando Storage..."
    launch_in_terminal "Storage" "cd '$BASE_DIR' && ./storage/bin/storage storage/storage.config"
    sleep 3

    # Master
    echo "  -> Lanzando Master..."
    launch_in_terminal "Master" "cd '$BASE_DIR' && ./master/bin/master master/master.config"
    sleep 3

    # Worker
    echo "  -> Lanzando Worker 1..."
    launch_in_terminal "Worker-1" "cd '$BASE_DIR' && ./worker/bin/worker worker/worker.config 1"
    sleep 3

    echo "Sistema base lanzado. Esperando estabilización..."
}

# Función para ejecutar queries
execute_queries() {
    local queries=("$@")
    local priorities=(0 2 4 6)  # Prioridades según la prueba

    echo "Ejecutando ${#queries[@]} queries..."

    for i in "${!queries[@]}"; do
        local query="${queries[$i]}"
        local priority="${priorities[$i]}"
        echo "  -> Ejecutando $query con prioridad $priority"
        launch_in_terminal "Query-$query" "cd '$BASE_DIR' && ./query_control/bin/query_control query_control/query.config pruebas_catedra/$query $priority"
        sleep 1
    done
}

# Función para ejecutar query individual
execute_query() {
    local query="$1"
    local priority="$2"

    echo "Ejecutando query: $query (prioridad: $priority)"
    launch_in_terminal "Query-$query" "cd '$BASE_DIR' && ./query_control/bin/query_control query_control/query.config pruebas_catedra/$query $priority"
}

# Función para mostrar estado del filesystem
show_fs_state() {
    echo ""
    echo "========================================"
    echo "ESTADO DEL FILESYSTEM"
    echo "========================================"
    echo "Verificando el estado del filesystem en: /home/utnso/storage"
    echo ""

    if [ -d "/home/utnso/storage" ]; then
        echo "Contenido del punto de montaje:"
        ls -la /home/utnso/storage/ 2>/dev/null || echo "Error al acceder al filesystem"
        echo ""
        echo "Tamaño total usado:"
        du -sh /home/utnso/storage/ 2>/dev/null || echo "Error al calcular tamaño"
    else
        echo "NOTA: El filesystem aún no está creado o no es accesible"
    fi

    echo "========================================"
    echo "Presiona ENTER para continuar..."
    read
}

# Función para esperar finalización
wait_for_completion() {
    echo ""
    echo "Queries enviadas. Presiona ENTER cuando todas las queries hayan finalizado..."
    read
}

# Función para terminar procesos
cleanup() {
    echo "Terminando procesos del sistema..."
    pkill -f "storage/bin/storage" 2>/dev/null
    pkill -f "master/bin/master" 2>/dev/null
    pkill -f "worker/bin/worker" 2>/dev/null
    pkill -f "query_control/bin/query_control" 2>/dev/null
    sleep 2
    echo "Procesos terminados"
}

# ========================================
# EJECUCIÓN PRINCIPAL
# ========================================

# Compilar y preparar
compile_system
prepare_directories

echo ""
echo "========================================"
echo "Iniciando Prueba de Storage"
echo "========================================"

setup_configs
launch_system

echo "Esperando estabilización del sistema..."
sleep 5

# ========================================
# PARTE 1: Queries iniciales de Storage
# ========================================
echo ""
echo "========================================"
echo "PARTE 1: Ejecutando queries STORAGE_1 a STORAGE_4"
echo "========================================"

storage_queries=("STORAGE_1" "STORAGE_2" "STORAGE_3" "STORAGE_4")
execute_queries "${storage_queries[@]}"

wait_for_completion

# Mostrar estado del filesystem después de las primeras queries
show_fs_state

# ========================================
# PARTE 2: Query adicional
# ========================================
echo ""
echo "========================================"
echo "PARTE 2: Ejecutando query STORAGE_5"
echo "========================================"

execute_query "STORAGE_5" "0"

echo ""
echo "Query STORAGE_5 enviada. Presiona ENTER cuando haya finalizado..."
read

# Mostrar estado final del filesystem
show_fs_state

cleanup

echo ""
echo "========================================"
echo "PRUEBA DE STORAGE COMPLETADA"
echo "========================================"
echo "Resultados esperados:"
echo "- Se observó correctamente el uso de bloques"
echo "- La deduplicación funcionó al hacer commit de archivos"
echo "- El filesystem mantuvo consistencia entre operaciones"
echo "- Los archivos se crearon y modificaron correctamente"
echo "========================================"
