#!/bin/bash

# Script simple para test básico de locks con 2 queries
# Basado en launch_dual.sh pero específico para test de concurrencia

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

echo "=================================="
echo "Test Básico de Locks - 2 Queries"
echo "=================================="
echo "Probará 2 queries accediendo al mismo archivo"
echo "para verificar el sistema de locks automáticos"
echo "=================================="

# Detectar terminal
if command -v gnome-terminal >/dev/null 2>&1; then
    TERMINAL="gnome-terminal"
elif command -v xterm >/dev/null 2>&1; then
    TERMINAL="xterm"
else
    echo "ERROR: Terminal gráfico no disponible"
    exit 1
fi

# Compilar
echo "Compilando..."
./build.sh > /dev/null 2>&1 || { echo "Error compilación"; exit 1; }
echo "✅ Compilado"

# Función para lanzar en terminal
launch_in_terminal() {
    local title="$1"
    local command="$2"
    case $TERMINAL in
        "gnome-terminal")
            gnome-terminal --title="$title" -- bash -c "$command; echo 'Enter para cerrar...'; read" &
            ;;
        "xterm")
            xterm -title "$title" -e bash -c "$command; echo 'Enter para cerrar...'; read" &
            ;;
    esac
}

# Limpiar
pkill -f "worker\|master\|storage\|query" 2>/dev/null || true
sleep 1

# Lanzar componentes
echo "🚀 Lanzando Storage..."
launch_in_terminal "Storage" "cd '$SCRIPT_DIR' && ./storage/bin/storage storage/storage.config"
sleep 2

echo "🎯 Lanzando Master..."
launch_in_terminal "Master" "cd '$SCRIPT_DIR' && ./master/bin/master master/master.config"
sleep 3

echo "👷 Lanzando Worker..."
launch_in_terminal "Worker-1" "cd '$SCRIPT_DIR' && ./worker/bin/worker worker/worker.config 1"
sleep 2

echo "⏱️ Esperando conexiones..."
sleep 3

# Lanzar queries de test
echo ""
echo "🔒 Enviando queries de test de locks..."
echo "Query A (Prioridad 1) - Iniciará primero"
launch_in_terminal "Query-A-Lock-Test" "cd '$SCRIPT_DIR' && ./query_control/bin/query_control query_control/query.config query_lock_test_A.txt 1"
sleep 1

echo "Query B (Prioridad 2) - Esperará por lock"
launch_in_terminal "Query-B-Lock-Test" "cd '$SCRIPT_DIR' && ./query_control/bin/query_control query_control/query.config query_lock_test_B.txt 2"

echo ""
echo "✅ Test lanzado!"
echo ""
echo "Monitorea los logs para ver:"
echo "- Auto-adquisición de locks en Worker"
echo "- Colas de espera en Storage"
echo "- Notificaciones push de locks disponibles"
echo ""
echo "Para parar: pkill -f \"worker\\|master\\|storage\\|query\""
