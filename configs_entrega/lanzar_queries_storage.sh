#!/bin/bash

# Script para lanzar queries STORAGE en orden
# Uso: ./lanzar_queries_storage.sh

QUERY_CONTROL_DIR=~/so-deploy/tp-2025-2c-DonSatur/query_control
CONFIG=query.config

echo "========================================="
echo "  Lanzando Queries STORAGE"
echo "========================================="
echo ""

cd $QUERY_CONTROL_DIR

echo "[1/5] Ejecutando STORAGE_1 con prioridad 0..."
./bin/query_control $CONFIG STORAGE_1 0
echo ""

echo "[2/5] Ejecutando STORAGE_2 con prioridad 2..."
./bin/query_control $CONFIG STORAGE_2 2
echo ""

echo "[3/5] Ejecutando STORAGE_3 con prioridad 4..."
./bin/query_control $CONFIG STORAGE_3 4
echo ""

echo "[4/5] Ejecutando STORAGE_4 con prioridad 6..."
./bin/query_control $CONFIG STORAGE_4 6
echo ""

echo "[5/5] Ejecutando STORAGE_5 con prioridad 8..."
./bin/query_control $CONFIG STORAGE_5 8
echo ""

echo "========================================="
echo "  Queries STORAGE completadas"
echo "========================================="
