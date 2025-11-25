#!/bin/bash

# ========================================
# Prueba de Planificación - TP Master of Files
# ========================================
# Ejecuta FIFO primero, luego Prioridades con Aging
# Basado en el documento de pruebas de la cátedra

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BASE_DIR="$(dirname "$SCRIPT_DIR")"
LOG_LEVEL=INFO

echo "========================================"
echo "PRUEBA DE PLANIFICACIÓN - TP 2025 2C"
echo "========================================"
echo "Esta prueba ejecuta:"
echo "1. FIFO con 4 queries (FIFO_1 a FIFO_4)"
echo "2. Prioridades+Aging con 4 queries (AGING_1 a AGING_4)"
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
    local aging_time="$2"
    local fresh_start="$3"

    echo "Configurando para algoritmo: $algorithm (aging: ${aging_time}ms, fresh_start: $fresh_start)"

    # Master config
    cat > "$BASE_DIR/master/master.config" << EOF
PUERTO_ESCUCHA=9001
ALGORITMO_PLANIFICACION=$algorithm
TIEMPO_AGING=$aging_time
LOG_LEVEL=$LOG_LEVEL
EOF

    # Storage config
    cat > "$BASE_DIR/storage/storage.config" << EOF
PUERTO_ESCUCHA=9002
FRESH_START=$fresh_start
PUNTO_MONTAJE=/home/utnso/storage
RETARDO_OPERACION=250
RETARDO_ACCESO_BLOQUE=250
LOG_LEVEL=$LOG_LEVEL
EOF

    # Worker1 config
    cat > "$BASE_DIR/worker/worker1.config" << EOF
IP_MASTER=127.0.0.1
PUERTO_MASTER=9001
IP_STORAGE=127.0.0.1
PUERTO_STORAGE=9002
TAM_MEMORIA=256
RETARDO_MEMORIA=250
ALGORITMO_REEMPLAZO=LRU
PATH_QUERIES=$BASE_DIR
LOG_LEVEL=$LOG_LEVEL
EOF

    # Worker2 config
    cat > "$BASE_DIR/worker/worker2.config" << EOF
IP_MASTER=127.0.0.1
PUERTO_MASTER=9001
IP_STORAGE=127.0.0.1
PUERTO_STORAGE=9002
TAM_MEMORIA=1024
RETARDO_MEMORIA=500
ALGORITMO_REEMPLAZO=CLOCK-M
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

    # Workers
    echo "  -> Lanzando Worker 1..."
    launch_in_terminal "Worker-1" "cd '$BASE_DIR' && ./worker/bin/worker worker/worker1.config 1"
    sleep 2

    echo "  -> Lanzando Worker 2..."
    launch_in_terminal "Worker-2" "cd '$BASE_DIR' && ./worker/bin/worker worker/worker2.config 2"
    sleep 3

    echo "Sistema base lanzado. Esperando estabilización..."
}

# Función para ejecutar queries
execute_queries() {
    local queries=("$@")
    local priorities=(4 3 5 1)  # Prioridades según la prueba

    echo "Ejecutando ${#queries[@]} queries..."

    for i in "${!queries[@]}"; do
        local query="${queries[$i]}"
        local priority="${priorities[$i]}"
        echo "  -> Ejecutando $query con prioridad $priority"
        launch_in_terminal "Query-$query" "cd '$BASE_DIR' && ./query_control/bin/query_control query_control/query.config pruebas_catedra/$query $priority"
        sleep 1
    done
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

# ========================================
# PARTE 1: FIFO
# ========================================
echo ""
echo "========================================"
echo "PARTE 1: Algoritmo FIFO"
echo "========================================"

setup_configs "FIFO" "5000" "TRUE"
launch_system

echo "Esperando estabilización del sistema..."
sleep 5

# Ejecutar queries FIFO
fifo_queries=("FIFO_1" "FIFO_2" "FIFO_3" "FIFO_4")
execute_queries "${fifo_queries[@]}"

wait_for_completion
cleanup

echo ""
echo "PARTE 1 completada. Continuando con PARTE 2..."
sleep 3

# ========================================
# PARTE 2: PRIORIDADES + AGING
# ========================================
echo ""
echo "========================================"
echo "PARTE 2: Algoritmo Prioridades + Aging"
echo "========================================"

setup_configs "PRIORIDADES" "5000" "FALSE"
launch_system

echo "Esperando estabilización del sistema..."
sleep 5

# Ejecutar queries AGING
aging_queries=("AGING_1" "AGING_2" "AGING_3" "AGING_4")
execute_queries "${aging_queries[@]}"

wait_for_completion
cleanup

echo ""
echo "========================================"
echo "PRUEBA DE PLANIFICACIÓN COMPLETADA"
echo "========================================"
echo "Resultados esperados:"
echo "- FIFO: Las queries se ejecutaron en orden FIFO"
echo "- Prioridades: Se respetaron las prioridades con aging"
echo "- Desalojos visibles en la segunda parte"
echo "========================================"
