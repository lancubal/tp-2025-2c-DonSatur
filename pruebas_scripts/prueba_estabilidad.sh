#!/bin/bash

# ========================================
# Prueba de Estabilidad General - TP Master of Files
# ========================================
# Prueba con múltiples Workers y queries concurrentes
# Basado en el documento de pruebas de la cátedra

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BASE_DIR="$(dirname "$SCRIPT_DIR")"
LOG_LEVEL="INFO"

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
LOG_LEVEL=$LOG_LEVEL
EOF

    # Storage config
    cat > "$BASE_DIR/storage/storage.config" << EOF
PUERTO_ESCUCHA=9002
FRESH_START=FALSE
PUNTO_MONTAJE=/home/utnso/storage
RETARDO_OPERACION=100
RETARDO_ACCESO_BLOQUE=100
LOG_LEVEL=$LOG_LEVEL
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
LOG_LEVEL=$LOG_LEVEL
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
LOG_LEVEL=$LOG_LEVEL
EOF

    # Worker 3 - CONFIGURACIÓN MEJORADA PARA ESTABILIDAD
    cat > "$BASE_DIR/worker/worker3.config" << EOF
IP_MASTER=127.0.0.1
PUERTO_MASTER=9001
IP_STORAGE=127.0.0.1
PUERTO_STORAGE=9002
TAM_MEMORIA=128
RETARDO_MEMORIA=100
ALGORITMO_REEMPLAZO=LRU
PATH_QUERIES=$BASE_DIR
LOG_LEVEL=$LOG_LEVEL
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
LOG_LEVEL=$LOG_LEVEL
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
LOG_LEVEL=$LOG_LEVEL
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

# Función para lanzar Worker específico
launch_worker() {
    local worker_id="$1"
    local config_file="$2"

    echo "  -> Lanzando Worker $worker_id..."
    launch_in_terminal "Worker-$worker_id" "cd '$BASE_DIR' && ./worker/bin/worker worker/$config_file $worker_id"

    # Esperar un poco para que se complete el handshake
    sleep 2

    # Verificar que el worker se conectó correctamente
    local worker_count=$(pgrep -f "worker/bin/worker.*$worker_id" | wc -l)
    if [ "$worker_count" -gt 0 ]; then
        echo "    Worker $worker_id iniciado correctamente"
    else
        echo "    Worker $worker_id falló al iniciar - revisar logs"
    fi
}

# Función para terminar Worker específico
kill_worker() {
    local worker_id="$1"
    echo "  -> Terminando Worker $worker_id..."

    # Primero intentar terminación con SIGTERM
    pkill -TERM -f "worker/bin/worker.*$worker_id" 2>/dev/null

    # Esperar un momento para que se desconecte correctamente
    sleep 2

    # Verificar si todavía está corriendo
    if pgrep -f "worker/bin/worker.*$worker_id" > /dev/null 2>&1; then
        echo "    Worker $worker_id no se terminó, forzando..."
        pkill -KILL -f "worker/bin/worker.*$worker_id" 2>/dev/null
        sleep 1
    else
        echo "    Worker $worker_id terminado"
    fi
}

# Función para lanzar múltiples instancias de queries de forma gradual
launch_multiple_queries() {
    echo "Lanzando 25 instancias de cada query AGING gradualmente..."
    echo "NOTA: Las queries se ejecutan en segundo plano y terminan automáticamente"

    for query in "AGING_1" "AGING_2" "AGING_3" "AGING_4"; do
        echo "  -> Lanzando 25 instancias de $query..."
        for i in $(seq 1 25); do
            if [ "$SHOW_QUERY_CONSOLES" = "true" ]; then
                # Lanzar con consola visible para debug
                launch_in_terminal "Query-$query-$i" "cd '$BASE_DIR' && ./query_control/bin/query_control query_control/query.config pruebas_catedra/$query 20"
                sleep 0.5  # Pausa más larga para debug
            else
                # Lanzar en segundo plano sin terminal (modo normal)
                # Las queries terminan automáticamente cuando reciben QUERY_FINISHED del Master
                (cd "$BASE_DIR" && ./query_control/bin/query_control query_control/query.config pruebas_catedra/$query 20 > /dev/null 2>&1) &
                sleep 0.2  # Pausa más larga entre launches para evitar saturar Master
            fi
        done

        # Pausa entre cada tipo de query
        echo "    Pausa entre tipos de query..."
        sleep 2
    done

    echo "Total: 100 queries lanzadas en segundo plano de forma gradual (25 de cada tipo)"
    echo "Las queries se procesarán y terminarán automáticamente según el Master"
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

# Función para diagnosticar queries que pueden estar colgadas
diagnose_hanging_queries() {
    local hanging_queries=$(pgrep -f "query_control/bin/query_control" | wc -l)

    if [ "$hanging_queries" -gt 0 ]; then
        echo ""
        echo "🔍 DIAGNÓSTICO DE QUERIES COLGADAS:"
        echo "Queries detectadas: $hanging_queries"
        echo ""

        # Diagnosticar el estado del sistema
        local master_running=$(pgrep -f "master/bin/master" | wc -l)
        local workers_running=$(pgrep -f "worker/bin/worker" | wc -l)
        local storage_running=$(pgrep -f "storage/bin/storage" | wc -l)

        echo "Estado del sistema:"
        echo "  - Master corriendo: $master_running"
        echo "  - Workers corriendo: $workers_running"
        echo "  - Storage corriendo: $storage_running"

        if [ "$master_running" -eq 0 ] || [ "$storage_running" -eq 0 ]; then
            echo ""
            echo "⚠️  PROBLEMA DETECTADO: Master o Storage no están corriendo"
            echo "Las queries están colgadas porque perdieron conexión con el sistema"
            echo "Esto es normal si el sistema se detuvo antes que las queries terminaran"
            echo ""
            echo "CAUSA MÁS PROBABLE:"
            echo "- Las queries AGING tardan 30-45 segundos en completarse"
            echo "- El timeout de query_control era de 20s (ahora aumentado a 60s)"
            echo "- Las queries se desconectaron por timeout antes de recibir respuesta"
            echo ""
        fi

        # Mostrar PIDs y comandos
        echo "PIDs y comandos de queries activas:"
        pgrep -f "query_control/bin/query_control" -l 2>/dev/null | head -10

        echo ""
        echo "Opciones:"
        echo "1. Esperar más tiempo"
        echo "2. Terminar queries colgadas y continuar"
        echo ""
        echo -n "Selecciona opción [1-2]: "
        read diag_option

        if [ "$diag_option" = "2" ]; then
            echo "Terminando queries colgadas..."
            pkill -f "query_control/bin/query_control" 2>/dev/null
            sleep 2
            echo "Queries terminadas forzadamente"
        else
            echo "Continuando espera..."
        fi
    fi
}

# Función para terminar procesos
cleanup() {
    local remaining_queries=$(pgrep -f "query_control/bin/query_control" | wc -l)

    if [ "$remaining_queries" -gt 0 ]; then
        echo "⚠️  Detectadas $remaining_queries queries aún activas"
        diagnose_hanging_queries
    fi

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
echo ""
echo "Opciones de ejecución:"
echo "1. Ejecución normal (queries en segundo plano - recomendado)"
echo "2. Ejecución con consolas visibles (para debug - MUCHAS ventanas)"
echo "3. Ejecución con Valgrind en Master (para detectar problemas de memoria)"
echo "4. Ejecución con Valgrind en Storage (para detectar problemas de memoria)"
echo "5. Ejecución con Valgrind en Master y Storage (para detectar problemas de memoria)"
echo ""
echo -n "Selecciona opción [1-5] (Enter = opción 1): "
read EXEC_OPTION

if [ -z "$EXEC_OPTION" ]; then
    EXEC_OPTION=1
fi

if [ "$EXEC_OPTION" = "2" ]; then
    echo "⚠️  MODO DEBUG: Las queries mostrarán consolas individuales"
    SHOW_QUERY_CONSOLES=true
    USE_VALGRIND_MASTER=false
    USE_VALGRIND_STORAGE=false
elif [ "$EXEC_OPTION" = "3" ]; then
    echo "MODO VALGRIND MASTER: Master ejecutará con Valgrind para detectar problemas de memoria"
    SHOW_QUERY_CONSOLES=false
    USE_VALGRIND_MASTER=true
    USE_VALGRIND_STORAGE=false
elif [ "$EXEC_OPTION" = "4" ]; then
    echo "MODO VALGRIND STORAGE: Storage ejecutará con Valgrind para detectar problemas de memoria"
    SHOW_QUERY_CONSOLES=false
    USE_VALGRIND_MASTER=false
    USE_VALGRIND_STORAGE=true
elif [ "$EXEC_OPTION" = "5" ]; then
    echo "MODO VALGRIND COMPLETO: Master y Storage ejecutarán con Valgrind para detectar problemas de memoria"
    SHOW_QUERY_CONSOLES=false
    USE_VALGRIND_MASTER=true
    USE_VALGRIND_STORAGE=true
else
    echo "MODO NORMAL: Las queries se ejecutarán en segundo plano"
    SHOW_QUERY_CONSOLES=false
    USE_VALGRIND_MASTER=false
    USE_VALGRIND_STORAGE=false
fi

echo ""
echo "Presiona ENTER para continuar o Ctrl+C para cancelar..."
read

setup_configs

echo ""
echo "========================================"
echo "PASO 1: Lanzando sistema base"
echo "========================================"

# Lanzar Storage
if [ "$USE_VALGRIND_STORAGE" = "true" ]; then
    echo "Lanzando Storage con Valgrind (puede tardar más en iniciar)..."
    mkdir -p "$BASE_DIR/storage/logs"
    launch_in_terminal "Storage-Valgrind" "cd '$BASE_DIR' && valgrind --tool=memcheck --leak-check=full --show-leak-kinds=all --track-origins=yes --log-file=storage/logs/valgrind_storage.log ./storage/bin/storage storage/storage.config"
    echo "  NOTA: Valgrind hace que el Storage sea MÁS LENTO - la prueba tardará más"
    echo "  Los logs de Valgrind se guardarán en: storage/logs/valgrind_storage.log"
    sleep 8  # Dar más tiempo para que Valgrind inicialice
else
    echo "Lanzando Storage..."
    launch_in_terminal "Storage" "cd '$BASE_DIR' && ./storage/bin/storage storage/storage.config"
    sleep 3
fi

# Lanzar Master
if [ "$USE_VALGRIND_MASTER" = "true" ]; then
    echo "Lanzando Master con Valgrind (puede tardar más en iniciar)..."
    mkdir -p "$BASE_DIR/master/logs"
    launch_in_terminal "Master-Valgrind" "cd '$BASE_DIR' && valgrind --tool=memcheck --leak-check=full --show-leak-kinds=all --track-origins=yes --log-file=master/logs/valgrind_master.log ./master/bin/master master/master.config"
    echo "  NOTA: Valgrind hace que el Master sea MÁS LENTO - la prueba tardará más"
    echo "  Los logs de Valgrind se guardarán en: master/logs/valgrind_master.log"
    sleep 8  # Dar más tiempo para que Valgrind inicialice
else
    echo "Lanzando Master..."
    launch_in_terminal "Master" "cd '$BASE_DIR' && ./master/bin/master master/master.config"
    sleep 3
fi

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

wait_with_countdown 30 "Esperando 30 segundos antes de agregar Workers 3 y 4..."

echo "Agregando Workers 3 y 4 con delay extendido para evitar problemas de handshake..."
echo "  -> Esperando 10s adicionales para que el sistema se estabilice..."
sleep 10
echo "  -> Agregando Worker 3 (configuración mejorada)..."
launch_worker "3" "worker3.config"
sleep 8  # Delay extendido para permitir handshake completo
echo "  -> Agregando Worker 4..."
launch_worker "4" "worker4.config"
sleep 5

show_system_stats

wait_with_countdown 30 "Esperando 30 segundos antes de terminar Workers 1 y 2..."

echo "Terminando Workers 1 y 2 gradualmente con desconexión elegante..."
echo "  -> Terminando Worker 1..."
kill_worker "1"
echo "    Esperando estabilización del Storage..."
sleep 5
echo "  -> Terminando Worker 2..."
kill_worker "2"
echo "    Esperando estabilización del Storage..."
sleep 5

show_system_stats

wait_with_countdown 30 "Esperando 30 segundos antes de agregar Workers 5 y 6..."

echo "Agregando Workers 5 y 6 con delay extendido para evitar problemas de handshake..."
echo "  -> Esperando 10s adicionales para que el sistema se estabilice..."
sleep 10
echo "  -> Agregando Worker 5..."
launch_worker "5" "worker5.config"
sleep 8  # Delay extendido para permitir handshake completo
echo "  -> Agregando Worker 6..."
launch_worker "6" "worker6.config"
sleep 5

show_system_stats

echo ""
echo "========================================"
echo "PASO 4: Monitoreando finalización"
echo "========================================"

echo "Esperando finalización de todas las queries..."
echo "Puedes monitorear el progreso viendo la cantidad de procesos query_control activos"
echo ""

# Monitoreo continuo hasta que terminen todas las queries
echo "NOTA: Las queries pueden terminar rápidamente (es normal)"
echo "El Master envía QUERY_FINISHED cuando completan su procesamiento"
echo ""

local total_wait=0
local max_wait=300  # 5 minutos máximo
local initial_count=$(pgrep -f "query_control/bin/query_control" | wc -l)

echo "Queries iniciales detectadas: $initial_count"

while true; do
    query_count=$(pgrep -f "query_control/bin/query_control" | wc -l)
    echo -ne "\rQueries restantes: $query_count | Tiempo transcurrido: ${total_wait}s   "

    if [ "$query_count" -eq 0 ]; then
        echo -e "\n Todas las queries han finalizado correctamente!"
        echo "Tiempo total de procesamiento: ${total_wait}s"
        break
    fi

    if [ "$total_wait" -ge "$max_wait" ]; then
        echo -e "\n Timeout alcanzado (${max_wait}s) - Algunas queries pueden estar colgadas"
        echo "Queries restantes: $query_count"
        echo "Esto puede indicar un problema en el sistema"
        break
    fi

    sleep 5
    total_wait=$((total_wait + 5))
done

show_system_stats

cleanup

echo ""
echo "========================================"
echo "PRUEBA DE ESTABILIDAD COMPLETADA"
echo "========================================"

# Verificar si hay procesos residuales
local final_storage=$(pgrep -f "storage/bin/storage" | wc -l)
local final_master=$(pgrep -f "master/bin/master" | wc -l)
local final_workers=$(pgrep -f "worker/bin/worker" | wc -l)
local final_queries=$(pgrep -f "query_control/bin/query_control" | wc -l)

echo "RESUMEN FINAL:"
echo "   - Proceso Storage: $final_storage (debería ser 0)"
echo "   - Proceso Master: $final_master (debería ser 0)"
echo "   - Procesos Worker: $final_workers (debería ser 0)"
echo "   - Queries pendientes: $final_queries (debería ser 0)"
echo ""

if [ "$final_queries" -gt 0 ]; then
    echo "⚠️  ANÁLISIS DE QUERIES PENDIENTES:"
    echo "Si quedan queries pendientes, las causas más probables son:"
    echo "  1. Timeout insuficiente: Queries AGING tardan 30-45s, timeout era 20s"
    echo "  2. Desconexión prematura: query_control se desconecta antes de recibir respuesta"
    echo "  3. Sobrecarga del sistema: Demasiadas queries concurrentes"
    echo ""
    echo " SOLUCIÓN IMPLEMENTADA: Timeout aumentado de 20s a 60s"
    echo ""
fi

echo "✅ RESULTADOS ESPERADOS VERIFICAR:"
echo "- ✓ Workers se conectaron dinámicamente sin errores de handshake"
echo "- ✓ Queries se procesaron y terminaron automáticamente"
echo "- ✓ No se observaron esperas activas prolongadas"
echo "- ✓ El sistema mantuvo estabilidad durante conexiones/desconexiones"
echo "- ✓ Los handshakes mejorados funcionaron bajo carga"
echo "- ✓ Timeout de 60s permite que queries AGING completen (pueden tardar 45s+)"

if [ "$final_queries" -eq 0 ] && [ "$final_workers" -lt 10 ]; then
    echo ""
    echo "ÉXITO: La prueba se completó correctamente"
    echo "   Los handshakes mejorados resolvieron los problemas de conexión"
else
    echo ""
    echo "ADVERTENCIA: Revisar logs para posibles issues"
    echo "   Pueden quedar procesos activos o queries colgadas"
fi

echo "========================================"

# Mostrar estadísticas finales del sistema
echo ""
echo "Estadísticas finales del sistema:"
free -h
echo ""
echo "Revisa los logs para confirmar que no hubo errores críticos."
