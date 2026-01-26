#include <Adafruit_NeoPixel.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ArduinoJson.h>
#include "DHT.h"

#define DHT_PIN 8     // Comunication pin for DHT sensor
#define DHTTYPE DHT11 // DHT sensor type
#define RGB_LED 48    // Built in led PIN
#define NUMPIXELS 1   // Número de leds
Adafruit_NeoPixel strip(NUMPIXELS, RGB_LED, NEO_GRB + NEO_KHZ800);
DHT dht(DHT_PIN, DHTTYPE);

const char* ssid = "Totalplay-02AE";
const char* password = "02AECF1EE6MDwQak";

WebServer server(80);

void handleGetEstado() {
  
  delay(2000);
  float h = dht.readHumidity();
  float t = dht.readTemperature();
  if (isnan(h) || isnan(t)) {
    Serial.println(F("Error al leer el sensor DHT11"));
    return;
  }

  StaticJsonDocument<200> doc;
  doc["Humedad"] = h;
  doc["Temperatura"] = t;
  
  String jsonResponse;
  serializeJson(doc, jsonResponse);
  server.send(200, "application/json", jsonResponse);
}

void handlePostConfig() {
  if (server.hasArg("plain") == false) {
    server.send(400, "text/plain", "Body vacio");
    return;
  }

  String body = server.arg("plain");
  StaticJsonDocument<200> doc;
  DeserializationError error = deserializeJson(doc, body);

  if (error) {
    server.send(400, "text/plain", "JSON invalido");
    return;
  }

  // Extraer datos del JSON
  const char* LedColor = doc["color"];
  int threshold = doc["threshold"];
  char color = LedColor[0];
  switch (color){
    case 'R':
      neopixelWrite(RGB_LED, 100, 0, 0);
      break;

    case 'G':
      neopixelWrite(RGB_LED, 0, 100, 0);
      break;
    
    case 'B':
      neopixelWrite(RGB_LED, 0, 0, 100);
      break;

    default:
      neopixelWrite(RGB_LED, 0, 0, 0);
      break;
  }

  Serial.print("Led Color: "); Serial.println(LedColor);
  Serial.print("Threshold: "); Serial.println(threshold);

  server.send(200, "application/json", "{\"message\":\"configuracion recibida\"}");
}

void setup() {
  // put your setup code here, to run once:
  Serial.begin(115200);
  WiFi.begin(ssid, password);
  WiFi.setTxPower(WIFI_POWER_8_5dBm);
  WiFi.setSleep(false);
  while (WiFi.status() != WL_CONNECTED) { delay(1000); Serial.println("."); }
  Serial.println(WiFi.localIP());

  server.on("/api/estado", HTTP_GET, handleGetEstado);
  server.on("/api/config", HTTP_POST, handlePostConfig);
  
  server.begin();
  dht.begin();

}

void loop() {
  // put your main code here, to run repeatedly:

  server.handleClient();

}
