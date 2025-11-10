#!/bin/bash

# Script para probar concurrencia con sistema de locks automáticos
# Ejecuta múltiples queries que compiten por el mismo FileTag para verificar
# que el sistema de locks funcione correctamente y evite condiciones de carrera

# Usage: ./test_concurrent_locks.sh [num_workers] [test_mode]
# Ejemplo: ./test_concurrent_locks.sh 2 triple
# test_mode puede ser: dual (2 queries) o triple (3 queries) o stress (múltiples)

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

# Configuración por defecto
NUM_WORKERS="${1:-2}"
TEST_MODE="${2:-triple}"

echo "=============================================="
echo "Test de Concurrencia con Sistema de Locks"
echo "=============================================="
echo "Sistema configurado:"
echo "- 1 Master"
echo "- 1 Storage"
echo "- $NUM_WORKERS Worker(s)"
echo "- Modo de test: $TEST_MODE"
echo "=============================================="

# Validar archivos de query necesarios
QUERY_FILES=()
case $TEST_MODE in
    "dual")
        QUERY_FILES=("query_lock_test_A.txt" "query_lock_test_B.txt")
        ;;
    "triple")
        QUERY_FILES=("query_lock_test_A.txt" "query_lock_test_B.txt" "query_lock_test_C.txt")
        ;;
    "stress")
        QUERY_FILES=("query_lock_test_A.txt" "query_lock_test_B.txt" "query_lock_test_C.txt" "query_write_intensive.txt")
        ;;
    *)
        echo "ERROR: Modo de test inválido: $TEST_MODE"
        echo "Modos válidos: dual, triple, stress"
        exit 1
        ;;
esac

# Verificar que los archivos de query existen
for query_file in "${QUERY_FILES[@]}"; do
    if [ ! -f "$query_file" ]; then
        echo "ERROR: El archivo '$query_file' no existe"
        echo "Archivos de query de lock test disponibles:"
        ls -1 query_lock_test_*.txt 2>/dev/null || echo "   (ninguno encontrado)"
        exit 1
    fi
done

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
echo "✅ Todos los módulos compilados exitosamente"
echo ""

# Función para lanzar procesos en terminal
launch_in_terminal() {
    local title="$1"
    local command="$2"
    local color="${3:-white}"

    case $TERMINAL in
        "gnome-terminal")
            gnome-terminal --title="$title" -- bash -c "echo -e '\033[1;32m=== $title ===\033[0m'; $command; echo ''; echo -e '\033[1;33mPresiona Enter para cerrar...\033[0m'; read" &
            ;;
        "xterm")
            xterm -title "$title" -e bash -c "echo -e '\033[1;32m=== $title ===\033[0m'; $command; echo ''; echo -e '\033[1;33mPresiona Enter para cerrar...\033[0m'; read" &
            ;;
        "konsole")
            konsole --title "$title" -e bash -c "echo -e '\033[1;32m=== $title ===\033[0m'; $command; echo ''; echo -e '\033[1;33mPresiona Enter para cerrar...\033[0m'; read" &
            ;;
    esac
}

# Limpiar procesos anteriores
echo "🧹 Limpiando procesos anteriores..."
pkill -f "worker\|master\|storage\|query" 2>/dev/null || true
sleep 1

# Lanzar Storage
echo "🚀 Launching STORAGE..."
launch_in_terminal "Storage-LockTest" "cd '$SCRIPT_DIR' && ./storage/bin/storage storage/storage.config"
sleep 3

# Lanzar Master
echo "🎯 Launching MASTER..."
launch_in_terminal "Master-LockTest" "cd '$SCRIPT_DIR' && ./master/bin/master master/master.config"
sleep 3

# Lanzar Workers
for ((i=1; i<=NUM_WORKERS; i++)); do
    echo "👷 Launching WORKER $i..."
    launch_in_terminal "Worker-$i-LockTest" "cd '$SCRIPT_DIR' && ./worker/bin/worker worker/worker.config $i"
    sleep 2
done

echo "⏱️  Esperando que todos los módulos se conecten..."
sleep 4

# Lanzar Queries para test de concurrencia
echo ""
echo "🔒 INICIANDO TEST DE CONCURRENCIA CON LOCKS"
echo "=============================================="

case $TEST_MODE in
    "dual")
        echo "📝 Test DUAL: 2 queries compitiendo por el mismo archivo"
        echo "Enviando Query A (Prioridad: 1)"
        launch_in_terminal "🔒Query-A-Lock" "cd '$SCRIPT_DIR' && echo 'Query A iniciando - Adquirirá lock primero' && ./query_control/bin/query_control query_control/query.config '${QUERY_FILES[0]}' 1"
        sleep 1
        echo "Enviando Query B (Prioridad: 2)"
        launch_in_terminal "🔒Query-B-Lock" "cd '$SCRIPT_DIR' && echo 'Query B iniciando - Esperará por lock' && ./query_control/bin/query_control query_control/query.config '${QUERY_FILES[1]}' 2"
        ;;
    "triple")
        echo "📝 Test TRIPLE: 3 queries compitiendo por el mismo archivo"
        echo "Enviando Query A (Prioridad: 1)"
        launch_in_terminal "🔒Query-A-Lock" "cd '$SCRIPT_DIR' && echo 'Query A iniciando - Primera en cola' && ./query_control/bin/query_control query_control/query.config '${QUERY_FILES[0]}' 1"
        sleep 1
        echo "Enviando Query B (Prioridad: 2)"
        launch_in_terminal "🔒Query-B-Lock" "cd '$SCRIPT_DIR' && echo 'Query B iniciando - Segunda en cola' && ./query_control/bin/query_control query_control/query.config '${QUERY_FILES[1]}' 2"
        sleep 1
        echo "Enviando Query C (Prioridad: 3)"
        launch_in_terminal "🔒Query-C-Lock" "cd '$SCRIPT_DIR' && echo 'Query C iniciando - Tercera en cola' && ./query_control/bin/query_control query_control/query.config '${QUERY_FILES[2]}' 3"
        ;;
    "stress")
        echo "📝 Test STRESS: 4 queries con múltiples archivos compartidos"
        for ((i=0; i<${#QUERY_FILES[@]}; i++)); do
            echo "Enviando Query $(($i + 1)): ${QUERY_FILES[$i]} (Prioridad: $(($i + 1)))"
            launch_in_terminal "🔒Query-$(($i + 1))-Stress" "cd '$SCRIPT_DIR' && echo 'Query $(($i + 1)) iniciando stress test' && ./query_control/bin/query_control query_control/query.config '${QUERY_FILES[$i]}' $(($i + 1))"
            sleep 0.5
        done
        ;;
esac

echo ""
echo "🎉 Test de concurrencia con locks lanzado exitosamente!"
echo ""
echo "🔍 VERIFICACIONES A REALIZAR:"
echo "=============================================="
echo "1. 📋 Monitorear logs del Storage para:"
echo "   - Mensajes de adquisición de locks"
echo "   - Colas de espera (waiters) cuando hay conflictos"
echo "   - Transferencias automáticas de locks"
echo "   - Notificaciones push a workers"
echo ""
echo "2. 👷 Monitorear logs del Worker para:"
echo "   - Auto-adquisición de locks transparente"
echo "   - Mensajes de espera por locks"
echo "   - Recepción de notificaciones de lock disponible"
echo "   - Liberación automática en FLUSH/COMMIT"
echo ""
echo "3. ✅ Verificar comportamiento esperado:"
echo "   - NO deben verse errores de concurrencia"
echo "   - Los workers deben esperar turno automáticamente"
echo "   - Las escrituras deben ser atómicas y consistentes"
echo "   - Los locks se deben liberar automáticamente"
echo ""
echo "4. 🎯 Señales de funcionamiento correcto:"
echo "   - Logs: '[AUTO LOCK] Query X ya posee lock' (cuando ya tiene)"
echo "   - Logs: '[AUTO LOCK] Solicitando lock automático' (cuando necesita)"
echo "   - Logs: '[LOCK TRACKER] Registrado lock' (cuando adquiere)"
echo "   - Logs: '[LOCK TRACKER] Liberado y removido lock' (cuando libera)"
echo "   - Storage: 'Encolando worker en waiters' (cuando hay conflicto)"
echo "   - Storage: 'Transfiriendo lock a próximo waiter' (cuando libera)"
echo ""

if [ "$TEST_MODE" = "triple" ] || [ "$TEST_MODE" = "stress" ]; then
    echo "⚠️  IMPORTANTE para test con 3+ queries:"
    echo "   - Verificar orden correcto de acceso al archivo compartido"
    echo "   - Comprobar que la cola de espera funciona en orden FIFO"
    echo "   - Asegurar que no se pierden notificaciones de locks"
fi

echo ""
echo "🔚 Para finalizar el test:"
echo "   pkill -f \"worker\\|master\\|storage\\|query\""
echo ""
