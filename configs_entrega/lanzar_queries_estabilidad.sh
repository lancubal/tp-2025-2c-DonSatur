#!/bin/bash

# Script para lanzar 100 queries en background (Prueba de Estabilidad)
# Uso: ./lanzar_queries_estabilidad.sh

QUERY_CONTROL_DIR=~/so-deploy/tp-2025-2c-DonSatur/query_control
CONFIG=query.config

echo "========================================="
echo "  Lanzando 100 Queries ESTABILIDAD"
echo "  (25 de cada script AGING en background)"
echo "========================================="
echo ""

cd $QUERY_CONTROL_DIR

# Ejecutar 25 queries de cada script en background
echo "Lanzando 25 queries AGING_1..."
for i in {1..25}; do
    ./bin/query_control $CONFIG AGING_1 20 &
done

echo "Lanzando 25 queries AGING_2..."
for i in {1..25}; do
    ./bin/query_control $CONFIG AGING_2 20 &
done

echo "Lanzando 25 queries AGING_3..."
for i in {1..25}; do
    ./bin/query_control $CONFIG AGING_3 20 &
done

echo "Lanzando 25 queries AGING_4..."
for i in {1..25}; do
    ./bin/query_control $CONFIG AGING_4 20 &
done

echo ""
echo "========================================="
echo "  100 queries lanzadas en background"
echo "  Use 'jobs' para ver el estado"
echo "  Use 'wait' para esperar a que terminen"
echo "========================================="
