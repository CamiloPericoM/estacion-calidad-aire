# Bitácora

Cómo se desarrolló la estación, qué problemas aparecieron y por qué cambió. Las fechas salen de los archivos y del informe. Lo que no quedó documentado aparece como **sin registro**.

## 1. Primer ensamble en Fusion 360
**Antes del 11 de diciembre de 2026**

- **Qué había:** una caja de 178 × 130 × 68,5 mm con la electrónica y un ventilador de 92 mm.
- **Problema:** varias piezas chocaban, entre ellas el PIR y el conector de alimentación. Todo figuraba como acero, con una masa irreal de 2,64 kg.
- **Decisión:** pasar el modelo a FreeCAD y corregirlo.

## 2. Rediseño de la carcasa
**11 de diciembre de 2026**

- **Versión 2:** caja más grande, choques corregidos y cámara separada para los sensores.
- **Versión 3:** se empezó de cero con un túnel de aire horizontal.
- **Versión 4:** sensores y electrónica abajo, extractor arriba.
- **Versión 5, final:** cuatro piezas: cuerpo, dos tapas y una bandeja deslizante para la electrónica. Es la que se imprimió.

El aire del extractor va por un camino distinto al de los sensores, para no alterar las medidas.

| Versión 2 | Versión 3 | Versión 4 | Versión 5 |
|:---:|:---:|:---:|:---:|
| <img src="imagenes/proceso/version2.png" width="200" alt="Versión 2"> | <img src="imagenes/proceso/version3.png" width="200" alt="Versión 3"> | <img src="imagenes/proceso/version4.png" width="200" alt="Versión 4"> | <img src="imagenes/carcasa_piezas.png" width="200" alt="Versión 5"> |

## 3. Electrónica
**11 de diciembre de 2026**

- **Regulador:** se eligió un LM2596, porque un L7805 habría disipado unos 5 W.
- **Protección:** un diodo evita que el USB alimente la línea de 5 V al programar.
- **Placa:** se diseñó en KiCad para 70 × 90 mm. Se soldó en placa perforada siguiendo una guía de 30 × 30 agujeros, por el [lado de componentes](electronica/Placa_perforada_componentes.jpg) y el [lado del cobre](electronica/Placa_perforada_cobre.jpg). La guía es anterior a los cambios de sensores y pines de la etapa 5.
- **Problema:** la primera versión dejaba la ESP32 montada al revés. Se corrigió antes de terminar el diseño.

<img src="imagenes/baquela.png" width="650" alt="Baquela por ambos lados">

## 4. Primera versión con panel web
**15 de diciembre de 2026**

- **Qué se hizo:** una versión inicial en MicroPython guardaba las lecturas en MySQL y las mostraba en una página web que se actualizaba cada 30 segundos.
- **Qué se probó:** los cambios de nivel y el encendido del extractor quedaron registrados.
- **Decisión:** la versión final pasó a Arduino y al cable USB, con toda la decisión en Python. El informe explica que así se evitaban los retrasos de la red y los cambios de dirección. El panel web no forma parte del sistema entregado.

<img src="imagenes/proceso/panel_web.jpg" width="560" alt="Panel web de la primera versión">

## 5. Integración y pruebas
**15 y 16 de diciembre de 2026**

| Problema | Causa | Solución |
|---|---|---|
| La ESP32 ignoraba las órdenes | Un espacio en el JSON hacía leer siempre cero | El firmware salta los espacios y Python envía JSON compacto |
| El extractor giraba con aire limpio | El relé se activa en bajo | La inversión quedó en una sola constante |
| El DHT22 falló 273 de 287 lecturas | Sin registro; ocurría en GPIO4 | Se movió a GPIO21 |
| La detección de personas no servía para fijar una distancia | El PIR no mide distancia | Se cambió por un Sharp, con límite de 20 cm, montado en la misma ventana del PIR |
| El Sharp daba una lectura saturada | GPIO27 quedaba fijo en 3,3 V | Se movió a GPIO32 |
| No se recuperaba al reconectar el USB | Python seguía usando el puerto anterior | Reabre el puerto una vez por segundo |
| Se repetían los avisos en la base | Se guardaba uno por ciclo | Se guarda uno por episodio |

### Problema sin resolver: contactos dentro de la caja
Al montar todo, los sensores de gas y polvo caían a 0 V a la vez, probablemente por un contacto común flojo. La ESP32 tomaba ese valor como válido y calibraba mal, lo que inflaba las lecturas de gas.

**Qué se hizo:** la validación se apoyó en una sesión final con el gas bien calibrado. Quedaron como mejora los conectores con traba y un límite mínimo más alto.

## 6. Validación y entrega
**16 de diciembre de 2026**

- Se cumplieron 10 de 11 pruebas.
- **Polvo, parcial:** hubo respuesta en sesiones anteriores, pero el sensor quedó sin señal en la final.

<img src="imagenes/proceso/sensor_polvo.jpg" width="180" alt="Sensor de polvo Sharp usado en la estación">

- Al terminar, el MQ-135 cayó a 0 V y la ESP32 dejó de responder. El programa registró la falla y cerró con normalidad.
- **Sin registro:** código de la versión con panel web, parámetros de impresión y cambios hechos en la placa al soldarla.

## Lo aprendido

- Dejar la decisión en Python permitió ajustar los umbrales sin reprogramar la placa.
- Hay que comprobar que un sensor está conectado antes de calibrarlo.
- Un prototipo que funciona en la mesa puede fallar por los contactos al meterlo en la caja.
- Los planos deben actualizarse cuando cambia el circuito.
