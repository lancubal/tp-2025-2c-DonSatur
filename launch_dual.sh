#!/bin/bash

# Script para lanzar el sistema con 2 queries y un solo worker
# Usage: ./launch_dual.sh <archivo_query1> <archivo_query2> [prioridad1] [prioridad2]
# Ejemplo: ./launch_dual.sh test_query.txt query_usuarios.txt 1 2

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

# Verificar parámetros
if [ $# -lt 2 ]; then
    echo "ERROR: Debes especificar dos archivos de query"
    echo "Usage: $0 <archivo_query1> <archivo_query2> [prioridad1] [prioridad2]"
    echo "Ejemplo: $0 test_query.txt query_usuarios.txt 1 2"
    echo ""
    echo "Archivos de query disponibles:"
    ls -1 *.txt 2>/dev/null | grep -E "(query|test)" || echo "   (ninguno encontrado)"
    exit 1
fi

QUERY_FILE1="$1"
QUERY_FILE2="$2"
PRIORITY1="${3:-1}"  # Prioridad por defecto: 1
PRIORITY2="${4:-2}"  # Prioridad por defecto: 2

# Verificar que los archivos de query existen
for query_file in "$QUERY_FILE1" "$QUERY_FILE2"; do
    if [ ! -f "$query_file" ]; then
        echo "ERROR: El archivo '$query_file' no existe"
        echo "Archivos de query disponibles:"
        ls -1 *.txt 2>/dev/null | grep -E "(query|test)" || echo "   (ninguno encontrado)"
        exit 1
    fi
done

echo "======================================"
echo "Dual Query Launch - TP 2025 2C"
echo "======================================"
echo "Sistema configurado:"
echo "- 1 Master"
echo "- 1 Storage"
echo "- 1 Worker (ID: 1)"
echo "- 2 Queries:"
echo "  * Query 1: $QUERY_FILE1 (Prioridad: $PRIORITY1)"
echo "  * Query 2: $QUERY_FILE2 (Prioridad: $PRIORITY2)"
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

# Lanzar Queries
echo ""
echo "Enviando QUERIES al sistema..."
echo "Enviando Query 1: $QUERY_FILE1 (Prioridad: $PRIORITY1)"
launch_in_terminal "Query-1-$QUERY_FILE1" "cd '$SCRIPT_DIR' && ./query_control/bin/query_control query_control/query.config '$QUERY_FILE1' $PRIORITY1"
sleep 1

echo "Enviando Query 2: $QUERY_FILE2 (Prioridad: $PRIORITY2)"
launch_in_terminal "Query-2-$QUERY_FILE2" "cd '$SCRIPT_DIR' && ./query_control/bin/query_control query_control/query.config '$QUERY_FILE2' $PRIORITY2"

echo ""
echo "Sistema lanzado exitosamente!"
echo ""

