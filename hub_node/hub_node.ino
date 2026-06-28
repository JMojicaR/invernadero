/**
 * Hybrid Hub — BLE Central + WiFi bridge
 *
 * Continuously scans BLE for plant node advertisements,
 * decodes and forwards readings to the FastAPI server.
 * Also relays pump commands from server to plant nodes via GATT.
 * Optionally monitors its own sensors if HUB_IS_PLANT is true.
 */

#include "config.h"
#include <WiFi.h>
#include <HTTPClient.h>
#include <DHT.h>
#include <BLEDevice.h>
#include <BLEUtils.h>
#include <BLEScan.h>
#include <BLEAdvertisedDevice.h>
#include <BLEClient.h>
#include <ArduinoJson.h>

#if HUB_IS_PLANT
DHT dht(DHT_PIN, DHT11);
#endif

BLEScan *pScanner = nullptr;
unsigned long lastScan = 0;
unsigned long lastPumpCheck = 0;

// ─────────────────────────────────────────────────
void setup() {
    Serial.begin(115200);
    Serial.println("\n=== Hybrid Hub ===");

    // WiFi
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    Serial.printf("WiFi: connecting to %s", WIFI_SSID);
    int wi = 0;
    while (WiFi.status() != WL_CONNECTED && wi < 30) {
        delay(500); Serial.print("."); wi++;
    }
    if (WiFi.status() != WL_CONNECTED) {
        Serial.println("\nWiFi FAILED — restarting");
        delay(10000);
        ESP.restart();
    }
    Serial.printf("\nWiFi OK. IP: %s\n", WiFi.localIP().toString().c_str());

    // BLE scanner
    BLEDevice::init(HUB_BLE_NAME);
    pScanner = BLEDevice::getScan();
    pScanner->setActiveScan(false);
    pScanner->setInterval(100);
    pScanner->setWindow(99);

    #if HUB_IS_PLANT
    dht.begin();
    pinMode(PUMP_PIN, OUTPUT);
    digitalWrite(PUMP_PIN, LOW);
    #endif

    Serial.println("Hub ready.");
}

void loop() {
    // BLE scan cycle
    if (millis() - lastScan >= SCAN_INTERVAL_SEC * 1000UL) {
        lastScan = millis();
        scanAndForward();
    }

    // Check for pump commands from server
    if (millis() - lastPumpCheck >= 15000) {
        lastPumpCheck = millis();
        checkPumpCommands();
    }

    // If hub is also a plant, read its own sensors
    #if HUB_IS_PLANT
    readOwnSensors();
    #endif

    delay(100);
}

// ─────────────────────────────────────────────────
void scanAndForward() {
    Serial.println("Scanning...");
    BLEScanResults results = pScanner->start(SCAN_DURATION_SEC, false);

    for (int i = 0; i < results.getCount(); i++) {
        BLEAdvertisedDevice dev = results.getDevice(i);
        if (!dev.haveManufacturerData()) continue;

        std::string mfg = dev.getManufacturerData();
        if (mfg.length() < 6) continue;

        uint8_t plant_id = (uint8_t)mfg[0];
        int16_t tx = ((int16_t)(uint8_t)mfg[1] << 8) | (uint8_t)mfg[2];
        float temp = tx / 10.0;
        float hum  = (uint8_t)mfg[3];
        float moist = (uint8_t)mfg[4];
        uint8_t mode_byte = (mfg.length() >= 7) ? (uint8_t)mfg[6] : 0x00;
        const char* mode_str = (mode_byte == 0x01) ? "wifi" : "ble";

        if (temp < -50 || hum > 100 || plant_id == 0) continue;

        Serial.printf("Plant %d [%s]: T=%.1f H=%.0f M=%.0f RSSI=%d\n",
                      plant_id, mode_str, temp, hum, moist, dev.getRSSI());
        postReading(plant_id, temp, hum, moist, mode_str);
    }

    pScanner->clearResults();
}

// ─────────────────────────────────────────────────
void postReading(int plant_id, float temp, float hum, float moist, const char* mode) {
    HTTPClient http;
    http.begin(String(SERVER_URL) + "/readings");
    http.addHeader("Content-Type", "application/json");
    http.setTimeout(5000);

    StaticJsonDocument<200> doc;
    doc["plant_id"] = plant_id;
    doc["temperature"] = temp;
    doc["humidity"] = hum;
    doc["moisture"] = moist;
    doc["mode"] = mode;

    String body;
    serializeJson(doc, body);
    int code = http.POST(body);
    if (code != 200) {
        Serial.printf("POST err %d: %s\n", code, http.getString().c_str());
    }
    http.end();
}

// ─────────────────────────────────────────────────
void checkPumpCommands() {
    HTTPClient http;
    http.begin(String(SERVER_URL) + "/dashboard");
    http.setTimeout(5000);
    if (http.GET() != 200) { http.end(); return; }

    StaticJsonDocument<2048> doc;
    deserializeJson(doc, http.getString());
    JsonArray plants = doc.as<JsonArray>();

    for (JsonObject p : plants) {
        if (p["pump_queued"]) {
            sendPumpViaBLE(p["id"], p["pump_duration"]);
        }
    }
    http.end();
}

// ─────────────────────────────────────────────────
void sendPumpViaBLE(int plant_id, int duration_sec) {
    String name = "Plant-" + String(plant_id);
    Serial.printf("Relay pump to %s: %ds\n", name.c_str(), duration_sec);

    BLEScanResults results = pScanner->start(3, false);
    for (int i = 0; i < results.getCount(); i++) {
        BLEAdvertisedDevice dev = results.getDevice(i);
        if (dev.getName() == name.c_str()) {
            BLEClient *client = BLEDevice::createClient();
            if (client->connect(dev)) {
                BLERemoteService *svc = client->getService(SERVICE_UUID);
                if (svc) {
                    BLERemoteCharacteristic *ch = svc->getCharacteristic(PUMP_CHAR_UUID);
                    if (ch) {
                        uint8_t cmd[2] = {(uint8_t)(duration_sec & 0xFF),
                                          (uint8_t)((duration_sec >> 8) & 0xFF)};
                        ch->writeValue(cmd, 2, true);
                        Serial.println("Pump GATT write OK");
                    }
                }
                client->disconnect();
            }
            break;
        }
    }
    pScanner->clearResults();
}

// ─────────────────────────────────────────────────
#if HUB_IS_PLANT
void readOwnSensors() {
    static unsigned long lastOwn = 0;
    if (millis() - lastOwn < SCAN_INTERVAL_SEC * 1000UL) return;
    lastOwn = millis();

    float temp = dht.readTemperature();
    float hum  = dht.readHumidity();
    int raw = analogRead(MOISTURE_PIN);
    float moist = constrain(map(raw, MOISTURE_AIR, MOISTURE_WATER, 0, 100), 0, 100);
    if (isnan(temp)) temp = -99;
    if (isnan(hum))  hum  = -99;

    Serial.printf("Self: T=%.1f H=%.0f M=%.0f\n", temp, hum, moist);
    postReading(HUB_PLANT_ID, temp, hum, moist, "wifi");
}
#endif
