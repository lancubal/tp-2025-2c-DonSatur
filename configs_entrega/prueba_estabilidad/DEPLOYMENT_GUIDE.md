# Guía de Deployment - Prueba Estabilidad General

## Asignación de Computadoras (IMPORTANTE: 6 Workers!)

| Módulo | Computadora | IP a Configurar | Notas |
|--------|-------------|-----------------|-------|
| Master | PC1 | 192.168.1.100 | - |
| Storage | PC2 | 192.168.1.101 | - |
| Worker 1 | PC3 | - | Inicia al principio, termina en paso 4 |
| Worker 2 | PC4 | - | Inicia al principio, termina en paso 4 |
| Worker 3 | PC5 | - | Inicia después de 30-60s |
| Worker 4 | PC6 | - | Inicia después de 30-60s |
| Worker 5 | PC7 | - | Inicia después de finalizar W1 y W2 |
| Worker 6 | PC8 | - | Inicia después de finalizar W1 y W2 |
| Query Control | PC1 o PC9 | - | - |

**NOTA:** Si no tienes 8-9 PCs, puedes correr múltiples workers en la misma PC usando diferentes worker.config y worker IDs.

## Preparación Previa

1. Compilar en todas las PCs
2. **Crear directorios en PC2 (Storage):**
   ```bash
   mkdir -p /home/utnso/storage/metadata
   mkdir -p /home/utnso/storage/blocks

   # Crear superblock.config
   cat > /home/utnso/storage/superblock.config << EOF
FS_SIZE=65536
BLOCK_SIZE=16
EOF
   ```
3. Actualizar IPs en TODAS las configs

**NOTA:** Los 4 scripts AGING ya están incluidos en esta carpeta.

## Ejecución en el Laboratorio

### Paso 1: Iniciar Master, Storage y Workers 1 y 2

```bash
# PC2 - Storage
cd ~/so-deploy/tp-2025-2c-DonSatur/storage
cp ../configs_entrega/prueba_estabilidad/storage.config .
./bin/storage storage.config

# PC1 - Master
cd ~/so-deploy/tp-2025-2c-DonSatur/master
cp ../configs_entrega/prueba_estabilidad/master.config .
./bin/master master.config

# PC3 - Worker 1
cd ~/so-deploy/tp-2025-2c-DonSatur/worker
cp ../configs_entrega/prueba_estabilidad/worker1.config worker.config
# Copiar queries ANTES de iniciar Worker
cp ../configs_entrega/prueba_estabilidad/AGING_* .
./bin/worker worker.config WORKER_01

# PC4 - Worker 2
cd ~/so-deploy/tp-2025-2c-DonSatur/worker
cp ../configs_entrega/prueba_estabilidad/worker2.config worker.config
# Copiar queries ANTES de iniciar Worker
cp ../configs_entrega/prueba_estabilidad/AGING_* .
./bin/worker worker.config WORKER_02
```

### Paso 2: Ejecutar 100 queries en segundo plano (25 de cada script)

```bash
# PC1 o PC9 - Query Control
cd ~/so-deploy/tp-2025-2c-DonSatur/query_control
cp ../configs_entrega/prueba_estabilidad/query.config .

# Ejecutar TODAS las queries en background
for i in {1..25}; do ./bin/query_control query.config AGING_1 20 & done
for i in {1..25}; do ./bin/query_control query.config AGING_2 20 & done
for i in {1..25}; do ./bin/query_control query.config AGING_3 20 & done
for i in {1..25}; do ./bin/query_control query.config AGING_4 20 & done

echo "100 queries lanzadas en background"
```

### Paso 3: Esperar 30-60 segundos e iniciar Workers 3 y 4

```bash
# Esperar 30-60 segundos
sleep 45

# PC5 - Worker 3
cd ~/so-deploy/tp-2025-2c-DonSatur/worker
cp ../configs_entrega/prueba_estabilidad/worker3.config worker.config
./bin/worker worker.config WORKER_03

# PC6 - Worker 4
cd ~/so-deploy/tp-2025-2c-DonSatur/worker
cp ../configs_entrega/prueba_estabilidad/worker4.config worker.config
./bin/worker worker.config WORKER_04
```

### Paso 4: Esperar 30-60 segundos y finalizar Workers 1 y 2

```bash
# Esperar 30-60 segundos
sleep 45

# En PC3 - Terminar Worker 1 con Ctrl+C
# En PC4 - Terminar Worker 2 con Ctrl+C
```

### Paso 5: Esperar 30-60 segundos e iniciar Workers 5 y 6

```bash
# Esperar 30-60 segundos
sleep 45

# PC7 - Worker 5
cd ~/so-deploy/tp-2025-2c-DonSatur/worker
cp ../configs_entrega/prueba_estabilidad/worker5.config worker.config
./bin/worker worker.config WORKER_05

# PC8 - Worker 6
cd ~/so-deploy/tp-2025-2c-DonSatur/worker
cp ../configs_entrega/prueba_estabilidad/worker6.config worker.config
./bin/worker worker.config WORKER_06
```

### Paso 6: Esperar finalización de todas las queries

Monitorear los logs del Master para ver cuando finalizan todas las queries.

## Verificación de Resultados

### Durante la ejecución:

1. **Monitorear CPU y memoria:**
   ```bash
   top -p $(pgrep -d, worker)
   htop
   ```

2. **Verificar conexiones:**
   ```bash
   netstat -an | grep 8001
   netstat -an | grep 8002
   ```

3. **No debe haber espera activa:**
   - CPU no debe estar al 100% constantemente
   - Uso de CPU debe ser bajo cuando no hay queries procesándose

### Al finalizar:

1. **Memory leaks con Valgrind:**
   ```bash
   valgrind --leak-check=full --show-leak-kinds=all ./bin/worker worker.config WORKER_01
   ```

2. **Verificar logs:**
   - No debe haber errores inesperados
   - Queries deben completarse correctamente
   - Debe verse aging en acción (incremento de prioridades)

3. **Sistema no debe crashear:**
   - Todos los módulos deben seguir corriendo
   - No debe haber segfaults

## Troubleshooting

- **Demasiadas queries:** Si el sistema se satura, reducir a 10 de cada script
- **Workers no se conectan:** Verificar que Master esté corriendo y aceptando conexiones
- **Memory leaks:** Verificar liberación de memoria en desconexión de workers
- **Deadlock:** Si el sistema se congela, verificar sincronización de mutexes

## Script Automatizado (Opcional)

Puedes crear este script en PC1 para automatizar pasos 2-5:

```bash
#!/bin/bash
# automation.sh

echo "=== Paso 2: Lanzando 100 queries ==="
for i in {1..25}; do ./bin/query_control query.config AGING_1 20 & done
for i in {1..25}; do ./bin/query_control query.config AGING_2 20 & done
for i in {1..25}; do ./bin/query_control query.config AGING_3 20 & done
for i in {1..25}; do ./bin/query_control query.config AGING_4 20 & done

echo "=== Paso 3: Esperando 45s para iniciar W3 y W4 ==="
sleep 45
echo "AHORA: Iniciar Worker 3 y Worker 4 en PC5 y PC6"

echo "=== Paso 4: Esperando 45s para terminar W1 y W2 ==="
sleep 45
echo "AHORA: Terminar Worker 1 y Worker 2 con Ctrl+C"

echo "=== Paso 5: Esperando 45s para iniciar W5 y W6 ==="
sleep 45
echo "AHORA: Iniciar Worker 5 y Worker 6 en PC7 y PC8"

echo "=== Monitoreo activo ==="
watch -n 5 'ps aux | grep worker | grep -v grep'
```
