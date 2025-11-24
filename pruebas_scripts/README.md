# Scripts de Pruebas Finales - Master of Files

Este directorio contiene scripts automáticos para ejecutar todas las pruebas finales especificadas por la cátedra para el TP Master of Files.

## Inicio Rápido

1. **Ejecutar el script maestro:**
```bash
./pruebas_scripts/ejecutar_pruebas.sh
```

2. **Seleccionar la prueba deseada del menú interactivo**

## Pruebas Disponibles

### 1. Prueba de Planificación (`prueba_planificacion.sh`)
- **Objetivo:** Probar algoritmos FIFO y Prioridades con Aging
- **Queries:** FIFO_1 a FIFO_4, luego AGING_1 a AGING_4
- **Configuración:** 2 Workers, diferentes algoritmos de planificación
- **Duración:** ~10-15 minutos

### 2. Prueba de Memoria Worker (`prueba_memoria_worker.sh`)
- **Objetivo:** Probar algoritmos de reemplazo LRU y CLOCK-M
- **Queries:** MEMORIA_WORKER (CLOCK-M), luego MEMORIA_WORKER_2 (LRU)
- **Configuración:** 1 Worker con memoria reducida (48 bytes)
- **Duración:** ~5-10 minutos

### 3. Prueba de Errores (`prueba_errores.sh`)
- **Objetivo:** Verificar manejo correcto de errores
- **Queries:** ESCRITURA_ARCHIVO_COMMITED, FILE_EXISTENTE, LECTURA_FUERA_DEL_LIMITE, TAG_EXISTENTE
- **Configuración:** 1 Worker, configuración estándar
- **Duración:** ~5 minutos

### 4. Prueba de Storage (`prueba_storage.sh`)
- **Objetivo:** Probar filesystem distribuido y deduplicación
- **Queries:** STORAGE_1 a STORAGE_5
- **Configuración:** 1 Worker, algoritmo de prioridades
- **Duración:** ~10-15 minutos

### 5. Prueba de Estabilidad General (`prueba_estabilidad.sh`)
- **Objetivo:** Probar estabilidad con alta carga
- **Queries:** 25 instancias de cada AGING (100 queries totales)
- **Configuración:** 6 Workers dinámicos (conexión/desconexión)
- **Duración:** **MUY LARGA** (~30-60 minutos)

## Configuraciones Automáticas

Cada script configura automáticamente:

- **Archivos .config** de todos los módulos según especificaciones
- **Superblock.config** para Storage
- **LOG_LEVEL=INFO** en todos los módulos
- **Parámetros específicos** según cada prueba

## Estructura de Archivos

```
pruebas_scripts/
├── ejecutar_pruebas.sh          # Script maestro con menú
├── prueba_planificacion.sh      # Prueba 1: Planificación
├── prueba_memoria_worker.sh     # Prueba 2: Memoria Worker
├── prueba_errores.sh            # Prueba 3: Errores
├── prueba_storage.sh            # Prueba 4: Storage
├── prueba_estabilidad.sh        # Prueba 5: Estabilidad
└── configs/                     # (reservado para futuras configuraciones)
```

## ⚡ Ejecución Individual

También puedes ejecutar cada prueba directamente:

```bash
# Ejemplo: Ejecutar solo la prueba de planificación
./pruebas_scripts/prueba_planificacion.sh
```

## Requisitos Previos

1. **Sistema compilado:**
```bash
./build.sh
```

2. **Queries de la cátedra descargadas:**
```bash
git clone https://github.com/sisoputnfrba/master-of-files-pruebas.git pruebas_catedra
```

3. **Terminal gráfico disponible** (gnome-terminal, xterm, o konsole)

4. **Permisos de ejecución:**
```bash
chmod +x pruebas_scripts/*.sh
```

## Funcionamiento de los Scripts

Cada script automáticamente:

1. **Compila** el sistema si es necesario
2. **Configura** todos los módulos según la prueba
3. **Lanza** los procesos en terminales separadas
4. **Ejecuta** las queries en el orden correcto
5. **Guía** al usuario durante el proceso
6. **Limpia** procesos al finalizar

## Notas Importantes

- **Prueba de Estabilidad**: Es muy larga y consume recursos intensivamente
- **Directorios**: Los scripts asumen estructura estándar del TP
- **Logs**: Se configuran en nivel INFO para mejor visibilidad
- **Limpieza**: Los scripts terminan automáticamente todos los procesos al finalizar

## 🚨 Troubleshooting

### Error "No se encontró terminal gráfico"
```bash
sudo apt install gnome-terminal
# o
sudo apt install xterm
```

### Error "pruebas_catedra no encontrado"
```bash
git clone https://github.com/sisoputnfrba/master-of-files-pruebas.git pruebas_catedra
```

### Error de compilación
```bash
./build.sh
# Revisar errores y corregir dependencias
```

### Procesos que no terminan
```bash
pkill -f "storage\|master\|worker\|query_control"
```

## Resultados Esperados

Cada prueba incluye en su output los **resultados esperados** según la especificación de la cátedra. Compara siempre los logs generados con estos resultados para validar el funcionamiento correcto.

---

**¡Buena suerte con las pruebas finales!**
