# Scripts para Lanzar Queries - Laboratorio

Este directorio contiene scripts para facilitar la ejecución de queries durante las pruebas en el laboratorio.

## Scripts Disponibles

### 1. `lanzar_queries_fifo.sh`
Ejecuta las 4 queries FIFO en orden con sus prioridades correspondientes.
```bash
./lanzar_queries_fifo.sh
```

### 2. `lanzar_queries_aging.sh`
Ejecuta las 4 queries AGING en orden con sus prioridades correspondientes.
```bash
./lanzar_queries_aging.sh
```

### 3. `lanzar_queries_storage.sh`
Ejecuta las 5 queries STORAGE en orden (STORAGE_1 a STORAGE_5).
```bash
./lanzar_queries_storage.sh
```

### 4. `lanzar_queries_memoria.sh`
Ejecuta las 2 queries de prueba de memoria del worker (MEMORIA_WORKER y MEMORIA_WORKER_2).
```bash
./lanzar_queries_memoria.sh
```

### 5. `lanzar_queries_errores.sh`
Ejecuta las 4 queries de prueba de errores una por una, esperando confirmación entre cada una.
```bash
./lanzar_queries_errores.sh
```

### 6. `lanzar_queries_estabilidad.sh`
Lanza 100 queries en background (25 de cada AGING_1-4) para la prueba de estabilidad.
```bash
./lanzar_queries_estabilidad.sh
```

## Prerequisitos

Antes de usar estos scripts, asegúrate de:

1. **Tener los módulos corriendo** (Storage, Master, Workers)
2. **Estar en la PC del Query Control**
3. **Tener el config copiado**:
   ```bash
   cd ~/so-deploy/tp-2025-2c-DonSatur/query_control
   cp ~/so-deploy/tp-2025-2c-DonSatur/configs_entrega/prueba_X/query.config .
   ```
4. **Tener las queries copiadas en los Workers** según las guías de deployment

## Uso Rápido en el Laboratorio

**Prueba Planificación:**
```bash
# Parte FIFO
cd ~/so-deploy/tp-2025-2c-DonSatur
./configs_entrega/lanzar_queries_fifo.sh

# Cambiar config del Master a PRIORIDADES y reiniciar módulos

# Parte AGING
./configs_entrega/lanzar_queries_aging.sh
```

**Prueba Storage:**
```bash
cd ~/so-deploy/tp-2025-2c-DonSatur
./configs_entrega/lanzar_queries_storage.sh
```

**Prueba Memoria Worker:**
```bash
cd ~/so-deploy/tp-2025-2c-DonSatur
./configs_entrega/lanzar_queries_memoria.sh
```

**Prueba Errores:**
```bash
cd ~/so-deploy/tp-2025-2c-DonSatur
./configs_entrega/lanzar_queries_errores.sh
```

**Prueba Estabilidad:**
```bash
cd ~/so-deploy/tp-2025-2c-DonSatur
./configs_entrega/lanzar_queries_estabilidad.sh
# Esperar 30-60 segundos y luego iniciar Workers 3-6
```

## Notas

- Los scripts asumen que el proyecto está en `~/so-deploy/tp-2025-2c-DonSatur`
- Todos los scripts muestran mensajes de progreso
- El script de errores espera confirmación entre queries para poder verificar cada error
- El script de estabilidad lanza queries en background - usa `jobs` para ver el estado
