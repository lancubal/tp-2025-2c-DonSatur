#!/bin/bash

# Script para actualizar IPs en todos los archivos de configuración
# Uso: ./update_ips.sh <IP_MASTER> <IP_STORAGE>
# Ejemplo: ./update_ips.sh 192.168.1.50 192.168.1.51

if [ "$#" -ne 2 ]; then
    echo "❌ Error: Se requieren exactamente 2 argumentos"
    echo ""
    echo "Uso: $0 <IP_MASTER> <IP_STORAGE>"
    echo ""
    echo "Ejemplo:"
    echo "  $0 192.168.1.50 192.168.1.51"
    echo ""
    echo "Esto actualizará:"
    echo "  - IP_MASTER en todos los archivos de configuración"
    echo "  - IP_STORAGE en todos los archivos de configuración"
    exit 1
fi

IP_MASTER=$1
IP_STORAGE=$2

# Validar formato de IP (simple)
if ! [[ $IP_MASTER =~ ^[0-9]+\.[0-9]+\.[0-9]+\.[0-9]+$ ]]; then
    echo "❌ Error: IP_MASTER '$IP_MASTER' no tiene formato válido"
    exit 1
fi

if ! [[ $IP_STORAGE =~ ^[0-9]+\.[0-9]+\.[0-9]+\.[0-9]+$ ]]; then
    echo "❌ Error: IP_STORAGE '$IP_STORAGE' no tiene formato válido"
    exit 1
fi

echo "🔧 Actualizando IPs en todos los archivos de configuración..."
echo "   IP_MASTER  : 192.168.1.100 → $IP_MASTER"
echo "   IP_STORAGE : 192.168.1.101 → $IP_STORAGE"
echo ""

# Contador de archivos modificados
count=0

# Ir al directorio configs_entrega
cd "$(dirname "$0")"

# Buscar todos los archivos .config en subdirectorios (excepto superblock)
for config_file in */*.config; do
    if [ -f "$config_file" ] && [[ "$config_file" != */superblock.config ]]; then
        # Crear backup
        cp "$config_file" "$config_file.bak"

        # Reemplazar IPs (solo en worker y query que tienen IP_MASTER/IP_STORAGE)
        sed -i "s/IP_MASTER=.*/IP_MASTER=$IP_MASTER/g" "$config_file"
        sed -i "s/IP_STORAGE=.*/IP_STORAGE=$IP_STORAGE/g" "$config_file"

        echo "✅ Actualizado: $config_file"
        ((count++))
    fi
done

echo ""
echo "✅ Proceso completado: $count archivos actualizados"
echo ""
echo "ℹ️  Se crearon backups con extensión .bak"
echo "   Para revertir cambios: ./restore_ips.sh"
echo ""
echo "📋 Archivos modificados:"
find . -name "*.config" -not -path "*/\.*" | sort
