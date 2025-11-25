#!/bin/bash

# ========================================
# Prueba de Estabilidad General - TP Master of Files
# ========================================
# Prueba con múltiples Workers y queries concurrentes
# Basado en el documento de pruebas de la cátedra

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BASE_DIR="$(dirname "$SCRIPT_DIR")"

echo "========================================"
echo "PRUEBA DE ESTABILIDAD GENERAL - TP 2025 2C"
echo "========================================"
echo "Esta prueba ejecuta:"
echo "1. 25 instancias de cada query AGING (100 queries total)"
echo "2. Workers dinámicos (conexión/desconexión)"
echo "3. Monitoreo de estabilidad del sistema"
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
    echo "Configurando sistema para prueba de estabilidad"

    # Master config
    cat > "$BASE_DIR/master/master.config" << EOF
PUERTO_ESCUCHA=9001
ALGORITMO_PLANIFICACION=PRIORIDADES
TIEMPO_AGING=250
LOG_LEVEL=INFO
EOF

    # Storage config
    cat > "$BASE_DIR/storage/storage.config" << EOF
PUERTO_ESCUCHA=9002
FRESH_START=FALSE
PUNTO_MONTAJE=/home/utnso/storage
RETARDO_OPERACION=100
RETARDO_ACCESO_BLOQUE=100
LOG_LEVEL=INFO
EOF

    # Worker configs individuales
    # Worker 1
    cat > "$BASE_DIR/worker/worker1.config" << EOF
IP_MASTER=127.0.0.1
PUERTO_MASTER=9001
IP_STORAGE=127.0.0.1
PUERTO_STORAGE=9002
TAM_MEMORIA=128
RETARDO_MEMORIA=100
ALGORITMO_REEMPLAZO=LRU
PATH_QUERIES=$BASE_DIR
LOG_LEVEL=INFO
EOF

    # Worker 2
    cat > "$BASE_DIR/worker/worker2.config" << EOF
IP_MASTER=127.0.0.1
PUERTO_MASTER=9001
IP_STORAGE=127.0.0.1
PUERTO_STORAGE=9002
TAM_MEMORIA=256
RETARDO_MEMORIA=50
ALGORITMO_REEMPLAZO=CLOCK-M
PATH_QUERIES=$BASE_DIR
LOG_LEVEL=INFO
EOF

    # Worker 3
    cat > "$BASE_DIR/worker/worker3.config" << EOF
IP_MASTER=127.0.0.1
PUERTO_MASTER=9001
IP_STORAGE=127.0.0.1
PUERTO_STORAGE=9002
TAM_MEMORIA=64
RETARDO_MEMORIA=150
ALGORITMO_REEMPLAZO=CLOCK-M
PATH_QUERIES=$BASE_DIR
LOG_LEVEL=INFO
EOF

    # Worker 4
    cat > "$BASE_DIR/worker/worker4.config" << EOF
IP_MASTER=127.0.0.1
PUERTO_MASTER=9001
IP_STORAGE=127.0.0.1
PUERTO_STORAGE=9002
TAM_MEMORIA=96
RETARDO_MEMORIA=125
ALGORITMO_REEMPLAZO=LRU
PATH_QUERIES=$BASE_DIR
LOG_LEVEL=INFO
EOF

    # Worker 5
    cat > "$BASE_DIR/worker/worker5.config" << EOF
IP_MASTER=127.0.0.1
PUERTO_MASTER=9001
IP_STORAGE=127.0.0.1
PUERTO_STORAGE=9002
TAM_MEMORIA=160
RETARDO_MEMORIA=75
ALGORITMO_REEMPLAZO=LRU
PATH_QUERIES=$BASE_DIR
LOG_LEVEL=INFO
EOF

    # Worker 6
    cat > "$BASE_DIR/worker/worker6.config" << EOF
IP_MASTER=127.0.0.1
PUERTO_MASTER=9001
IP_STORAGE=127.0.0.1
PUERTO_STORAGE=9002
TAM_MEMORIA=192
RETARDO_MEMORIA=175
ALGORITMO_REEMPLAZO=CLOCK-M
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

# Función para lanzar Worker específico
launch_worker() {
    local worker_id="$1"
    local config_file="$2"

    echo "  -> Lanzando Worker $worker_id..."
    launch_in_terminal "Worker-$worker_id" "cd '$BASE_DIR' && ./worker/bin/worker worker/$config_file $worker_id"
}

# Función para terminar Worker específico
kill_worker() {
    local worker_id="$1"
    echo "  -> Terminando Worker $worker_id..."
    pkill -f "worker/bin/worker.*$worker_id" 2>/dev/null
}

# Función para lanzar múltiples instancias de queries
launch_multiple_queries() {
    echo "Lanzando 25 instancias de cada query AGING en segundo plano..."

    for query in "AGING_1" "AGING_2" "AGING_3" "AGING_4"; do
        echo "  -> Lanzando 25 instancias de $query..."
        for i in $(seq 1 25); do
            # Lanzar en segundo plano sin terminal (para no saturar la pantalla)
            (cd "$BASE_DIR" && ./query_control/bin/query_control query_control/query.config pruebas_catedra/$query 20 > /dev/null 2>&1) &
            sleep 0.1  # Pequeña pausa entre launches
        done
    done

    echo "Total: 100 queries lanzadas en segundo plano"
}

# Función para mostrar estadísticas del sistema
show_system_stats() {
    echo ""
    echo "========================================"
    echo "ESTADÍSTICAS DEL SISTEMA"
    echo "========================================"
    echo "Procesos activos:"

    local storage_count=$(pgrep -f "storage/bin/storage" | wc -l)
    local master_count=$(pgrep -f "master/bin/master" | wc -l)
    local worker_count=$(pgrep -f "worker/bin/worker" | wc -l)
    local query_count=$(pgrep -f "query_control/bin/query_control" | wc -l)

    echo "  - Storage: $storage_count"
    echo "  - Master: $master_count"
    echo "  - Workers: $worker_count"
    echo "  - Queries activas: $query_count"

    echo ""
    echo "Memoria del sistema:"
    free -h | head -2

    echo "========================================"
}

# Función para esperar con countdown
wait_with_countdown() {
    local seconds="$1"
    local message="$2"

    echo "$message"
    for i in $(seq $seconds -1 1); do
        echo -ne "\rEsperando $i segundos...   "
        sleep 1
    done
    echo -e "\r¡Tiempo completado!        "
}

# Función para terminar procesos
cleanup() {
    echo "Terminando todos los procesos del sistema..."
    pkill -f "storage/bin/storage" 2>/dev/null
    pkill -f "master/bin/master" 2>/dev/null
    pkill -f "worker/bin/worker" 2>/dev/null
    pkill -f "query_control/bin/query_control" 2>/dev/null
    sleep 3
    echo "Todos los procesos terminados"
}

# ========================================
# EJECUCIÓN PRINCIPAL
# ========================================

# Compilar y preparar
compile_system
prepare_directories

echo ""
echo "========================================"
echo "Iniciando Prueba de Estabilidad General"
echo "========================================"
echo "ADVERTENCIA: Esta prueba es intensiva y puede tardar mucho tiempo"
echo "Presiona ENTER para continuar o Ctrl+C para cancelar..."
read

setup_configs

echo ""
echo "========================================"
echo "PASO 1: Lanzando sistema base"
echo "========================================"

# Lanzar Storage
echo "Lanzando Storage..."
launch_in_terminal "Storage" "cd '$BASE_DIR' && ./storage/bin/storage storage/storage.config"
sleep 3

# Lanzar Master
echo "Lanzando Master..."
launch_in_terminal "Master" "cd '$BASE_DIR' && ./master/bin/master master/master.config"
sleep 3

# Lanzar Workers iniciales (1 y 2)
echo "Lanzando Workers iniciales (1 y 2)..."
launch_worker "1" "worker1.config"
sleep 1
launch_worker "2" "worker2.config"
sleep 3

show_system_stats

echo ""
echo "========================================"
echo "PASO 2: Lanzando 100 queries concurrentes"
echo "========================================"

launch_multiple_queries

show_system_stats

echo ""
echo "========================================"
echo "PASO 3: Dinámicas de Workers"
echo "========================================"

wait_with_countdown 45 "Esperando 30-60 segundos antes de agregar Workers 3 y 4..."

echo "Agregando Workers 3 y 4..."
launch_worker "3" "worker3.config"
sleep 1
launch_worker "4" "worker4.config"

show_system_stats

wait_with_countdown 45 "Esperando 30-60 segundos antes de terminar Workers 1 y 2..."

echo "Terminando Workers 1 y 2..."
kill_worker "1"
kill_worker "2"
sleep 2

show_system_stats

wait_with_countdown 45 "Esperando 30-60 segundos antes de agregar Workers 5 y 6..."

echo "Agregando Workers 5 y 6..."
launch_worker "5" "worker5.config"
sleep 1
launch_worker "6" "worker6.config"

show_system_stats

echo ""
echo "========================================"
echo "PASO 4: Monitoreando finalización"
echo "========================================"

echo "Esperando finalización de todas las queries..."
echo "Puedes monitorear el progreso viendo la cantidad de procesos query_control activos"
echo ""

# Monitoreo continuo hasta que terminen todas las queries
while true; do
    query_count=$(pgrep -f "query_control/bin/query_control" | wc -l)
    echo -ne "\rQueries restantes: $query_count   "

    if [ "$query_count" -eq 0 ]; then
        echo -e "\n¡Todas las queries han finalizado!"
        break
    fi

    sleep 5
done

show_system_stats

cleanup

echo ""
echo "========================================"
echo "PRUEBA DE ESTABILIDAD COMPLETADA"
echo "========================================"
echo "Resultados esperados verificar:"
echo "- ✓ No se observaron esperas activas"
echo "- ✓ No se detectaron memory leaks"
echo "- ✓ El sistema no finalizó de manera abrupta"
echo "- ✓ Las conexiones/desconexiones dinámicas funcionaron"
echo "- ✓ Todas las 100 queries se procesaron correctamente"
echo "========================================"

# Mostrar estadísticas finales del sistema
echo ""
echo "Estadísticas finales del sistema:"
free -h
echo ""
echo "Revisa los logs para confirmar que no hubo errores críticos."
