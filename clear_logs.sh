#!/bin/bash

# Script para borrar todos los archivos .log del proyecto
# Usage: ./clear_logs.sh

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

echo "======================================"
echo "Clear Logs - TP 2025 2C DonSatur"
echo "======================================"

# Buscar todos los archivos .log en el proyecto
LOG_FILES=$(find "$SCRIPT_DIR" -name "*.log" -type f 2>/dev/null)

if [ -z "$LOG_FILES" ]; then
    echo "No se encontraron archivos .log en el proyecto"
    echo "   El proyecto ya está limpio"
else
    echo "Archivos .log encontrados:"
    echo "$LOG_FILES" | while read -r file; do
        # Mostrar la ruta relativa desde el directorio del proyecto
        relative_path=$(realpath --relative-to="$SCRIPT_DIR" "$file")
        echo "   - $relative_path"
    done

    echo ""
    echo "Borrando archivos .log..."

    # Contador de archivos borrados
    count=0
    echo "$LOG_FILES" | while read -r file; do
        if [ -f "$file" ]; then
            rm -f "$file"
            if [ $? -eq 0 ]; then
                relative_path=$(realpath --relative-to="$SCRIPT_DIR" "$file")
                echo "   Borrado: $relative_path"
                count=$((count + 1))
            else
                relative_path=$(realpath --relative-to="$SCRIPT_DIR" "$file")
                echo "   ERROR al borrar: $relative_path"
            fi
        fi
    done

    # Contar archivos finales
    REMAINING_LOGS=$(find "$SCRIPT_DIR" -name "*.log" -type f 2>/dev/null | wc -l)

    echo ""
    if [ "$REMAINING_LOGS" -eq 0 ]; then
        echo "Todos los archivos .log han sido borrados exitosamente"
    else
        echo "ADVERTENCIA: Quedan $REMAINING_LOGS archivos .log sin borrar"
    fi
fi

echo ""
echo "También limpiando archivos temporales comunes..."

# Limpiar otros archivos temporales comunes
find "$SCRIPT_DIR" -name "core" -type f -delete 2>/dev/null
find "$SCRIPT_DIR" -name "*.tmp" -type f -delete 2>/dev/null
find "$SCRIPT_DIR" -name "*.swp" -type f -delete 2>/dev/null
find "$SCRIPT_DIR" -name "*~" -type f -delete 2>/dev/null

echo "   Archivos temporales limpiados (core, *.tmp, *.swp, *~)"

echo ""
echo "======================================"
echo "Proyecto limpio y listo para ejecutar"
echo "======================================"
