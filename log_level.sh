#!/bin/bash

# Scripts rápidos para cambiar niveles de log comunes
# Uso: ./quick_log.sh [info|debug|trace]

case "$1" in
    "info"|"INFO")
        echo "Cambiando a INFO (solo logs obligatorios)..."
        ./change_log_level.sh INFO
        ;;
    "debug"|"DEBUG")
        echo "Cambiando a DEBUG (desarrollo)..."
        ./change_log_level.sh DEBUG
        ;;
    "trace"|"TRACE")
        echo "Cambiando a TRACE (detallado)..."
        ./change_log_level.sh TRACE
        ;;
    *)
        echo "Uso: $0 [info|debug|trace]"
        echo ""
        echo "info  - Solo logs obligatorios (para entrega)"
        echo "debug - Logs de desarrollo"
        echo "trace - Logs detallados"
        ;;
esac
