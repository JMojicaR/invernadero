#include <Adafruit_NeoPixel.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ArduinoJson.h>
#include <esp_now.h>
#include <ESPmDNS.h>
#include "DHT.h"

// --- Configuración Distribuida ---
#define DEVICE_PRIORITY 1      // ¡Cambiar a 2 o 3 para otros dispositivos!
#define HEARTBEAT_INTERVAL 1000 // ms
#define TIMEOUT_THRESHOLD 3000  // ms
#define MAX_PEERS 3
const uint8_t broadcastAddress[] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

struct HeartbeatData {
  uint32_t priority;
  uint8_t mac[6];
};

enum Role { ROLE_SLAVE, ROLE_MASTER };
Role currentRole = ROLE_SLAVE;
bool serverRunning = false;

uint32_t lastHeartbeatTime = 0;
uint32_t lastMasterSeenTime = 0;
uint32_t highestSawPriority = 0;

// --- Configuración Original ---

#define DHT_PIN 8     // Comunication pin for DHT sensor
#define DHTTYPE DHT11 // DHT sensor type
#define RGB_LED 48    // Built in led PIN
#define NUMPIXELS 1   // Número de leds
Adafruit_NeoPixel strip(NUMPIXELS, RGB_LED, NEO_GRB + NEO_KHZ800);
DHT dht(DHT_PIN, DHTTYPE);

const char* ssid = "********";
const char* password = "********";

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

void onDataRecv(const esp_now_recv_info *info, const uint8_t *data, int len) {
  HeartbeatData incoming;
  memcpy(&incoming, data, sizeof(HeartbeatData));
  
  if (incoming.priority > highestSawPriority) {
    highestSawPriority = incoming.priority;
  }
  
  if (incoming.priority > DEVICE_PRIORITY) {
    lastMasterSeenTime = millis();
  }
}

void setupESPNow() {
  if (esp_now_init() != ESP_OK) {
    Serial.println("Error init ESP-NOW");
    return;
  }
  
  esp_now_register_recv_cb(onDataRecv);
  
  esp_now_peer_info_t peerInfo;
  memset(&peerInfo, 0, sizeof(peerInfo));
  memcpy(peerInfo.peer_addr, broadcastAddress, 6);
  peerInfo.channel = 0;  
  peerInfo.encrypt = false;
  
  if (esp_now_add_peer(&peerInfo) != ESP_OK) {
    Serial.println("Error adding peer");
  }
}

void startMasterServices() {
  if (!serverRunning) {
    Serial.println(">>> Promoting to MASTER");
    if (!MDNS.begin("ESP32")) {
      Serial.println("Error setup MDNS");
    } else {
      MDNS.addService("http", "tcp", 80);
      Serial.println("mDNS responder started at ESP32.local");
    }
    
    server.on("/api/estado", HTTP_GET, handleGetEstado);
    server.on("/api/config", HTTP_POST, handlePostConfig);
    server.begin();
    serverRunning = true;
    neopixelWrite(RGB_LED, 0, 0, 100); // Azul for Master
  }
}

void stopMasterServices() {
  if (serverRunning) {
    Serial.println("<<< Demoting to SLAVE");
    server.stop();
    MDNS.end();
    serverRunning = false;
    neopixelWrite(RGB_LED, 0, 100, 0); // Verde for Slave
  }
}

void updateLeaderElection() {
  uint32_t now = millis();
  
  // Enviar heartbeat
  if (now - lastHeartbeatTime > HEARTBEAT_INTERVAL) {
    HeartbeatData me;
    me.priority = DEVICE_PRIORITY;
    WiFi.macAddress(me.mac);
    esp_now_send(broadcastAddress, (uint8_t *)&me, sizeof(HeartbeatData));
    lastHeartbeatTime = now;
  }
  
  // Elección de líder
  if (now - lastMasterSeenTime > TIMEOUT_THRESHOLD) {
    // Si no he visto a nadie mayor que yo por un tiempo, soy Maestro
    currentRole = ROLE_MASTER;
    startMasterServices();
  } else {
    // Hay alguien con mayor prioridad activo
    currentRole = ROLE_SLAVE;
    stopMasterServices();
  }
}

void setup() {
  Serial.begin(115200);
  WiFi.mode(WIFI_AP_STA);
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) { delay(1000); Serial.print("."); }
  Serial.println("\nWiFi Connected. IP: " + WiFi.localIP().toString());

  setupESPNow();
  dht.begin();
  neopixelWrite(RGB_LED, 0, 100, 0); // Comenzar como Verde (Esclavo)
}

void loop() {
  updateLeaderElection();
  if (serverRunning) {
    server.handleClient();
  }
}
