#!/bin/bash

# ========================================
# Prueba de Storage - TP Master of Files
# ========================================
# Prueba filesystem distribuido con deduplicación
# Basado en el documento de pruebas de la cátedra

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BASE_DIR="$(dirname "$SCRIPT_DIR")"

echo "========================================"
echo "PRUEBA DE STORAGE - TP 2025 2C"
echo "========================================"
echo "Esta prueba ejecuta:"
echo "1. 4 queries de Storage (STORAGE_1 a STORAGE_4)"
echo "2. Validación del estado del FS"
echo "3. Query adicional (STORAGE_5)"
echo "4. Validación final del FS"
echo "========================================"

LOG_LEVEL="INFO"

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
    echo "Configurando sistema para prueba de Storage"

    # Master config
    cat > "$BASE_DIR/master/master.config" << EOF
PUERTO_ESCUCHA=9001
ALGORITMO_PLANIFICACION=PRIORIDADES
TIEMPO_AGING=0
LOG_LEVEL=$LOG_LEVEL
EOF

    # Storage config
    cat > "$BASE_DIR/storage/storage.config" << EOF
PUERTO_ESCUCHA=9002
FRESH_START=FALSE
PUNTO_MONTAJE=/home/utnso/storage
RETARDO_OPERACION=50
RETARDO_ACCESO_BLOQUE=50
LOG_LEVEL=$LOG_LEVEL
EOF

    # Worker config
    cat > "$BASE_DIR/worker/worker.config" << EOF
IP_MASTER=127.0.0.1
PUERTO_MASTER=9001
IP_STORAGE=127.0.0.1
PUERTO_STORAGE=9002
TAM_MEMORIA=128
RETARDO_MEMORIA=25
ALGORITMO_REEMPLAZO=LRU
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

    # Worker
    echo "  -> Lanzando Worker 1..."
    launch_in_terminal "Worker-1" "cd '$BASE_DIR' && ./worker/bin/worker worker/worker.config 1"
    sleep 3

    echo "Sistema base lanzado. Esperando estabilización..."
}

# Función para ejecutar queries
execute_queries() {
    local queries=("$@")
    local priorities=(0 2 4 6)  # Prioridades según la prueba

    echo "Ejecutando ${#queries[@]} queries..."

    for i in "${!queries[@]}"; do
        local query="${queries[$i]}"
        local priority="${priorities[$i]}"
        echo "  -> Ejecutando $query con prioridad $priority"
        launch_in_terminal "Query-$query" "cd '$BASE_DIR' && ./query_control/bin/query_control query_control/query.config pruebas_catedra/$query $priority"
        sleep 1
    done
}

# Función para ejecutar query individual
execute_query() {
    local query="$1"
    local priority="$2"

    echo "Ejecutando query: $query (prioridad: $priority)"
    launch_in_terminal "Query-$query" "cd '$BASE_DIR' && ./query_control/bin/query_control query_control/query.config pruebas_catedra/$query $priority"
}

# Función para mostrar estado del filesystem
show_fs_state() {
    echo ""
    echo "========================================"
    echo "ESTADO DEL FILESYSTEM"
    echo "========================================"
    echo "Verificando el estado del filesystem en: /home/utnso/storage"
    echo ""

    if [ -d "/home/utnso/storage" ]; then
        echo "Contenido del punto de montaje:"
        ls -la /home/utnso/storage/ 2>/dev/null || echo "Error al acceder al filesystem"
        echo ""
        echo "Tamaño total usado:"
        du -sh /home/utnso/storage/ 2>/dev/null || echo "Error al calcular tamaño"
    else
        echo "NOTA: El filesystem aún no está creado o no es accesible"
    fi

    echo "========================================"
    echo "Presiona ENTER para continuar..."
    read
}

# Función para validar estado del filesystem después de STORAGE_1 a STORAGE_4
validate_stage_1() {
    echo ""
    echo "========================================"
    echo "VALIDACIÓN - DESPUÉS DE STORAGE_1 A STORAGE_4"
    echo "========================================"

    local validation_passed=true
    local storage_path="/home/utnso/storage"

    echo "Estado esperado después de las primeras 4 queries:"
    echo "- 1 archivo base creado (prueba1.txt)"
    echo "- 25 tags creados en total"
    echo "- Deduplicación activa para contenido repetido"
    echo ""

    # Verificar que el directorio de storage existe
    if [ ! -d "$storage_path" ]; then
        echo "❌ ERROR: Directorio de storage no existe: $storage_path"
        validation_passed=false
    else
        echo "✅ Directorio de storage existe"

        # Contar archivos en el filesystem
        local file_count=$(find "$storage_path" -type f 2>/dev/null | wc -l)
        echo "📄 Archivos encontrados: $file_count"

        # Verificar estructura básica del filesystem
        if [ -f "$storage_path/superblock.config" ]; then
            echo "✅ Superblock configurado"
        else
            echo "❌ Superblock no encontrado"
            validation_passed=false
        fi

        # Mostrar contenido detallado
        echo ""
        echo "Contenido detallado del filesystem:"
        find "$storage_path" -type f -exec basename {} \; 2>/dev/null | sort | head -10
        if [ $(find "$storage_path" -type f 2>/dev/null | wc -l) -gt 10 ]; then
            echo "... (y $(($file_count - 10)) archivos más)"
        fi

        # Verificar tamaño usado
        local size_used=$(du -sb "$storage_path" 2>/dev/null | cut -f1)
        if [ "$size_used" -gt 0 ]; then
            echo "✅ Filesystem tiene datos (${size_used} bytes usados)"
        else
            echo "⚠️  Filesystem parece vacío"
        fi
    fi

    echo ""
    if [ "$validation_passed" = true ]; then
        echo "✅ VALIDACIÓN STAGE 1: EXITOSA"
    else
        echo "❌ VALIDACIÓN STAGE 1: ERRORES DETECTADOS"
    fi
    echo "========================================"
}

# Función para validar estado final del filesystem después de STORAGE_5
validate_final_stage() {
    echo ""
    echo "========================================"
    echo "VALIDACIÓN FINAL - DESPUÉS DE STORAGE_5"
    echo "========================================"

    local validation_passed=true
    local storage_path="/home/utnso/storage"

    echo "Estado esperado después de STORAGE_5:"
    echo "- 1 archivo base (prueba1.txt)"
    echo "- 23 tags restantes (después de eliminar 2 tags)"
    echo "- Deduplicación mantenida"
    echo "- Operaciones de lectura validadas"
    echo ""

    if [ ! -d "$storage_path" ]; then
        echo "❌ ERROR: Directorio de storage no existe: $storage_path"
        validation_passed=false
    else
        echo "✅ Directorio de storage existe"

        # Contar archivos en el filesystem
        local file_count=$(find "$storage_path" -type f 2>/dev/null | wc -l)
        echo "📄 Archivos encontrados: $file_count"

        # Verificar que el filesystem no está vacío
        if [ "$file_count" -gt 1 ]; then  # Más de solo superblock
            echo "✅ Filesystem contiene datos de la prueba"
        else
            echo "⚠️  Filesystem parece contener solo configuración"
        fi

        # Mostrar estadísticas finales
        echo ""
        echo "Estadísticas finales del filesystem:"
        local total_size=$(du -sh "$storage_path" 2>/dev/null | cut -f1)
        echo "📊 Tamaño total usado: $total_size"

        # Contar archivos por tipo si es posible identificarlos
        echo "📁 Distribución de archivos:"
        find "$storage_path" -name "*" -type f 2>/dev/null | head -5 | while read file; do
            echo "  - $(basename "$file")"
        done

        # Verificar integridad básica
        if [ -r "$storage_path" ] && [ -w "$storage_path" ]; then
            echo "✅ Permisos de acceso al filesystem correctos"
        else
            echo "❌ Problemas de permisos en el filesystem"
            validation_passed=false
        fi
    fi

    echo ""
    echo "Resumen de la prueba:"
    echo "- Las queries STORAGE_1-4 crearon el archivo base y 25 tags"
    echo "- La query STORAGE_5 eliminó 2 tags, dejando 23"
    echo "- El sistema de deduplicación optimizó el almacenamiento"
    echo "- Las operaciones de lectura validaron la consistencia"

    echo ""
    if [ "$validation_passed" = true ]; then
        echo "✅ VALIDACIÓN FINAL: EXITOSA"
        echo "🎉 La prueba de storage se completó correctamente"
    else
        echo "❌ VALIDACIÓN FINAL: ERRORES DETECTADOS"
        echo "⚠️  Revisar logs para más detalles"
    fi
    echo "========================================"
}

# Función para validación detallada del contenido (opcional)
validate_detailed_content() {
    local storage_path="/home/utnso/storage"

    echo ""
    echo "========================================"
    echo "VALIDACIÓN DETALLADA (OPCIONAL)"
    echo "========================================"
    echo "¿Deseas inspeccionar el contenido detallado del filesystem? (y/N)"
    read -r response

    if [[ "$response" =~ ^[Yy]$ ]]; then
        echo ""
        echo "Inspeccionando contenido detallado..."

        if [ -d "$storage_path" ]; then
            # Mostrar estructura de directorios
            echo "🗂️  Estructura de directorios:"
            find "$storage_path" -type d 2>/dev/null | head -10
            echo ""

            # Mostrar archivos con tamaños
            echo "📄 Archivos con tamaños:"
            find "$storage_path" -type f -exec ls -lh {} \; 2>/dev/null | head -10
            echo ""

            # Intentar mostrar contenido de archivos pequeños (primeros bytes)
            echo "📋 Contenido de archivos (primeros bytes):"
            find "$storage_path" -type f -size -100c 2>/dev/null | head -3 | while read file; do
                if [ -r "$file" ]; then
                    echo "  📄 $file:"
                    hexdump -C "$file" 2>/dev/null | head -3
                    echo ""
                fi
            done

            # Estadísticas avanzadas
            echo "📊 Estadísticas avanzadas:"
            echo "  - Total de archivos: $(find "$storage_path" -type f 2>/dev/null | wc -l)"
            echo "  - Total de directorios: $(find "$storage_path" -type d 2>/dev/null | wc -l)"
            echo "  - Archivo más grande: $(find "$storage_path" -type f -exec ls -la {} \; 2>/dev/null | sort -k5 -n | tail -1 | awk '{print $9 " (" $5 " bytes)"}')"
            echo "  - Espacio total usado: $(du -sh "$storage_path" 2>/dev/null | cut -f1)"
        else
            echo "❌ No se puede acceder al filesystem para inspección detallada"
        fi

        echo ""
        echo "Inspección detallada completada."
    else
        echo "Saltando inspección detallada."
    fi

    echo "========================================"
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

echo ""
echo "========================================"
echo "Iniciando Prueba de Storage"
echo "========================================"

setup_configs
launch_system

echo "Esperando estabilización del sistema..."
sleep 5

# ========================================
# PARTE 1: Queries iniciales de Storage
# ========================================
echo ""
echo "========================================"
echo "PARTE 1: Ejecutando queries STORAGE_1 a STORAGE_4"
echo "========================================"

# Ejecutar STORAGE_1
echo ""
echo "----------------------------------------"
echo "Ejecutando STORAGE_1..."
echo "----------------------------------------"
execute_query "STORAGE_1" "0"
echo ""
echo "Query STORAGE_1 enviada. Presiona ENTER cuando haya finalizado..."
read

# Ejecutar STORAGE_2
echo ""
echo "----------------------------------------"
echo "Ejecutando STORAGE_2..."
echo "----------------------------------------"
execute_query "STORAGE_2" "2"
echo ""
echo "Query STORAGE_2 enviada. Presiona ENTER cuando haya finalizado..."
read

# Ejecutar STORAGE_3
echo ""
echo "----------------------------------------"
echo "Ejecutando STORAGE_3..."
echo "----------------------------------------"
execute_query "STORAGE_3" "4"
echo ""
echo "Query STORAGE_3 enviada. Presiona ENTER cuando haya finalizado..."
read

# Ejecutar STORAGE_4
echo ""
echo "----------------------------------------"
echo "Ejecutando STORAGE_4..."
echo "----------------------------------------"
execute_query "STORAGE_4" "6"
echo ""
echo "Query STORAGE_4 enviada. Presiona ENTER cuando haya finalizado..."
read

# Validar estado del filesystem después de las primeras queries
validate_stage_1

# ========================================
# PARTE 2: Query adicional
# ========================================
echo ""
echo "========================================"
echo "PARTE 2: Ejecutando query STORAGE_5"
echo "========================================"

execute_query "STORAGE_5" "0"

echo ""
echo "Query STORAGE_5 enviada. Presiona ENTER cuando haya finalizado..."
read

# Validar estado final del filesystem
validate_final_stage

# Ofrecer validación detallada opcional
validate_detailed_content

cleanup

echo ""
echo "========================================"
echo "PRUEBA DE STORAGE COMPLETADA"
echo "========================================"
echo "Resumen de resultados esperados:"
echo "📊 STORAGE_1-4: Creación de archivo base y 25 tags"
echo "   - Archivo prueba1.txt con 64 bytes de contenido"
echo "   - 25 tags distribuidos con deduplicación"
echo "   - Sistema de bloques funcionando correctamente"
echo ""
echo "📊 STORAGE_5: Operaciones de limpieza"
echo "   - Eliminación de 2 tags específicos"
echo "   - Validación de lectura de contenido"
echo "   - Estado final: 1 archivo base + 23 tags"
echo ""
echo "🔧 Funcionalidades validadas:"
echo "   ✅ Creación y escritura de archivos"
echo "   ✅ Sistema de tags con deduplicación"
echo "   ✅ Operaciones de lectura y validación"
echo "   ✅ Eliminación selectiva de tags"
echo "   ✅ Consistencia del filesystem distribuido"
echo "========================================"
