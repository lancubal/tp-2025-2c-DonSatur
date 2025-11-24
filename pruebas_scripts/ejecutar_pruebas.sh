#!/bin/bash

# ========================================
# Script Maestro de Pruebas - TP Master of Files
# ========================================
# Ejecuta todas las pruebas finales de la cátedra
# Basado en el documento de pruebas oficial

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BASE_DIR="$(dirname "$SCRIPT_DIR")"

echo "========================================"
echo "PRUEBAS FINALES - TP MASTER OF FILES"
echo "========================================"
echo "Sistema: Master of Files - TP 2025 2C"
echo "========================================"

# Verificar que existe el directorio de pruebas de la cátedra
if [ ! -d "$BASE_DIR/pruebas_catedra" ]; then
    echo "ERROR: No se encontró el directorio pruebas_catedra"
    echo "Ejecuta primero: git clone https://github.com/sisoputnfrba/master-of-files-pruebas.git pruebas_catedra"
    exit 1
fi

# Función para mostrar menú
show_menu() {
    echo ""
    echo "========================================"
    echo "SELECCIONA LA PRUEBA A EJECUTAR:"
    echo "========================================"
    echo "1. Prueba de Planificación (FIFO + Prioridades/Aging)"
    echo "2. Prueba de Memoria Worker (LRU + CLOCK-M)"
    echo "3. Prueba de Errores (Manejo de errores del sistema)"
    echo "4. Prueba de Storage (Filesystem + Deduplicación)"
    echo "5. Prueba de Estabilidad General (100 queries + Workers dinámicos)"
    echo ""
    echo "6. Ejecutar TODAS las pruebas secuencialmente"
    echo "7. Compilar sistema solamente"
    echo "8. Limpiar logs del sistema"
    echo "0. Salir"
    echo "========================================"
}

# Función para compilar el sistema
compile_system() {
    echo "Compilando el sistema completo..."
    cd "$BASE_DIR"
    if ! ./build.sh; then
        echo "ERROR: Error en compilación del sistema"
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

# Función para limpiar logs
clean_logs() {
    echo "Limpiando logs del sistema..."
    cd "$BASE_DIR"
    if [ -f "./clear_logs.sh" ]; then
        ./clear_logs.sh
    else
        # Limpiar logs manualmente
        find . -name "*.log" -delete 2>/dev/null
        echo "Logs limpiados"
    fi
}

# Función para verificar dependencias
check_dependencies() {
    echo "Verificando dependencias del sistema..."

    # Verificar que los binarios existan después de compilar
    local missing_binaries=false

    for module in master storage worker query_control; do
        if [ ! -f "$BASE_DIR/$module/bin/$module" ]; then
            echo "ERROR: Falta binario $module/bin/$module"
            missing_binaries=true
        fi
    done

    if [ "$missing_binaries" = true ]; then
        echo "ERROR: Faltan binarios. Ejecuta la opción 7 para compilar."
        return 1
    fi

    # Verificar queries de la cátedra
    local queries=("FIFO_1" "FIFO_2" "FIFO_3" "FIFO_4" "AGING_1" "AGING_2" "AGING_3" "AGING_4"
                   "MEMORIA_WORKER" "MEMORIA_WORKER_2" "STORAGE_1" "STORAGE_2" "STORAGE_3"
                   "STORAGE_4" "STORAGE_5" "ESCRITURA_ARCHIVO_COMMITED" "FILE_EXISTENTE"
                   "LECTURA_FUERA_DEL_LIMITE" "TAG_EXISTENTE")

    for query in "${queries[@]}"; do
        if [ ! -f "$BASE_DIR/pruebas_catedra/$query" ]; then
            echo "WARNING: Falta query $query en pruebas_catedra/"
        fi
    done

    echo "Verificación completada"
    return 0
}

# Función para ejecutar una prueba específica
run_test() {
    local test_number="$1"
    local test_name="$2"
    local script_name="$3"

    echo ""
    echo "========================================"
    echo "EJECUTANDO PRUEBA $test_number: $test_name"
    echo "========================================"

    if [ ! -f "$SCRIPT_DIR/$script_name" ]; then
        echo "ERROR: Script $script_name no encontrado"
        return 1
    fi

    # Hacer ejecutable el script
    chmod +x "$SCRIPT_DIR/$script_name"

    # Ejecutar el script
    if "$SCRIPT_DIR/$script_name"; then
        echo ""
        echo "PRUEBA $test_number COMPLETADA: $test_name"
        echo ""
        echo "Presiona ENTER para continuar..."
        read
        return 0
    else
        echo ""
        echo "PRUEBA $test_number FALLÓ: $test_name"
        echo ""
        echo "Presiona ENTER para continuar..."
        read
        return 1
    fi
}

# Función para ejecutar todas las pruebas
run_all_tests() {
    echo ""
    echo "========================================"
    echo "EJECUTANDO TODAS LAS PRUEBAS"
    echo "========================================"
    echo "ADVERTENCIA: Este proceso puede tardar mucho tiempo"
    echo "La prueba de estabilidad especialmente es muy larga"
    echo ""
    echo "¿Deseas continuar? (y/N)"
    read -r response

    if [[ ! "$response" =~ ^[Yy]$ ]]; then
        echo "Ejecución cancelada"
        return 1
    fi

    local passed=0
    local total=5

    # Compilar y preparar primero
    if ! compile_system; then
        echo "ERROR: No se pudo compilar el sistema"
        return 1
    fi
    prepare_directories

    # Ejecutar cada prueba
    echo "Iniciando secuencia de pruebas..."

    if run_test "1" "Planificación" "prueba_planificacion.sh"; then
        ((passed++))
    fi

    if run_test "2" "Memoria Worker" "prueba_memoria_worker.sh"; then
        ((passed++))
    fi

    if run_test "3" "Errores" "prueba_errores.sh"; then
        ((passed++))
    fi

    if run_test "4" "Storage" "prueba_storage.sh"; then
        ((passed++))
    fi

    echo ""
    echo "¿Deseas ejecutar la prueba de estabilidad? (Es muy larga) (y/N)"
    read -r response

    if [[ "$response" =~ ^[Yy]$ ]]; then
        if run_test "5" "Estabilidad General" "prueba_estabilidad.sh"; then
            ((passed++))
        fi
    else
        echo "Prueba de estabilidad omitida por el usuario"
        total=4
    fi

    # Resumen final
    echo ""
    echo "========================================"
    echo "RESUMEN DE EJECUCIÓN"
    echo "========================================"
    echo "Pruebas ejecutadas: $passed/$total"

    if [ $passed -eq $total ]; then
        echo "¡TODAS LAS PRUEBAS COMPLETADAS!"
    else
        echo "Algunas pruebas tuvieron problemas"
    fi

    echo "========================================"
}

# Hacer ejecutables todos los scripts
chmod +x "$SCRIPT_DIR"/*.sh 2>/dev/null

# Bucle principal del menú
while true; do
    show_menu
    echo -n "Ingresa tu opción: "
    read -r option

    case $option in
        1)
            run_test "1" "Planificación (FIFO + Prioridades/Aging)" "prueba_planificacion.sh"
            ;;
        2)
            run_test "2" "Memoria Worker (LRU + CLOCK-M)" "prueba_memoria_worker.sh"
            ;;
        3)
            run_test "3" "Errores (Manejo de errores del sistema)" "prueba_errores.sh"
            ;;
        4)
            run_test "4" "Storage (Filesystem + Deduplicación)" "prueba_storage.sh"
            ;;
        5)
            run_test "5" "Estabilidad General (100 queries + Workers dinámicos)" "prueba_estabilidad.sh"
            ;;
        6)
            run_all_tests
            ;;
        7)
            compile_system
            prepare_directories
            check_dependencies
            ;;
        8)
            clean_logs
            ;;
        0)
            echo "Saliendo del script de pruebas."
            exit 0
            ;;
        *)
            echo "Opción inválida. Por favor ingresa un número del 0 al 8."
            ;;
    esac
done
