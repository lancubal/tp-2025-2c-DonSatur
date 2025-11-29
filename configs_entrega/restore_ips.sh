#!/bin/bash

# Script para restaurar IPs desde los backups
# Uso: ./restore_ips.sh

echo "🔄 Restaurando archivos de configuración desde backups..."
echo ""

# Contador de archivos restaurados
count=0

# Buscar todos los backups
for backup_file in */*.config.bak; do
    if [ -f "$backup_file" ]; then
        original_file="${backup_file%.bak}"
        cp "$backup_file" "$original_file"
        echo "✅ Restaurado: $original_file"
        ((count++))
    fi
done

if [ $count -eq 0 ]; then
    echo "⚠️  No se encontraron archivos backup (.config.bak)"
    exit 1
fi

echo ""
echo "✅ Proceso completado: $count archivos restaurados"
echo ""
echo "Para limpiar los backups:"
echo "  find . -name '*.config.bak' -delete"
