//Huerto hidroponico 2026
// -------------------- BLYNK --------------------
#include "secrets.h"
#define BLYNK_TEMPLATE_ID   "TMPL5QtqHJfXA"
#define BLYNK_TEMPLATE_NAME "Quickstart Device"
#define BLYNK_PRINT Serial


// --------------------LIBRERÍAS --------------------

#include <WiFi.h>
#include <WiFiClient.h>
#include <BlynkSimpleEsp32.h>
#include <DHT.h> //Incluimos librería del sensor DHT11
#include <FastLED.h> //Incluimos librería de la tira LED
#include <ThingSpeak.h>

// -------------------- WIFI --------------------

WiFiClient wifiClient;
BlynkTimer timer;

// --------------------THINGSPEAK --------------------
constexpr unsigned long THINGSPEAK_CHANNEL_ID = 2291497;


//-------------------- CONFIGURACIÓN SENSOR SUELO CAPACITIVO V1.2 --------------------
const int SENSOR_SUELO = 34;       // Pin analógico del sensor capacitivo
const int RELAY_PIN = 26;      // Pin digital del relé
constexpr int SUELO_SECO = 2400;   // Valor seco → activa riego
constexpr int SUELO_MOJADO = 1800;   // Valor húmedo → desactiva riego
bool bombaActiva = false;
const unsigned long TIEMPO_RIEGO = 1000UL;   // Establemcemos constante con sufijo UL (el compilador tratará como numero entero largo sin signo)3 s de riego
const unsigned long INTERVALO = 150000UL;  // 60s para empezar nuevo ciclo de riego

unsigned long tiempoInicioRiego = 0;
unsigned long ultimoChequeoDeSuelo = 0;



//-------------------- CONFIGURACIÓN SENSOR DHT11 --------------------
const int DHTPIN = 4;      // Pin donde está conectado el DHT11
const int DHTTYPE = DHT11;  // Tipo de sensor en uso 
DHT dht(DHTPIN, DHTTYPE);   // Inicializamos el sensor DHT | Declaramos objeto tipo DHT 

//-------------------- RANGOS DE TEMPERATURA --------------------
// Temperatura minima de 15ºC y maxima de 30ºC | Humedad minima de 40% y Humedad maxima de 60%
constexpr float TEMPERATURA_MIN = 15.0;
constexpr float TEMPERATURA_MAX = 30.0;
constexpr float HUMEDAD_MIN  = 40.0;
constexpr float HUMEDAD_MAX  = 60.0;

// -------------------- TIEMPOS (ms) --------------------
constexpr unsigned long LECTURA_INTERVALO  = 15000;
constexpr unsigned long ENVIO_INTERVALO  = 15000;


/* ================= VARIABLES DE TEMPERATURA Y HUMEDAD ================= */
float temperatura = NAN;
float humedad = NAN;
bool alarmaTemperaturaActiva = false;
bool alarmaHumedadActiva  = false;

// -------------------- CONFIGURACIÓN DE LA TIRA LED --------------------
const uint8_t LED_PIN = 5;        // Pin de datos D5 para la Tira
const uint16_t NUM_LEDS = 146;    // Cantidad de LEDs que tiene la tira | cambiar a const uint8_t en caso de que la tira tenga menos de 255 LEDS
const uint8_t BRIGHTNESS = 80;    // Brillo seguro para powerbank (0-255)| Aparte va conectado el ESP32
CRGB leds[NUM_LEDS];               // Declaramos objeto CRGB Array (3bytes de memoria- 1 cada color) con nombre leds y le pasamos [tamaño de la tira] para encender los indicados

// -------------------- CONFIGURACIÓN DEL SENSOR LDR --------------------
const uint8_t LDR_PIN = 35;   //Pin de datos D35 para salida del modulo LDR | Menos memoria y adecuado ya que solo tendremos 2 valores posibles
bool estadoLEDManual = false;  // Control desde Blynk
bool estadoLEDLDR    = false;  // Control automático por LDR // Histéresis: evitamos parpadeos      
unsigned long tCambio = 0;    // Almacena el tiempo del último cambio
const int DEBOUNCE_TIME = 1000; // 1 segundo de estabilidad

//-----------------FUNCIONES BLYNK-------------------------
BLYNK_WRITE(V0){
  int value = param.asInt(); // Valor que llega del V0 al la variable
  Blynk.virtualWrite(V1, value); //Actualizar estado
}

BLYNK_WRITE(V11){
  int value = param.asInt();// Valor que llega del V11 al la variable
  estadoLEDManual = value; // Actualiza el estado manual
  if (estadoLEDManual) {
    fill_solid(leds, NUM_LEDS, CRGB::Blue);
    Serial.println("LED activado desde Blynk");
  } else {
    FastLED.clear();
    Serial.println("LED desactivado desde Blynk");
  }
  FastLED.show();
}

BLYNK_CONNECTED(){ //Se llama a la función cada vez que el dispositivo se concecta a blynk cloud
  // Change Web Link Button message to "Congratulations!"
  Blynk.setProperty(V3, "offImageUrl", "https://static-image.nyc3.cdn.digitaloceanspaces.com/general/fte/congratulations.png");
  Blynk.setProperty(V3, "onImageUrl",  "https://static-image.nyc3.cdn.digitaloceanspaces.com/general/fte/congratulations_pressed.png");
  Blynk.setProperty(V3, "url", "https://docs.blynk.io/en/getting-started/what-do-i-need-to-blynk/how-quickstart-device-was-made");
}

// This function sends Arduino's uptime every second to Virtual Pin 2.
void myTimerEvent(){ //Enviar valor en cada momento | No mandar mas de 10 valores por segundo
  Blynk.virtualWrite(V2, millis() / 1000);
}


// -------------------- FUNCIÓN PARA SENSOR SUELO V1.2 (HUMEDAD SUELO) --------------------
void controlarRiego() {
  unsigned long ahora = millis();//guardamos en la variable ahora la funcion millis| y unsigned para evitar desbordamiento de datos 49,7 dias se guarda el dato
  
  int valorSuelo = analogRead(SENSOR_SUELO); // Leer sensor capacitivo
  Serial.printf("Sensor suelo: %d\n", valorSuelo);

   if (!bombaActiva) {
    // Solo activar si el suelo está seco y ha pasado el intervalo desde el último riego
    if (valorSuelo <= SUELO_SECO && (ahora - ultimoChequeoDeSuelo >= INTERVALO)) {
        digitalWrite(RELAY_PIN, LOW);   // Encender bomba (activo LOW)
        bombaActiva = true;
        tiempoInicioRiego = ahora;
        Serial.println("Riego ACTIVADO");
        }
    } else {
        // Si la bomba está activa, revisa si ya pasó el tiempo de riego
        if (ahora - tiempoInicioRiego >= TIEMPO_RIEGO) {
          digitalWrite(RELAY_PIN, HIGH);  // Apagar bomba (activo LOW)
          bombaActiva = false;
          ultimoChequeoDeSuelo = ahora;  // Marca inicio del intervalo
          Serial.println("Riego DESACTIVADO");
        }
    }

  float humedadSuelo = humedadPorcentaje(valorSuelo); //La función humedadPorcentaje nos retorna el valor del sensor de suelo en porcentaje
  Blynk.virtualWrite(V8, humedadSuelo); // Enviamos el valor en porcentaje guardado en variable humedadSuelo a la app de Blynk en el movil
}

// -------------------- FUNCIÓN PARA CONVERTIR (HUMEDAD SUELO) EN PORCENTAJE --------------------
float humedadPorcentaje(int valorSuelo) {
    const int maxSeco = 2600;  // Declaramos variables de valor minimo de humedad 0%- El sensor se mueve en un rango de 2600 a 2300
    const int minHumedo = 600; // Declaramos variables de valor maximo de humedad 100%- El sensor se mueve en un rango a partir de 1800 hasta los 600
    if (valorSuelo >= maxSeco) return 0.0;// Limitar valores fuera del rango por encima del minimo de humedad
    if (valorSuelo <= minHumedo) return 100.0;// Limitar valores fuera del rango por debajo del máximo de humedad
    float porcentaje = (float)(maxSeco - valorSuelo) * 100.0 / (maxSeco - minHumedo);// Mapear linealmente desde 0 a 100% y guardar en variable porcentaje
    return porcentaje; //Enviamos el porcentaje a la funcion de controlarRiego
}

// -------------------- FUNCIÓN PARA SENSOR DHT11 (HUMEDAD/TEMPERATURA) --------------------
void leerSensorDHT() { //Creamos nueva funcion para la lectura del sensor DHT11 
  humedad = dht.readHumidity(); //guardamos en la variable tipo float el valor que obtemos del sensor de humedad 
  temperatura = dht.readTemperature(); //guardamos en la variable tipo float el valor que obtemos del sensor de temepratura 

  if (isnan(humedad) || isnan(temperatura)) { // Validación de lecturas | isnan=isNotaNumber evitar que el sensor mande valor NaN
    Serial.println("Error al leer del sensor DHT11"); //Mostrar por monitor mensaje de Error en la lectura del sensor
    return;
  }
  Serial.printf(" %.1f °C |  %.1f %%\n", temperatura, humedad); //Mostrar por monitor ambos valores

  //-------------------- Enviar a Blynk --------------------
  Blynk.virtualWrite(V13, humedad);//Enviamos a la aplicacion Blynk los datos de Humedad
  Blynk.virtualWrite(V12, temperatura); //Enviamos a la aplicacion Blynk los datos de Temperatura
  
  //Creamos dos alarmas. Cada una nos alertará que los valores de humedad y temperatura no son adecuados y están "fuera de rnago"
  // -------------------- ALARMA TEMPERATURA --------------------
  if (temperatura < TEMPERATURA_MIN || temperatura > TEMPERATURA_MAX){ //Si la temperatura es menor que la minima o la maxima entonces
    if (!alarmaTemperaturaActiva) { //envia alarma si no está activa
      Blynk.logEvent("temperatura_fuera_rango",String("⚠️ Temperatura fuera de rango: ") + temperatura + " °C");
      Blynk.virtualWrite(V10, "¡Temperatura fuera de rango!");
      alarmaTemperaturaActiva = true; //Cambiamos a estado TRUE
    }
    Blynk.virtualWrite(V15, 255); // LED encendido de temperatura en app blynk 
    
  }else{
    Blynk.virtualWrite(V15, 0); // LED apagado
    alarmaTemperaturaActiva = false; // reset de la alarma
  }

   // -------------------- ALARMA HUMEDAD--------------------
  if (humedad < HUMEDAD_MIN || humedad > HUMEDAD_MAX) {//Si la Humedad es menor que la minima o la maxima 
    if (!alarmaHumedadActiva) {
      Blynk.logEvent("humedad_fuera_rango",String("⚠️ Humedad fuera de rango: ") + humedad + " %");
      Blynk.virtualWrite(V9, "¡Humedad fuera de rango!");
      alarmaHumedadActiva = true;//Cambiamos a estado TRUE
    }
    Blynk.virtualWrite(V14, 255); // LED encendido de humedad en app blynk 
  }else {
    Blynk.virtualWrite(V14, 0);   // LED apagado
    alarmaHumedadActiva = false; // reset de la alarma
  }
}

// Control de tira LED con LDR
void controlarLED() {

  if (estadoLEDManual) return;  //  prioridad manual
  const int valorLDR = digitalRead(LDR_PIN); //Guardamos en variable valorLDR el valor (HIGH -LOW) del LDR
  unsigned long now = millis();
  
  // Dependiendo de si detecta 1 o 0 La tira de LED se encenderá o apagará
  //Ponemos 2 condiciones. La primera que si se detecta oscuridad y la tira está encendida 
  //Segunda condición. Calcular tiempo desde el ultimo cambio de estado y compararlo con el tiempo de seguridad DEBOUNCE_TIME 1000ms 
  if (valorLDR != estadoLEDLDR && (now - tCambio > DEBOUNCE_TIME)) { //Si el valor del sensor es diferente al guardado en variable y si se cumple el tiempo de cambio de estado
    
    if (valorLDR == HIGH) { //Encender tira de LEDS si el valor es 1
      fill_solid(leds, NUM_LEDS, CRGB::Blue); //Utilizamos la función global fill_solid y "rellena" la tira led con luz Azul
      Serial.println("Estado estable. Oscuridad: LEDs encendidos");//Mostrar mensaje por monitor 
      estadoLEDLDR = true;
    } 
    else if (valorLDR == LOW) { // Apagar LEDs
      FastLED.clear(); // Apaga todos los LEDs
      Serial.println("Estado estable. Luz: LEDs apagados"); //Mostrar mensaje por monitor 
      estadoLEDLDR = false;
    }
    FastLED.show();        //  Envía los datos a la tira |
      // Sincronizamos el estado y guardar el nuevo estado. Autocorregible.
    tCambio = now;         // Reiniciamos el cronómetro de estabilidad
    Blynk.virtualWrite(V11, estadoLEDLDR); //Actualiza automaticamente el boton con el  valor que haya 
  }
}


void enviarThingSpeak() { //Creamos nueva funcion para enviar datos del sensor DHT11 a campos en los correspondientes canales de ThingSpeak
  if (isnan(temperatura) || isnan(humedad)) return;
  float lecturaSuelo = analogRead(SENSOR_SUELO);
  float humedadSuelo = (float)humedadPorcentaje(lecturaSuelo);
  
  // Field 2 → temperatura, Field 3 → humedad
  ThingSpeak.setField(2, temperatura);
  ThingSpeak.setField(3, humedad);
  ThingSpeak.setField(4, estadoLEDLDR ? 1 : 0);
  ThingSpeak.setField(8, humedadSuelo);

  int status = ThingSpeak.writeFields(THINGSPEAK_CHANNEL_ID,THINGSPEAK_WRITE_API_KEY);

  if (status == 200) {
    Serial.println("ThingSpeak: datos enviados correctamente");
  } else {
    Serial.printf("ThingSpeak error: %d\n", status);
  }
}



// -------------------- SETUP: inicialización --------------------
void setup() {
  delay(2000);           // Un margen de seguridad para la energia que entra se estabilice
  Serial.begin(115200);  //Iniciamos monitor serial a 115200 baudios
  
  pinMode(RELAY_PIN, OUTPUT); //Declarar el pin 26 Relé como salida
  pinMode(LDR_PIN, INPUT); //Declarar el pin LDR como entrada
  dht.begin(); // Inicializamos el sensor DHT11

  // Inicializa la tira
  FastLED.addLeds<WS2812B, LED_PIN, GRB>(leds, NUM_LEDS); //Función para mapear la tira Led. Pasamos el tipo de tira, GPIO del ESP32 que usamos para DIN, GRB orden de colores. Le pasamos 
  FastLED.setBrightness(BRIGHTNESS); //Se iluminará acorde al valor indicado. Está limitado para proteger todo el circuito. Pero ilumina bastante
  FastLED.clear();// Apaga todos los LEDs al inicio. Mejor para evitar datos basura al encender el ESP32
  FastLED.show();// Manda los datos del Array a la tira de LEDs. Enciende todos los LEDs de azul --> Mejor para el huerto
  Serial.println("Sistema de Huerto 2026 Iniciado...");
  Serial.println(F("Sensor DHT11 iniciado"));

  //Funciones para el control de datos en app y nube de IoT
  Blynk.begin(BLYNK_AUTH_TOKEN, WIFI_SSID, WIFI_PASS);
  ThingSpeak.begin(wifiClient);
   
  // Lectura y envío programados cada 15 s/ Son 15 segundos para que de tiempo a enviar los datos al canal IoT thingSpeak
  timer.setInterval(LECTURA_INTERVALO, leerSensorDHT);
  timer.setInterval(ENVIO_INTERVALO, enviarThingSpeak);
  timer.setInterval(5000L, controlarRiego); // cada 5 segundos | //Funcion bomba de agua que activa riego acorde lecturas del sensor del suelo
}

// -------------------- LOOP: lectura del sensor y control de la tira --------------------
void loop() {
  Blynk.run();   // Mantiene la app Blynk activa
  timer.run();   // Ejecuta funciones temporizadas
  //controlarRiego(); 
  controlarLED();
  
}





