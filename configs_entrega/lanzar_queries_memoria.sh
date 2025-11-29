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

echo "[1/2] Ejecutando MEMORIA_WORKER con prioridad 0..."
./bin/query_control $CONFIG MEMORIA_WORKER 0
echo ""

echo "Esperando 5 segundos antes de la siguiente query..."
sleep 5

echo "[2/2] Ejecutando MEMORIA_WORKER_2 con prioridad 0..."
./bin/query_control $CONFIG MEMORIA_WORKER_2 0
echo ""

echo "========================================="
echo "  Queries MEMORIA completadas"
echo "========================================="
