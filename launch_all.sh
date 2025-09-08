#!/bin/bash

# Script para lanzar el sistema Storage completo
# Usage: ./launch_all.sh

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$SCRIPT_DIR"

echo "======================================"
echo "Launching All Modules - TP 2025 2C"
echo "======================================"
echo "Sistema configurado:"
echo "- 1 Master"
echo "- 1 Storage"
echo "- 4 Workers (con worker.config e IDs 1-4)"
echo "- 10+ Queries (con query.config, paths y prioridades)"
echo "======================================"

detect_terminal() {
    if command -v gnome-terminal &> /dev/null; then
        echo "gnome-terminal"
    elif command -v xterm &> /dev/null; then
        echo "xterm"
    elif command -v konsole &> /dev/null; then
        echo "konsole"
    elif command -v alacritty &> /dev/null; then
        echo "alacritty"
    elif command -v terminator &> /dev/null; then
        echo "terminator"
    else
        echo "none"
    fi
}

launch_in_terminal() {
    local title=$1
    local directory=$2
    local command=$3
    local terminal_type=$4

    case $terminal_type in
        "gnome-terminal")
            gnome-terminal --title="$title" --working-directory="$directory" -- bash -c "$command; echo 'Press Enter to close...'; read"
            ;;
        "xterm")
            xterm -title "$title" -e "cd $directory && $command; echo 'Press Enter to close...'; read" &
            ;;
        "konsole")
            konsole --title "$title" --workdir "$directory" -e bash -c "$command; echo 'Press Enter to close...'; read" &
            ;;
        "alacritty")
            alacritty --title "$title" --working-directory "$directory" -e bash -c "$command; echo 'Press Enter to close...'; read" &
            ;;
        "terminator")
            terminator --title="$title" --working-directory="$directory" -e "bash -c '$command; echo Press Enter to close...; read'" &
            ;;
        *)
            echo "❌ No supported terminal emulator found. Please install gnome-terminal, xterm, konsole, alacritty, or terminator."
            exit 1
            ;;
    esac
}

TERMINAL=$(detect_terminal)
echo "Using terminal emulator: $TERMINAL"

if [ "$TERMINAL" = "none" ]; then
    echo "❌ No supported terminal emulator found!"
    echo "Please install one of: gnome-terminal, xterm, konsole, alacritty, terminator"
    exit 1
fi

echo ""

# Compilar todos los módulos primero
echo "🔧 Compilando módulos..."
make -C utils > /dev/null 2>&1
if [ $? -ne 0 ]; then
    echo "❌ Error compilando utils"
    exit 1
fi

make -C storage > /dev/null 2>&1
if [ $? -ne 0 ]; then
    echo "❌ Error compilando storage"
    exit 1
fi

make -C worker > /dev/null 2>&1
if [ $? -ne 0 ]; then
    echo "❌ Error compilando worker"
    exit 1
fi

make -C master > /dev/null 2>&1
if [ $? -ne 0 ]; then
    echo "❌ Error compilando master"
    exit 1
fi

make -C query_control > /dev/null 2>&1
if [ $? -ne 0 ]; then
    echo "❌ Error compilando query_control"
    exit 1
fi

echo "✅ Todos los módulos compilados exitosamente"
echo ""

# 1. Lanzar Storage (debe iniciar primero)
echo "🚀 Launching STORAGE..."
launch_in_terminal "STORAGE - TP 2025" "$PROJECT_ROOT/storage" "bin/storage" "$TERMINAL"
sleep 3

# 2. Lanzar Master
echo "🚀 Launching MASTER..."
launch_in_terminal "MASTER - TP 2025" "$PROJECT_ROOT/master" "bin/master" "$TERMINAL"
sleep 3

# 3. Lanzar 4 Workers
echo "🚀 Launching WORKER 1..."
launch_in_terminal "WORKER-1 - TP 2025" "$PROJECT_ROOT/worker" "bin/worker worker.config 1" "$TERMINAL"
sleep 2

echo "🚀 Launching WORKER 2..."
launch_in_terminal "WORKER-2 - TP 2025" "$PROJECT_ROOT/worker" "bin/worker worker.config 2" "$TERMINAL"
sleep 2

echo "🚀 Launching WORKER 3..."
launch_in_terminal "WORKER-3 - TP 2025" "$PROJECT_ROOT/worker" "bin/worker worker.config 3" "$TERMINAL"
sleep 2

echo "🚀 Launching WORKER 4..."
launch_in_terminal "WORKER-4 - TP 2025" "$PROJECT_ROOT/worker" "bin/worker worker.config 4" "$TERMINAL"
sleep 3

# 4. Esperar un momento para que todo se estabilice
echo "⏳ Esperando que todos los módulos se conecten..."
sleep 5

# 5. Lanzar Query Control con las 10 queries
echo ""
echo "🚀 Enviando QUERIES al sistema..."

# Array de archivos de query
QUERY_FILES=(
    "test_query.txt"
    "query_usuarios.txt"
    "query_productos.txt"
    "query_ventas.txt"
    "query_logs.txt"
    "query_config.txt"
    "query_reportes.txt"
    "query_stress.txt"
    "query_backup.txt"
    "query_cache.txt"
    "query_auditoria.txt"
)

# Enviar cada query con una prioridad diferente
for i in "${!QUERY_FILES[@]}"; do
    query_file="${QUERY_FILES[$i]}"
    priority=$((i + 1))

    if [ -f "$PROJECT_ROOT/$query_file" ]; then
        echo "📤 Enviando Query $((i+1)): $query_file (Prioridad: $priority)"
        launch_in_terminal "QUERY-$((i+1)) - $query_file" "$PROJECT_ROOT/query_control" "bin/query_control query.config $PROJECT_ROOT/$query_file $priority" "$TERMINAL"
        sleep 1
    else
        echo "⚠️  Archivo no encontrado: $query_file"
    fi
done

echo ""
echo "======================================"
echo "✅ Sistema Storage lanzado completamente!"
echo "======================================"
echo "Módulos activos:"
echo "- Storage: Procesando solicitudes"
echo "- Master: Coordinando workers"
echo "- Workers (4): Ejecutando queries con IDs 1-4"
echo "- Queries (10+): Enviadas con configuración y prioridades"
echo ""
echo "📊 Monitorea los logs en cada terminal"
echo "📈 Las queries se ejecutarán con delays de 2s"
echo "🔄 Los workers procesarán en paralelo"
echo ""
echo "Para detener el sistema:"
echo "- Cierra cada terminal individualmente"
echo "- O usa Ctrl+C en cada proceso"
echo "======================================"
