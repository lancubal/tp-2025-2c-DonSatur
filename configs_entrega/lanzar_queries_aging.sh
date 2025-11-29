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

echo "[1/4] Ejecutando AGING_1 con prioridad 4..."
./bin/query_control $CONFIG AGING_1 4
echo ""

echo "[2/4] Ejecutando AGING_2 con prioridad 3..."
./bin/query_control $CONFIG AGING_2 3
echo ""

echo "[3/4] Ejecutando AGING_3 con prioridad 5..."
./bin/query_control $CONFIG AGING_3 5
echo ""

echo "[4/4] Ejecutando AGING_4 con prioridad 1..."
./bin/query_control $CONFIG AGING_4 1
echo ""

echo "========================================="
echo "  Queries AGING completadas"
echo "========================================="
