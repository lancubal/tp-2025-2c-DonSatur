***Master of Files***

***Documento de pruebas Finales***

*Leading on your code destruction. Test me, you will see, results is all you need*

Cátedra de Sistemas Operativos

Trabajo práctico Cuatrimestral

\-2C2025 \-
Versión 1.0

# **Índice** {#índice}

[**Índice	2**](#índice)

[**Versión de Cambios	3**](#versión-de-cambios)

[**Criterios de Evaluación	4**](#criterios-de-evaluación)

[**Aclaraciones	4**](#aclaraciones)

[**Prueba Planificación	5**](#prueba-planificación)

[Actividades	5](#actividades)

[Resultados Esperados	5](#resultados-esperados)

[Configuración del sistema	5](#configuración-del-sistema)

[**Prueba Memoria Worker	7**](#prueba-memoria-worker)

[Actividades	7](#actividades-1)

[Resultados Esperados	7](#resultados-esperados-1)

[Configuración del sistema	7](#configuración-del-sistema-1)

[**Prueba Errores	8**](#prueba-errores)

[Actividades	8](#actividades-2)

[Resultados Esperados	8](#resultados-esperados-2)

[Configuración del sistema	8](#configuración-del-sistema-2)

[**Prueba Storage	9**](#prueba-storage)

[Actividades	9](#actividades-3)

[Resultados Esperados	9](#resultados-esperados-3)

[Configuración del sistema	9](#configuración-del-sistema-3)

[**Prueba Estabilidad General	10**](#prueba-estabilidad-general)

[Actividades	10](#actividades-4)

[Resultados Esperados	10](#resultados-esperados-4)

[Configuración del sistema	10](#configuración-del-sistema-4)

#

# **Versión de Cambios** {#versión-de-cambios}

*v1.0 (23/11/2025) Publicación Inicial de Pruebas Finales*

# **Criterios de Evaluación** {#criterios-de-evaluación}

Los grupos deberán concurrir al laboratorio habiendo corrido las pruebas y siendo conscientes de que las mismas funcionan en un entorno distribuido, es decir, **si el trabajo práctico no puede correr en más de una máquina el mismo no se evaluará**.

Al momento de realizar la evaluación en el laboratorio los alumnos dispondrán de un máximo de **10 minutos[^1]** para configurar el ambiente en las computadoras del laboratorio y validar que las conexiones se encuentren funcionando mediante la ejecución de una prueba indicada por el ayudante, caso contrario se considerará que el grupo no se encuentra en condiciones de ser evaluado.

Los grupos contarán con **una única instancia de evaluación por fecha**, es decir, que ante un error no resoluble en el momento, se considerará que el grupo no puede continuar la evaluación y por lo tanto esa entrega se encuentra **desaprobada**, teniendo que presentarse en las siguientes si las hubiera.

# **Aclaraciones** {#aclaraciones}

Todos los scripts para realizar las pruebas que se enumeran en este documento se encuentran subidos al repositorio: [master-of-files-pruebas](https://github.com/sisoputnfrba/master-of-files-pruebas)

Dentro de las configuraciones propuestas en cada prueba puede haber casos de algunos procesos que no tengan su respectiva configuración, ya que contendrían valores que no afectan al resultado de la prueba en sí.

Los datos de los config que no son provistos en el documento de pruebas es porque dependen de la computadora o del desarrollo de los alumnos (por ejemplo IPs, Puertos o Paths), la configuración del log\_level siempre deberá estar en **INFO**.

Será responsabilidad del grupo verificar las dependencias requeridas para la compilación, y en caso de requerir bibliotecas provistas por la cátedra, descargarlas e instalarlas en la vm.

Está totalmente prohibido subir archivos binarios o ejecutables al repositorio.

Además de ejecutar cada caso de prueba, se deben comparar los resultados obtenidos con el resultado esperado según los conceptos vistos en la materia. Verificando que lo observado en la prueba coincida con lo que teóricamente debería ocurrir para cada caso puntual.

# **Prueba Planificación** {#prueba-planificación}

## **Actividades** {#actividades}

1. Iniciar los módulos Master, Storage y 2 Workers.
2. Ejecutar 4 Query Control en orden con los siguientes parámetros:

| *Query Control 1* | *Query Control 2* |
| :---- | :---- |
| SCRIPT\=FIFO\_1 PRIORIDAD\=4 | SCRIPT\=FIFO\_2 PRIORIDAD\=3 |
| *Query Control 3* | *Query Control 4* |
| SCRIPT\=FIFO\_3 PRIORIDAD\=5 | SCRIPT\=FIFO\_4 PRIORIDAD\=1 |

3. Una vez finalizados los 4 scripts bajar todos los módulos, cambia el algoritmo de Master a Prioridades y el fresh start del Storage a False
4. Iniciar Master, Storage y 2 Workers
5. Ejecutar 4 Query Control en orden con los siguientes parámetros:

| *Query Control 1* | *Query Control 2* |
| :---- | :---- |
| SCRIPT\=AGING\_1 PRIORIDAD\=4 | SCRIPT\=AGING\_2 PRIORIDAD\=3 |
| *Query Control 3* | *Query Control 4* |
| SCRIPT\=AGING\_3 PRIORIDAD\=5 | SCRIPT\=AGING\_4 PRIORIDAD\=1 |

6. Esperar la finalización de las queries.

## **Resultados Esperados** {#resultados-esperados}

* Las Queries se ejecutan respetando el algoritmo elegido y en el caso de Aging empiezan a haber desalojos a medida que se incrementa la prioridad.

## **Configuración del sistema** {#configuración-del-sistema}

| *Master.config* | *Worker1.config* |
| :---- | :---- |
| ALGORITMO\_PLANIFICACION\=FIFO TIEMPO\_AGING\=5000 | TAM\_MEMORIA\=1024 RETARDO\_MEMORIA\=500 ALGORITMO\_REEMPLAZO\=LRU |
| *Storage.config* | *Worker2.config* |
| RETARDO\_OPERACION\=250 RETARDO\_ACCESO\_BLOQUE\=250 FRESH\_START\=TRUE | TAM\_MEMORIA\=1024 RETARDO\_MEMORIA\=500 ALGORITMO\_REEMPLAZO\=CLOCK-M |
| *superblock.config* |  |
| FS\_SIZE\=65536 BLOCK\_SIZE\=16 |  |

#

# **Prueba Memoria Worker** {#prueba-memoria-worker}

## **Actividades** {#actividades-1}

1. Iniciar los módulos Storage, Master y 1 Worker.
2. Ejecutar una Query con el script: MEMORIA\_WORKER y prioridad 0\.
3. Esperar la finalización de un script, bajar todo, cambiar el algoritmo de reemplazo de memoria a LRU y volver a iniciar la prueba ejecutando la Query con el script MEMORIA\_WORKER \_2.

## **Resultados Esperados** {#resultados-esperados-1}

* La query finaliza correctamente en ambos casos y los reemplazos se dan de acuerdo al algoritmo elegido.

## **Configuración del sistema** {#configuración-del-sistema-1}

| *Master.config* | *Worker.config* |
| :---- | :---- |
| ALGORITMO\_PLANIFICACION\=FIFO TIEMPO\_AGING\=0 | TAM\_MEMORIA\=48 RETARDO\_MEMORIA\=250 ALGORITMO\_REEMPLAZO\=CLOCK-M |
| *Storage.config* | *superblock.config* |
| RETARDO\_OPERACION\=500 RETARDO\_ACCESO\_BLOQUE\=500 FRESH\_START\=FALSE | FS\_SIZE\=4096 BLOCK\_SIZE\=16 |

# **Prueba Errores** {#prueba-errores}

## **Actividades** {#actividades-2}

1. Iniciar los módulos Storage, Master y 1 Worker.
   1. Ir iniciando Queries con los siguientes scripts y siempre con prioridad 1
      1. ESCRITURA\_ARCHIVO\_COMMITED
      2. FILE\_EXISTENTE
      3. LECTURA\_FUERA\_DEL\_LIMITE
      4. TAG\_EXISTENTE

## **Resultados Esperados** {#resultados-esperados-2}

* Las queries finalizan con los errores correspondientes.

## **Configuración del sistema** {#configuración-del-sistema-2}

| *Master.config* | *Worker.config* |
| :---- | :---- |
| ALGORITMO\_PLANIFICACION\=FIFO TIEMPO\_AGING\=0 | TAM\_MEMORIA\=256 RETARDO\_MEMORIA\=250 ALGORITMO\_REEMPLAZO\=LRU |
| *Storage.config* | *superblock.config* |
| RETARDO\_OPERACION\=500 RETARDO\_ACCESO\_BLOQUE\=500 FRESH\_START\=FALSE | FS\_SIZE\=4096 BLOCK\_SIZE\=16 |

# **Prueba Storage** {#prueba-storage}

## **Actividades** {#actividades-3}

1. Iniciar los módulos Storage, Master y 1 Worker.
2. Ejecutar 4 Query Control en orden con los siguientes parámetros:

| *Query Control 1* | *Query Control 2* |
| :---- | :---- |
| SCRIPT\=STORAGE\_1 PRIORIDAD\=0 | SCRIPT\=STORAGE\_2 PRIORIDAD\=2 |
| *Query Control 3* | *Query Control 4* |
| SCRIPT\=STORAGE\_3 PRIORIDAD\=4 | SCRIPT\=STORAGE\_4 PRIORIDAD\=6 |

3. Una vez finalizados las queries validar el estado del FS y a continuación ejecutar un nuevo Query Control con el script STORAGE\_5
4. Esperar la finalización de la query y validar nuevamente el estado del FS.

## **Resultados Esperados** {#resultados-esperados-3}

Se puede observar correctamente el uso de los bloques y la deduplicación al momento de realizar el commit de los archivos.

## **Configuración del sistema** {#configuración-del-sistema-3}

| *Master.config* | *Worker.config* |
| :---- | :---- |
| ALGORITMO\_PLANIFICACION\=PRIORIDADES TIEMPO\_AGING\=0 | TAM\_MEMORIA\=128 RETARDO\_MEMORIA\=250 ALGORITMO\_REEMPLAZO\=LRU |
| *Storage.config* | *superblock.config* |
| RETARDO\_OPERACION\=500 RETARDO\_ACCESO\_BLOQUE\=500 FRESH\_START\=FALSE | FS\_SIZE\=4096 BLOCK\_SIZE\=16 |

#

# **Prueba Estabilidad General** {#prueba-estabilidad-general}

## **Actividades** {#actividades-4}

1. Iniciar los módulos Storage, Master y los Worker 1 y 2\.
2. Ejecutar en segundo plano 25 instancias de **cada** Query de Aging, todas con prioridad 20\.
3. Esperar entre 30 y 60 segundos e iniciar los workers  3 y 4\.
4. Esperar entre 30 y 60 segundos y finalizar los Workers 1 y 2\.
5. Esperar entre 30 y 60 segundos e iniciar los Workers 5 y 6\.
6. Esperar la finalización de las queries.

## **Resultados Esperados** {#resultados-esperados-4}

No se observan esperas activas ni memory leaks y el sistema no finaliza de manera abrupta.

## **Configuración del sistema** {#configuración-del-sistema-4}

| *Master.config* | *Storage.config* |
| :---- | :---- |
| ALGORITMO\_PLANIFICACION\=PRIORIDADES TIEMPO\_AGING\=250 | RETARDO\_OPERACION=100 RETARDO\_ACCESO\_BLOQUE=100 FRESH\_START=FALSE |
| *Worker1.config* | *Worker2.config* |
| TAM\_MEMORIA\=128 RETARDO\_MEMORIA\=100 ALGORITMO\_REEMPLAZO\=LRU | TAM\_MEMORIA\=256 RETARDO\_MEMORIA\=50 ALGORITMO\_REEMPLAZO\=CLOCK-M |
| *Worker3.config* | *Worker4.config* |
| TAM\_MEMORIA\=64 RETARDO\_MEMORIA\=150 ALGORITMO\_REEMPLAZO\=CLOCK-M | TAM\_MEMORIA\=96 RETARDO\_MEMORIA\=125 ALGORITMO\_REEMPLAZO\=LRU |
| *Worker5.config* | *Worker6.config* |
| TAM\_MEMORIA\=160 RETARDO\_MEMORIA\=75 ALGORITMO\_REEMPLAZO\=LRU | TAM\_MEMORIA\=192 RETARDO\_MEMORIA\=175 ALGORITMO\_REEMPLAZO\=CLOCK-M |
| *superblock.config* |  |
| FS\_SIZE\=4096 BLOCK\_SIZE\=16 |  |

#

# Planilla de Evaluación \- TP2C2025

| Nombre del Grupo | Nota (Grupal) |
| :---- | :---- |
|  |  |

| Legajo | Apellido y Nombres | Nota (Coloquio) |
| :---- | :---- | :---- |
|  |  |  |
|  |  |  |
|  |  |  |
|  |  |  |
|  |  |  |

| Evaluador/es Práctica |  |
| :---- | :---- |
| Evaluador/es Coloquio |  |

**Observaciones:**

---

---

---

---

---

---

---

---

---

---

| Sistema Completo |   |
| :---- | :---- |
| El deploy se hace compilando los módulos en las máquinas del laboratorio en menos de 10 minutos. |  |
| Los procesos se ejecutan de forma simultánea y la cantidad de hilos y subprocesos en el sistema es la adecuada. |  |
| Los procesos establecen conexiones TCP/IP. |  |
| El sistema no registra casos de Espera Activa ni Memory Leaks. |  |
| El log respeta los lineamientos de logs mínimos y obligatorios de cada módulo |  |
| El sistema no requiere permisos de superuser (sudo/root) para ejecutar correctamente. |  |
| El sistema no requiere de Valgrind o algún proceso similar para ejecutar correctamente. |  |
| El sistema utiliza una sincronización determinística (no utiliza más sleeps de los solicitados). |  |

| Módulo Master |   |
| :---- | :---- |
| Se permite la conexión y desconexión de los worker sin presentar errores. |  |
| Se permite la conexiòn y desconexión de las Queries sin presentar errores. |  |
| El planificador respeta las prioridades definidas. |  |
| El aging se aplica de manera correcta. |  |
| El master reenvia los mensajes desde el Worker a la query sin problemas. |  |

| Módulo Worker |  |
| :---- | :---- |
| Interpreta correctamente las instrucciones definidas. |  |
| Realiza las traducciones de direcciones lógicas a físicas sin presentar errores. |  |
| Se respetan los retardos de accesos a memoria. |  |
| Se respeta el algoritmo LRU al momento de reemplazar las páginas. |  |
| Se respeta el algoritmo CLOCK-M al momento de reemplazar las páginas. |  |
| Es capaz de recibir correctamente las interrupciones del Kernel. |  |

| Módulo Storage |  |
| :---- | :---- |
| Respeta la estructura definida |  |
| Actualiza correctamente las estructuras administrativas |  |
| Mantiene el estado del FS luego de un reinicio |  |
| Aplica correctamente el FRESH\_START |  |
| Respeta los errores definidos y los informa de manera correcta |  |
| Calcula correctamente los hash. |  |

[^1]:  Recomendamos leer la [Guía de Deploy](https://docs.utnso.com.ar/guias/herramientas/deploy)
