# Guía de Deployment - Prueba Planificación

## Asignación de Computadoras

| Módulo | Computadora | IP a Configurar |
|--------|-------------|-----------------|
| Master | PC1 | 192.168.1.100 (actualizar en configs) |
| Storage | PC2 | 192.168.1.101 (actualizar en configs) |
| Worker 1 | PC3 | - |
| Worker 2 | PC4 | - |
| Query Control | PC5 o PC1 | - |

## Preparación Previa (antes de llegar al laboratorio)

1. **Compilar el proyecto** en cada computadora:
   ```bash
   cd ~/so-deploy/tp-2025-2c-DonSatur
   ./build.sh
   ```

2. **Crear directorios necesarios** en cada PC:

   **PC2 (Storage):**
   ```bash
   mkdir -p /home/utnso/storage/metadata
   mkdir -p /home/utnso/storage/blocks

   # Crear superblock.config
   cat > /home/utnso/storage/superblock.config << EOF
FS_SIZE=65536
BLOCK_SIZE=16
EOF
   ```

3. **Actualizar IPs** en todos los archivos de configuración según las IPs reales del laboratorio

**NOTA:** Los scripts de queries (FIFO_1-4 y AGING_1-4) ya están incluidos en esta carpeta, listos para copiar.## Ejecución en el Laboratorio

### PARTE 1: FIFO (Steps 1-3)

**Paso 1:** Iniciar módulos EN ORDEN:

1. **PC2 - Storage:**
   ```bash
   cd ~/so-deploy/tp-2025-2c-DonSatur/storage
   cp ../configs_entrega/prueba_planificacion/storage.config .
   # VERIFICAR: FRESH_START=TRUE
   ./bin/storage storage.config
   ```

2. **PC1 - Master:**
   ```bash
   cd ~/so-deploy/tp-2025-2c-DonSatur/master
   cp ../configs_entrega/prueba_planificacion/master.config .
   # VERIFICAR: ALGORITMO_PLANIFICACION=FIFO
   ./bin/master master.config
   ```

3. **PC3 - Worker 1:**
   ```bash
   cd ~/so-deploy/tp-2025-2c-DonSatur/worker
   cp ../configs_entrega/prueba_planificacion/worker1.config worker.config
   ./bin/worker worker.config WORKER_01
   ```

4. **PC4 - Worker 2:**
   ```bash
   cd ~/so-deploy/tp-2025-2c-DonSatur/worker
   cp ../configs_entrega/prueba_planificacion/worker2.config worker.config
   ./bin/worker worker.config WORKER_02
   ```

5. **Copiar queries a los Workers:**
   ```bash
   # En PC3 (Worker 1)
   cd ~/so-deploy/tp-2025-2c-DonSatur
   cp ~/so-deploy/tp-2025-2c-DonSatur/configs_entrega/prueba_planificacion/FIFO_* .
   cp ~/so-deploy/tp-2025-2c-DonSatur/configs_entrega/prueba_planificacion/AGING_* .

   # En PC4 (Worker 2)
   cd ~/so-deploy/tp-2025-2c-DonSatur
   cp ~/so-deploy/tp-2025-2c-DonSatur/configs_entrega/prueba_planificacion/FIFO_* .
   cp ~/so-deploy/tp-2025-2c-DonSatur/configs_entrega/prueba_planificacion/AGING_* .
   ```

**Paso 2:** Ejecutar queries FIFO (desde PC5 o PC1):

```bash
cd ~/so-deploy/tp-2025-2c-DonSatur/query_control
cp ../configs_entrega/prueba_planificacion/query.config .

./bin/query_control query.config FIFO_1 4
./bin/query_control query.config FIFO_2 3
./bin/query_control query.config FIFO_3 5
./bin/query_control query.config FIFO_4 1
```

**Paso 3:** Esperar que finalicen todas las queries y bajar todos los módulos (Ctrl+C en cada terminal)

### PARTE 2: PRIORIDADES (Steps 4-6)

**Paso 4:** Cambiar configuraciones:

**PC1 - Master:**
```bash
# Editar master.config y cambiar:
# ALGORITMO_PLANIFICACION=PRIORIDADES
```

**PC2 - Storage:**
```bash
# Editar storage.config y cambiar:
# FRESH_START=FALSE
```

**Paso 5:** Iniciar módulos nuevamente (mismo orden que Parte 1)

**Paso 6:** Ejecutar queries AGING (desde PC5 o PC1):

```bash
cd ~/so-deploy/tp-2025-2c-DonSatur/query_control

./bin/query_control query.config AGING_1 4
./bin/query_control query.config AGING_2 3
./bin/query_control query.config AGING_3 5
./bin/query_control query.config AGING_4 1
```

## Verificación de Resultados

- **PARTE 1 (FIFO):** Las queries se ejecutan en orden de llegada (FIFO_1, FIFO_2, FIFO_3, FIFO_4)
- **PARTE 2 (PRIORIDADES):** Las queries se ejecutan según prioridad, con aging incrementando prioridades cada 5000ms
  - Debe haber desalojos visibles en los logs del Master

## Troubleshooting

- **Conexión rechazada:** Verificar que Master y Storage estén corriendo antes de iniciar Workers
- **IPs incorrectas:** Usar `ifconfig` o `ip addr` para verificar IPs reales
- **Puerto en uso:** Cambiar puertos en configs si están ocupados
- **Timeout:** Verificar firewall: `sudo ufw allow 8001` y `sudo ufw allow 8002`
