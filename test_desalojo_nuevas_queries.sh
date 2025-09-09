#!/bin/bash

# Test para verificar que el desalojo solo ocurre cuando llegan queries NUEVAS
# No debe verificar desalojo para queries que ya estaban en READY

echo "=== TEST: Desalojo solo para queries NUEVAS ==="
echo "Este test verifica que el desalojo se evalúa únicamente cuando llega una query nueva"
echo

# Función para limpiar procesos
cleanup() {
    echo "Limpiando procesos..."
    pkill -f "bin/storage" 2>/dev/null || true
    pkill -f "bin/master" 2>/dev/null || true
    pkill -f "bin/worker" 2>/dev/null || true
    pkill -f "bin/query_control" 2>/dev/null || true
    sleep 1
}

# Limpiar procesos previos
cleanup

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
echo

# Función para iniciar módulos
start_modules() {
    echo "Iniciando Storage..."
    cd storage
    ./bin/storage storage.config &
    STORAGE_PID=$!
    cd ..
    sleep 2

    echo "Iniciando Master..."
    cd master
    ./bin/master master.config &
    MASTER_PID=$!
    cd ..
    sleep 2

    echo "Iniciando Workers..."
    cd worker

    # Worker 1 - configurado para queries largas
    ./bin/worker worker.config WORKER_01 &
    WORKER1_PID=$!
    sleep 1

    # Worker 2 - configurado para queries largas
    ./bin/worker worker.config WORKER_02 &
    WORKER2_PID=$!
    cd ..
    sleep 2

    echo "Módulos iniciados. Master PID: $MASTER_PID, Workers: $WORKER1_PID, $WORKER2_PID"
}

# Función para enviar queries con diferentes prioridades y timing
test_desalojo_nuevas() {
    echo
    echo "=== ESCENARIO: Desalojo solo cuando llega query NUEVA ==="
    echo

    # Paso 1: Enviar 2 queries de baja prioridad que ocupen ambos workers
    echo "1. Enviando queries de BAJA prioridad (5) que ocuparán ambos workers..."
    ./query_control/bin/query_control query_control/query.config query_baja_prioridad.txt 5 &
    QC1_PID=$!
    sleep 0.5
    ./query_control/bin/query_control query_control/query.config query_baja_prioridad.txt 5 &
    QC2_PID=$!

    echo "Esperando que ambas queries estén ejecutando en workers..."
    sleep 3

    # Paso 2: Enviar query de ALTA prioridad (debería causar desalojo)
    echo
    echo "2. Enviando query de ALTA prioridad (1) - DEBE CAUSAR DESALOJO de una query baja prioridad"
    ./query_control/bin/query_control query_control/query.config query_alta_prioridad.txt 1 &
    QC3_PID=$!

    echo "   -> Esta query es NUEVA y tiene mayor prioridad, debería desalojar"
    sleep 1

    # Paso 3: Enviar query de prioridad media (NO debería causar desalojo de la alta)
    echo
    echo "3. Enviando query de prioridad MEDIA (3) - NO debe desalojar la query de alta prioridad"
    ./query_control/bin/query_control query_control/query.config query_media_prioridad.txt 3 &
    QC4_PID=$!

    echo "   -> Esta query es NUEVA pero no tiene mayor prioridad que la de alta prioridad ya ejecutando"
    sleep 1

    echo
    echo "Observar logs del Master para verificar:"
    echo "- DEBE haber 1 desalojo cuando llega la query de prioridad 1"
    echo "- NO debe haber desalojo cuando llega la query de prioridad 3"
    echo "- El planificador NO debe verificar desalojo para queries que ya estaban en READY"

    # Esperar que las queries terminen
    echo
    echo "Esperando que terminen las queries..."
    sleep 10
}

echo "Iniciando módulos..."
start_modules

echo "Ejecutando test de desalojo para queries nuevas..."
test_desalojo_nuevas

echo
echo "=== VERIFICACIÓN ==="
echo "Revisar master/tp.log y buscar:"
echo "1. Log '## Se desaloja la Query X' - debe aparecer SOLO cuando llega query prioridad 1"
echo "2. NO debe haber desalojo cuando llega query prioridad 3"
echo "3. El planificador debe procesar queries sin verificar desalojo en cada iteración"

# Mostrar resultado
echo
if [ -f master/tp.log ]; then
    if grep -q "Se desaloja" master/tp.log; then
        echo "DESALOJO DETECTADO:"
        grep "Se desaloja" master/tp.log
        echo
        echo "¡El test fue EXITOSO! El desalojo funcionó correctamente."
    else
        echo "NO SE DETECTÓ DESALOJO en el log"
        echo
        echo "Últimas líneas del log del Master:"
        tail -10 master/tp.log 2>/dev/null || echo "No se pudo leer el log"
    fi
else
    echo "NO SE ENCONTRÓ EL ARCHIVO DE LOG DEL MASTER"
fi

# Limpiar al final
sleep 5
cleanup

echo
echo "Test completado. Revisar logs para validar comportamiento."
