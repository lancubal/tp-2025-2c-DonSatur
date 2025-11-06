# TP Sistemas Operativos 2025 2C DonSatur

## Compilación y ejecución

Cada módulo del proyecto se compila de forma independiente a través de un
archivo `makefile`. Para compilar un módulo, es necesario ejecutar el comando
`make` desde la carpeta correspondiente. (/master, /storage, /worker y /query_control)

El ejecutable resultante de la compilación se guardará en la carpeta `bin` del
módulo.

### Orden de ejecucion
Master -> Storage -> Worker -> Query

Ejemplo de ejecucion (En terminales separadas)
```sh
cd master
make
./bin/master
```

```sh
cd storage
make
./bin/storage
```

```sh
cd worker
make
bin/worker worker.config WORKER_01
```

```sh
cd query_control
make
bin/query_control query.config unaQuery 0
```

## Scripts utiles
### Compilar todo
./build.sh

### Ejecutar el sistema
./launch_all.sh

./launch_single.sh test_query.txt 1

./launch_dual.sh test_query.txt query_usuarios.txt 1 2

### Limpiar logs
./clear_logs.sh


## Archivos importantes

*_config: Se encargan de la carga de los archivos de configuracion de los modulos

*_conexion: Se encargan de iniciar y conectar los servidores e interpretar las peticiones entre modulos

### Utils
codigos: Definen los codigos de operacion usados en las peticiones

module_tads: Definen las estructuras que seran usadas por multiples modulos, entre ellas las estructuas usadas en las peticiones y sus funciones de serializacion necesarias para enviarlas en paquetes.

## Módulo STORAGE

El módulo Storage implementa un filesystem distribuido con deduplicación y copy-on-write.
### Arquitectura del Filesystem

#### Conceptos Fundamentales
- **File:Tag**: Unidad básica de almacenamiento. Un archivo puede tener múltiples tags (versiones/variantes)
- **Bloques Lógicos**: Vista abstracta de los datos desde la perspectiva del usuario
- **Bloques Físicos**: Archivos reales en disco que almacenan los datos
- **Hard Links**: Enlaces que conectan bloques lógicos con bloques físicos
- **Deduplicación**: Eliminación automática de datos duplicados usando hashes MD5
- **Copy-on-Write**: Creación de copias solo cuando se modifican datos compartidos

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
    int fs_size;        // Tamaño total del FS en bytes
    int block_size;     // Tamaño de cada bloque (128 bytes)
    int total_blocks;   // Número total de bloques
} superblock_t;

// Índice de hash para deduplicación
typedef struct {
    t_dictionary* hash_to_block;    // hash MD5 -> número de bloque
    t_dictionary* block_to_hash;    // número de bloque -> hash MD5
} hash_index_t;
```

### Operaciones Principales

#### 1. CREATE
- **Propósito**: Crea un nuevo File:Tag
- **Estado inicial**: WORK_IN_PROGRESS
- **Estructura**: Crea directorios y metadata inicial
```bash
Ejemplo: CREATE archivo1:tag1
```

#### 2. TRUNCATE
- **Propósito**: Cambia el tamaño de un File:Tag
- **Funcionamiento**: Asigna o libera bloques según sea necesario
- **Restricción**: Solo File:Tags en WORK_IN_PROGRESS
```bash
Ejemplo: TRUNCATE archivo1:tag1 256
```

#### 3. WRITE (por bloques)
- **Propósito**: Escribe un bloque completo de datos
- **Tamaño**: Siempre BLOCK_SIZE
- **Copy-on-Write**: Si el bloque tiene múltiples referencias, se copia antes de escribir
- **Restricción**: Solo File:Tags en WORK_IN_PROGRESS
```bash
Ejemplo: WRITE archivo1:tag1 bloque_0 "datos_del_bloque"
```

#### 4. READ (por bloques)
- **Propósito**: Lee un bloque completo de datos
- **Tamaño**: Siempre devuelve BLOCK_SIZE bytes
- **Acceso**: Permite leer File:Tags en cualquier estado
```bash
Ejemplo: READ archivo1:tag1 bloque_0
```

#### 5. TAG (copia)
- **Propósito**: Copia un File:Tag existente a un nuevo destino
- **Deduplicación**: Crea hard links a los mismos bloques físicos
- **Estado destino**: WORK_IN_PROGRESS
```bash
Ejemplo: TAG archivo1:tag1 archivo2:tag1  # Copia tag1 de archivo1 a archivo2
```

#### 6. COMMIT
- **Propósito**: Marca un File:Tag como COMMITED (solo lectura)
- **Deduplicación**: Aplica deduplicación basada en hashes MD5
- **Optimización**: Elimina bloques duplicados y optimiza el espacio
```bash
Ejemplo: COMMIT archivo1:tag1
```

#### 7. DELETE
- **Propósito**: Elimina un File:Tag del sistema
- **Liberación**: Libera bloques físicos si no tienen más referencias
- **Cleanup**: Elimina metadata y estructura de directorios
```bash
Ejemplo: DELETE archivo1:tag1
```

### Flujos de Operación

#### Flujo CREATE → WRITE → READ → COMMIT
```
1. CREATE archivo1:tag1
   └── Crea estructura de directorios y metadata inicial (tamaño: 0)

2. TRUNCATE archivo1:tag1 256
   └── Asigna 2 bloques físicos (256 bytes ÷ 128 = 2 bloques)
   └── Crea hard links: bloque_lógico_0 → bloque_físico_X
                       bloque_lógico_1 → bloque_físico_Y

3. WRITE archivo1:tag1 bloque_0 "datos..."
   └── Escribe en bloque_físico_X
   └── Log: "##query_id - archivo1:tag1 Bloque lógico escrito: 0"

4. READ archivo1:tag1 bloque_0
   └── Lee desde bloque_físico_X
   └── Log: "##query_id - archivo1:tag1 Bloque lógico leído: 0"

5. COMMIT archivo1:tag1
   └── Cambia estado a COMMITED
   └── Agrega hashes MD5 al índice para deduplicación
   └── Tag ahora es de solo lectura
```

#### Flujo de Deduplicación (durante COMMIT)
```
1. COMMIT archivo1:tag1
   └── Para cada bloque del tag:
       ├── Calcula hash MD5 del contenido
       ├── Busca si existe otro bloque con el mismo hash
       ├── Si existe duplicado:
       │   ├── Elimina hard link actual
       │   ├── Crea hard link al bloque existente
       │   ├── Libera bloque duplicado si no tiene más referencias
       │   └── Log: "##query_id - Bloque deduplicado - Hash: XXXXX"
       └── Si no existe duplicado:
           └── Agrega hash al índice para futuras deduplicaciones
```

#### Flujo Copy-on-Write (durante WRITE)
```
1. WRITE archivo1:tag1 bloque_0 "nuevos_datos"
   └── Verifica referencias del bloque físico actual
   └── Si referencias > 1:
       ├── Busca bloque físico libre
       ├── Copia contenido actual al nuevo bloque
       ├── Elimina hard link original
       ├── Crea hard link al nuevo bloque
       ├── Escribe nuevos datos en el nuevo bloque
       └── Log: "##query_id - archivo1:tag1 Se eliminó/agregó hard link"
   └── Si referencias == 1:
       └── Escribe directamente en el bloque existente
```

### Estructura del Filesystem en Disco

```
{MOUNT_DIR}/
├── superblock.config          # Configuración del filesystem
├── bitmap.bin                 # Bitmap de bloques libres/ocupados
├── hash_index.bin            # Índice de hash para deduplicación
├── blocks/                   # Bloques físicos
│   ├── 0.bin                 # Bloque físico 0 (128 bytes)
│   ├── 1.bin                 # Bloque físico 1 (128 bytes)
│   └── ...
└── files/                    # Estructura de File:Tags
    └── archivo1/             # Directorio del archivo
        ├── tag1/             # Directorio del tag
        │   ├── metadata.bin  # Metadata del tag
        │   └── logical_blocks/
        │       ├── 0         # Hard link a bloque físico
        │       └── 1         # Hard link a bloque físico
        └── tag2/             # Otro tag del mismo archivo
            └── ...
```

## Planificacion modulo MASTER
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

### Prioridades con desalojo y aging
1. Query llega → se coloca en READY con tiempo actual
2. Planificador evalúa:
   - ¿Hay workers disponibles? → Asignar directamente
   - ¿Query tiene mayor prioridad que alguna ejecutando? → Desalojar
3. Aging corre en paralelo reduciendo prioridades cada intervalo
4. Cuando worker termina → Query pasa a EXIT, worker queda disponible

## Checkpoint

Para cada checkpoint de control obligatorio, se debe crear un tag en el
repositorio con el siguiente formato:

```
checkpoint-{número}
```

Donde `{número}` es el número del checkpoint, ejemplo: `checkpoint-1`.

Para crear un tag y subirlo al repositorio, podemos utilizar los siguientes
comandos:

```bash
git tag -a checkpoint-{número} -m "Checkpoint {número}"
git push origin checkpoint-{número}
```

> [!WARNING]
> Asegúrense de que el código compila y cumple con los requisitos del checkpoint
> antes de subir el tag.

## Entrega

Para desplegar el proyecto en una máquina Ubuntu Server, podemos utilizar el
script [so-deploy] de la cátedra:

```bash
git clone https://github.com/sisoputnfrba/so-deploy.git
cd so-deploy
./deploy.sh -r=release -p=utils -p=query_control -p=master -p=worker -p=storage "tp-{año}-{cuatri}-{grupo}"
```

El mismo se encargará de instalar las Commons, clonar el repositorio del grupo
y compilar el proyecto en la máquina remota.

> [!NOTE]
> Ante cualquier duda, pueden consultar la documentación en el repositorio de
> [so-deploy], o utilizar el comando `./deploy.sh --help`.

## Guías útiles

- [Cómo interpretar errores de compilación](https://docs.utnso.com.ar/primeros-pasos/primer-proyecto-c#errores-de-compilacion)
- [Cómo utilizar el debugger](https://docs.utnso.com.ar/guias/herramientas/debugger)
- [Cómo configuramos Visual Studio Code](https://docs.utnso.com.ar/guias/herramientas/code)
- **[Guía de despliegue de TP](https://docs.utnso.com.ar/guías/herramientas/deploy)**

[so-commons-library]: https://github.com/sisoputnfrba/so-commons-library
[so-deploy]: https://github.com/sisoputnfrba/so-deploy
