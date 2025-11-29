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

echo "Lanzando primeras 4 queries en background con delay..."
./bin/query_control $CONFIG STORAGE_1 0 &
sleep 1
./bin/query_control $CONFIG STORAGE_2 2 &
sleep 1
./bin/query_control $CONFIG STORAGE_3 4 &
sleep 1
./bin/query_control $CONFIG STORAGE_4 6 &

echo ""
echo "========================================="
echo "  4 queries STORAGE lanzadas"
echo "  Use 'jobs' para ver el estado"
echo "========================================="
echo ""
echo "Presione ENTER para lanzar STORAGE_5..."
read

echo ""
echo "Lanzando STORAGE_5..."
./bin/query_control $CONFIG STORAGE_5 8 &

echo ""
echo "========================================="
echo "  Query STORAGE_5 lanzada"
echo "  Use 'jobs' para ver el estado"
echo "  Use 'wait' para esperar a que terminen todas"
echo "========================================="
