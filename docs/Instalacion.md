# Instalación y puesta en marcha

Los componentes, umbrales y la explicación del código están en la
[documentación técnica](Documentacion_tecnica.md). Las instrucciones son
para Ubuntu, donde se probó el sistema.

## Puesta en marcha

**1. La base de datos**, desde la raíz del repositorio. Se puede repetir
sin peligro: solo crea lo que falta.

```
sudo mysql < software/sql/esquema.sql
```

El archivo trae una clave de ejemplo. Cámbiela ahí antes de ejecutarlo y
use la misma al abrir el notebook:

```
export ESTACION_DB_PASSWORD="su_clave"
```

**2. Las librerías del sketch.** En el IDE de Arduino, *Herramientas →
Administrar bibliotecas*, buscar e instalar:

- **DHT sensor library** (de Adafruit)
- **Adafruit Unified Sensor** (la pide la anterior)

**3. Las librerías de Python:**

```
pip install mysql-connector-python pandas matplotlib notebook pyserial
```

**4. Cargar la ESP32.** En el IDE de Arduino:

- *Herramientas → Placa → ESP32 Dev Module*
- *Herramientas → Puerto → /dev/ttyACM0*
- *Archivo → Abrir* → `firmware/estacion/estacion.ino`
- *Programa → Subir*

Al arrancar enciende los tres LED uno tras otro, da un pitido corto y
deja el verde fijo un segundo: ya está midiendo y esperando órdenes.

**Cierre el monitor serie antes de seguir.** Dos programas no pueden
tener el mismo puerto abierto a la vez, y el síntoma confunde porque el
segundo no siempre falla: a veces solo lee datos a medias.

**5. Conecte los 12 V y espere de 5 a 10 minutos.** Sin los 12 V, el
LM2596 no entrega 5 V y los sensores quedan sin alimentación aunque la
ESP32 encienda por USB. La espera es para el sensor de polvo: su salida
en reposo baja mientras se calienta, y una línea base tomada en frío
deja después todas las lecturas en cero.

**6. El notebook:**

```
jupyter notebook software/python/estacion.ipynb
```

Menú *Kernel → Restart Kernel and Run All Cells* (en versiones viejas de
Jupyter, *Restart & Run All*). Hay que correrlo desde la primera celda:
las de abajo usan lo que definen las de arriba. La sesión dura 5
minutos; para alargarla, cambie `SEG_PRUEBA` en la celda de
configuración.

## Borrar la placa por completo

Normalmente no hace falta: al subir el sketch, el IDE sobrescribe lo
que hubiera. Sirve solo cuando la placa trae otro firmware y se quiere
dejar la memoria en blanco. Con el monitor serie y el notebook cerrados:

```
pip install esptool
esptool --chip esp32 --port /dev/ttyACM0 --baud 460800 erase-flash
```

Después hay que volver a subir el sketch: tras el borrado la placa no
ejecuta nada y los pines quedan al aire (el relé puede conmutar solo
hasta que se cargue el programa).

**Nunca con `--no-stub`**: el borrado necesita el cargador intermedio
que esptool carga en RAM; sin él la ROM contesta *ESP32 ROM does not
support function erase_flash*. En versiones de esptool anteriores a la
5, el comando se escribe `erase_flash`. Si se queda en *Connecting....*,
mantenga pulsado **BOOT** hasta que enganche.

## El puerto serie

El enlace va por el cable USB a 115 200 baudios. Con el adaptador
CH9102 de esta placa aparece como `/dev/ttyACM0`; con un CP210x saldría
como `/dev/ttyUSB0`. Para ver cuál hay:

```
ls -l /dev/ttyACM* /dev/ttyUSB*
```

No hace falta acertar: si el puerto de la configuración no existe o no
manda lecturas, el notebook prueba los demás y se queda con el que mande
lecturas de la estación.

Errores frecuentes al abrir el puerto:

- *Permission denied* → `sudo usermod -aG dialout $USER` y volver a
  entrar a la sesión.
- *Device or resource busy* → el monitor serie del IDE está abierto.
- *No such file or directory* → el puerto no existe: la placa no está
  conectada, el cable es solo de carga o cambió el nombre del puerto.

Si nada funciona, corra la celda de **diagnóstico** del final del
notebook: lista los puertos y muestra en crudo lo que sale por cada uno.

### Si el extractor queda siempre encendido

El módulo de relé se activa con el pin en **bajo**. En el sketch:

```c
const bool RELE_ACTIVO_EN_BAJO = true;
```

Si se cambia el módulo por uno que se active en alto, póngalo en
`false`.
