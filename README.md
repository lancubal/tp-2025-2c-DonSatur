# Master of Files - Sistema Distribuido de Procesamiento de Queries
**TP Sistemas Operativos 2025 2C - Grupo DonSatur**

---

## TODOs y Pendientes

### Críticos
- [ ] **Desalojo de Workers con Locks**: ¿Qué sucede cuando se desaloja un worker que está bloqueado esperando un lock?
- [ ] **Mejorar el Sistema de Locks**
### Importantes
- [ ] **Validación de Resultados**
- [ ] **Warnings de Compilación**: Resolver warnings en storage_errors.c (typedef no utilizado) y worker_struct.c (función no utilizada).
- [ ] **Error Handshake Worker**: Resolver error "Código de operación desconocido: 213" durante el handshake Worker-Storage.
- [ ] **Pruebas Oficiales**: Validar cuando la cátedra publique las pruebas oficiales.

---

## Arquitectura del Sistema

El sistema implementa una plataforma distribuida para procesamiento de queries sobre archivos con las siguientes características:

### Componentes Principales
```
Query Control ←→ Master ←→ Worker ←→ Storage
      ↑                      ↑         ↑
   Consultas              Ejecución   FileSystem
                         + Memoria    + Locks
```

### Flujo de Ejecución
1. **Query Control** envía consulta al **Master** con prioridad
2. **Master** planifica y asigna consulta a **Worker** disponible
3. **Worker** ejecuta instrucciones, accede a **Storage** y gestiona memoria interna
4. **Storage** maneja filesystem distribuido con deduplicación y concurrencia
5. **Worker** retorna resultados al **Master**, que los envía al **Query Control**

---

## Compilación y Ejecución

### Compilación
```bash
# Compilar todo el sistema
./build.sh

# O compilar módulos individuales
cd master && make
cd storage && make
cd worker && make
cd query_control && make
```

### Orden de Ejecución
**Crítico**: Master → Storage → Worker → Query Control

```bash
# Terminal 1: Master
cd master && ./bin/master master.config

# Terminal 2: Storage
cd storage && ./bin/storage storage.config

# Terminal 3: Worker
cd worker && ./bin/worker worker.config WORKER_01

# Terminal 4: Query Control
cd query_control && ./bin/query_control query.config query_usuarios.txt 1
```

### Scripts Automatizados
```bash
# Ejecutar sistema completo
./launch_all.sh

# Ejecutar query individual
./launch_single.sh test_query.txt 1

# Ejecutar queries concurrentes
./launch_dual.sh query_A.txt query_B.txt 1 2

# Tests de concurrencia
./test_concurrent_locks.sh
./test_basic_locks.sh

# Limpieza
./clear_logs.sh
```

---

## Estructura del Proyecto

### Módulos Principales
```
tp-2025-2c-DonSatur/
├── master/              # Planificador de queries
├── storage/             # Sistema de archivos distribuido
├── worker/              # Ejecutor de queries + memoria
├── query_control/       # Interfaz cliente
├── utils/               # Bibliotecas compartidas
└── *.sh                # Scripts de automatización
```

### Archivos Clave por Módulo

#### Utils (`/utils/src/utils/`)
- **`codigos.h/c`**: Definición de códigos de operación del protocolo
- **`module_tads.h/c`**: Estructuras compartidas y serialización
- **`sockets/`**: Implementación de comunicación por sockets

#### Master (`/master/src/`)
- **`main.c`**: Punto de entrada y configuración
- **`master_conexion.c`**: Gestión de conexiones Query Control/Worker
- **`planificador.c`**: Algoritmos FIFO y Prioridades con desalojo
- **`master_config.c`**: Carga de configuración

#### Storage (`/storage/src/`)
- **`main.c`**: Inicialización del filesystem
- **`storage_conexion.c`**: **Manejo de conexiones y sistema de locks**
- **`storage_filesystem.c`**: Operaciones del filesystem (CREATE, READ, WRITE, etc.)
- **`storage_utils.c`**: Utilidades (bitmap, hash index, metadata)

#### Worker (`/worker/src/`)
- **`main.c`**: Conexión a Master y Storage
- **`ciclo_de_instruccion.c`**: **Intérprete de queries y locks automáticos**
- **`worker_memoria.c`**: Gestión de memoria interna y paginación
- **`worker_conexion.c`**: Comunicación con Master/Storage

---

## Módulo Query Control

### Funcionalidad
Cliente que envía queries al Master y recibe resultados de lectura.

### Parámetros de Ejecución
```bash
./bin/query_control [config_file] [query_file] [priority]
```

### Configuración (`query.config`)
```ini
IP_MASTER=127.0.0.1
PUERTO_MASTER=9001
LOG_LEVEL=INFO
```

### Logs Obligatorios
```
## Conexión al Master exitosa. IP: <ip>, Puerto: <puerto>
## Solicitud de ejecución de Query: <archivo_query>, prioridad: <prioridad>
## Lectura realizada: File <File:Tag>, contenido: <CONTENIDO>
## Query Finalizada - <MOTIVO>
```

---

## Módulo Master

### Funcionalidad
Planificador central que gestiona queries de Query Controls y Workers.

### Características Implementadas
- **Algoritmos**: FIFO y Prioridades con desalojo
- **Aging**: Reducción automática de números de prioridad
- **Multiprocesamiento**: Soporte para múltiples Workers concurrentes
- **Gestión de conexiones**: Manejo de desconexiones de Query Controls y Workers

### Parámetros de Ejecución
```bash
./bin/master [config_file]
```

### Configuración (`master.config`)
```ini
PUERTO_ESCUCHA=9001
ALGORITMO_PLANIFICACION=PRIORIDADES  # FIFO | PRIORIDADES
TIEMPO_AGING=2500                    # ms, 0 = sin aging
LOG_LEVEL=INFO
```

### Estados de Query
- **READY**: En cola de planificación
- **EXEC**: Ejecutándose en Worker
- **EXIT**: Finalizada o cancelada

### Flujo de Planificación
```
Query Control → QUERY_HANDSHAKE → Master
                                    ↓
                           Query en READY state
                                    ↓
                          sem_post(queries_pendientes)
                                    ↓
Hilo Planificador ← sem_wait(queries_pendientes)
                                    ↓
                          sem_wait(workers_disponibles)
                                    ↓
                     Asignar Query → Worker (EXEC state)
                                    ↓
Worker procesa y envía WORKER_FINISHED
                                    ↓
                    Query → EXIT + Worker disponible
                                    ↓
                      sem_post(workers_disponibles)
```

### Algoritmo de Prioridades con Desalojo
1. Query llega → se coloca en READY con timestamp actual
2. Planificador evalúa:
   - ¿Hay workers disponibles? → Asignar directamente
   - ¿Query tiene mayor prioridad que alguna ejecutando? → Desalojar
3. Aging corre en paralelo reduciendo prioridades cada intervalo
4. Cuando worker termina → Query pasa a EXIT, worker queda disponible

### Logs Obligatorios
```
## Se conecta un Query Control para ejecutar la Query <PATH> con prioridad <PRIORIDAD> - Id asignado: <ID>. Nivel multiprocesamiento <CANTIDAD>
## Se conecta el Worker <WORKER_ID> - Cantidad total de Workers: <CANTIDAD>
## Se envía la Query <QUERY_ID> (<PRIORIDAD>) al Worker <WORKER_ID>
## Se desaloja la Query <QUERY_ID> (<PRIORIDAD>) del Worker <WORKER_ID> - Motivo: <DESCONEXION/PRIORIDAD>
##<QUERY_ID> Cambio de prioridad: <ANTERIOR> - <NUEVA>
```

---

## Módulo Worker

### Funcionalidad
Ejecutor de queries con memoria interna paginada y comunicación con Storage.

### Características Implementadas
- **Query Interpreter**: Parsing y ejecución de todas las instrucciones
- **Memoria Interna**: Paginación simple a demanda con LRU/CLOCK-M
- **Locks Automáticos**: Sistema de locks automático por File:Tag con semáforos
- **Algoritmos de Reemplazo**: LRU y CLOCK-M para páginas

### Parámetros de Ejecución
```bash
./bin/worker [config_file] [worker_id]
```

### Configuración (`worker.config`)
```ini
IP_MASTER=127.0.0.1
PUERTO_MASTER=9001
IP_STORAGE=127.0.0.1
PUERTO_STORAGE=9002
TAM_MEMORIA=4096                    # bytes
RETARDO_MEMORIA=1500               # ms
ALGORITMO_REEMPLAZO=LRU            # LRU | CLOCK-M
PATH_QUERIES=/home/utnso/queries
LOG_LEVEL=INFO
```

### Instrucciones Soportadas

#### Operaciones Básicas
```bash
CREATE <ARCHIVO>:<TAG>                    # Crear File:Tag
TRUNCATE <ARCHIVO>:<TAG> <TAMAÑO>         # Cambiar tamaño
WRITE <ARCHIVO>:<TAG> <DIR> <CONTENIDO>   # Escribir datos
READ <ARCHIVO>:<TAG> <DIR> <TAMAÑO>       # Leer datos
```

#### Operaciones Avanzadas
```bash
TAG <ARCHIVO_ORIGEN>:<TAG> <ARCHIVO_DESTINO>:<TAG>  # Copiar tag
COMMIT <ARCHIVO>:<TAG>                               # Confirmar cambios
FLUSH <ARCHIVO>:<TAG>                               # Persistir en Storage
DELETE <ARCHIVO>:<TAG>                              # Eliminar tag
END                                                 # Finalizar query
```

### Sistema de Locks Automático

#### Funcionamiento
- **Automático**: Se adquiere lock antes de cualquier operación sobre File:Tag
- **Semáforos**: Bloqueo por `sem_wait()` hasta que el lock esté disponible
- **FIFO**: Transferencia de locks en orden de llegada

#### Flujo de Lock
```c
// Antes de cada operación
if (!posee_lock(file, tag)) {
    solicitar_lock_automatico(file, tag);  // Puede bloquear con semáforos
}
ejecutar_operacion(file, tag);

// Al finalizar query o cambiar File:Tag
liberar_locks_automaticamente();
```

#### Implementación con Semáforos
```c
// En Storage
typedef struct {
    char* archivo;
    char* tag;
    int owner_query_id;
    bool is_locked;
    t_list* waiters;           // Cola FIFO de waiters
    sem_t wait_semaphore;      // Semáforo para bloqueo
} t_filetag_lock;

// Adquirir lock
bool adquirir_lock() {
    if (ya_poseido) return true;
    if (disponible) { asignar_lock(); return true; }

    // Agregar a waiters y bloquear
    agregar_waiter();
    sem_wait(&lock->wait_semaphore);  // BLOQUEA hasta transferencia
    return true;  // Al despertar, lock ya fue transferido
}

// Liberar lock
void liberar_lock() {
    if (waiters_empty) { marcar_disponible(); return; }

    // Transferir directamente al siguiente waiter
    next_waiter = pop_waiter();
    lock->owner = next_waiter->query_id;
    sem_post(&lock->wait_semaphore);  // Despertar siguiente
}
```

### Memoria Interna

#### Características
- **Paginación Simple**: Páginas del tamaño de bloque del Storage (configurable)
- **A Demanda**: Carga páginas solo cuando se necesitan
- **Tabla de páginas por File:Tag**: Gestión independiente por archivo
- **Algoritmos de reemplazo**: LRU (Least Recently Used) y CLOCK-M

#### Flujo de Acceso a Memoria
```
Acceso a dirección lógica
         ↓
¿Página presente en memoria?
         ↓
    NO: Page Fault
         ↓
¿Hay marcos libres?
         ↓
NO: Algoritmo de reemplazo
         ↓
Solicitar página al Storage
         ↓
Cargar en marco asignado
         ↓
Actualizar tabla de páginas
```

### Logs Obligatorios
```
## Query <ID>: Se recibe la Query. El path de operaciones es: <PATH>
## Query <ID>: FETCH - Program Counter: <PC> - <INSTRUCCIÓN>
## Query <ID>: - Instrucción realizada: <INSTRUCCIÓN>
Query <ID>: Acción: <LEER/ESCRIBIR> - Dirección Física: <DIR> - Valor: <VALOR>
Query <ID>: Se asigna el Marco: <MARCO> a la Página: <PAGINA> perteneciente al - File: <FILE> - Tag: <TAG>
## Query <ID>: Se reemplaza la página <File1:Tag1>/<NUM_PAG1> por la <File2:Tag2><NUM_PAG2>
```

---

## Módulo Storage

### Funcionalidad
Sistema de archivos distribuido con deduplicación, copy-on-write y control de concurrencia.

### Características Implementadas
- **Filesystem Completo**: Estructura de directorios, metadata, bitmap
- **Deduplicación**: Eliminación automática de bloques duplicados con MD5
- **Copy-on-Write**: Copias eficientes solo cuando se modifican datos
- **Control de Concurrencia**: Sistema de locks por File:Tag con semáforos
- **Persistencia**: Datos guardados en bloques físicos en disco

### Parámetros de Ejecución
```bash
./bin/storage [config_file]
```

### Configuración (`storage.config`)
```ini
PUERTO_ESCUCHA=9002
FRESH_START=FALSE                    # true = formatear, false = usar existente
PUNTO_MONTAJE=/home/utnso/storage
RETARDO_OPERACION=8000               # ms por operación
RETARDO_ACCESO_BLOQUE=4000          # ms por bloque
LOG_LEVEL=INFO
```

### Prerequisitos del Storage
```bash
# PARA QUE FUNCIONE EL MODULO STORAGE TIENE QUE EXISTIR:
# 1. El directorio de montaje
mkdir -p /home/utnso/storage

# 2. El archivo superblock.config (se crea automáticamente en primera ejecución con FRESH_START=TRUE)
# Si no existe, usar FRESH_START=TRUE para inicializar el filesystem
```

**Nota**: El tamaño de bloque se configura automáticamente en el archivo `superblock.config` durante la inicialización del filesystem. Este valor determina el tamaño de todos los bloques físicos del sistema.

**IMPORTANTE**: Para que funcione el módulo Storage tiene que existir el directorio de montaje y el archivo `superblock.config`.

### Arquitectura del Filesystem

#### Conceptos Fundamentales
- **File:Tag**: Unidad básica. Un archivo puede tener múltiples tags (versiones/variantes)
- **Bloques Lógicos**: Vista abstracta desde perspectiva del usuario
- **Bloques Físicos**: Archivos reales en disco (tamaño configurable en superblock)
- **Hard Links**: Enlaces que conectan bloques lógicos con físicos
- **Estados**: WORK_IN_PROGRESS (modificable) y COMMITED (solo lectura)

#### Estructuras de Datos Principales
```c
// Metadata de un File:Tag
typedef struct {
    int tamaño;                 // Tamaño lógico en bytes
    tag_estado_t estado;        // WORK_IN_PROGRESS o COMMITED
    t_list* blocks;             // Lista de bloques físicos asignados
} tag_metadata_t;

// Superblock del filesystem
typedef struct {
    int fs_size;        // Tamaño total del FS
    int block_size;     // Tamaño configurable por bloque
    int total_blocks;   // Número total de bloques
} superblock_t;

// Control de concurrencia
typedef struct {
    char* archivo;
    char* tag;
    int owner_query_id;
    bool is_locked;
    t_list* waiters;           // Cola FIFO
    sem_t wait_semaphore;      // Semáforo de bloqueo
} t_filetag_lock;
```

### Operaciones del Storage

#### 1. CREATE
```bash
Formato: CREATE archivo1:tag1
Propósito: Crea nuevo File:Tag en estado WORK_IN_PROGRESS
Estructura: Directorios + metadata inicial (tamaño 0)
```

#### 2. TRUNCATE
```bash
Formato: TRUNCATE archivo1:tag1 256
Propósito: Cambia tamaño del File:Tag
Funcionamiento: Asigna/libera bloques según tamaño
Restricción: Solo WORK_IN_PROGRESS
```

#### 3. WRITE (por bloques)
```bash
Formato: WRITE archivo1:tag1 bloque_0 "datos_del_bloque"
Propósito: Escribe un bloque completo
Copy-on-Write: Copia bloque si tiene múltiples referencias
Tamaño: Siempre BLOCK_SIZE (configurado en superblock)
```

#### 4. READ (por bloques)
```bash
Formato: READ archivo1:tag1 bloque_0
Propósito: Lee bloque completo
Retorno: Siempre BLOCK_SIZE bytes (configurado en superblock)
Acceso: Funciona en cualquier estado
```

#### 5. TAG (copia)
```bash
Formato: TAG archivo1:tag1 archivo2:tag1
Propósito: Copia File:Tag existente
Eficiencia: Crea hard links (sin duplicar datos)
Estado destino: WORK_IN_PROGRESS
```

#### 6. COMMIT
```bash
Formato: COMMIT archivo1:tag1
Propósito: Marca como COMMITED (solo lectura)
Deduplicación: Elimina bloques duplicados vía MD5
Optimización: Reduce espacio en disco
```

#### 7. DELETE
```bash
Formato: DELETE archivo1:tag1
Propósito: Elimina File:Tag completamente
Liberación: Libera bloques sin más referencias
Cleanup: Elimina metadata y directorios
```

### Estructura en Disco
```
{MOUNT_DIR}/
├── superblock.config          # Config del filesystem
├── bitmap.bin                 # Bitmap de bloques libres/ocupados
├── blocks_hash_index.config   # Índice MD5 para deduplicación
├── physical_blocks/           # Bloques físicos (tamaño definido en superblock)
│   ├── block0000.dat         # Bloque 0
│   ├── block0001.dat         # Bloque 1
│   └── ...
└── files/                     # Estructura lógica
    └── archivo1/              # Directorio del archivo
        ├── tag1/              # Directorio del tag
        │   ├── metadata.config
        │   └── logical_blocks/
        │       ├── 000000.dat # Hard link a bloque físico
        │       └── 000001.dat # Hard link a bloque físico
        └── tag2/              # Otro tag del mismo archivo
```

### Flujos de Operación Detallados

#### Flujo CREATE → TRUNCATE → WRITE → READ → COMMIT
```
1. CREATE archivo1:tag1
   └── Crea /files/archivo1/tag1/metadata.config (tamaño: 0, estado: WORK_IN_PROGRESS)

2. TRUNCATE archivo1:tag1 256
   └── Calcula: 256 ÷ BLOCK_SIZE = bloques necesarios
   └── Asigna bloques físicos libres del bitmap
   └── Crea hard links: logical_blocks/000000.dat → physical_blocks/block0003.dat
                       logical_blocks/000001.dat → physical_blocks/block0007.dat
   └── Actualiza metadata: tamaño=256, blocks=[3,7]

3. WRITE archivo1:tag1 0 "datos_del_bloque_0..."
   └── Convierte: bloque lógico 0 → bloque físico 3
   └── Verifica referencias del bloque 3 (copy-on-write)
   └── Escribe datos en physical_blocks/block0003.dat
   └── Log: "##query_id - archivo1:tag1 Bloque lógico escrito: 0"

4. READ archivo1:tag1 0
   └── Lee desde physical_blocks/block0003.dat
   └── Retorna exactamente BLOCK_SIZE bytes
   └── Log: "##query_id - archivo1:tag1 Bloque lógico leído: 0"

5. COMMIT archivo1:tag1
   └── Cambia metadata: estado=COMMITED
   └── Para cada bloque: calcula MD5, busca duplicados, deduplica
   └── Agrega hashes al índice para futuras deduplicaciones
   └── Tag ahora es solo lectura permanentemente
```

#### Flujo de Deduplicación (durante COMMIT)
```
COMMIT archivo1:tag1 con bloques [3, 7]
│
├── Bloque físico 3:
│   ├── Calcula MD5: "a1b2c3d4..."
│   ├── Busca en blocks_hash_index.config
│   ├── Si existe bloque con mismo hash:
│   │   ├── Elimina hard link: logical_blocks/000000.dat
│   │   ├── Crea nuevo hard link al bloque existente
│   │   ├── Marca bloque 3 como libre en bitmap
│   │   └── Log: "##query_id - Bloque deduplicado - Hash: a1b2c3d4"
│   └── Si no existe:
│       └── Agrega "a1b2c3d4=block0003" al índice
│
└── Bloque físico 7: (mismo proceso)
```

#### Flujo Copy-on-Write (durante WRITE)
```
WRITE archivo1:tag1 0 "nuevos_datos"
│
├── Busca bloque físico del lógico 0 → bloque físico 3
├── Cuenta referencias al bloque 3 usando stat() → nlink
├── Si nlink > 1 (compartido):
│   ├── Busca bloque libre en bitmap → bloque físico 15
│   ├── Copia contenido: block0003.dat → block0015.dat
│   ├── Elimina hard link: logical_blocks/000000.dat
│   ├── Crea nuevo hard link: 000000.dat → block0015.dat
│   ├── Actualiza metadata: blocks=[15,7] (cambió 3→15)
│   ├── Escribe nuevos datos en block0015.dat
│   └── Log: "Se eliminó hard link 0→3, se agregó 0→15"
└── Si nlink == 1 (exclusivo):
    └── Escribe directamente en block0003.dat
```

### Sistema de Concurrencia con Semáforos

#### Implementación
```c
// Estructura de lock por File:Tag
typedef struct {
    char* archivo;             // "archivo1"
    char* tag;                 // "tag1"
    int owner_query_id;        // ID de query propietaria
    bool is_locked;            // Estado del lock
    time_t lock_time;          // Timestamp de adquisición
    t_list* waiters;           // Cola FIFO de waiters
    sem_t wait_semaphore;      // Semáforo (inicializado con 0)
} t_filetag_lock;

// Worker esperando
typedef struct {
    int query_id;              // ID de query esperando
    int worker_id;             // ID del worker
    int client_socket;         // Socket para respuesta
    time_t wait_start_time;    // Timestamp de inicio de espera
} t_lock_waiter;
```

#### Flujo de Adquisición de Lock
```
Worker solicita lock para "archivo1:tag1" query_2
│
├── ¿Existe lock para "archivo1:tag1"?
│   │
│   ├── NO: Crear nuevo lock
│   │   ├── owner_query_id = 2
│   │   ├── is_locked = true
│   │   ├── sem_init(&wait_semaphore, 0, 0)
│   │   ├── Enviar STORAGE_LOCK_ACQUIRED
│   │   └── Log: "Lock adquirido para archivo1:tag1 por query 2"
│   │
│   └── SÍ: ¿Owner es query_2?
│       │
│       ├── SÍ: Ya posee el lock
│       │   ├── Enviar STORAGE_LOCK_ACQUIRED
│       │   └── Log: "Query 2 ya posee lock"
│       │
│       └── NO: Lock ocupado por otra query
│           ├── Crear t_lock_waiter para query_2
│           ├── Agregar a lock->waiters (cola FIFO)
│           ├── Log: "Query 2 esperando lock (poseído por query_X)"
│           ├── pthread_mutex_unlock(&locks_mutex)
│           ├── sem_wait(&lock->wait_semaphore)  ← BLOQUEA AQUÍ
│           ├── Log: "Query 2 despertó, ahora posee lock"
│           └── Enviar STORAGE_LOCK_ACQUIRED
```

#### Flujo de Liberación de Lock
```
Query_1 libera lock "archivo1:tag1"
│
├── ¿Hay waiters en la cola?
│   │
│   ├── NO: Marcar lock como disponible
│   │   ├── is_locked = false
│   │   └── Log: "Lock liberado, sin waiters"
│   │
│   └── SÍ: Transferir directamente
│       ├── next_waiter = list_remove(waiters, 0)  // FIFO
│       ├── lock->owner_query_id = next_waiter->query_id
│       ├── Log: "Transfiriendo lock de query_1 a query_2"
│       ├── sem_post(&lock->wait_semaphore)  ← DESPIERTA AL WAITER
│       └── Worker de query_2 continúa ejecución automáticamente
```

### Logs Obligatorios
```
##Se conecta el Worker <WORKER_ID> - Cantidad de Workers: <CANTIDAD>
##<QUERY_ID> - File Creado <ARCHIVO>:<TAG>
##<QUERY_ID> - File Truncado <ARCHIVO>:<TAG> - Tamaño: <TAMAÑO>
##<QUERY_ID> - Bloque Lógico Leído <ARCHIVO>:<TAG> - Número de Bloque: <BLOQUE>
##<QUERY_ID> - Bloque Lógico Escrito <ARCHIVO>:<TAG> - Número de Bloque: <BLOQUE>
##<QUERY_ID> - Bloque Físico Reservado - Número de Bloque: <BLOQUE>
##<QUERY_ID> - <ARCHIVO>:<TAG> Se agregó el hard link del bloque lógico <L> al bloque físico <F>
##<QUERY_ID> - <ARCHIVO>:<TAG> Bloque Lógico <L> se reasigna de <F1> a <F2>
```

---

## Testing y Validación

### Scripts de Testing Disponibles

#### Tests Básicos
```bash
# Test básico de locks
./test_basic_locks.sh

# Test de operaciones básicas
./test_handshake.sh

# Test de queries individuales
./launch_single.sh test_query.txt 1
```

#### Tests de Concurrencia
```bash
# Test principal de concurrencia (3 queries simultáneas)
./test_concurrent_locks.sh

# Test de desalojo simple
./test_desalojo_simple.sh

# Test de desalojo con nuevas queries
./test_desalojo_nuevas_queries.sh
```

### Queries de Ejemplo

#### Queries Básicas
- **`test_query.txt`**: Query simple para testing básico
- **`query_usuarios.txt`**: Operaciones con usuarios
- **`query_productos.txt`**: Gestión de productos
- **`query_ventas.txt`**: Procesamiento de ventas

#### Queries de Testing de Concurrencia
- **`query_lock_test_A.txt`**: Query A para test de locks concurrentes
- **`query_lock_test_B.txt`**: Query B para test de locks concurrentes
- **`query_lock_test_C.txt`**: Query C para test de locks concurrentes

#### Queries de Performance
- **`query_stress.txt`**: Query de stress testing
- **`query_read_intensive.txt`**: Operaciones intensivas de lectura
- **`query_write_intensive.txt`**: Operaciones intensivas de escritura

#### Queries de Prioridades
- **`query_alta_prioridad.txt`**: Query con prioridad 0
- **`query_media_prioridad.txt`**: Query con prioridad 5
- **`query_baja_prioridad.txt`**: Query con prioridad 10

### Formato de Query
```bash
# Ejemplo de archivo de query
CREATE MATERIAS:BASE
TRUNCATE MATERIAS:BASE 1024
WRITE MATERIAS:BASE 0 SISTEMAS_OPERATIVOS
FLUSH MATERIAS:BASE
COMMIT MATERIAS:BASE
READ MATERIAS:BASE 0 8
TAG MATERIAS:BASE MATERIAS:V2
DELETE MATERIAS:BASE
WRITE MATERIAS:V2 0 SISTEMAS_OPERATIVOS_2
COMMIT MATERIAS:V2
END
```

---

## Monitoreo y Debugging

### Archivos de Log Generados
- **`master.log`**: Logs del planificador
- **`storage.log`**: Logs del filesystem y locks
- **`worker_1.log`**, **`worker_2.log`**: Logs de workers individuales
- **`query_control_<nombre_query>.log`**: Logs de las queries

### Configuración de Logging

#### Cambiar Nivel de Log
```bash
# Cambiar a DEBUG para más detalle
./log_level.sh DEBUG

# Cambiar a INFO para logs normales
./log_level.sh INFO

# Cambiar a ERROR para solo errores
./log_level.sh ERROR
```

#### Limpiar Logs
```bash
# Limpiar todos los logs
./clear_logs.sh

# Limpiar logs específicos
rm -f *.log
```

---

## Versionado y Entregas

### Checkpoints de Control
Para cada checkpoint, crear tag en el repositorio:

```bash
# Checkpoint 1: Conexión inicial
git tag -a checkpoint-1 -m "Checkpoint 1 - Conexiones básicas"
git push origin checkpoint-1

# Checkpoint 2: Ejecución básica
git tag -a checkpoint-2 -m "Checkpoint 2 - FIFO y operaciones básicas"
git push origin checkpoint-2

# Checkpoint 3: Comenzando a persistir
git tag -a checkpoint-3 -m "Checkpoint 3 - Storage completo sin deduplicación"
git push origin checkpoint-3
```

### Entrega Final
```bash
# Entrega final con todas las funcionalidades
git tag -a entrega-final -m "Entrega Final - Sistema completo"
git push origin entrega-final
```

### Verificación antes de Entrega
```bash
# Compilación limpia
./clear_logs.sh && ./build.sh

# Test básico
./test_handshake.sh
./test_basic_locks.sh

# Test de concurrencia
./test_concurrent_locks.sh

# Verificar logs sin errores críticos
grep -E "(ERROR|FAULT|SEGMENTATION)" *.log || echo "No hay errores críticos"
```

---

---

**Desarrollado por**: Grupo DonSatur - Sistemas Operativos UTN FRBA 2025
