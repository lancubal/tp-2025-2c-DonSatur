# Guía de Deployment - Prueba Memoria Worker

## Asignación de Computadoras

| Módulo | Computadora | IP a Configurar |
|--------|-------------|-----------------|
| Master | PC1 | 192.168.1.100 (actualizar en configs) |
| Storage | PC2 | 192.168.1.101 (actualizar en configs) |
| Worker | PC3 | - |
| Query Control | PC4 o PC1 | - |

## Preparación Previa

1. **Compilar** en cada PC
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
3. **Actualizar IPs** en configs

**NOTA:** Los scripts MEMORIA_WORKER y MEMORIA_WORKER_2 ya están incluidos en esta carpeta.

## Ejecución en el Laboratorio

### PARTE 1: CLOCK-M

**Paso 1:** Iniciar módulos:

```bash
# PC2 - Storage
cd ~/so-deploy/tp-2025-2c-DonSatur/storage
cp ../configs_entrega/prueba_memoria_worker/storage.config .
./bin/storage storage.config

# PC1 - Master
cd ~/so-deploy/tp-2025-2c-DonSatur/master
cp ../configs_entrega/prueba_memoria_worker/master.config .
./bin/master master.config

# PC3 - Worker
cd ~/so-deploy/tp-2025-2c-DonSatur/worker
cp ../configs_entrega/prueba_memoria_worker/worker.config .
# VERIFICAR: ALGORITMO_REEMPLAZO=CLOCK-M
./bin/worker worker.config WORKER_01

# Copiar queries al Worker
cd ~/so-deploy/tp-2025-2c-DonSatur
cp ~/so-deploy/tp-2025-2c-DonSatur/configs_entrega/prueba_memoria_worker/MEMORIA_WORKER .
cp ~/so-deploy/tp-2025-2c-DonSatur/configs_entrega/prueba_memoria_worker/MEMORIA_WORKER_2 .
```

**Paso 2:** Ejecutar query MEMORIA_WORKER:

```bash
# PC4 - Query Control
cd ~/so-deploy/tp-2025-2c-DonSatur/query_control
cp ../configs_entrega/prueba_memoria_worker/query.config .
./bin/query_control query.config MEMORIA_WORKER 0
```

**Paso 3:** Esperar finalización y bajar todos los módulos

### PARTE 2: LRU

**Paso 4:** Cambiar configuración del Worker:

```bash
# PC3 - Editar worker.config
# Cambiar: ALGORITMO_REEMPLAZO=LRU
```

**Paso 5:** Iniciar módulos nuevamente

**Paso 6:** Ejecutar query MEMORIA_WORKER_2:

```bash
# PC4 - Query Control
cd ~/so-deploy/tp-2025-2c-DonSatur/query_control
./bin/query_control query.config MEMORIA_WORKER_2 0
```

## Verificación de Resultados

- La query finaliza correctamente en ambos casos
- Los reemplazos de página se observan según el algoritmo (CLOCK-M primero, LRU después)
- Con TAM_MEMORIA=48 y BLOCK_SIZE=16, hay solo 3 frames disponibles
- Debe haber múltiples page faults y reemplazos visibles en los logs

## Troubleshooting

- **Memoria insuficiente:** Verificar que TAM_MEMORIA=48 en worker.config
- **Sin reemplazos:** El script debe generar más de 3 bloques para forzar reemplazos
