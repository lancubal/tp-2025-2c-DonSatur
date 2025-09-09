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
