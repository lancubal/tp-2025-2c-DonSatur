#!/bin/bash

# Script para lanzar queries de MEMORIA WORKER
# Uso: ./lanzar_queries_memoria.sh

QUERY_CONTROL_DIR=~/so-deploy/tp-2025-2c-DonSatur/query_control
CONFIG=query.config

echo "========================================="
echo "  Lanzando Queries MEMORIA WORKER"
echo "========================================="
echo ""

cd $QUERY_CONTROL_DIR

echo "Lanzando queries en background con delay..."
./bin/query_control $CONFIG MEMORIA_WORKER 0 &
sleep 2
./bin/query_control $CONFIG MEMORIA_WORKER_2 0 &

echo ""
echo "========================================="
echo "  2 queries MEMORIA lanzadas concurrentemente"
echo "  Use 'jobs' para ver el estado"
echo "  Use 'wait' para esperar a que terminen"
echo "========================================="
