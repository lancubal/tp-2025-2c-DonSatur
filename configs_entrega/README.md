# Configuraciones para Entrega Final - Entorno Distribuido

Este directorio contiene todas las configuraciones Y SCRIPTS DE QUERIES necesarios para ejecutar las pruebas finales en un entorno distribuido (cada módulo en una computadora diferente).

## Estructura de Carpetas

Cada carpeta de prueba contiene:
- ✅ Archivos de configuración (.config) para cada módulo
- ✅ Scripts de queries necesarios (FIFO_*, AGING_*, STORAGE_*, etc.)
- ✅ Guía de deployment paso a paso (DEPLOYMENT_GUIDE.md)
- ✅ superblock.config (cuando aplica)

Además, en el directorio raíz de `configs_entrega/`:
- ✅ **Scripts para lanzar queries** (lanzar_queries_*.sh) - Ver SCRIPTS_QUERIES_README.md
- ✅ **Script para actualizar IPs** (update_ips.sh)
- ✅ **Script para restaurar IPs** (restore_ips.sh)

```
configs_entrega/
├── README.md (este archivo)
├── prueba_planificacion/
│   ├── DEPLOYMENT_GUIDE.md
│   ├── master.config, storage.config, worker1.config, worker2.config, query.config
│   ├── superblock.config
│   └── FIFO_1, FIFO_2, FIFO_3, FIFO_4, AGING_1, AGING_2, AGING_3, AGING_4
├── prueba_memoria_worker/
│   ├── DEPLOYMENT_GUIDE.md
│   ├── master.config, storage.config, worker.config, query.config
│   ├── superblock.config
│   └── MEMORIA_WORKER, MEMORIA_WORKER_2
├── prueba_errores/
│   ├── DEPLOYMENT_GUIDE.md
│   ├── master.config, storage.config, worker.config, query.config
│   ├── superblock.config
│   └── ESCRITURA_ARCHIVO_COMMITED, FILE_EXISTENTE, LECTURA_FUERA_DEL_LIMITE, TAG_EXISTENTE
├── prueba_storage/
│   ├── DEPLOYMENT_GUIDE.md
│   ├── master.config, storage.config, worker.config, query.config
│   ├── superblock.config
│   └── STORAGE_1, STORAGE_2, STORAGE_3, STORAGE_4, STORAGE_5
└── prueba_estabilidad/
    ├── DEPLOYMENT_GUIDE.md
    ├── master.config, storage.config, worker1-6.config, query.config
    ├── superblock.config
    └── AGING_1, AGING_2, AGING_3, AGING_4
```

## Instrucciones Generales

### Asignación de IPs

**IMPORTANTE:** Antes de ejecutar las pruebas, debes actualizar las siguientes IPs en TODOS los archivos de configuración:

- **IP_MASTER**: IP de la computadora donde corre el Master
- **IP_STORAGE**: IP de la computadora donde corre el Storage
- **IP_QUERY_CONTROL**: IP de la computadora donde corre el Query Control (si aplica)

### Puertos por Defecto

Los puertos sugeridos son:
- Master: 8001
- Storage: 8002
- Workers: Se conectan a Master y Storage, no requieren puerto de escucha

### Pasos para Ejecutar cada Prueba

1. **Actualizar las IPs** usando el script automático:
   ```bash
   cd configs_entrega
   ./update_ips.sh <IP_MASTER> <IP_STORAGE>
   # Ejemplo: ./update_ips.sh 192.168.1.50 192.168.1.51
   ```
   Esto actualizará todas las IPs en todos los archivos .config automáticamente.

2. **Ir a la carpeta de la prueba correspondiente**
3. **Leer el DEPLOYMENT_GUIDE.md** - contiene instrucciones detalladas paso a paso
4. **Copiar los archivos** a cada módulo según las instrucciones del DEPLOYMENT_GUIDE
5. **Ejecutar** siguiendo el orden especificado

**IMPORTANTE:**
- Ya NO necesitas copiar scripts desde `pruebas_catedra`, todos los scripts necesarios ya están en cada carpeta de prueba
- El script `update_ips.sh` crea backups automáticos (.config.bak) por si necesitas revertir cambios con `restore_ips.sh`

### Tiempos de Deploy

Recuerda que tienes **10 minutos máximo** para configurar y validar las conexiones.

## Notas Importantes

- Todas las configuraciones usan LOG_LEVEL=INFO según lo requerido
- Los paths de queries y storage deben adaptarse a cada máquina
- Verificar que no haya firewalls bloqueando los puertos
- El FRESH_START cambia entre pruebas, verificar el valor correcto
