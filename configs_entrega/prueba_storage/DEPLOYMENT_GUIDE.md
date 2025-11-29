# Guía de Deployment - Prueba Storage

## Asignación de Computadoras

| Módulo | Computadora | IP a Configurar |
|--------|-------------|-----------------|
| Master | PC1 | 192.168.1.100 |
| Storage | PC2 | 192.168.1.101 |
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

**NOTA:** Los 5 scripts STORAGE ya están incluidos en esta carpeta.

## Ejecución en el Laboratorio

**Paso 1:** Iniciar módulos:

```bash
# PC2 - Storage
cd ~/so-deploy/tp-2025-2c-DonSatur/storage
cp ../configs_entrega/prueba_storage/storage.config .
./bin/storage storage.config

# PC1 - Master (PRIORIDADES)
cd ~/so-deploy/tp-2025-2c-DonSatur/master
cp ../configs_entrega/prueba_storage/master.config .
./bin/master master.config

# PC3 - Worker
cd ~/so-deploy/tp-2025-2c-DonSatur/worker
cp ../configs_entrega/prueba_storage/worker.config .
./bin/worker worker.config WORKER_01

# Copiar queries al Worker
cd ~/so-deploy/tp-2025-2c-DonSatur
cp ~/so-deploy/tp-2025-2c-DonSatur/configs_entrega/prueba_storage/STORAGE_* .
```

**Paso 2:** Ejecutar queries STORAGE 1-4 EN ORDEN:

```bash
# PC4 - Query Control
cd ~/so-deploy/tp-2025-2c-DonSatur/query_control
cp ../configs_entrega/prueba_storage/query.config .

./bin/query_control query.config STORAGE_1 0
./bin/query_control query.config STORAGE_2 2
./bin/query_control query.config STORAGE_3 4
./bin/query_control query.config STORAGE_4 6
```

**Paso 3:** Validar estado del Filesystem:

```bash
# PC2 - En la terminal del Storage o en otra terminal
ls -la /home/utnso/storage/metadata/
ls -la /home/utnso/storage/blocks/
cat /home/utnso/storage/superblock.config
```

Verificar:
- Archivos creados en metadata
- Bloques asignados en blocks
- Deduplicación de bloques (bloques compartidos entre archivos)

**Paso 4:** Ejecutar query STORAGE_5:

```bash
# PC4 - Query Control
./bin/query_control query.config STORAGE_5 0
```

**Paso 5:** Validar nuevamente el estado del FS y verificar cambios

## Verificación de Resultados

- **Uso correcto de bloques:** Los bloques se asignan y liberan correctamente
- **Deduplicación:** Bloques con contenido idéntico (mismo hash) se comparten
- **Persistencia:** El estado del FS se mantiene entre queries (FRESH_START=FALSE)
- **Prioridades:** Las queries se ejecutan según su prioridad

## Comandos Útiles para Validación

```bash
# Ver archivos de metadata
find /home/utnso/storage/metadata -type f -exec echo {} \; -exec cat {} \;

# Contar bloques usados
ls /home/utnso/storage/blocks | wc -l

# Ver contenido de bloques
hexdump -C /home/utnso/storage/blocks/XXXXX
```
