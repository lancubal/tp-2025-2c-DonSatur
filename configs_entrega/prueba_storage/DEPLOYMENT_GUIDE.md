# Guía de Deployment - Prueba Storage

## Asignación de Computadoras

| Módulo | Computadora | IP a Configurar |
|--------|-------------|-----------------|
| Master | PC1 | 192.168.1.100 |
| Storage | PC2 | 192.168.1.101 |
| Worker | PC3 | - |
| Query Control | PC4 o PC1 | - |

## Preparación Previa

Compilar, crear directorios, actualizar IPs.

**NOTA:** Los 5 scripts STORAGE ya están incluidos en esta carpeta.

## Ejecución en el Laboratorio

**Paso 1:** Iniciar módulos:

```bash
# PC2 - Storage
cd tp-2025-2c-DonSatur/storage
cp ../configs_entrega/prueba_storage/storage.config .
cp ../configs_entrega/prueba_storage/superblock.config /home/storage/
./bin/storage storage.config

# PC1 - Master (PRIORIDADES)
cd tp-2025-2c-DonSatur/master
cp ../configs_entrega/prueba_storage/master.config .
./bin/master master.config

# PC3 - Worker
cd tp-2025-2c-DonSatur/worker
cp ../configs_entrega/prueba_storage/worker.config .
./bin/worker worker.config WORKER_01
```

**Paso 2:** Ejecutar queries STORAGE 1-4 EN ORDEN:

```bash
# PC4 - Query Control
cd tp-2025-2c-DonSatur/query_control
cp ../configs_entrega/prueba_storage/query.config .
cp ../configs_entrega/prueba_storage/STORAGE_* .

./bin/query_control query.config STORAGE_1 0
./bin/query_control query.config STORAGE_2 2
./bin/query_control query.config STORAGE_3 4
./bin/query_control query.config STORAGE_4 6
```

**Paso 3:** Validar estado del Filesystem:

```bash
# PC2 - En la terminal del Storage o en otra terminal
ls -la /home/storage/metadata/
ls -la /home/storage/blocks/
cat /home/storage/superblock.config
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
find /home/storage/metadata -type f -exec echo {} \; -exec cat {} \;

# Contar bloques usados
ls /home/storage/blocks | wc -l

# Ver contenido de bloques
hexdump -C /home/storage/blocks/XXXXX
```
