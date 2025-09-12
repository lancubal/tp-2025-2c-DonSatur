#!/bin/bash

# Script simple para probar desalojo - Con terminales separadas
echo "TEST RÁPIDO DE DESALOJO (2 Workers)"
echo "===================================="

# Función para cleanup
cleanup() {
    echo ""
    echo "Terminando test..."
    pkill -f "bin/storage" 2>/dev/null || true
    pkill -f "bin/master" 2>/dev/null || true
    pkill -f "bin/worker" 2>/dev/null || true
    pkill -f "bin/query_control" 2>/dev/null || true
    sleep 1
    echo "Procesos terminados."
    exit 0
}

# Registrar cleanup para Ctrl+C
trap cleanup SIGINT

# Detectar terminal disponible
TERMINAL_CMD=""
if command -v gnome-terminal >/dev/null 2>&1; then
    TERMINAL_CMD="gnome-terminal --title"
elif command -v xterm >/dev/null 2>&1; then
    TERMINAL_CMD="xterm -title"
elif command -v konsole >/dev/null 2>&1; then
    TERMINAL_CMD="konsole --title"
else
    echo "ADVERTENCIA: No se encontró terminal gráfica disponible."
    echo "Ejecutando en modo background sin terminales separadas."
    TERMINAL_CMD="background"
fi

echo "Usando terminal: $TERMINAL_CMD"

# Función para lanzar procesos
launch_process() {
    local title="$1"
    local command="$2"
    local dir="$3"

    if [ "$TERMINAL_CMD" = "background" ]; then
        echo "   Iniciando $title en background..."
        cd "$dir" && $command &
        cd - >/dev/null
    elif [ "$TERMINAL_CMD" = "gnome-terminal --title" ]; then
        echo "   Iniciando $title en gnome-terminal..."
        gnome-terminal --title="$title" -- bash -c "
        cd $dir && $command;
        echo '$title terminado. Presiona Enter para cerrar.';
        read" &
    elif [ "$TERMINAL_CMD" = "xterm -title" ]; then
        echo "   Iniciando $title en xterm..."
        xterm -title "$title" -e bash -c "
        cd $dir && $command;
        echo '$title terminado. Presiona Enter para cerrar.';
        read" &
    elif [ "$TERMINAL_CMD" = "konsole --title" ]; then
        echo "   Iniciando $title en konsole..."
        konsole --title "$title" -e bash -c "
        cd $dir && $command;
        echo '$title terminado. Presiona Enter para cerrar.';
        read" &
    fi
    sleep 1
}

# Cleanup inicial
echo "Limpiando procesos anteriores..."
pkill -f "bin/storage" 2>/dev/null || true
pkill -f "bin/master" 2>/dev/null || true
pkill -f "bin/worker" 2>/dev/null || true
pkill -f "bin/query_control" 2>/dev/null || true
sleep 1

# Limpiar logs anteriores
echo "Limpiando logs anteriores..."
rm -f master/tp.log worker/worker.log storage/storage.log

# Verificar y compilar ejecutables si es necesario
echo "Verificando ejecutables..."
NEED_COMPILE=false

if [ ! -f "storage/storage" ]; then
    echo "   storage/storage no encontrado"
    NEED_COMPILE=true
fi

if [ ! -f "master/master" ]; then
    echo "   master/master no encontrado"
    NEED_COMPILE=true
fi

if [ ! -f "worker/worker" ]; then
    echo "   worker/worker no encontrado"
    NEED_COMPILE=true
fi

if [ ! -f "query_control/query_control" ]; then
    echo "   query_control/query_control no encontrado"
    NEED_COMPILE=true
fi

if [ "$NEED_COMPILE" = true ]; then
    echo ""
    echo "Compilando módulos necesarios..."

    echo "   Compilando utils..."
    make -C utils || { echo "Error compilando utils"; exit 1; }

    echo "   Compilando storage..."
    make -C storage || { echo "Error compilando storage"; exit 1; }

    echo "   Compilando master..."
    make -C master || { echo "Error compilando master"; exit 1; }

    echo "   Compilando worker..."
    make -C worker || { echo "Error compilando worker"; exit 1; }

    echo "   Compilando query_control..."
    make -C query_control || { echo "Error compilando query_control"; exit 1; }

    echo "Compilación completada"
else
    echo "Todos los ejecutables están disponibles"
fi
echo ""

if [ "$TERMINAL_CMD" = "background" ]; then
    echo "1. Iniciando componentes en background..."
else
    echo "1. Iniciando componentes en terminales separadas..."
fi

# Storage
launch_process "Storage - Test Desalojo" "./bin/storage storage.config" "$(pwd)/storage"
sleep 1

# Master
launch_process "Master - Test Desalojo" "./bin/master master.config" "$(pwd)/master"
sleep 1

# 2 Workers
launch_process "Worker 1 - Test Desalojo" "./bin/worker worker.config WORKER_01" "$(pwd)/worker"
launch_process "Worker 2 - Test Desalojo" "./bin/worker worker.config WORKER_02" "$(pwd)/worker"
sleep 2

echo "2. Todos los componentes iniciados"
echo ""

# Verificar que existen los archivos de query
echo "3. Verificando archivos de query de prueba..."

if [ ! -f "query_lenta_A.txt" ]; then
    echo "ERROR: Archivo query_lenta_A.txt no encontrado"
    exit 1
fi

if [ ! -f "query_lenta_B.txt" ]; then
    echo "ERROR: Archivo query_lenta_B.txt no encontrado"
    exit 1
fi

if [ ! -f "query_urgente_test.txt" ]; then
    echo "ERROR: Archivo query_urgente_test.txt no encontrado"
    exit 1
fi

echo "Todos los archivos de query están disponibles"

if [ "$TERMINAL_CMD" = "background" ]; then
    echo "4. Enviando queries para ocupar workers en background..."
else
    echo "4. Enviando queries para ocupar workers en terminales separadas..."
fi

# Query de baja prioridad 1
if [ "$TERMINAL_CMD" = "background" ]; then
    echo "   Enviando Query Lenta A (prioridad 10)..."
    ./query_control/bin/query_control query_control/query.config query_lenta_A.txt 10 &
    sleep 1
else
    launch_process "Query Lenta A (P:10)" "./query_control/bin/query_control query_control/query.config query_lenta_A.txt 10" "$(pwd)"
fi

# Query de baja prioridad 2
if [ "$TERMINAL_CMD" = "background" ]; then
    echo "   Enviando Query Lenta B (prioridad 15)..."
    ./query_control/bin/query_control query_control/query.config query_lenta_B.txt 15 &
    sleep 2
else
    launch_process "Query Lenta B (P:15)" "./query_control/bin/query_control query_control/query.config query_lenta_B.txt 15" "$(pwd)"
    sleep 1
fi

echo ""
echo "5. Workers ahora están ocupados. Enviando query URGENTE..."
echo "   -> Esta query con prioridad 1 DEBE desalojar una de las anteriores"
echo ""

# Query urgente que debe causar desalojo
if [ "$TERMINAL_CMD" = "background" ]; then
    echo "   Enviando Query URGENTE (prioridad 1)..."
    ./query_control/bin/query_control query_control/query.config query_urgente_test.txt 1 &
    sleep 1
else
    launch_process "Query URGENTE (P:1) - DEBE DESALOJAR" "./query_control/bin/query_control query_control/query.config query_urgente_test.txt 1" "$(pwd)"
fi

echo ""
echo "TODOS LOS PROCESOS INICIADOS"
echo ""
echo "Sistema ejecutándose:"
echo "   - Storage, Master, 2 Workers ejecutando"
echo "   - Query Lenta A (prioridad 10) enviada"
echo "   - Query Lenta B (prioridad 15) enviada"
echo "   - Query URGENTE (prioridad 1) enviada - DEBE DESALOJAR"
echo ""

echo ""
echo ""
echo "Test completado - procesos ejecutándose."
