# Estación de calidad del aire con ventilación automática

Vigila gas, polvo y temperatura en un recinto cerrado, enciende un extractor cuando el aire se degrada y avisa con un pitido si hay una persona cerca. Cada lectura queda guardada en una base de datos.

| Estación armada | Diseño de la carcasa |
|:---:|:---:|
| <img src="imagenes/estacion_armada.jpg" height="330" alt="Estación armada con sus dos ventiladores"> | <img src="imagenes/carcasa_explosionada.png" height="330" alt="Vista explosionada de la carcasa"> |

> [!WARNING]
> **Este proyecto puede estar incompleto.** Es un trabajo académico: revise a fondo los planos, el código, las conexiones y las piezas antes de usarlo o construirlo.

**Estado:** sistema construido, probado y entregado en diciembre de 2026. Cumplió 10 de 11 pruebas; la del sensor de polvo fue parcial.

## Cómo funciona

```mermaid
flowchart LR
    S[Sensores] --> E[ESP32<br>mide y obedece]
    E -- lectura JSON por USB --> P[Python<br>decide]
    P -- órdenes --> E
    P --> D[(MySQL<br>recuerda)]
    E --> A[Semáforo, extractor y buzzer]
```

La lógica está en Python, así que los umbrales se ajustan sin volver a programar la ESP32.

| Magnitud | Pasa a amarillo | Pasa a rojo |
|---|---|---|
| Gas, respecto al aire de referencia | > 15 % | > 35 % |
| Polvo estimado | > 35 µg/m³ | > 55 µg/m³ |
| Temperatura | > 28 °C | > 32 °C |

- Manda la magnitud más grave.
- En **rojo** se enciende el extractor. Si además hay alguien a 20 cm o menos, suena un pitido cada 10 s.
- Cada nivel baja con un umbral menor que el de subida, para que el relé no conmute sin parar.

## Resultados

| Dato registrado en unas 24 h de pruebas | Valor |
|---|---|
| Lecturas guardadas | 5095 |
| Eventos guardados | 522 |
| Arranques del extractor | 47 |
| Alarmas sonoras | 59 |

En la sesión de validación, un marcador destapado cerca del sensor llevó el gas de −0,8 % a 19,4 % y luego a 67,6 %: de verde a rojo en dos lecturas.

<img src="imagenes/sesion_validacion.png" width="560" alt="Gas y distancia durante la sesión de validación">

Parte de las lecturas de gas anteriores a esa sesión se tomaron con un contacto flojo y no son confiables. El [informe](docs/Informe_final.pdf) lo explica junto con el plan de pruebas.

## Hardware final

| Elemento | Función | Pin de la ESP32 |
|---|---|---|
| MQ-135 | Gas | GPIO34, divisor 10k/15k |
| GP2Y1010AU0F | Polvo | GPIO35, divisor 10k/10k; LED en GPIO25 |
| DHT22 | Temperatura y humedad | GPIO21 |
| Sharp GP2Y0A21YK0F | Distancia a una persona | GPIO32 |
| LED rojo, amarillo y verde | Semáforo | GPIO16, 17 y 18, con 220 Ω |
| Buzzer | Alarma | GPIO19 |
| Relé y dos ventiladores de 92 mm (12 V) | Extractor | GPIO26, activo en bajo |

La fuente es de 12 V y un LM2596 entrega los 5 V. Un ventilador de 50 mm gira siempre.

> **Atención:** los archivos de `electronica/` y `mecanica/` son del diseño inicial y no se actualizaron con los últimos cambios. Para armar el sistema final, use la tabla anterior.

| Diferencia | Planos | Sistema final |
|---|---|---|
| Detección de personas | PIR en GPIO27 | Sharp en GPIO32 |
| DHT22 | GPIO4 | GPIO21 |
| Divisores | 10k/20k en ambos | 10k/15k (gas) y 10k/10k (polvo) |
| Resistencias de los LED | 150 Ω | 220 Ω |
| Pulsador manual | GPIO13 | El firmware no lo usa |
| Tapa frontal | Ventana para el PIR | El Sharp ocupa esa misma ventana |

## Contenido

| Carpeta | Qué hay |
|---|---|
| [`firmware`](firmware) | Programa de la ESP32 (Arduino) |
| [`software`](software) | Notebook de Python y base de datos MySQL |
| [`electronica`](electronica) | Esquemático y placa de 70 × 90 mm en KiCad, y guía para armarla en placa perforada de 30 × 30 agujeros |
| [`mecanica`](mecanica) | Carcasa en FreeCAD, STEP y 4 STL |
| [`docs`](docs) | Instalación, documentación técnica e informe |
| [`BITACORA.md`](BITACORA.md) | Cómo se desarrolló y qué problemas aparecieron |

## Puesta en marcha

1. Crear la base con `software/sql/esquema.sql`.
2. Cargar `firmware/estacion/estacion.ino` en la ESP32.
3. Conectar los 12 V y esperar de 5 a 10 minutos.
4. Ejecutar `software/python/estacion.ipynb` desde la primera celda.

Los comandos y librerías están en la [guía de instalación](docs/Instalacion.md). Para probar sin la placa, use `SIMULAR = True` en la configuración del notebook; la base de datos sigue siendo necesaria.

## Limitaciones y mejoras

- El MQ-135 da un índice relativo, no partes por millón de CO₂.
- Los µg/m³ son una estimación sin instrumento de referencia, y el sensor de polvo quedó sin señal en la sesión final.
- Un sensor desconectado puede pasar por válido durante la calibración. Falta elevar el límite mínimo aceptado.
- Conviene usar conectores con traba y actualizar los planos al diseño final.

## Créditos

Proyecto en grupo para **Programación Mecatrónica 2**, Ingeniería Mecatrónica, Universidad de Pamplona.

- **Diseño CAD, diseño de la placa e impresión 3D:** Juan Camilo Perico Mogollón
- **Código de la ESP32, Python y base de datos:** un compañero de grupo, con apoyo de IA
- **Informe, armado y soldadura de la placa perforada:** mis dos compañeros de grupo

El CAD incluye modelos de componentes comerciales hechos por terceros. La carcasa es diseño del proyecto.

**Uso de IA:** se utilizó Claude (Anthropic) como apoyo en el diseño y la documentación. El código también se hizo con ayuda de IA.

## Licencia

[MIT](LICENSE). No cubre los modelos de componentes comerciales incluidos en el CAD, que pertenecen a sus autores.
