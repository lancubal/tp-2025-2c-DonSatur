***Master of Files***



# **Módulo: Storage** {#módulo:-storage}

Este módulo representará un sistema de archivos (File System) sobre el que los Workers pueden operar de forma concurrente.

## **Lineamiento e Implementación** {#lineamiento-e-implementación-3}

Al iniciar leerá su archivo de configuración, de ser necesario se crearán los archivos y estructuras necesarias para inicializar el FS, de lo contrario leerá los archivos ya existentes para poder atender las peticiones de los Workers. Creará un servidor multihilo y quedará a la espera de las conexiones de los Workers.

El módulo Storage al momento de iniciarse deberá poder recibir como mínimo el siguiente parámetro de ejecución:

* Archivo de configuración, el cual se encuentra detallado más abajo.

| `➜ ~ ./bin/storage [archivo_config]` |
| :---- |

### **Estructura de directorios y archivos** {#estructura-de-directorios-y-archivos}

El FS se montará sobre un path (ruta) definido por archivo de configuración que llamaremos raíz.  
Este directorio raíz deberá contener 3 archivos nativos:

* Un archivo “superblock.config” que contendrá la información administrativa del FS.  
* Un archivo “bitmap.bin” que indicará el estado de los bloques del FS (libre/ocupado).  
* Un archivo “blocks\_hash\_index.config” que contendrá un hash por cada bloque reservado del FS.

A su vez, contendrá 2 directorios nativos:

* Un directorio “physical\_blocks”, donde se encontrará el espacio de bloques físicos del volumen del FS  
* Un directorio nativo “files” donde se encontrará el espacio lógico del FS.

#### **Archivo superblock.config** {#archivo-superblock.config}

Debe ser un archivo compatible con las config de la biblioteca commons y contendrá mínimamente:

* Tamaño del FS en bytes  
* Tamaño de Bloque en bytes

Ejemplo:  
FS\_SIZE\=4096  
BLOCK\_SIZE\=128

#### **Archivo bitmap.bin** {#archivo-bitmap.bin}

El objetivo de este archivo es identificar los bloques físicos reservados en nuestro File System.

Indicará para cada bloque físico su estado (libre/ocupado) utilizando *un bit* por cada bloque (estructura conocida como bitarray). [^6][^7]

**Cualquier implementación que no resguarde el contenido del bitmap como array de bits es motivo de desaprobación del TP.**

#### **Archivo blocks\_hash\_index.config** {#archivo-blocks_hash_index.config}

El objetivo de este archivo es asociar cada bloque físico *ocupado* con un identificador único (hash), generado a partir del contenido del mismo. De esta manera, dos bloques lógicos con el mismo contenido podrán ser asociados al mismo bloque físico al tener el mismo hash.

Un ejemplo de este archivo es el siguiente:

4d186321c1a7f0f354b297e8914ab240\=block0000  
ea5cb8ff0abf6b4ca0080069daaeada0\=block0001  
67d6c28fac7541d9ce1f46ba4f84e149\=block0002  
749dfe7c0cd3b291ec96d0bb8924cb46\=block0003  
5058f1af8388633f609cadb75a75dc9d\=block0004

##### Función de Hash {#función-de-hash}

Se utilizará el algoritmo Message-Digest Algorithm 5 (MD5), el cual, en base a un contenido (input), genera  un resultado (digest) de 128 bits, representados por una cadena de 32 caracteres hexadecimales.

Para realizar dicho cálculo, se debe utilizar la función [crypto\_md5()](https://sisoputnfrba.github.io/so-commons-library/crypto_8h.html) de la biblioteca commons.

#### **Directorio ‘physical\_blocks‘** {#directorio-‘physical_blocks‘}

Este directorio representará cada bloque físico del FS como un archivo de tamaño fijo definido por archivo de superbloque, por ejemplo:

| /home/utnso/storage/            ⤷ ./physical\_blocks/               ⤷ ./block0000.dat               ⤷ ./block0001.dat               ⤷ ./block0002.dat               ⤷ ./block0003.dat               ⤷ ./block0004.dat               …               ⤷ ./block9997.dat               ⤷ ./block9998.dat               ⤷ ./block9999.dat |
| :---- |

#### 

#### **Directorio ‘files’** {#directorio-‘files’}

Este directorio representará cada archivo dentro de nuestro FS, que a partir de este momento lo llamaremos **File,** como un directorio nativo, siendo el nombre del directorio el nombre que tendrá el *File* dentro del FS. Teniendo esto en cuenta, no podrán haber múltiples *Files* con el mismo nombre dentro de este FS.

Cada directorio dentro del *File* contendrá un subdirectorio nativo por cada ***Tag*** del mismo dentro del FS, siendo el nombre del directorio el nombre que tendrá el *Tag* dentro del FS. Similarmente a los *Files*, no podrán haber múltiples *Tags* con el mismo nombre para un mismo File.

| /home/utnso/storage/            ⤷ ./physical\_blocks \# physical space            ⤷ ./files/ \# logical space               ⤷ ./arch1/                  ⤷ ./tag\_1\_0\_0/                     ⤷ ./metadata.config                     ⤷ ./logical\_blocks/                        ⤷ ./000000.dat                        ⤷ ./000001.dat                        ⤷ ./000002.dat                  ⤷ ./tag\_2\_0\_0/                     ⤷ ./metadata.config                     ⤷ ./logical\_blocks/                        ⤷ ./000000.dat                        ⤷ ./000001.dat                        ⤷ ./000002.dat |
| :---- |

Dentro de cada uno de estos directorios de tags tendrá un archivo compatible con las config de la biblioteca commons llamado “metadata.config”, el cuál contendrá el tamaño del File:Tag, el estado del File:Tag (el cual podrá ser WORK\_IN\_PROGRESS o COMMITED) y la lista ordenada de los números de bloques físicos del FS que pertenecen al File:Tag, por ejemplo:

TAMAÑO\=160  
BLOCKS\=\[17,2,5,10,8\]  
ESTADO\=WORK\_IN\_PROGRESS

Por último, con el objetivo de tener una visión más directa de los bloques lógicos del File:Tag, se deberá tener también un directorio nativo “logical\_blocks” cuyo contenido será de un archivo nativo por cada bloque lógico del File:Tag. Cada uno de estos archivos nativos será un hard link[^8] al bloque físico que corresponde del FS.

### **Inicialización** {#inicialización}

Al momento de inicializar el FS lo primero que se debe verificar es el valor FRESH\_START del archivo de configuración. Este valor nos indicará si se debe formatear el volumen (iniciando un FS nuevo) o si se quiere mantener el contenido preexistente.

Al inicializar desde cero el FS (FRESH\_START=TRUE), el único archivo nativo que necesitamos tener obligatoriamente es el archivo superblock.config. Ese archivo nos indicará los datos necesarios para poder formatear nuestro FS, eliminando previamente los demás archivos que componen nuestro FS en caso de existir.

También se deberá crear un primer File llamado “initial\_file” confirmado con un único Tag “BASE”, cuyo contenido será un (1) bloque lógico con el bloque físico nro 0 (cero) asignado, completando el bloque con el caracter 0, por ejemplo: “00000…”. Dicho File/Tag no se podrá borrar.

### **Estructura interna** {#estructura-interna}

Un ejemplo de cómo se vería la estructura completa de directorios y archivos nativos de nuestro TP sería el siguiente:

| /home/utnso/storage/            ⤷ ./superblock.config            ⤷ ./bitmap.bin            ⤷ ./blocks\_hash\_index.config            ⤷ ./physical\_blocks/               ⤷ ./block0000.dat               ⤷ ./block0001.dat               ⤷ ./block0002.dat               ⤷ ./block0003.dat               ⤷ ./block0004.dat            ⤷ ./files/               ⤷ ./initial\_file/                  ⤷ ./BASE/                     ⤷ ./metadata.config                     ⤷ ./logical\_blocks/                        ⤷ ./000000.dat \# hard link a ‘block0000.dat’               ⤷ ./arch1/                  ⤷ ./tag\_1\_0\_0/                     ⤷ ./metadata.config                     ⤷ ./logical\_blocks/                        ⤷ ./000000.dat \# hard link a ‘block0003.dat’                        ⤷ ./000001.dat \# hard link a …                        ⤷ ./000002.dat                  ⤷ ./tag\_2\_0\_0/                     ⤷ ./metadata.config                     ⤷ ./logical\_blocks/                        ⤷ ./000000.dat                        ⤷ ./000001.dat                        ⤷ ./000002.dat                  ⤷ ./tag\_3\_0\_0/                     ⤷ ./metadata.config                     ⤷ ./logical\_blocks/                        ⤷ ./000000.dat                        ⤷ ./000001.dat                        ⤷ ./000002.dat                        ⤷ ./000003.dat |
| :---- |

### **Operaciones** {#operaciones}

El storage ofrecerá una serie de operaciones, susceptibles de ser solicitadas por los Workers. Las mismas no deberán ser confundidas con las instrucciones de una Query a ser interpretadas por los Workers. Las instrucciones ejecutadas en los Workers implicarán la ejecución de una o más operaciones del Storage.

#### **Creación de File** {#creación-de-file}

Esta operación creará un nuevo File dentro del FS. Para ello recibirá el nombre del File y un Tag inicial para crearlo.

Deberá crear el archivo de metadata en estado WORK\_IN\_PROGRESS y no asignarle ningún bloque.

#### **Truncado de archivo** {#truncado-de-archivo}

Esta operación se encargará de modificar el tamaño del File:Tag especificados agrandando o achicando el tamaño del mismo para reflejar el nuevo tamaño deseado (actualizando la metadata necesaria).

Al incrementar el tamaño del File, se le asignarán tantos bloques lógicos (hard links) como sea necesario. Inicialmente, todos ellos deberán apuntar el bloque físico nro 0\.

Al reducir el tamaño del File, se deberán desasignar tantos bloques lógicos como sea necesario (empezando por el final del archivo). Si el bloque físico al que apunta el bloque lógico eliminado no es referenciado por ningún otro File:Tag, deberá ser marcado como libre en el bitmap[^9].

#### **Tag de File** {#tag-de-file}

Esta operación creará una copia completa del directorio nativo correspondiente al Tag de origen en un nuevo directorio correspondiente al Tag destino y modificará en el archivo de metadata del Tag destino para que el mismo se encuentre en estado WORK\_IN\_PROGRESS.

#### **Commit de un Tag** {#commit-de-un-tag}

Confirmará un File:Tag pasado por parámetro. En caso de que un Tag ya se encuentre confirmado, esta operación no realizará nada. Para esto se deberá actualizar el archivo metadata del Tag pasando su estado a “COMMITED”.

Se deberá, por cada bloque lógico, buscar si existe algún bloque físico que tenga el mismo contenido (utilizando el hash y archivo blocks\_hash\_index.config). En caso de encontrar uno, se deberá liberar el bloque físico actual y reapuntar el bloque lógico al bloque físico pre-existente. En caso contrario, simplemente se agregará el hash del nuevo contenido al archivo blocks\_hash\_index.config.

#### **Escritura de Bloque** {#escritura-de-bloque}

Esta operación recibirá el contenido de un bloque lógico de un File:Tag y guardará los cambios en el bloque físico correspondiente, siempre y cuando el File:Tag no se encuentre en estado COMMITED y el bloque lógico se encuentre asignado.

Si el bloque lógico a escribir fuera el único referenciando a su bloque físico asignado, se escribirá dicho bloque físico directamente. En caso contrario, se deberá buscar un nuevo bloque físico, escribir en el mismo y asignarlo al bloque lógico en cuestión.

#### **Lectura de Bloque** {#lectura-de-bloque}

Dado un File:Tag y número de bloque lógico, la operación de lectura obtendrá y devolverá el contenido del mismo.

#### **Eliminar un tag** {#eliminar-un-tag}

Esta operación eliminará el directorio correspondiente al File:Tag indicado. Al realizar esta operación, si el bloque físico al que apunta cada bloque lógico eliminado no es referenciado por ningún otro File:Tag, deberá ser marcado como libre en el bitmap[^10].

### **Errores en las operaciones** {#errores-en-las-operaciones}

A fin de unificar los posibles errores que se puedan dar a lo largo de la ejecución del módulo storage, vamos a detallar los mismos a continuación. Es posible que algunos errores no apliquen para ciertas operaciones.

Cualquier error que se de en la ejecución de una query, será motivo de finalización de la misma y se informará al Worker correspondiente el motivo del error.

#### **File / Tag inexistente** {#file-/-tag-inexistente}

Una operación quiere realizar una acción sobre un File:Tag que no existe (salvo la operación de CREATE que crea un nuevo File:Tag).

Una operación quiere realizar una acción sobre un tag que no existe, salvo la operación de TAG que crea un nuevo Tag.

#### **File / Tag preexistente** {#file-/-tag-preexistente}

La operación CREATE o la operacipon TAG intentan crear un un File:Tag que ya existen.

**Espacio Insuficiente**

Al intentar asignar un nuevo bloque físico, no se encuentra ninguno disponible.

#### **Escritura no permitida** {#escritura-no-permitida}

Una query intenta escribir o truncar un File:Tag que se encuentre en estado COMMITED.

#### **Lectura o escritura fuera de limite** {#lectura-o-escritura-fuera-de-limite}

Una query intenta leer o escribir por fuera del tamaño del File:Tag.

### **Retardos en las operaciones** {#retardos-en-las-operaciones}

Para todas las operaciones se deberá esperar un tiempo determinado por el valor del archivo de configuración RETARDO\_OPERACION.

Adicionalmente, por cada bloque que se quiera leer y/o escribir se deberá esperar el tiempo determinado por el valor del archivo de configuración RETARDO\_ACCESO\_BLOQUE.

## **Logs mínimos y obligatorios** {#logs-mínimos-y-obligatorios-3}

**Conexión de Worker**: “\#\#Se conecta el Worker \<WORKER\_ID\> \- Cantidad de Workers: \<CANTIDAD\>”

**Desconexión de Worker**: “\#\#Se desconecta el Worker \<WORKER\_ID\> \- Cantidad de Workers: \<CANTIDAD\>”

**File Creado**: “\#\#\<QUERY\_ID\> \- File Creado \<NOMBRE\_FILE\>:\<TAG\>”

**File Truncado**: “\#\#\<QUERY\_ID\> \- File Truncado \<NOMBRE\_FILE\>:\<TAG\> \- Tamaño: \<TAMAÑO\>”

**Creación de Tag**: “\#\#\<QUERY\_ID\> \- Tag creado \<NOMBRE\_FILE\>:\<TAG\>”

**Commit de Tag**: “\#\#\<QUERY\_ID\> \- Commit de File:Tag \<NOMBRE\_FILE\>:\<TAG\>”

**Eliminación de Tag**: “\#\#\<QUERY\_ID\> \- Tag Eliminado \<NOMBRE\_FILE\>:\<TAG\>”

**Bloque Lógico Leído**: “\#\#\<QUERY\_ID\> \- Bloque Lógico Leído \<NOMBRE\_FILE\>:\<TAG\> \- Número de Bloque: \<BLOQUE\>”

**Bloque Lógico Escrito**: “\#\#\<QUERY\_ID\> \- Bloque Lógico Escrito \<NOMBRE\_FILE\>:\<TAG\> \- Número de Bloque: \<BLOQUE\>”

**Bloque Físico Reservado**: “\#\#\<QUERY\_ID\> \- Bloque Físico Reservado \- Número de Bloque: \<BLOQUE\>”

**Bloque Físico Liberado**: “\#\#\<QUERY\_ID\> \- Bloque Físico Liberado \- Número de Bloque: \<BLOQUE\>”

**Hard Link Agregado**: “\#\#\<QUERY\_ID\> \- \<NOMBRE\_FILE\>:\<TAG\> Se agregó el hard link del bloque lógico \<BLOQUE\_LOGICO\> al bloque físico \<BLOQUE\_FISICO\>”

**Hard Link Eliminado**: “\#\#\<QUERY\_ID\> \- \<NOMBRE\_FILE\>:\<TAG\> Se eliminó el hard link del bloque lógico \<BLOQUE\_LOGICO\> al bloque físico \<BLOQUE\_FISICO\>”

**Deduplicación de Bloque**: “\#\#\<QUERY\_ID\> \- \<NOMBRE\_FILE\>:\<TAG\> Bloque Lógico \<BLOQUE\> se reasigna de \<BLOQUE\_FISICO\_ACTUAL\> a \<BLOQUE\_FISICO\_CONFIRMADO\>”

## **Archivo de Configuración** {#archivo-de-configuración-3}

| Campo | Tipo | Descripción |
| :---: | :---: | :---: |
| PUERTO\_ESCUCHA | Numérico | Puerto al cual se deberán conectar los procesos worker |
| FRESH\_START | Booleano | Declara si se debe realizar una limpieza e inicialización de cero del FS. |
| PUNTO\_MONTAJE | String | PATH donde se encontrará el punto de montaje de nuestra Storage con todas sus estructuras adentro |
| RETARDO\_OPERACION | Numérico | Tiempo en milisegundos que se deberá esperar ante cada petición. |
| RETARDO\_ACCESO\_BLOQUE | Numérico | Tiempo en milisegundos que se deberá esperar luego de cada acceso a bloque. |
| LOG\_LEVEL | String | Nivel de detalle máximo a mostrar.Compatible con [log\_level\_from\_string()](https://faq.utnso.com.ar/commons-docs/log_8h.html) |

### **Ejemplo de Archivo de Configuración** {#ejemplo-de-archivo-de-configuración-3}

PUERTO\_ESCUCHA\=9002  
FRESH\_START\=TRUE  
PUNTO\_MONTAJE\=/home/utnso/storage  
RETARDO\_OPERACION\=8000  
RETARDO\_ACCESO\_BLOQUE\=4000  
LOG\_LEVEL\=INFO

# **Descripción de las entregas** {#descripción-de-las-entregas}

Debido al orden en que se enseñan los temas de la materia en clase, los checkpoints están diseñados para que se pueda realizar el trabajo práctico de manera iterativa incremental tomando en cuenta los conceptos aprendidos hasta el momento de cada checkpoint.

## **Check de Control Obligatorio 1: Conexión inicial** {#check-de-control-obligatorio-1:-conexión-inicial}

| Fecha: 13/09/2025 Objetivos: Familiarizarse con Linux y su consola, el entorno de desarrollo y el repositorio. Aprender a utilizar las Commons, principalmente las funciones para listas, archivos de configuración y logs. Definir el [Protocolo de Comunicación](https://docs.utnso.com.ar/guias/linux/sockets#protocolo-de-comunicacion). Todos los módulos están creados y son capaces de establecer conexiones entre sí y compartir información. Por ejemplo: El path de un archivo de Query se envía desde el Query Control es capaz de ser recibido por el Master. El Master es capaz de enviarle el path de la query al Worker. El Worker es capaz de solicitarle a Storage el tamaño de bloque. |
| :---- |

## **Check de Control Obligatorio 2: Ejecución Básica**   {#check-de-control-obligatorio-2:-ejecución-básica}

| Fecha: 11/10/2025 Objetivos: Módulo Query Control: Completo  Módulo Master: Permitir la conexión de múltiples Workers y múltiples Query Control Planificación bajo algoritmo FIFO Módulo Worker: Lectura de archivos de Queries Es capaz de interpretar y ejecutar todas las instrucciones Creación de tablas de páginas Módulo Storage: Creación de estructura de archivos y directorios bajo FRESH\_START Todas las operaciones se responden con un valor fijo definido por el grupo[^11] Carga de trabajo estimada: Módulo Query Control: 10% Módulo Master: 35% Módulo Worker: 35% Módulo Storage: 20% |
| :---- |

## **Check de Control Obligatorio 3: Comenzando a Persistir** {#check-de-control-obligatorio-3:-comenzando-a-persistir}

| Fecha: 08/11/2025 Objetivos: Módulo Master:  Completo  Módulo Worker: Completo  Módulo Storage: Implementada la creación de File:Tag Las operaciones de lectura y escritura devuelven valores reales y son persistidas en el FS. Manejo de espacio libre sin deduplicación (Chequeo de MD5) Carga de trabajo estimada: Módulo Master: 20% Módulo Worker: 40% Módulo Storage: 40% |
| :---- |
