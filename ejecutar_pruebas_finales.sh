#!/bin/bash

# Acceso directo a las pruebas finales

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

echo "Ejecutando Scripts de Pruebas Finales..."
echo ""

exec "$SCRIPT_DIR/pruebas_scripts/ejecutar_pruebas.sh"
