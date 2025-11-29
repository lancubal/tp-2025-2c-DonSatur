#!/bin/bash

# Script para lanzar queries AGING en orden
# Uso: ./lanzar_queries_aging.sh

QUERY_CONTROL_DIR=~/so-deploy/tp-2025-2c-DonSatur/query_control
CONFIG=query.config

echo "========================================="
echo "  Lanzando Queries AGING"
echo "========================================="
echo ""

cd $QUERY_CONTROL_DIR

echo "Lanzando queries en background con delay..."
./bin/query_control $CONFIG AGING_1 4 &
sleep 1
./bin/query_control $CONFIG AGING_2 3 &
sleep 1
./bin/query_control $CONFIG AGING_3 5 &
sleep 1
./bin/query_control $CONFIG AGING_4 1 &

echo ""
echo "========================================="
echo "  4 queries AGING lanzadas concurrentemente"
echo "  Use 'jobs' para ver el estado"
echo "  Use 'wait' para esperar a que terminen"
echo "========================================="
