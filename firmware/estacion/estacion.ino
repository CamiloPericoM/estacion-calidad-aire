/*
  Estacion de calidad del aire - nodo de sensores y actuadores
  ESP32 + Arduino

  Esta placa no decide nada: mide, informa, y obedece. Toda la logica
  de umbrales vive en el programa de Python, que recibe las lecturas y
  devuelve las ordenes.

  Se comunica por el puerto serie del cable USB a 115 200 baudios.

  Protocolo, una linea JSON por mensaje en ambos sentidos:

    ESP32 -> PC   {"mq":1234.0,"polvo":615.0,"temp":24.3,"hum":58.1,"dist":1530.0}
    PC -> ESP32   {"rojo":1,"amarillo":0,"verde":0,"buzzer":1,"ventilador":1}

  El campo "buzzer" es un pulso, no un estado: un 1 hace sonar el
  avisador una vez. Python decide cada cuanto lo manda.

  "dist" es la tension del sensor de distancia Sharp en milivoltios, no
  centimetros: la curva para convertirla vive en Python, igual que la
  linea base del polvo, para poder ajustarla sin recargar la placa.

  Si el DHT22 no responde, "temp" y "hum" salen como null y el resto de
  la lectura viaja igual: un sensor caido no puede callar a los otros.

  El ventilador de 50 mm no aparece aqui porque va cableado
  directamente a los 5 V: gira siempre que la placa tenga corriente, y
  no hay nada que controlar.

  LIBRERIAS. En el IDE de Arduino, Herramientas > Administrar
  bibliotecas, buscar e instalar:

    DHT sensor library        (Adafruit)
    Adafruit Unified Sensor   (la pide la anterior)

*/

#include <DHT.h>

// ---- Pines ----------------------------------------------------------
// Las tres entradas analogicas (gas, polvo y distancia) estan en GPIO32,
// GPIO34 y GPIO35, que son del ADC1. El ADC2 deja de funcionar en cuanto
// se enciende la radio WiFi; aunque este proyecto no la usa, asi no hay
// nada que mover si algun dia se usa.
const int PIN_MQ135     = 34;
const int PIN_POLVO_VO  = 35;   // salida analogica del GP2Y1010
const int PIN_POLVO_LED = 25;   // base de Q1, que enciende su LED
const int PIN_DHT22     = 21;
const int PIN_DIST      = 32;   // salida Vo del Sharp GP2Y0A21YK0F

DHT dht(PIN_DHT22, DHT22);

const int PIN_LED_ROJO  = 16;
const int PIN_LED_AMAR  = 17;
const int PIN_LED_VERDE = 18;
const int PIN_BUZZER    = 19;
const int PIN_VENTILA   = 26;   // entrada IN del modulo de rele

/*
  Casi todos los modulos de rele de una sola entrada se activan con el
  pin en BAJO, no en ALTO. Con la logica al derecho el extractor queda
  encendido justo cuando deberia estar apagado, que es lo que se vio en
  las pruebas. Si su modulo fuera de los otros, ponga esto en false.
*/
const bool RELE_ACTIVO_EN_BAJO = true;

// Divisores: el del MQ-135 es 10k/15k y el del polvo 10k/10k.
const float FACTOR_DIVISOR = 25.0 / 15.0;
const float FACTOR_DIVISOR_POLVO = 2.0;

const int MUESTRAS_ADC   = 16;
const int MUESTRAS_POLVO = 15;
const int MUESTRAS_DIST  = 9;
const int MS_ENTRE_DIST  = 12;  // 9 muestras en ~100 ms: unas tres medidas del Sharp
const unsigned long MS_ENTRE_ENVIOS = 1000;
const unsigned long MS_ENTRE_DHT = 2200;   // el DHT22 no admite mas seguido
const int MS_PITIDO = 200;

unsigned long ultimoEnvio = 0;
unsigned long ultimoDHT = 0;
float temperatura = NAN;
float humedad = NAN;
String ordenEntrante = "";

void apagarTodo();
void pruebaDeSalidas();
void ventilador(bool encendido);
float leerMQ135();
float leerPolvo();
float leerDistancia();
float mediana(float *v, int n);
void  refrescarDHT22();
void enviarLectura();
void leerOrdenes();
int  valorDe(String json, String clave);
void aplicarOrden(String json);

void setup() {
  Serial.begin(115200);

  // El rele primero y en este orden: fijar el nivel de reposo antes de
  // declarar el pin como salida evita que chasquee durante el arranque.
  digitalWrite(PIN_VENTILA, RELE_ACTIVO_EN_BAJO ? HIGH : LOW);
  pinMode(PIN_VENTILA, OUTPUT);
  ventilador(false);

  dht.begin();

  pinMode(PIN_POLVO_LED, OUTPUT);
  pinMode(PIN_LED_ROJO, OUTPUT);
  pinMode(PIN_LED_AMAR, OUTPUT);
  pinMode(PIN_LED_VERDE, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);

  apagarTodo();
  pruebaDeSalidas();

  // Verde fijo un segundo: la placa esta lista y esperando ordenes.
  digitalWrite(PIN_LED_VERDE, HIGH);
  delay(1000);
  digitalWrite(PIN_LED_VERDE, LOW);
}

void loop() {
  leerOrdenes();
  refrescarDHT22();

  if (millis() - ultimoEnvio >= MS_ENTRE_ENVIOS) {
    ultimoEnvio = millis();
    enviarLectura();
  }
}

// ---- Salidas --------------------------------------------------------

void ventilador(bool encendido) {
  digitalWrite(PIN_VENTILA,
               RELE_ACTIVO_EN_BAJO ? (encendido ? LOW : HIGH)
                                   : (encendido ? HIGH : LOW));
}

void apagarTodo() {
  digitalWrite(PIN_LED_ROJO, LOW);
  digitalWrite(PIN_LED_AMAR, LOW);
  digitalWrite(PIN_LED_VERDE, LOW);
  digitalWrite(PIN_BUZZER, LOW);
  digitalWrite(PIN_POLVO_LED, LOW);
  ventilador(false);
}

void pruebaDeSalidas() {
  int leds[3] = {PIN_LED_ROJO, PIN_LED_AMAR, PIN_LED_VERDE};
  for (int i = 0; i < 3; i++) {
    digitalWrite(leds[i], HIGH);
    delay(300);
    digitalWrite(leds[i], LOW);
  }
  digitalWrite(PIN_BUZZER, HIGH);
  delay(80);
  digitalWrite(PIN_BUZZER, LOW);
}

// ---- Sensores -------------------------------------------------------

// Promediar varias muestras quita el ruido del ADC, que en el ESP32 es
// bastante visible en una sola lectura.
float leerMQ135() {
  long suma = 0;
  for (int i = 0; i < MUESTRAS_ADC; i++) {
    suma += analogReadMilliVolts(PIN_MQ135);
    delay(2);
  }
  return (suma / (float)MUESTRAS_ADC) * FACTOR_DIVISOR;
}

/*
  Sensor de polvo GP2Y1010AU0F.

  No da una tension continua que baste con leer. Lleva un LED infrarrojo
  y un fotodetector colocados en angulo, de modo que al detector solo le
  llega la luz que dispersan las particulas al cruzar. Como el LED no
  puede estar siempre encendido, el fabricante define un pulso que hay
  que respetar:

    t = 0       se enciende el LED
    t = 280 us  se muestrea  <- este instante es el que importa
    t = 320 us  se apaga el LED
    t = 10 ms   empieza el siguiente pulso

  Muestrear fuera de esa ventana devuelve un numero convincente que no
  significa nada. La conversion a microgramos la hace Python, que es
  quien conoce la linea base medida en aire limpio.
*/
float leerPolvo() {
  float muestras[MUESTRAS_POLVO];

  for (int i = 0; i < MUESTRAS_POLVO; i++) {
    digitalWrite(PIN_POLVO_LED, HIGH);    // Q1 invierte: alto enciende
    delayMicroseconds(280);
    float mv = analogReadMilliVolts(PIN_POLVO_VO) * FACTOR_DIVISOR_POLVO;
    delayMicroseconds(40);                // completa los 320 us del pulso
    digitalWrite(PIN_POLVO_LED, LOW);
    muestras[i] = mv;
    delayMicroseconds(9680);              // el resto del ciclo de 10 ms
  }

  return mediana(muestras, MUESTRAS_POLVO);
}

/*
  Sensor de distancia Sharp GP2Y0A21YK0F.

  Lanza un haz infrarrojo y entrega una tension que sube cuanto mas cerca
  esta lo que tiene delante: unos 0,4 V a 80 cm y unos 2,3 V a 10 cm. No
  pasa de unos 3 V, asi que entra directa al pin, sin divisor.

  Repite la medida cada 38 ms, mas o menos, y entre una y otra su salida
  se queda quieta. Por eso las muestras se reparten en unos 100 ms: asi
  caen sobre varias medidas distintas y no sobre la misma repetida. Y
  mediana, por lo mismo que en el polvo: el LED del Sharp tira pulsos de
  corriente que a veces dejan una muestra suelta muy lejos de las demas.
*/
float leerDistancia() {
  float muestras[MUESTRAS_DIST];
  for (int i = 0; i < MUESTRAS_DIST; i++) {
    muestras[i] = analogReadMilliVolts(PIN_DIST);
    if (i < MUESTRAS_DIST - 1) delay(MS_ENTRE_DIST);
  }
  return mediana(muestras, MUESTRAS_DIST);
}

// Mediana y no promedio: si algo interrumpe una muestra, esa se dispara
// y el promedio se la lleva. La mediana la ignora. Ordena el arreglo en
// su sitio por insercion, que para quince valores sobra.
float mediana(float *v, int n) {
  for (int i = 1; i < n; i++) {
    float x = v[i];
    int j = i - 1;
    while (j >= 0 && v[j] > x) {
      v[j + 1] = v[j];
      j--;
    }
    v[j + 1] = x;
  }
  return v[n / 2];
}

/*
  DHT22 a traves de la libreria de Adafruit.

  Es un sensor lento: el fabricante pide al menos dos segundos entre
  lecturas, y por eso no se consulta en cada ciclo sino cada 2,2 s. La
  libreria devuelve NAN cuando la suma de verificacion de la trama no
  cuadra, que es su forma de decir que la lectura no sirve. Esa
  condicion se traslada tal cual a Python como null, en vez de repetir
  el ultimo valor bueno: un dato viejo disfrazado de actual es peor que
  un hueco declarado.
*/
void refrescarDHT22() {
  if (millis() - ultimoDHT < MS_ENTRE_DHT) return;
  ultimoDHT = millis();

  float g = dht.readTemperature();   // grados Celsius
  float p = dht.readHumidity();

  if (isnan(g) || isnan(p)) {
    temperatura = NAN;
    humedad = NAN;
  } else {
    temperatura = g;
    humedad = p;
  }
}

void enviarLectura() {
  float mq    = leerMQ135();
  float polvo = leerPolvo();
  float dist  = leerDistancia();

  Serial.print("{\"mq\":");
  Serial.print(mq, 1);
  Serial.print(",\"polvo\":");
  Serial.print(polvo, 1);

  Serial.print(",\"temp\":");
  if (isnan(temperatura)) Serial.print("null"); else Serial.print(temperatura, 1);
  Serial.print(",\"hum\":");
  if (isnan(humedad)) Serial.print("null"); else Serial.print(humedad, 1);

  Serial.print(",\"dist\":");
  Serial.print(dist, 1);
  Serial.println("}");
}

// ---- Ordenes --------------------------------------------------------

void leerOrdenes() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n') {
      aplicarOrden(ordenEntrante);
      ordenEntrante = "";
    } else if (c != '\r' && ordenEntrante.length() < 120) {
      ordenEntrante += c;
    }
  }
}

/*
  Se busca cada clave por su nombre en vez de usar una libreria de JSON:
  el mensaje es fijo y corto, y asi el sketch no depende de nada que haya
  que instalar aparte.

  Lo que no se puede dar por sentado es donde cae el valor. json.dumps
  escribe {"rojo": 1} con un espacio despues de los dos puntos, asi que
  contar un numero fijo de caracteres desde la clave aterriza en el
  espacio y lee un cero para todo. Por eso se saltan los blancos en vez
  de contar posiciones.

  Devuelve -1 si la clave no esta, para que una orden incompleta no
  apague una salida que nadie nombro.
*/
int valorDe(String json, String clave) {
  String patron = "\"" + clave + "\":";
  int i = json.indexOf(patron);
  if (i < 0) return -1;

  int j = i + patron.length();
  while (j < (int)json.length() &&
         (json.charAt(j) == ' ' || json.charAt(j) == '\t')) j++;
  if (j >= (int)json.length()) return -1;

  return json.charAt(j) == '1' ? 1 : 0;
}

void aplicarOrden(String json) {
  int rojo  = valorDe(json, "rojo");
  int amar  = valorDe(json, "amarillo");
  int verde = valorDe(json, "verde");
  int vent  = valorDe(json, "ventilador");
  int pitar = valorDe(json, "buzzer");

  if (rojo  >= 0) digitalWrite(PIN_LED_ROJO,  rojo);
  if (amar  >= 0) digitalWrite(PIN_LED_AMAR,  amar);
  if (verde >= 0) digitalWrite(PIN_LED_VERDE, verde);
  if (vent  >= 0) ventilador(vent == 1);

  // El buzzer es un pulso, no un estado: Python decide cada cuanto
  // suena y aqui solo se emite.
  if (pitar == 1) {
    digitalWrite(PIN_BUZZER, HIGH);
    delay(MS_PITIDO);
    digitalWrite(PIN_BUZZER, LOW);
  }
}
