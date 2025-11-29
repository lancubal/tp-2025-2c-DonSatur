#!/bin/bash

# Script para lanzar queries FIFO en orden
# Uso: ./lanzar_queries_fifo.sh

QUERY_CONTROL_DIR=~/so-deploy/tp-2025-2c-DonSatur/query_control
CONFIG=query.config

echo "========================================="
echo "  Lanzando Queries FIFO"
echo "========================================="
echo ""

cd $QUERY_CONTROL_DIR

echo "[1/4] Ejecutando FIFO_1 con prioridad 4..."
./bin/query_control $CONFIG FIFO_1 4
echo ""

echo "[2/4] Ejecutando FIFO_2 con prioridad 3..."
./bin/query_control $CONFIG FIFO_2 3
echo ""

echo "[3/4] Ejecutando FIFO_3 con prioridad 5..."
./bin/query_control $CONFIG FIFO_3 5
echo ""

echo "[4/4] Ejecutando FIFO_4 con prioridad 1..."
./bin/query_control $CONFIG FIFO_4 1
echo ""

echo "========================================="
echo "  Queries FIFO completadas"
echo "========================================="
