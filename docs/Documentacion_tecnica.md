# Estación de calidad del aire con ventilación — documentación técnica

Este documento explica qué hace cada componente, cuáles son los
umbrales con los que decide el sistema y qué hace cada parte del código.
Para instalarlo y ponerlo en marcha, ver [Instalacion.md](Instalacion.md).

---

## 1. La idea general

El sistema vigila la calidad del aire de un recinto cerrado y acciona la
ventilación por su cuenta. Está hecho de tres piezas, cada una con una
sola responsabilidad:

```
  sensores --> ESP32 --(puerto serie, JSON)--> Python --> MySQL
                  ^                              |
                  +---------- órdenes -----------+
```

**La ESP32 mide y obedece. Python decide. MySQL recuerda.**

- **La ESP32** lee los cuatro sensores, manda una línea JSON por segundo
  y aplica las órdenes que le llegan. No tiene ningún umbral programado:
  no sabe qué es "aire malo".
- **Python** (el notebook) recibe cada lectura, la valida, la compara con
  los umbrales, decide el nivel del aire y le dice a la ESP32 qué
  encender. También guarda todo en la base de datos.
- **MySQL** guarda cada lectura y cada evento, y permite consultarlos
  después.

Toda la lógica vive en Python por dos razones: el enunciado del parcial
lo exige, y así los umbrales se pueden cambiar sin volver a cargar el
programa en la placa.

### Qué pasa en un segundo

1. La ESP32 mide gas, polvo y distancia, y toma la última temperatura
   que leyó el DHT22.
2. Manda una línea como esta por el cable USB:
   `{"mq":492.0,"polvo":1105.0,"temp":24.3,"hum":58.1,"dist":1805.0}`
3. Python la recibe, descarta los valores imposibles y convierte los
   milivoltios en magnitudes: % de gas sobre la base, µg/m³ de polvo,
   centímetros de distancia.
4. Calcula un nivel (verde, amarillo o rojo) para el gas, otro para el
   polvo y otro para la temperatura, y se queda con el más grave.
5. Decide si hay una persona: el Sharp mide 20 cm o menos.
6. Le manda a la ESP32 la orden:
   `{"rojo":1,"amarillo":0,"verde":0,"buzzer":1,"ventilador":1}`
7. La ESP32 enciende el LED que corresponde, el extractor y, si hace
   falta, un pitido.
8. Python guarda la lectura en la tabla `lecturas` y, si pasó algo
   notable, un evento en la tabla `eventos`.

---

## 2. Los componentes y qué hace cada uno

### 2.1 Sensores

**MQ-135 — gas.** Es un sensor resistivo con un calefactor interno. Su
resistencia baja cuando en el aire hay gases contaminantes (humo,
alcohol, amoníaco, entre otros), y eso sube la tensión de su salida
analógica. No distingue un gas de otro ni da partes por millón: su
salida depende también de la humedad, de la temperatura y de la edad de
la unidad. Por eso el sistema no lo usa como medida absoluta, sino como
**desviación respecto a una línea base** tomada en aire limpio al
arrancar. Necesita unos minutos de calentamiento para estabilizarse.

**GP2Y1010AU0F — polvo (material particulado).** Es un sensor óptico:
tiene un LED infrarrojo y un fotodetector colocados en ángulo dentro de
una cámara, de modo que al detector solo le llega la luz que dispersan
las partículas al cruzar. Cuanto más polvo, más luz dispersada y más
alta la tensión de salida. El LED no puede estar siempre encendido: hay
que encenderlo en pulsos y medir exactamente 280 µs después (ver
`leerPolvo()`). La hoja de datos da una pendiente de 5 mV por µg/m³, que
es lo que usa Python para estimar la concentración. Su salida en reposo
cambia mucho de una unidad a otra y baja mientras el sensor se calienta,
por eso también se mide contra una línea base.

**DHT22 — temperatura y humedad.** Es un sensor digital: no tiene salida
analógica, sino que responde por un solo cable con una trama de 40 bits
que trae la humedad, la temperatura y una suma de verificación. Si la
suma no cuadra, la lectura se descarta. Es lento: no admite más de una
consulta cada dos segundos. Si es el sensor de cuatro patas (no el
módulo de tres), necesita una resistencia de 10 kΩ entre la línea de
datos y 3,3 V.

**Sharp GP2Y0A21YK0F — distancia y presencia.** Lanza un haz infrarrojo
y mide el ángulo con el que vuelve el reflejo: cuanto más cerca está el
objeto, más alta es la tensión de salida. Mide entre 10 y 80 cm y repite
la medida cada 38 ms, aproximadamente. Se alimenta a 5 V y su salida no
pasa de unos 3 V, así que entra directa al pin de la ESP32, sin divisor.
Su hoja de datos pide un condensador de 10 µF o más entre Vcc y GND,
cerca del sensor, porque su LED tira pulsos de corriente. En este
sistema sirve para saber **si hay una persona a 20 cm o menos** de la
estación.

### 2.2 Actuadores

| Actuador | Qué hace | Cuándo se activa |
|---|---|---|
| LED verde | Indica aire bueno | Nivel verde |
| LED amarillo | Indica aire regular | Nivel amarillo |
| LED rojo | Indica aire malo | Nivel rojo |
| Relé + extractor de 12 V | Saca el aire contaminado del recinto | Nivel rojo |
| Buzzer | Avisa a la persona que está junto a la estación | Nivel rojo **y** persona a 20 cm o menos; un pitido de 200 ms cada 10 s |
| Ventilador de 50 mm | Ventilación continua, independiente del programa | Siempre: va cableado a 5 V, sin control |

### 2.3 Electrónica de apoyo

| Componente | Para qué está |
|---|---|
| ESP32 | Lee los sensores, manda las lecturas por el puerto serie y aplica las órdenes |
| LM2596 | Baja los 12 V de la fuente a 5 V para los sensores y para la ESP32 |
| Diodo Schottky 1N5819 | Entre los 5 V y el pin VIN de la ESP32: impide que el USB realimente la línea de 5 V mientras se programa la placa |
| Divisor 10 kΩ / 15 kΩ | Baja la salida del MQ-135 (hasta 5 V) a menos de 3,3 V, que es lo que aguanta la ESP32 |
| Divisor 10 kΩ / 10 kΩ | Lo mismo para la salida del sensor de polvo |
| Transistor Q1 | Enciende el LED del sensor de polvo desde GPIO25 |
| 150 Ω y 220 µF | En la línea V-LED del sensor de polvo, como pide su hoja de datos |
| Transistor 2N2222 | Enciende el buzzer desde GPIO19 |
| Resistencias de 220 Ω | Limitan la corriente de los tres LED |
| Módulo de relé | Conmuta los 12 V del extractor; se activa con la entrada en **bajo** |

Los 12 V alimentan el extractor y el LM2596. **Sin los 12 V conectados,
los sensores no tienen alimentación**, aunque la ESP32 encienda por USB.

### 2.4 Conexiones

| Elemento | Pin de la ESP32 | Nota |
|---|---|---|
| MQ-135 (AO) | GPIO34 | por divisor 10k/15k |
| GP2Y1010 (Vo) | GPIO35 | por divisor 10k/10k |
| GP2Y1010 (LED) | GPIO25 | a la base de Q1 |
| Sharp GP2Y0A21YK0F (Vo) | GPIO32 | directo; Vcc a 5 V |
| DHT22 (datos) | GPIO21 | 10 kΩ a 3,3 V si es el sensor de cuatro patas |
| LED rojo | GPIO16 | con 220 Ω |
| LED amarillo | GPIO17 | con 220 Ω |
| LED verde | GPIO18 | con 220 Ω |
| Buzzer | GPIO19 | por 2N2222; alto enciende |
| Relé del extractor (IN) | GPIO26 | activo en bajo |
| Ventilador de 50 mm | — | a 5 V, siempre encendido |

Las tres entradas analógicas (GPIO32, GPIO34 y GPIO35) son del **ADC1**.
La ESP32 tiene dos conversores, y el ADC2 deja de funcionar en cuanto se
enciende la radio WiFi. Este proyecto no usa WiFi, pero con todo en el
ADC1 no habría nada que mover si algún día se usa.

---

## 3. Umbrales y parámetros

Todos están en la celda **Configuración** del notebook. Cambiarlos no
requiere volver a cargar la placa.

### 3.1 Los tres niveles

Cada magnitud tiene su propio nivel, calculado por separado:

| Magnitud | Unidad | Sube a amarillo | Baja a verde | Sube a rojo | Baja a amarillo |
|---|---|---|---|---|---|
| Gas | % sobre la línea base | más de 15 | menos de 10 | más de 35 | menos de 28 |
| Polvo | µg/m³ | más de 35 | menos de 28 | más de 55 | menos de 45 |
| Temperatura | °C | más de 28 | menos de 26 | más de 32 | menos de 30 |

**Manda el más grave de los tres.** Si el gas está en verde, el polvo
en amarillo y la temperatura en rojo, el nivel del sistema es rojo.

De dónde salen:

- **Polvo**: son los cortes del índice de calidad del aire de la EPA de
  Estados Unidos para PM2.5. Hasta 35 µg/m³ es "moderado"; de 35 a 55,
  "dañino para grupos sensibles".
- **Temperatura**: son de confort, no de seguridad. Por encima de 32 °C
  el extractor renueva el aire igual que con el gas.
- **Gas**: no hay una norma para "% sobre la base de un MQ-135"; son
  valores elegidos para que respirar cerca no dispare nada y un marcador
  destapado o humo sí.

### 3.2 Por qué subir y bajar tienen umbrales distintos (histéresis)

Si hubiera un solo umbral, por ejemplo 35 % para el rojo, un valor que
oscila entre 34 % y 36 % haría que el semáforo saltara entre amarillo y
rojo, y el relé conmutaría varias veces por minuto. Con dos umbrales, el
nivel sube a rojo al pasar de 35 % pero no vuelve a amarillo hasta bajar
de 28 %. Entre los dos hay una franja donde el nivel se queda como está.

Además, el nivel cambia **un escalón por lectura** como mucho. Ejemplo
con el gas, una lectura por segundo:

| Lectura | Gas | Nivel | Por qué |
|---|---|---|---|
| 1 | 12 % | verde | no pasa de 15 |
| 2 | 16 % | amarillo | pasó de 15 |
| 3 | 40 % | rojo | pasó de 35 |
| 4 | 30 % | rojo | no bajó de 28 |
| 5 | 27 % | amarillo | bajó de 28 |
| 6 | 12 % | amarillo | no bajó de 10 |
| 7 | 9 % | verde | bajó de 10 |

Si de verde salta directo a 40 %, en esa lectura pasa a amarillo y en la
siguiente, si sigue por encima de 35 %, a rojo.

### 3.3 Presencia de una persona

**Hay una persona si el Sharp mide 20 cm o menos. A más de 20 cm se
asume que la persona está a una distancia segura.** Una lectura inválida
del Sharp cuenta como "sin presencia", porque no confirma a nadie.

La ESP32 manda la tensión del Sharp en milivoltios, y Python la pasa a
centímetros con la curva ajustada a la hoja de datos:

```
distancia (cm) = 29,988 × V^(−1,173)        con V en voltios
```

| Distancia | Tensión del Sharp (según la curva) | ¿Presencia? |
|---|---|---|
| 15 cm | unos 1805 mV | sí |
| 20 cm | unos 1410 mV | sí (es el límite) |
| 30 cm | unos 1000 mV | no |
| 50 cm | unos 650 mV | no |
| 80 cm | unos 435 mV | no |

La distancia se recorta al alcance del sensor: un 80 en la base quiere
decir "80 cm o más" (nada a la vista) y un 10, "10 cm o menos". Se
redondea a un decimal **antes** de decidir, así que en la base nunca
aparece una fila con 20,0 cm marcada como "sin presencia".

### 3.4 Qué hace cada nivel

| Nivel | LED | Extractor | Buzzer |
|---|---|---|---|
| Verde | verde | apagado | no |
| Amarillo | amarillo | apagado | no |
| Rojo, sin persona a 20 cm o menos | rojo | **encendido** | no |
| Rojo, con persona a 20 cm o menos | rojo | **encendido** | **un pitido cada 10 s** y PELIGRO en pantalla |

El buzzer solo suena si coinciden las dos cosas. No tiene sentido
alarmar cuando no hay nadie cerca, y un pitido continuo se vuelve un
ruido que la gente aprende a ignorar.

### 3.5 Rangos de validez

Una lectura fuera de estos rangos se considera imposible (sensor
desconectado, sin alimentación o cable suelto). Se guarda como NULL, no
se usa para decidir y se anota un evento `sensor_invalido`.

| Magnitud | Rango creíble |
|---|---|
| MQ-135 | 50 a 4900 mV |
| Polvo | 50 a 4000 mV |
| Sharp | 50 a 3300 mV |
| Temperatura | −10 a 60 °C |
| Humedad | 0 a 100 % |

### 3.6 Tiempos

| Parámetro | Valor | Qué controla |
|---|---|---|
| `SEG_CALIBRACION` | 20 s | Cuánto dura la toma de líneas base al arrancar |
| `SEG_PRUEBA` | 300 s | Cuánto corre el bucle principal |
| `SEG_ENTRE_PITIDOS` | 10 s | Separación mínima entre pitidos |
| `MAX_SIN_DATOS` | 5 s | Silencio de la ESP32 antes de darla por caída |
| `MS_ENTRE_ENVIOS` (sketch) | 1000 ms | Cada cuánto manda la ESP32 una lectura |
| `MS_ENTRE_DHT` (sketch) | 2200 ms | Cada cuánto se consulta el DHT22 |
| `MS_PITIDO` (sketch) | 200 ms | Duración de un pitido |

---

## 4. El protocolo entre la ESP32 y Python

Una línea JSON por mensaje, terminada en salto de línea, en ambos
sentidos, por el puerto serie del cable USB a 115 200 baudios.

**De la ESP32 a Python**, una vez por segundo:

```json
{"mq":492.0,"polvo":1105.0,"temp":24.3,"hum":58.1,"dist":1805.0}
```

| Campo | Qué es |
|---|---|
| `mq` | Tensión del MQ-135 en mV, ya corregida por el divisor |
| `polvo` | Tensión del sensor de polvo en mV, ya corregida por el divisor |
| `temp` | Temperatura en °C, o `null` si el DHT22 no respondió |
| `hum` | Humedad en %, o `null` si el DHT22 no respondió |
| `dist` | Tensión del Sharp en mV (no centímetros) |

Las tensiones viajan en milivoltios y no en magnitudes, porque convertir
necesita datos que tiene Python: las líneas base del gas y del polvo y la
curva del Sharp.

**De Python a la ESP32**, después de cada lectura:

```json
{"rojo":1,"amarillo":0,"verde":0,"buzzer":1,"ventilador":1}
```

`buzzer` es un **pulso**, no un estado: un 1 hace sonar un pitido de
200 ms y la placa lo apaga sola. Así es Python quien decide cada cuánto
suena.

---

## 5. El sketch de la ESP32 (`firmware/estacion/estacion.ino`)

Usa dos librerías del IDE de Arduino: **DHT sensor library** (Adafruit)
y **Adafruit Unified Sensor**.

### 5.1 Pines y constantes

Al principio están los pines (sección 2.4) y las constantes:

- `RELE_ACTIVO_EN_BAJO = true`: el módulo de relé se activa con la
  entrada en bajo. Con la lógica al revés, el extractor quedaría
  encendido justo cuando debería estar apagado.
- `FACTOR_DIVISOR = 25/15` y `FACTOR_DIVISOR_POLVO = 2`: deshacen los
  divisores, para que el valor que viaja sea la tensión real del sensor.
- `MUESTRAS_ADC = 16`, `MUESTRAS_POLVO = 15`, `MUESTRAS_DIST = 9`:
  cuántas muestras se toman de cada sensor analógico en cada lectura.
- Los tiempos de la tabla 3.6.

### 5.2 `setup()` — el arranque

1. Abre el puerto serie a 115 200 baudios.
2. **Deja el relé en reposo antes de declarar su pin como salida.** En
   ese orden, el pin nunca pasa por el estado "encendido" y el relé no
   chasquea al arrancar.
3. Inicia el DHT22 y declara los pines de salida.
4. Apaga todo (`apagarTodo()`) y hace la prueba de luces
   (`pruebaDeSalidas()`): rojo, amarillo y verde, 300 ms cada uno, y un
   pitido de 80 ms.
5. Deja el verde fijo un segundo: es la señal de que está lista.

### 5.3 `loop()` — el ciclo

No usa `delay()` para marcar el ritmo, sino `millis()`, así que nunca
deja de atender las órdenes:

1. `leerOrdenes()`: procesa lo que haya llegado por el puerto serie.
2. `refrescarDHT22()`: consulta el DHT22 si ya pasaron 2,2 s.
3. Si pasó un segundo desde el último envío, `enviarLectura()`.

### 5.4 Salidas

- **`ventilador(encendido)`**: enciende o apaga el extractor teniendo en
  cuenta `RELE_ACTIVO_EN_BAJO`. Es el único lugar del código que sabe
  que el relé es activo en bajo.
- **`apagarTodo()`**: apaga los LED, el buzzer, el LED del sensor de
  polvo y el extractor.
- **`pruebaDeSalidas()`**: la secuencia de luces del arranque. Sirve
  para comprobar a simple vista que los LED y el buzzer funcionan.

### 5.5 Sensores

**`leerMQ135()`** toma 16 muestras separadas 2 ms, las promedia y
multiplica por el factor del divisor. Promediar quita el ruido del
conversor de la ESP32, que en una sola lectura es bastante visible.

**`leerPolvo()`** sigue el pulso que exige la hoja de datos del
GP2Y1010, 15 veces seguidas:

```
t = 0       se enciende el LED
t = 280 µs  se toma la muestra      <- el instante que importa
t = 320 µs  se apaga el LED
t = 10 ms   empieza el siguiente pulso
```

Muestrear fuera de esa ventana devuelve un número que parece razonable
pero no significa nada. De las 15 muestras se queda con la **mediana**.

**`leerDistancia()`** toma 9 muestras del Sharp separadas 12 ms, unos
100 ms en total. Como el Sharp renueva su medida cada 38 ms, las
muestras caen sobre unas tres medidas distintas y no sobre la misma
repetida. También se queda con la mediana.

**`mediana(v, n)`** ordena las `n` muestras por inserción y devuelve la
del medio. Se usa la mediana y no el promedio porque, si una muestra sale
disparada (un pulso interrumpido, un pico de corriente del LED del
Sharp), el promedio se la lleva y la mediana la ignora.

**`refrescarDHT22()`** consulta el sensor cada 2,2 s, porque el DHT22
no admite consultas más seguidas. Si la librería devuelve `NAN` (la suma
de verificación no cuadró o el sensor no respondió), la temperatura y la
humedad quedan en `NAN`, y viajan como `null`. **No se repite el último
valor bueno**: un dato viejo disfrazado de actual es peor que un hueco
declarado.

### 5.6 `enviarLectura()`

Lee el MQ-135, el polvo y la distancia, y arma la línea JSON con
`Serial.print`, campo por campo. Si la temperatura o la humedad son
`NAN`, escribe `null`. Un sensor caído no impide que viajen los demás.
Toda la lectura tarda unos 280 ms: 32 del MQ-135, 150 del polvo y 96 del
Sharp.

### 5.7 Órdenes

**`leerOrdenes()`** junta los caracteres que llegan hasta encontrar un
salto de línea, y entonces llama a `aplicarOrden()`. Ignora los `\r` y
no deja crecer el mensaje más allá de 120 caracteres.

**`valorDe(json, clave)`** busca `"clave":` dentro del mensaje y
devuelve 1 si el valor es `1`, 0 si es otra cosa, y −1 si la clave no
está. No usa una librería de JSON porque el mensaje es fijo y corto.
**Se salta los espacios** después de los dos puntos en vez de contar
posiciones fijas: Python, por defecto, escribe `{"rojo": 1}` con un
espacio, y contar caracteres caería en el espacio y leería 0 en todas
las órdenes.

**`aplicarOrden(json)`** aplica cada salida que venga en la orden. Si una
clave falta (−1), esa salida no se toca: una orden incompleta no apaga
lo que nadie nombró. Si `buzzer` vale 1, da un pitido de 200 ms.

---

## 6. El notebook de Python (`software/python/estacion.ipynb`)

Se ejecuta completo con *Kernel → Restart Kernel and Run All Cells*.
Las celdas dependen unas de otras: hay que correrlas en orden.

### 6.1 Configuración

Importa las librerías (`json`, `time`, `datetime`, `mysql.connector`,
`serial`) y define todo lo ajustable: puerto serie, datos de conexión a
la base, umbrales, rangos de validez, tiempos y el interruptor `SIMULAR`.
Es la única celda que hay que tocar para ajustar el comportamiento.

### 6.2 Base de datos — `conectar_bd()`

Abre la conexión con el usuario `estacion`. Si no puede, se detiene con
un mensaje que dice qué hacer (correr `esquema.sql`). Después:

1. Crea las tablas `lecturas` y `eventos` si no existen.
2. **Migra una base vieja**: intenta agregar las columnas que se fueron
   sumando al proyecto (`polvo_ugm3`, `temperatura`, `humedad`,
   `distancia_cm`) y actualizar la lista de tipos de evento. Si una
   columna ya existe, MySQL da error y se ignora. Así una base creada
   por una versión anterior del proyecto sigue sirviendo sin borrar nada.

### 6.3 Guardar en la base

- **`guardar_lectura(cn, datos)`** inserta una fila en `lecturas` y
  devuelve su `id`, para que los eventos de ese ciclo puedan apuntar a
  ella.
- **`guardar_evento(cn, tipo, detalle, id_lectura)`** inserta una fila
  en `eventos` y la muestra en pantalla.

Las dos usan **marcadores `%s`**: los valores viajan separados del texto
de la sentencia y nunca se pegan dentro de él. Eso impide que un dato
pueda alterar la consulta (inyección SQL).

### 6.4 Enlace con la ESP32

- **`puertos_posibles()`** lista los puertos serie que podrían ser la
  placa (`/dev/ttyACM*`, `/dev/ttyUSB*`), con el de la configuración de
  primero si existe.
- **`Enlace`** es la conexión con la placa:
  - Al abrirse espera 2 s, porque abrir el puerto reinicia la ESP32, y
    descarta lo que quedó del arranque.
  - **`leer()`** lee una línea y devuelve un diccionario, o `None` si no
    llegó nada utilizable: línea vacía, algo que no empieza por `{`, JSON
    roto o JSON sin el campo `mq`. Guarda las últimas cinco líneas
    crudas para poder mostrar qué llegó si algo falla.
  - **`enviar(orden)`** manda la orden en JSON compacto, sin espacios.
  - **Si se desconecta el cable**, leer el puerto da error. Un puerto
    desenchufado no vuelve a servir aunque la placa reaparezca: hay que
    abrirlo de nuevo. Por eso `leer()` lo suelta (`_soltar()`), y en las
    llamadas siguientes `_reabrir()` intenta abrir la placa una vez por
    segundo, primero con el mismo nombre de puerto y luego con los
    demás.
- **`habla_la_estacion()`** espera hasta 10 s a que por un puerto salga
  una lectura válida. Abrir el puerto no basta: puede ser otra placa u
  otro programa.
- **`abrir_enlace()`** prueba los puertos candidatos uno por uno y se
  queda con el primero que mande lecturas de la estación. Si ninguno
  sirve, dice qué llegó por cada uno y sugiere la causa.

### 6.5 Simulador — `EnlaceFalso`

Imita a la ESP32 para ensayar sin la placa (`SIMULAR = True`). Genera
una subida de gas, una de polvo, una de temperatura, una persona que se
acerca a 15 cm y se aleja, y, al azar, una lectura de gas inválida de
cada veinte.
No reemplaza a la placa en la sustentación.

### 6.6 Validación y decisión

- **`en_rango(valor, rango)`**: `True` si el valor existe y está dentro
  del rango creíble.
- **`distancia_cm(mv)`**: aplica la curva del Sharp (sección 3.3),
  recorta al alcance de 10 a 80 cm y redondea a un decimal.
- **`peor(*niveles)`**: devuelve el nivel más grave, usando
  `GRAVEDAD = {"verde": 0, "amarillo": 1, "rojo": 2}`.
- **`escalon(nivel, valor, ...)`**: un paso de la histéresis de la
  sección 3.2. Recibe el nivel actual y el valor nuevo, y devuelve el
  nivel siguiente, que puede ser el mismo o el de al lado:

  ```python
  if nivel == "verde":
      if valor > sube_amarillo: return "amarillo"
  elif nivel == "amarillo":
      if valor > sube_rojo:     return "rojo"
      if valor < baja_verde:    return "verde"
  else:  # rojo
      if valor < baja_amarillo: return "amarillo"
  return nivel
  ```

- **`ordenes_para(nivel, pitar)`**: arma la orden para la ESP32. Se
  enciende el LED del nivel, el extractor solo en rojo y el buzzer si
  toca pitar.

### 6.7 Calibración — `calibrar()`

Durante 20 s lee la placa y promedia las lecturas válidas de gas y de
polvo: esas son las **líneas base**, la referencia de aire limpio contra
la que se mide todo lo demás. Por eso, durante la calibración no hay que
respirar cerca del sensor.

- Si no llegó ninguna lectura de gas válida, se detiene y muestra lo
  último que llegó por el puerto.
- Avisa si el MQ-135 marca menos de 300 mV (probablemente sin 5 V o sin
  conectar) o si los dos sensores analógicos leen casi lo mismo (señal
  de que ninguno está conectado: son dos pines al aire).
- Anota un evento `calibracion` con las dos bases.

### 6.8 Bucle principal — `bucle_principal()`

Corre durante `SEG_PRUEBA` segundos. En cada vuelta:

1. **Lee** una lectura de la placa.
2. **Si no llegó nada**, cuenta el silencio. Pasados 5 s anota
   `esp32_sin_respuesta`, una sola vez, y sigue esperando: el programa no
   se cae. Cuando la placa vuelve, anota `esp32_recuperada`.
3. **Gas**: si el valor es creíble, calcula
   `índice = (mq − base_gas) / base_gas × 100` y le aplica `escalon()`.
   Si no es creíble, el nivel del gas se queda como estaba.
4. **Polvo**: calcula `µg/m³ = (polvo − base_polvo) / 5`, con mínimo 0,
   y le aplica `escalon()`.
5. **Temperatura**: si es creíble, le aplica `escalon()`. La humedad se
   valida y se guarda, pero no decide nada.
6. **Nivel**: el peor de los tres.
7. **Presencia**: convierte la tensión del Sharp a centímetros;
   presencia = 1 si la distancia es de 20 cm o menos.
8. **Alarma**: hay alarma si el nivel es rojo y hay presencia. Si la hay
   y pasaron 10 s desde el último pitido, toca pitar.
9. **Manda la orden** a la ESP32.
10. **Guarda la lectura** en la base. Todo valor no creíble va como NULL.
11. **Anota los eventos**, cada uno una sola vez por episodio:
    - `sensor_invalido` cuando un sensor (MQ-135, polvo, DHT22 o Sharp)
      empieza a dar lecturas no válidas. Si vuelve y se cae otra vez, es
      un episodio nuevo.
    - `cambio_nivel` cuando cambia el nivel, con el detalle de qué
      magnitud manda (por ejemplo, `amarillo -> rojo (manda gas)`).
    - `ventilador_on` al entrar en rojo y `ventilador_off` al salir.
    - `buzzer_on` y `peligro` al empezar una alarma, `buzzer_off` al
      terminar.
12. **Muestra** una línea de resumen, y PELIGRO si hay alarma:

```
MQ 825 mV (37.7%) | PM 0 ug/m3 | 24.1 C | 15 cm, presencia si | rojo | PITIDO
```

Los episodios se anotan una vez y no en cada ciclo porque, si no, una
alarma de dos minutos dejaría ciento veinte filas iguales en `eventos`.

### 6.9 La celda que arranca todo

Cierra un enlace que haya quedado abierto de un intento anterior (si
no, el puerto seguiría tomado), abre el enlace, anota `arranque`,
calibra y corre el bucle principal.

### 6.10 Consultas

`consultar(sql, parámetros)` ejecuta una consulta con marcadores y
devuelve una tabla de pandas. Las tres consultas están explicadas en la
sección 8.

### 6.11 Gráfica

Dibuja la evolución del gas, del polvo y de la temperatura en las
últimas 24 horas, en tres paneles, con los umbrales de amarillo (naranja)
y de rojo (rojo) como líneas punteadas.

### 6.12 Diagnóstico del enlace

Solo para cuando no se encuentra la placa. Lista los puertos serie del
sistema y muestra, sin filtrar, lo que sale por cada uno. Si el puerto
no abre, sugiere la causa: falta de permisos (grupo `dialout`) o el
monitor serie del IDE abierto.

---

## 7. La base de datos (`software/sql/esquema.sql`)

Crea la base `estacion`, sus dos tablas y el usuario `estacion` con
una contraseña de ejemplo que conviene cambiar. Se puede ejecutar varias veces sin dañar
nada: crea solo lo que falta, y el `ALTER USER` deja la contraseña
correcta aunque el usuario ya existiera.

### Tabla `lecturas` — una fila por segundo

| Columna | Tipo | Qué guarda |
|---|---|---|
| `id` | INT | Número de la lectura |
| `tomada_en` | DATETIME | Fecha y hora |
| `mq135_mv` | DECIMAL(7,1) | Tensión del MQ-135; NULL si no era creíble |
| `indice` | DECIMAL(6,2) | Gas en % sobre la línea base |
| `polvo_ugm3` | DECIMAL(6,1) | Polvo estimado en µg/m³ |
| `temperatura` | DECIMAL(4,1) | °C; NULL si el DHT22 no respondió |
| `humedad` | DECIMAL(4,1) | % |
| `distancia_cm` | DECIMAL(5,1) | Distancia del Sharp; 80 quiere decir "80 o más" |
| `presencia` | TINYINT(1) | 1 si había alguien a 20 cm o menos |
| `nivel` | ENUM | `verde`, `amarillo` o `rojo` |
| `ventilador` | TINYINT(1) | 1 si el extractor estaba encendido |
| `buzzer` | TINYINT(1) | 1 si en ese ciclo sonó un pitido |

### Tabla `eventos` — solo lo que pasa

| Columna | Qué guarda |
|---|---|
| `id` | Número del evento |
| `ocurrido_en` | Fecha y hora |
| `tipo` | `arranque`, `calibracion`, `cambio_nivel`, `ventilador_on`, `ventilador_off`, `buzzer_on`, `buzzer_off`, `peligro`, `sensor_invalido`, `esp32_sin_respuesta` o `esp32_recuperada` |
| `detalle` | Texto libre, por ejemplo `verde -> amarillo (manda gas)` |
| `lectura_id` | La lectura que provocó el evento |

### La relación entre las dos tablas

`eventos.lectura_id` es una **clave foránea** hacia `lecturas.id`: cada
evento apunta a la lectura que lo provocó. Así se puede responder "¿qué
medían los sensores justo cuando arrancó el extractor?" sin cruzar fechas
a mano. Tiene `ON DELETE SET NULL`: si se borra una lectura, el evento se
conserva y solo pierde el enlace.

Están separadas porque crecen a ritmos muy distintos: una lectura por
segundo contra un evento de vez en cuando.

---

## 8. Las tres consultas (`software/sql/consultas.sql`)

Las tres usan marcadores `%s`. El notebook las ejecuta en la sección 7;
el archivo `consultas.sql` las tiene sueltas para revisarlas.

**Consulta 1 — Evolución por hora.** Entre dos fechas (en el notebook,
las últimas 24 horas), agrupa las lecturas por hora y da, para cada una,
cuántas lecturas hubo, el promedio y el máximo del gas y del polvo, y la
temperatura máxima. Parámetros: fecha inicial y fecha final.

**Consulta 2 — Trabajo de los actuadores.** Entre dos fechas, cuenta
cuántas veces ocurrió cada tipo de evento y cuándo fue la primera y la
última vez. Ahí se ve cuántas veces arrancó el extractor o sonó la
alarma. Parámetros: fecha inicial y fecha final.

**Consulta 3 — Qué medían los sensores en cada evento.** Cruza las dos
tablas por `lectura_id` (un `JOIN`) y muestra, para cada evento de un
tipo dado, la lectura exacta que lo provocó: gas, polvo, temperatura,
distancia, nivel y presencia. Es la consulta que aprovecha la relación
entre las tablas. Parámetros: el tipo de evento (en el notebook,
`cambio_nivel`) y cuántas filas mostrar (10).

---

## 9. Qué pasa cuando algo falla

| Falla | Qué hace el sistema |
|---|---|
| Una lectura fuera de rango | Se guarda NULL, no se decide con ella y se anota `sensor_invalido` una vez por episodio |
| El gas deja de ser creíble | El nivel del gas se queda como estaba hasta que vuelva una lectura válida |
| El DHT22 no responde | Manda `null`; la temperatura se guarda NULL y el nivel lo deciden el gas y el polvo |
| El Sharp sin alimentación o sin cable | La distancia se guarda NULL y cuenta como sin presencia: el buzzer no suena |
| Llega algo que no es JSON | Se descarta la línea y el bucle sigue |
| La ESP32 deja de mandar | A los 5 s se anota `esp32_sin_respuesta` y el programa sigue vivo |
| Se desconecta el cable USB | Se suelta el puerto, se anota `esp32_sin_respuesta` a los 5 s y se intenta reabrir una vez por segundo |
| La ESP32 vuelve | Se anota `esp32_recuperada` y se retoma |
| Python se detiene | La placa sigue midiendo, pero las salidas se quedan como estaban |

---

## 10. Lo que este montaje no hace

- **No mide ppm de CO₂.** El MQ-135 no distingue gases; el sistema
  informa desviación respecto a la base.
- **Los µg/m³ del polvo son una estimación**, no un valor trazable:
  harían falta un patrón y una cámara de calibración.
- **El Sharp ve solo lo que tiene delante.** Mide en un haz estrecho:
  alguien a un lado de la estación no cuenta como presente. Y por debajo
  de 10 cm su curva se dobla: algo pegado al sensor puede parecer más
  lejos de lo que está.
- **La temperatura del DHT22 no está compensada.** Si el sensor queda
  cerca del regulador o del relé, lee de más.
- **No hay respaldo de energía.** Si se va la luz, se apaga todo.
