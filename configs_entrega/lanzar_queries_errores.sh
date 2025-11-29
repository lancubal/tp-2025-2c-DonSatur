#!/bin/bash

# Script para lanzar queries de ERRORES una por una
# Uso: ./lanzar_queries_errores.sh

QUERY_CONTROL_DIR=~/so-deploy/tp-2025-2c-DonSatur/query_control
CONFIG=query.config

echo "========================================="
echo "  Lanzando Queries de ERRORES"
echo "========================================="
echo ""

cd $QUERY_CONTROL_DIR

echo "[1/4] Ejecutando ESCRITURA_ARCHIVO_COMMITED (error esperado)..."
./bin/query_control $CONFIG ESCRITURA_ARCHIVO_COMMITED 1
echo ""
echo "Presiona ENTER para continuar con la siguiente query..."
read

echo "[2/4] Ejecutando FILE_EXISTENTE (error esperado)..."
./bin/query_control $CONFIG FILE_EXISTENTE 1
echo ""
echo "Presiona ENTER para continuar con la siguiente query..."
read

echo "[3/4] Ejecutando LECTURA_FUERA_DEL_LIMITE (error esperado)..."
./bin/query_control $CONFIG LECTURA_FUERA_DEL_LIMITE 1
echo ""
echo "Presiona ENTER para continuar con la siguiente query..."
read

echo "[4/4] Ejecutando TAG_EXISTENTE (error esperado)..."
./bin/query_control $CONFIG TAG_EXISTENTE 1
echo ""

echo "========================================="
echo "  Queries de ERRORES completadas"
echo "========================================="
