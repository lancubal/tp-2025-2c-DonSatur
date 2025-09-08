#!/bin/bash

# Script para compilar el sistema Storage
# Usage: ./build.sh

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$SCRIPT_DIR"

echo "======================================"
echo "Build Storage System - TP 2025 2C"
echo "======================================"

# Compilar
echo "🔧 Compilando..."
make -C utils && make -C storage && make -C worker && make -C master && make -C query_control

if [ $? -ne 0 ]; then
    echo "❌ Error en compilación"
    exit 1
fi

echo ""
echo "✅ Compilación exitosa"
echo ""
echo "🚀 Para lanzar el sistema completo, ejecuta:"
echo "   ./launch_all.sh"
echo ""
echo "📋 Archivos de query disponibles:"
echo "   - test_query.txt (Query básico de prueba)"
echo "   - query_usuarios.txt (Gestión de usuarios)"
echo "   - query_productos.txt (Inventario de productos)"
echo "   - query_ventas.txt (Registro de ventas)"
echo "   - query_logs.txt (Logs del sistema)"
echo "   - query_config.txt (Configuración)"
echo "   - query_reportes.txt (Reportes y estadísticas)"
echo "   - query_stress.txt (Prueba de stress)"
echo "   - query_backup.txt (Backup y recuperación)"
echo "   - query_cache.txt (Cache y optimización)"
echo "   - query_auditoria.txt (Auditoría y seguridad)"
echo ""
echo "🎯 Sistema configurado para:"
echo "   - 1 Storage (con delays de 2s)"
echo "   - 1 Master (coordinador)"
echo "   - 4 Workers (procesamiento paralelo con IDs 1-4)"
echo "   - 10+ Queries (casos de prueba diversos)"
echo "======================================"
