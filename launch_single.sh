#!/bin/bash

# Script para lanzar el sistema con una sola query y un solo worker
# Usage: ./launch_single.sh <archivo_query> [prioridad]
# Ejemplo: ./launch_single.sh test_query.txt 1

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

# Verificar parámetros
if [ $# -lt 1 ]; then
    echo "ERROR: Debes especificar el archivo de query"
    echo "Usage: $0 <archivo_query> [prioridad]"
    echo "Ejemplo: $0 test_query.txt 1"
    exit 1
fi

QUERY_FILE="$1"
PRIORITY="${2:-1}"  # Prioridad por defecto: 1

# Verificar que el archivo de query existe
if [ ! -f "$QUERY_FILE" ]; then
    echo "ERROR: El archivo '$QUERY_FILE' no existe"
    echo "Archivos de query disponibles:"
    ls -1 *.txt 2>/dev/null | grep -E "(query|test)" || echo "   (ninguno encontrado)"
    exit 1
fi

echo "======================================"
echo "Single Query Launch - TP 2025 2C"
echo "======================================"
echo "Sistema simplificado:"
echo "- 1 Master"
echo "- 1 Storage"
echo "- 1 Worker (ID: 1)"
echo "- 1 Query: $QUERY_FILE (Prioridad: $PRIORITY)"
echo "======================================"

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

echo "Using terminal emulator: $TERMINAL"
echo ""

# Compilar primero
echo "Compilando módulos..."
if ! ./build.sh > /dev/null 2>&1; then
    echo "ERROR: Error en compilación"
    exit 1
fi
echo "Todos los módulos compilados exitosamente"
echo ""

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

# Lanzar Storage
echo "Launching STORAGE..."
launch_in_terminal "Storage" "cd '$SCRIPT_DIR' && ./storage/bin/storage storage/storage.config"
sleep 2

# Lanzar Master
echo "Launching MASTER..."
launch_in_terminal "Master" "cd '$SCRIPT_DIR' && ./master/bin/master master/master.config"
sleep 3

# Lanzar Worker
echo "Launching WORKER 1..."
launch_in_terminal "Worker-1" "cd '$SCRIPT_DIR' && ./worker/bin/worker worker/worker.config 1"
sleep 2

echo "Esperando que todos los módulos se conecten..."
sleep 3

# Lanzar Query
echo ""
echo "Enviando QUERY al sistema..."
echo "Enviando Query: $QUERY_FILE (Prioridad: $PRIORITY)"
launch_in_terminal "Query-$QUERY_FILE" "cd '$SCRIPT_DIR' && ./query_control/bin/query_control query_control/query.config '$QUERY_FILE' $PRIORITY"

echo ""
echo "Sistema lanzado exitosamente!"
echo ""
