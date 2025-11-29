# Guía de Deployment - Prueba Errores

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

**NOTA:** Los 4 scripts de errores ya están incluidos en esta carpeta.

## Ejecución en el Laboratorio

**Paso 1:** Iniciar todos los módulos:

```bash
# PC2 - Storage
cd ~/so-deploy/tp-2025-2c-DonSatur/storage
cp ../configs_entrega/prueba_errores/storage.config .
./bin/storage storage.config

# PC1 - Master
cd ~/so-deploy/tp-2025-2c-DonSatur/master
cp ../configs_entrega/prueba_errores/master.config .
./bin/master master.config

# PC3 - Worker
cd ~/so-deploy/tp-2025-2c-DonSatur/worker
cp ../configs_entrega/prueba_errores/worker.config .
./bin/worker worker.config WORKER_01

# Copiar queries al Worker
cd ~/so-deploy/tp-2025-2c-DonSatur
cp ~/so-deploy/tp-2025-2c-DonSatur/configs_entrega/prueba_errores/ESCRITURA_ARCHIVO_COMMITED .
cp ~/so-deploy/tp-2025-2c-DonSatur/configs_entrega/prueba_errores/FILE_EXISTENTE .
cp ~/so-deploy/tp-2025-2c-DonSatur/configs_entrega/prueba_errores/LECTURA_FUERA_DEL_LIMITE .
cp ~/so-deploy/tp-2025-2c-DonSatur/configs_entrega/prueba_errores/TAG_EXISTENTE .
```

**Paso 2:** Ejecutar queries de error UNA POR UNA (todas con prioridad 1):

```bash
# PC4 - Query Control
cd ~/so-deploy/tp-2025-2c-DonSatur/query_control
cp ../configs_entrega/prueba_errores/query.config .

# Query 1
./bin/query_control query.config ESCRITURA_ARCHIVO_COMMITED 1
# Esperar error y verificar

# Query 2
./bin/query_control query.config FILE_EXISTENTE 1
# Esperar error y verificar

# Query 3
./bin/query_control query.config LECTURA_FUERA_DEL_LIMITE 1
# Esperar error y verificar

# Query 4
./bin/query_control query.config TAG_EXISTENTE 1
# Esperar error y verificar
```

## Verificación de Resultados

Cada query debe finalizar con el error correspondiente:

1. **ESCRITURA_ARCHIVO_COMMITED:** Error al intentar escribir en un archivo ya commiteado
2. **FILE_EXISTENTE:** Error al crear un archivo que ya existe
3. **LECTURA_FUERA_DEL_LIMITE:** Error al leer fuera del tamaño del archivo
4. **TAG_EXISTENTE:** Error al crear un tag que ya existe

## Notas Importantes

- **FRESH_START=FALSE:** El storage mantiene estado entre queries
- Los errores deben ser informativos y aparecer en los logs
- El sistema NO debe crashear, debe manejar los errores gracefully
