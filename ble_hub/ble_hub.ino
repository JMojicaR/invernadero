/**
 * BLE Hub — Central scanner + WiFi bridge
 *
 * Scans for BLE advertisements from plant nodes, decodes sensor data,
 * forwards to FastAPI server via HTTP POST. Also relays pump commands
 * from server to plant nodes via GATT writes.
 */

#include "config.h"
#include <WiFi.h>
#include <HTTPClient.h>
#include <BLEDevice.h>
#include <BLEUtils.h>
#include <BLEScan.h>
#include <BLEAdvertisedDevice.h>
#include <BLEClient.h>
#include <ArduinoJson.h>

BLEScan *pScanner = nullptr;
unsigned long lastScan = 0;
unsigned long lastPumpCheck = 0;

// ─────────────────────────────────────────────────
void setup() {
    Serial.begin(115200);
    Serial.println("\n=== BLE Hub ===");

    // WiFi
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    Serial.printf("WiFi: connecting to %s", WIFI_SSID);
    int wi = 0;
    while (WiFi.status() != WL_CONNECTED && wi < 30) {
        delay(500); Serial.print("."); wi++;
    }
    if (WiFi.status() != WL_CONNECTED) {
        Serial.println("\nWiFi FAILED — restarting in 10s");
        delay(10000);
        ESP.restart();
    }
    Serial.printf("\nWiFi OK. IP: %s\n", WiFi.localIP().toString().c_str());

    // BLE scanner
    BLEDevice::init("");
    pScanner = BLEDevice::getScan();
    pScanner->setActiveScan(false);  // passive scan saves power
    pScanner->setInterval(100);
    pScanner->setWindow(99);

    Serial.println("Hub ready. Scanning...");
}

// ─────────────────────────────────────────────────
void loop() {
    if (millis() - lastScan >= SCAN_INTERVAL_SEC * 1000UL) {
        lastScan = millis();
        scanAndForward();
    }

    // Check server for pump commands every 15 seconds
    if (millis() - lastPumpCheck >= 15000) {
        lastPumpCheck = millis();
        checkPumpCommands();
    }

    delay(100);
}

// ─────────────────────────────────────────────────
void scanAndForward() {
    Serial.println("Scanning BLE...");
    BLEScanResults results = pScanner->start(SCAN_DURATION_SEC, false);
    int count = results.getCount();

    for (int i = 0; i < count; i++) {
        BLEAdvertisedDevice dev = results.getDevice(i);
        if (!dev.haveManufacturerData()) continue;

        std::string mfg = dev.getManufacturerData();
        if (mfg.length() < 5) continue;

        // Decode manufacturer data (see plant_node for format)
        uint8_t plant_id = (uint8_t)mfg[0];
        int16_t temp_x10 = ((int16_t)(uint8_t)mfg[1] << 8) | (uint8_t)mfg[2];
        float temp = temp_x10 / 10.0;
        float hum  = (uint8_t)mfg[3];
        float moist = (uint8_t)mfg[4];

        if (temp < -50 || hum > 100) continue;  // garbage filter

        Serial.printf("Plant %d: T=%.1f H=%.0f M=%.0f\n", plant_id, temp, hum, moist);
        postReading(plant_id, temp, hum, moist);
    }

    pScanner->clearResults();
    Serial.printf("Forwarded %d plant(s)\n", count);
}

// ─────────────────────────────────────────────────
void postReading(int plant_id, float temp, float hum, float moisture) {
    HTTPClient http;
    http.begin(String(SERVER_URL) + "/readings");
    http.addHeader("Content-Type", "application/json");
    http.setTimeout(5000);

    StaticJsonDocument<200> doc;
    doc["plant_id"] = plant_id;
    doc["temperature"] = temp;
    doc["humidity"] = hum;
    doc["moisture"] = moisture;
    doc["mode"] = "ble";

    String body;
    serializeJson(doc, body);
    int code = http.POST(body);
    if (code != 200) {
        Serial.printf("POST plant %d → HTTP %d: %s\n", plant_id, code, http.getString().c_str());
    }
    http.end();
}

// ─────────────────────────────────────────────────
void checkPumpCommands() {
    HTTPClient http;
    http.begin(String(SERVER_URL) + "/dashboard");
    http.setTimeout(5000);
    int code = http.GET();

    if (code == 200) {
        StaticJsonDocument<2048> doc;
        deserializeJson(doc, http.getString());
        JsonArray plants = doc.as<JsonArray>();

        for (JsonObject p : plants) {
            if (p["pump_queued"]) {
                int plant_id = p["id"];
                int dur = p["pump_duration"];
                sendPumpViaBLE(plant_id, dur);
            }
        }
    }
    http.end();
}

// ─────────────────────────────────────────────────
void sendPumpViaBLE(int plant_id, int duration_sec) {
    String name = "Plant-" + String(plant_id);
    Serial.printf("Sending pump cmd to %s: %ds\n", name.c_str(), duration_sec);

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
                        uint8_t cmd[2] = {(uint8_t)(duration_sec & 0xFF), (uint8_t)((duration_sec >> 8) & 0xFF)};
                        ch->writeValue(cmd, 2, true);
                        Serial.println("Pump cmd written via GATT");
                    }
                }
                client->disconnect();
            }
            break;
        }
    }
    pScanner->clearResults();
}
