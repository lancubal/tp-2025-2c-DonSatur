#!/bin/bash

# Script para cambiar el LOG_LEVEL de todos los módulos del TP
# Uso: ./change_log_level.sh <NUEVO_NIVEL>
# Niveles válidos: TRACE, DEBUG, INFO, WARNING, ERROR

# Colores para output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m' # No Color

# Función para mostrar ayuda
show_help() {
    echo -e "${BLUE}=== Cambiador de LOG_LEVEL para TP SO ===${NC}"
    echo ""
    echo "Uso: $0 <NIVEL_LOG>"
    echo ""
    echo "Niveles válidos:"
    echo "  TRACE   - Logs más detallados (desarrollo)"
    echo "  DEBUG   - Logs de depuración"
    echo "  INFO    - Logs informativos (recomendado para entrega)"
    echo "  WARNING - Solo advertencias y errores"
    echo "  ERROR   - Solo errores"
    echo ""
    echo "Ejemplo:"
    echo "  $0 INFO    # Cambiar todos los módulos a nivel INFO"
    echo "  $0 DEBUG   # Cambiar todos los módulos a nivel DEBUG"
    echo ""
}

# Verificar argumentos
if [ $# -ne 1 ]; then
    echo -e "${RED}Error: Debe especificar un nivel de log${NC}"
    show_help
    exit 1
fi

NUEVO_NIVEL="$1"

# Validar nivel de log
case $NUEVO_NIVEL in
    TRACE|DEBUG|INFO|WARNING|ERROR)
        echo -e "${GREEN}✓ Nivel válido: $NUEVO_NIVEL${NC}"
        ;;
    *)
        echo -e "${RED}Error: Nivel '$NUEVO_NIVEL' no válido${NC}"
        show_help
        exit 1
        ;;
esac

# Array con los archivos de configuración principales
CONFIG_FILES=(
    "storage/storage.config"
    "master/master.config"
    "worker/worker.config"
    "query_control/query.config"
)

# Directorio base del proyecto
BASE_DIR="$(dirname "$0")"

echo -e "${BLUE}=== Cambiando LOG_LEVEL a $NUEVO_NIVEL ===${NC}"
echo ""

# Contador de archivos modificados
MODIFIED_COUNT=0
FAILED_COUNT=0

# Función para cambiar LOG_LEVEL en un archivo
change_log_level() {
    local file="$1"
    local full_path="$BASE_DIR/$file"

    if [ ! -f "$full_path" ]; then
        echo -e "${RED}✗ No encontrado: $file${NC}"
        ((FAILED_COUNT++))
        return 1
    fi

    # Verificar si el archivo tiene LOG_LEVEL
    if ! grep -q "^LOG_LEVEL=" "$full_path"; then
        echo -e "${YELLOW}⚠ Sin LOG_LEVEL: $file${NC}"
        return 1
    fi

    # Crear directorio de backups si no existe
    local backup_dir="$BASE_DIR/.backups"
    mkdir -p "$backup_dir"

    # Hacer backup del archivo original en carpeta .backups/
    local timestamp=$(date +%Y%m%d_%H%M%S)
    local backup_filename=$(basename "$file")
    local backup_path="$backup_dir/${backup_filename}.backup.$timestamp"
    cp "$full_path" "$backup_path"

    # Cambiar el LOG_LEVEL usando sed
    if sed -i "s/^LOG_LEVEL=.*/LOG_LEVEL=$NUEVO_NIVEL/" "$full_path"; then
        echo -e "${GREEN}✓ Modificado: $file${NC}"
        ((MODIFIED_COUNT++))
        return 0
    else
        echo -e "${RED}✗ Error al modificar: $file${NC}"
        ((FAILED_COUNT++))
        return 1
    fi
}

# Cambiar LOG_LEVEL en cada archivo
for config_file in "${CONFIG_FILES[@]}"; do
    change_log_level "$config_file"
done

echo ""
echo -e "${BLUE}=== Resumen ===${NC}"
echo -e "${GREEN}Archivos modificados: $MODIFIED_COUNT${NC}"
echo -e "${RED}Archivos fallidos: $FAILED_COUNT${NC}"

# Mostrar estado actual
echo ""
echo -e "${BLUE}=== Estado actual de LOG_LEVEL ===${NC}"
for config_file in "${CONFIG_FILES[@]}"; do
    full_path="$BASE_DIR/$config_file"
    if [ -f "$full_path" ]; then
        current_level=$(grep "^LOG_LEVEL=" "$full_path" | cut -d'=' -f2)
        if [ -n "$current_level" ]; then
            echo -e "${YELLOW}$config_file${NC}: $current_level"
        fi
    fi
done
