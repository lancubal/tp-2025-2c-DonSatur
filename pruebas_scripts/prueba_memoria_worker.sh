#!/bin/bash

# ========================================
# Prueba de Memoria Worker - TP Master of Files
# ========================================
# Prueba algoritmos de reemplazo LRU y CLOCK-M
# Basado en el documento de pruebas de la cátedra

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BASE_DIR="$(dirname "$SCRIPT_DIR")"
LOG_LEVEL="DEBUG"

echo "========================================"
echo "PRUEBA DE MEMORIA WORKER - TP 2025 2C"
echo "========================================"
echo "Esta prueba ejecuta:"
echo "1. MEMORIA_WORKER con algoritmo CLOCK-M"
echo "2. MEMORIA_WORKER_2 con algoritmo LRU"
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
    local algorithm="$1"

    echo "Configurando para algoritmo de reemplazo: $algorithm"

    # Master config
    cat > "$BASE_DIR/master/master.config" << EOF
PUERTO_ESCUCHA=9001
ALGORITMO_PLANIFICACION=FIFO
TIEMPO_AGING=0
LOG_LEVEL=$LOG_LEVEL
EOF

    # Storage config - fresh_start depende de la etapa
    local fresh_start="$2"
    cat > "$BASE_DIR/storage/storage.config" << EOF
PUERTO_ESCUCHA=9002
FRESH_START=$fresh_start
PUNTO_MONTAJE=/home/utnso/storage
RETARDO_OPERACION=500
RETARDO_ACCESO_BLOQUE=500
LOG_LEVEL=$LOG_LEVEL
EOF

    # Worker config con memoria reducida para forzar reemplazos
    cat > "$BASE_DIR/worker/worker.config" << EOF
IP_MASTER=127.0.0.1
PUERTO_MASTER=9001
IP_STORAGE=127.0.0.1
PUERTO_STORAGE=9002
TAM_MEMORIA=48
RETARDO_MEMORIA=250
ALGORITMO_REEMPLAZO=$algorithm
PATH_QUERIES=$BASE_DIR
LOG_LEVEL=$LOG_LEVEL
EOF

    # Query control config
    cat > "$BASE_DIR/query_control/query.config" << EOF
IP_MASTER=127.0.0.1
PUERTO_MASTER=9001
LOG_LEVEL=$LOG_LEVEL
EOF

    # Superblock config
    mkdir -p "/home/utnso/storage"
    cat > "/home/utnso/storage/superblock.config" << EOF
FS_SIZE=65536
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

# Función para ejecutar query
execute_query() {
    local query="$1"

    echo "Ejecutando query: $query"
    launch_in_terminal "Query-$query" "cd '$BASE_DIR' && ./query_control/bin/query_control query_control/query.config pruebas_catedra/$query 0"
}

# Función para esperar finalización
wait_for_completion() {
    echo ""
    echo "Query enviada. Presiona ENTER cuando la query haya finalizado..."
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

# ========================================
# PARTE 1: CLOCK-M
# ========================================
echo ""
echo "========================================"
echo "PARTE 1: Algoritmo CLOCK-M"
echo "========================================"

setup_configs "CLOCK-M" "TRUE"
launch_system

echo "Esperando estabilización del sistema..."
sleep 5

execute_query "MEMORIA_WORKER"

wait_for_completion
cleanup

echo ""
echo "PARTE 1 completada. Continuando con PARTE 2..."
sleep 3

# ========================================
# PARTE 2: LRU
# ========================================
echo ""
echo "========================================"
echo "PARTE 2: Algoritmo LRU"
echo "========================================"

setup_configs "LRU" "FALSE"
launch_system

echo "Esperando estabilización del sistema..."
sleep 5

execute_query "MEMORIA_WORKER_2"

wait_for_completion
cleanup

echo ""
echo "========================================"
echo "PRUEBA DE MEMORIA WORKER COMPLETADA"
echo "========================================"
echo "Resultados esperados:"
echo "- Ambas queries finalizaron correctamente"
echo "- Los reemplazos se ejecutaron según el algoritmo configurado"
echo "- Con TAM_MEMORIA=48 se forzaron múltiples page faults"
echo "========================================"
