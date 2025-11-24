# Documentación Detallada de Scripts de Pruebas - TP Master of Files

## Índice
1. [Script Maestro: ejecutar_pruebas.sh](#script-maestro-ejecutar_pruebassh)
2. [Prueba de Planificación: prueba_planificacion.sh](#prueba-de-planificación-prueba_planificacionsh)
3. [Prueba de Memoria Worker: prueba_memoria_worker.sh](#prueba-de-memoria-worker-prueba_memoria_workersh)
4. [Prueba de Errores: prueba_errores.sh](#prueba-de-errores-prueba_erroressh)
5. [Prueba de Storage: prueba_storage.sh](#prueba-de-storage-prueba_storagesh)
6. [Prueba de Estabilidad: prueba_estabilidad.sh](#prueba-de-estabilidad-prueba_estabilidadsh)
7. [Arquitectura Común](#arquitectura-común)
8. [Resolución de Problemas](#resolución-de-problemas)

---

## Script Maestro: ejecutar_pruebas.sh

### Propósito
Este es el script principal que actúa como interfaz de usuario y controlador para todas las pruebas del sistema Master of Files. Proporciona un menú interactivo y gestiona la ejecución de las pruebas individuales.

### Funcionamiento Paso a Paso

#### 1. Inicialización
```bash
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BASE_DIR="$(dirname "$SCRIPT_DIR")"
```
- **Detección de rutas**: Establece automáticamente las rutas al directorio de scripts y al directorio base del proyecto.
- **Verificación de dependencias**: Comprueba que existe el directorio `pruebas_catedra` con las queries oficiales.

#### 2. Sistema de Menú Interactivo
```bash
show_menu() {
    echo "1. Prueba de Planificación (FIFO + Prioridades/Aging)"
    echo "2. Prueba de Memoria Worker (LRU + CLOCK-M)"
    # ... resto del menú
}
```
- **Interfaz de usuario**: Muestra opciones numeradas para cada tipo de prueba.
- **Navegación**: Permite ejecutar pruebas individuales o todas secuencialmente.
- **Opciones auxiliares**: Incluye compilación del sistema y limpieza de logs.

#### 3. Gestión de Compilación
```bash
compile_system() {
    cd "$BASE_DIR"
    if ! ./build.sh; then
        echo "ERROR: Error en compilación del sistema"
        exit 1
    fi
}
```
- **Compilación automática**: Ejecuta el script de build del proyecto.
- **Manejo de errores**: Termina la ejecución si la compilación falla.
- **Verificación de binarios**: Confirma que todos los ejecutables se generaron correctamente.

#### 4. Verificación de Dependencias
```bash
check_dependencies() {
    for module in master storage worker query_control; do
        if [ ! -f "$BASE_DIR/$module/bin/$module" ]; then
            echo "ERROR: Falta binario $module/bin/$module"
            missing_binaries=true
        fi
    done
}
```
- **Validación de binarios**: Verifica que todos los módulos estén compilados.
- **Validación de queries**: Comprueba la existencia de todas las queries de la cátedra.
- **Reporte de estado**: Informa sobre dependencias faltantes.

#### 5. Ejecución de Pruebas
```bash
run_test() {
    chmod +x "$SCRIPT_DIR/$script_name"
    if "$SCRIPT_DIR/$script_name"; then
        echo "PRUEBA COMPLETADA"
    else
        echo "PRUEBA FALLÓ"
    fi
}
```
- **Permisos**: Asegura que los scripts sean ejecutables.
- **Ejecución controlada**: Captura el código de salida de cada prueba.
- **Feedback visual**: Proporciona indicadores claros de éxito/fallo.

#### 6. Ejecución Secuencial
```bash
run_all_tests() {
    for cada_prueba in lista_pruebas; do
        run_test "$numero" "$nombre" "$script"
        ((passed++))
    done
    echo "Pruebas ejecutadas: $passed/$total"
}
```
- **Confirmación de usuario**: Pide confirmación antes de ejecutar todas las pruebas.
- **Conteo de resultados**: Lleva registro de pruebas exitosas vs fallidas.
- **Manejo especial**: La prueba de estabilidad es opcional por su duración.

---

## Prueba de Planificación: prueba_planificacion.sh

### Propósito
Evalúa los algoritmos de planificación FIFO y Prioridades+Aging del Master, ejecutando queries con diferentes prioridades y comparando los comportamientos.

### Funcionamiento Paso a Paso

#### 1. Detección de Terminal
```bash
if command -v gnome-terminal >/dev/null 2>&1; then
    TERMINAL="gnome-terminal"
elif command -v xterm >/dev/null 2>&1; then
    TERMINAL="xterm"
# ... otros terminales
```
- **Compatibilidad multi-plataforma**: Detecta automáticamente el terminal disponible.
- **Fallback**: Prueba múltiples opciones (gnome-terminal, xterm, konsole).
- **Error handling**: Falla si no encuentra ningún terminal gráfico disponible.

#### 2. Configuración Automática
```bash
setup_configs() {
    local algorithm="$1"

    # Master config con algoritmo específico
    cat > "$BASE_DIR/master/master.config" << EOF
ALGORITMO_PLANIFICACION=$algorithm
TIEMPO_AGING=750
EOF
}
```
- **Configuración dinámica**: Genera archivos .config automáticamente según el algoritmo.
- **Parámetros específicos**:
  - FIFO: `TIEMPO_AGING=0`
  - Prioridades: `TIEMPO_AGING=750`
- **Configuración completa**: Establece todos los parámetros necesarios para cada módulo.

#### 3. Lanzamiento del Sistema
```bash
launch_system() {
    # Storage primero
    launch_in_terminal "Storage" "cd '$BASE_DIR' && ./storage/bin/storage ..."
    sleep 3

    # Master segundo
    launch_in_terminal "Master" "cd '$BASE_DIR' && ./master/bin/master ..."
    sleep 3

    # Worker tercero
    launch_in_terminal "Worker-1" "cd '$BASE_DIR' && ./worker/bin/worker ..."
}
```
- **Orden específico**: Storage → Master → Worker (dependencias del sistema).
- **Delays controlados**: Pausa entre lanzamientos para permitir inicialización.
- **Terminales separados**: Cada proceso en su propia ventana para monitoreo individual.

#### 4. Ejecución de Queries
```bash
execute_queries() {
    local priorities=(4 3 5 1)

    for i in "${!queries[@]}"; do
        local query="${queries[$i]}"
        local priority="${priorities[$i]}"
        launch_in_terminal "Query-$query" "... query_control ... $priority"
        sleep 1
    done
}
```
- **Prioridades específicas**: FIFO_1(4), FIFO_2(3), FIFO_3(5), FIFO_4(1).
- **Lanzamiento secuencial**: Envía todas las queries con 1 segundo de diferencia.
- **Monitoreo individual**: Cada query en su propia terminal para seguimiento.

#### 5. Fases de Testing
**FASE 1 - FIFO:**
```bash
setup_configs "FIFO"
launch_system
execute_queries "FIFO_1" "FIFO_2" "FIFO_3" "FIFO_4"
```
- **Algoritmo FIFO**: Las queries se ejecutan en orden de llegada.
- **Resultado esperado**: Orden de finalización: FIFO_1, FIFO_2, FIFO_3, FIFO_4.

**FASE 2 - Prioridades+Aging:**
```bash
setup_configs "PRIORIDADES"
launch_system
execute_queries "AGING_1" "AGING_2" "AGING_3" "AGING_4"
```
- **Algoritmo Prioridades**: Las queries se ejecutan por prioridad (menor número = mayor prioridad).
- **Aging activado**: Evita starvation de queries de baja prioridad.
- **Resultado esperado**: Orden de finalización: AGING_4(1), AGING_2(3), AGING_1(4), AGING_3(5).

#### 6. Limpieza del Sistema
```bash
cleanup() {
    pkill -f "storage/bin/storage" 2>/dev/null
    pkill -f "master/bin/master" 2>/dev/null
    pkill -f "worker/bin/worker" 2>/dev/null
    pkill -f "query_control/bin/query_control" 2>/dev/null
}
```
- **Terminación controlada**: Mata todos los procesos relacionados.
- **Supresión de errores**: Usa `/dev/null` para evitar mensajes si el proceso ya terminó.
- **Pausa de seguridad**: Espera 2 segundos para permitir limpieza completa.

---

## Prueba de Memoria Worker: prueba_memoria_worker.sh

### Propósito
Evalúa los algoritmos de reemplazo de páginas LRU y CLOCK-M en los Workers, forzando page faults mediante memoria limitada.

### Funcionamiento Paso a Paso

#### 1. Configuración de Memoria Limitada
```bash
# Worker config con memoria reducida
cat > "$BASE_DIR/worker/worker.config" << EOF
TAM_MEMORIA=48
RETARDO_MEMORIA=250
ALGORITMO_REEMPLAZO=$algorithm
EOF
```
- **Memoria reducida**: 48 bytes para forzar múltiples page faults.
- **Retardo controlado**: 250ms para observar mejor el comportamiento.
- **Algoritmo variable**: Se cambia entre LRU y CLOCK-M.

#### 2. Ejecución Dual
**PARTE 1 - CLOCK-M:**
```bash
setup_configs "CLOCK-M"
launch_system
execute_query "MEMORIA_WORKER"
```
- **Algoritmo CLOCK-M**: Usa bit de referencia para reemplazo circular.
- **Query específica**: MEMORIA_WORKER diseñada para este algoritmo.

**PARTE 2 - LRU:**
```bash
setup_configs "LRU"
launch_system
execute_query "MEMORIA_WORKER_2"
```
- **Algoritmo LRU**: Reemplaza la página menos recientemente usada.
- **Query específica**: MEMORIA_WORKER_2 diseñada para este algoritmo.

#### 3. Forzado de Page Faults
- **Memoria insuficiente**: Con solo 48 bytes, las queries no pueden mantener todas las páginas.
- **Actividad de reemplazo**: Los algoritmos deben decidir qué páginas descartar.
- **Observación**: Los logs muestran el comportamiento de cada algoritmo.

---

## Prueba de Errores: prueba_errores.sh

### Propósito
Valida el manejo correcto de errores del sistema ejecutando queries diseñadas para fallar de maneras específicas.

### Funcionamiento Paso a Paso

#### 1. Queries de Error Específicas
```bash
execute_error_query() {
    local query="$1"
    local expected_error="$2"

    echo "Error esperado: $expected_error"
    launch_in_terminal "Query-$query" "... $query 1"
}
```
- **Prioridad alta**: Usa prioridad 1 para ejecución inmediata.
- **Descripción del error**: Explica qué tipo de error debe producirse.
- **Monitoreo visual**: Permite al usuario observar el error en tiempo real.

#### 2. Tipos de Errores Evaluados
1. **ESCRITURA_ARCHIVO_COMMITED**: Intenta escribir en un archivo ya confirmado.
2. **FILE_EXISTENTE**: Intenta crear un archivo que ya existe.
3. **LECTURA_FUERA_DEL_LIMITE**: Lee más allá del final del archivo.
4. **TAG_EXISTENTE**: Intenta crear un tag que ya existe.

#### 3. Verificación de Estabilidad
- **Sistema persistente**: El sistema debe mantenerse estable tras cada error.
- **Manejo adecuado**: Los errores deben reportarse correctamente sin crash.
- **Recuperación**: El sistema debe poder ejecutar queries subsecuentes.

---

## Prueba de Storage: prueba_storage.sh

### Propósito
Evalúa el filesystem distribuido y la funcionalidad de deduplicación mediante operaciones complejas de archivos.

### Funcionamiento Paso a Paso

#### 1. Configuración Específica de Storage
```bash
# Storage config optimizado
cat > "$BASE_DIR/storage/storage.config" << EOF
FRESH_START=FALSE
PUNTO_MONTAJE=/home/utnso/storage
RETARDO_OPERACION=500
RETARDO_ACCESO_BLOQUE=500
EOF
```
- **Persistencia**: FRESH_START=FALSE para mantener estado entre ejecuciones.
- **Punto de montaje**: Directorio específico para el filesystem.
- **Retardos moderados**: Permiten observar las operaciones.

#### 2. Ejecución en Dos Fases
**PARTE 1 - Operaciones Iniciales:**
```bash
storage_queries=("STORAGE_1" "STORAGE_2" "STORAGE_3" "STORAGE_4")
execute_queries "${storage_queries[@]}"
```
- **Queries concurrentes**: Se lanzan las 4 queries con diferentes prioridades.
- **Prioridades**: STORAGE_1(0), STORAGE_2(2), STORAGE_3(4), STORAGE_4(6).
- **Operaciones variadas**: Creación, escritura, lectura y modificación de archivos.

**PARTE 2 - Query Adicional:**
```bash
execute_query "STORAGE_5" "0"
```
- **Query final**: Operación adicional después del estado establecido.
- **Validación**: Verifica que el filesystem mantiene consistencia.

#### 3. Monitoreo del Filesystem
```bash
show_fs_state() {
    echo "Contenido del punto de montaje:"
    ls -la /home/utnso/storage/
    echo "Tamaño total usado:"
    du -sh /home/utnso/storage/
}
```
- **Estado visible**: Muestra el contenido actual del filesystem.
- **Uso del espacio**: Calcula el espacio ocupado.
- **Deduplicación**: Permite observar si los bloques se reutilizan correctamente.

#### 4. Validaciones Esperadas
- **Consistencia**: Los archivos se mantienen íntegros entre operaciones.
- **Deduplicación**: Bloques idénticos se reutilizan (menor uso de espacio).
- **Operaciones concurrentes**: Múltiples queries no corrompen el filesystem.

---

## Prueba de Estabilidad: prueba_estabilidad.sh

### Propósito
Ejecuta una prueba intensiva con 100 queries concurrentes y Workers dinámicos para validar la estabilidad del sistema bajo carga.

### Funcionamiento Paso a Paso

#### 1. Configuraciones Múltiples de Workers
```bash
# Worker 1 - Configuración LRU rápida
cat > "$BASE_DIR/worker/worker1.config" << EOF
TAM_MEMORIA=128
RETARDO_MEMORIA=100
ALGORITMO_REEMPLAZO=LRU
EOF

# Worker 2 - Configuración CLOCK-M con más memoria
cat > "$BASE_DIR/worker/worker2.config" << EOF
TAM_MEMORIA=256
RETARDO_MEMORIA=50
ALGORITMO_REEMPLAZO=CLOCK-M
EOF
```
- **Configuraciones diversas**: Cada Worker tiene parámetros diferentes.
- **Variedad de algoritmos**: Mix de LRU y CLOCK-M.
- **Diferentes capacidades**: Memoria desde 64 hasta 256 bytes.
- **Retardos variables**: Desde 50ms hasta 175ms.

#### 2. Lanzamiento Masivo de Queries
```bash
launch_multiple_queries() {
    for query in "AGING_1" "AGING_2" "AGING_3" "AGING_4"; do
        for i in $(seq 1 25); do
            (cd "$BASE_DIR" && ./query_control/bin/query_control ... $query 20 > /dev/null 2>&1) &
            sleep 0.1
        done
    done
}
```
- **100 queries total**: 25 instancias de cada AGING query.
- **Ejecución en background**: Sin terminales para evitar saturación visual.
- **Prioridad uniforme**: Todas con prioridad 20 para usar aging.
- **Lanzamiento escalonado**: 0.1s entre queries para evitar congestión.

#### 3. Dinámicas de Workers
**Fase 1 - Workers iniciales:**
```bash
launch_worker "1" "worker1.config"
launch_worker "2" "worker2.config"
```

**Fase 2 - Adición de Workers:**
```bash
wait_with_countdown 45 "Esperando antes de agregar Workers 3 y 4..."
launch_worker "3" "worker3.config"
launch_worker "4" "worker4.config"
```

**Fase 3 - Rotación de Workers:**
```bash
kill_worker "1"
kill_worker "2"
launch_worker "5" "worker5.config"
launch_worker "6" "worker6.config"
```

#### 4. Monitoreo Continuo
```bash
show_system_stats() {
    local worker_count=$(pgrep -f "worker/bin/worker" | wc -l)
    local query_count=$(pgrep -f "query_control/bin/query_control" | wc -l)
    echo "Workers: $worker_count"
    echo "Queries activas: $query_count"
    free -h | head -2
}
```
- **Conteo de procesos**: Verifica Workers y queries activos.
- **Uso de memoria**: Monitorea consumo de RAM del sistema.
- **Actualizaciones periódicas**: Muestra el estado cada 30-60 segundos.

#### 5. Monitoreo de Finalización
```bash
while true; do
    query_count=$(pgrep -f "query_control/bin/query_control" | wc -l)
    echo -ne "\rQueries restantes: $query_count"

    if [ "$query_count" -eq 0 ]; then
        echo "¡Todas las queries han finalizado!"
        break
    fi
    sleep 5
done
```
- **Polling continuo**: Verifica cada 5 segundos las queries restantes.
- **Contador visual**: Muestra progreso en tiempo real.
- **Detección automática**: Termina cuando no quedan queries activas.

#### 6. Validaciones de Estabilidad
- **No esperas activas**: El sistema no debe entrar en loops infinitos.
- **No memory leaks**: La memoria debe liberarse correctamente.
- **No terminación abrupta**: Los procesos no deben crashear.
- **Manejo de conexiones**: Los Workers deben conectarse/desconectarse limpiamente.
- **Procesamiento completo**: Las 100 queries deben procesarse exitosamente.

---

## Arquitectura Común

### Detección de Terminal
Todos los scripts implementan detección automática de terminal:
```bash
if command -v gnome-terminal >/dev/null 2>&1; then
    TERMINAL="gnome-terminal"
elif command -v xterm >/dev/null 2>&1; then
    TERMINAL="xterm"
elif command -v konsole >/dev/null 2>&1; then
    TERMINAL="konsole"
```

### Función de Lanzamiento Universal
```bash
launch_in_terminal() {
    local title="$1"
    local command="$2"
    case $TERMINAL in
        "gnome-terminal")
            gnome-terminal --title="$title" -- bash -c "$command; echo 'Presiona Enter para cerrar...'; read" &
            ;;
        # ... otros casos
    esac
}
```

### Generación Automática de Configuraciones
Todos los scripts generan archivos `.config` dinámicamente:
- **Master**: Algoritmo de planificación y timing de aging
- **Storage**: Configuración del filesystem y retardos
- **Worker**: Memoria, algoritmo de reemplazo y retardos
- **Query Control**: Conexión al Master
- **Superblock**: Configuración del filesystem

### Manejo de Procesos
- **Lanzamiento ordenado**: Storage → Master → Workers
- **Terminación controlada**: `pkill` con patrones específicos
- **Sincronización**: Delays entre lanzamientos y confirmaciones del usuario

---

## Resolución de Problemas

### Error: "No se encontró terminal gráfico"
**Causa**: Sistema sin entorno gráfico o terminales no instalados.
**Solución**:
```bash
# En Ubuntu/Debian:
sudo apt install xterm

# En sistemas headless, modificar scripts para usar terminal actual
```

### Error: "Falta binario"
**Causa**: Sistema no compilado o compilación fallida.
**Solución**:
```bash
# Compilar manualmente
./build.sh

# O usar opción 7 del menú principal
```

### Error: "Cannot create/open log file: No such file or directory"
**Causa**: Directorios de logs no existen.
**Solución**: Los scripts ahora crean automáticamente todos los directorios necesarios:
```bash
# Si ejecutas manualmente, crear estos directorios:
mkdir -p master/logs storage/logs worker/logs query_control/logs
mkdir -p worker_pruebas_catedra
mkdir -p /home/utnso/storage
```

### Error: "No se encontró pruebas_catedra"
**Causa**: Directorio de queries oficiales no clonado.
**Solución**:
```bash
git clone https://github.com/sisoputnfrba/master-of-files-pruebas.git pruebas_catedra
```

### Queries no responden
**Causa**: Puertos ocupados o configuración incorrecta.
**Solución**:
```bash
# Verificar puertos en uso
netstat -tlnp | grep :9001
netstat -tlnp | grep :9002

# Terminar procesos conflictivos
pkill -f master
pkill -f storage
```

### Filesystem no encontrado
**Causa**: Permisos o directorio inexistente.
**Solución**:
```bash
# Crear directorio y dar permisos
mkdir -p /home/utnso/storage
chmod 755 /home/utnso/storage
```

### Memory leaks en prueba de estabilidad
**Causa**: Posible bug en el código del TP.
**Diagnóstico**:
```bash
# Monitorear memoria antes y después
free -h

# Usar valgrind para debugging detallado
valgrind --leak-check=full ./master/bin/master master/master.config
```

### Terminales no se cierran
**Causa**: Procesos zombie o comandos bloqueantes.
**Solución**:
```bash
# Forzar terminación
pkill -f gnome-terminal
pkill -f xterm

# Limpiar procesos zombie
ps aux | grep defunct
```

---

## Notas Importantes

1. **Orden de ejecución**: Siempre Storage → Master → Workers → Queries
2. **Dependencias**: Verificar que `pruebas_catedra/` existe y contiene todas las queries
3. **Permisos**: Los scripts necesitan permisos de ejecución (`chmod +x`)
4. **Recursos**: La prueba de estabilidad consume muchos recursos del sistema
5. **Logs**: Revisar los archivos `.log` generados para debugging detallado
6. **Cleanup**: Siempre ejecutar cleanup entre pruebas para evitar conflictos

Esta documentación cubre el funcionamiento completo de todos los scripts de pruebas, proporcionando la información necesaria para entender, ejecutar y debuggear cada componente del sistema de testing automatizado.
