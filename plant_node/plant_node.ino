/**
 * Hybrid Plant Node — BLE primary, WiFi fallback
 *
 * State machine:
 *   WAKE → scan for hub → HUB FOUND? → BLE mode (advertise + GATT pump)
 *                                      → WIFI mode (POST readings + HTTP pump poll)
 *
 * On hub lost (RSSI < threshold for 3 cycles): switch BLE → WiFi
 * On hub found (in WiFi mode, periodic scan): switch WiFi → BLE
 */

#include "config.h"
#include <WiFi.h>
#include <HTTPClient.h>
#include <DHT.h>
#include <BLEDevice.h>
#include <BLEAdvertising.h>
#include <BLEUtils.h>
#include <BLEServer.h>
#include <BLEScan.h>
#include <BLEAdvertisedDevice.h>
#include <ArduinoJson.h>
#include "esp_sleep.h"

DHT dht(DHT_PIN, DHT11);

RTC_DATA_ATTR int boot_count = 0;
RTC_DATA_ATTR int hub_lost_count = 0;
RTC_DATA_ATTR bool last_mode_ble = true;  // true=BLE, false=WiFi

BLEAdvertising *pAdvertising = nullptr;
BLEServer *pServer = nullptr;
bool pump_triggered = false;
int  pump_duration = 0;

// ─────────────────────────────────────────────────
class PumpCallback : public BLECharacteristicCallbacks {
    void onWrite(BLECharacteristic *pChar) override {
        std::string val = pChar->getValue();
        if (val.length() >= 2) {
            pump_duration = (uint8_t)val[0] | ((uint8_t)val[1] << 8);
            pump_triggered = true;
            Serial.printf("Pump via BLE: %ds\n", pump_duration);
        }
    }
};

// ─────────────────────────────────────────────────
void setup() {
    Serial.begin(115200);
    boot_count++;
    Serial.printf("\n=== Hybrid Node %d — Boot #%d ===\n", PLANT_ID, boot_count);

    pinMode(PUMP_PIN, OUTPUT);
    digitalWrite(PUMP_PIN, LOW);

    // Read sensors (common for both modes)
    dht.begin();
    delay(250);
    float temp = dht.readTemperature();
    float hum  = dht.readHumidity();
    int raw_moisture = analogRead(MOISTURE_PIN);
    float moisture = map(raw_moisture, MOISTURE_AIR, MOISTURE_WATER, 0, 100);
    moisture = constrain(moisture, 0, 100);
    if (isnan(temp)) temp = -99;
    if (isnan(hum))  hum  = -99;

    Serial.printf("Sensors: T=%.1f H=%.1f M=%.0f%%\n", temp, hum, moisture);

    // Decide mode
    bool hub_found = scanForHub();

    if (hub_found) {
        hub_lost_count = 0;
        last_mode_ble = true;
        runBLEMode(temp, hum, moisture);
    } else {
        hub_lost_count++;
        if (last_mode_ble && hub_lost_count >= HUB_LOST_CYCLES) {
            // Fallback to WiFi
            last_mode_ble = false;
            Serial.println("Hub lost 3 cycles → switching to WiFi mode");
        }
        if (!last_mode_ble) {
            runWiFiMode(temp, hum, moisture);
        } else {
            // Hub not found but still in BLE grace period — advertise anyway
            runBLEMode(temp, hum, moisture);
        }
    }

    goToSleep();
}

void loop() {}

// ─────────────────────────────────────────────────
bool scanForHub() {
    BLEDevice::init("");
    BLEScan *pScan = BLEDevice::getScan();
    pScan->setActiveScan(false);
    pScan->setInterval(50);
    pScan->setWindow(49);

    BLEScanResults results = pScan->start(3, false);
    for (int i = 0; i < results.getCount(); i++) {
        BLEAdvertisedDevice dev = results.getDevice(i);
        String name = dev.getName().c_str();
        if (name.startsWith(HUB_BLE_PREFIX) && dev.getRSSI() > HUB_RSSI_THRESHOLD) {
            Serial.printf("Hub found: %s RSSI=%d\n", name.c_str(), dev.getRSSI());
            pScan->clearResults();
            return true;
        }
    }
    pScan->clearResults();
    Serial.println("Hub not found");
    return false;
}

// ─────────────────────────────────────────────────
// BLE MODE: advertise readings, listen for GATT pump commands
// ─────────────────────────────────────────────────
void runBLEMode(float temp, float hum, float moisture) {
    Serial.println(">>> BLE MODE <<<");

    // Encode manufacturer data
    uint8_t mfg[7];
    mfg[0] = PLANT_ID;
    int16_t tx = (int16_t)(temp * 10);
    mfg[1] = (tx >> 8) & 0xFF;
    mfg[2] = tx & 0xFF;
    mfg[3] = (uint8_t)constrain(hum, 0, 100);
    mfg[4] = (uint8_t)moisture;
    mfg[5] = 0;   // battery
    mfg[6] = 0x00; // mode: BLE

    pServer = BLEDevice::createServer();
    BLEService *pService = pServer->createService(SERVICE_UUID);
    BLECharacteristic *pPump = pService->createCharacteristic(
        PUMP_CHAR_UUID, BLECharacteristic::PROPERTY_WRITE);
    pPump->setCallbacks(new PumpCallback());
    pService->start();

    pAdvertising = BLEDevice::getAdvertising();
    pAdvertising->addServiceUUID(SERVICE_UUID);
    BLEAdvertisementData adv;
    adv.setManufacturerData(std::string((char*)mfg, sizeof(mfg)));
    pAdvertising->setAdvertisementData(adv);
    pAdvertising->setMinInterval(ADV_INTERVAL_MS / 0.625);
    pAdvertising->setMaxInterval((ADV_INTERVAL_MS * 2) / 0.625);
    pAdvertising->start();

    Serial.println("Advertising...");

    // Listen for pump commands
    unsigned long start = millis();
    while (millis() - start < ADV_DURATION_SEC * 1000UL) {
        if (pump_triggered) break;
        delay(100);
    }

    if (pump_triggered) {
        runPump(pump_duration);
    } else if (moisture < MOISTURE_DRY) {
        int d = min((int)(MOISTURE_DRY - moisture) / 5 + 2, PUMP_MAX_SEC);
        runPump(d);
    }

    pAdvertising->stop();
    BLEDevice::deinit(true);
}

// ─────────────────────────────────────────────────
// WIFI MODE: POST readings directly to server
// ─────────────────────────────────────────────────
void runWiFiMode(float temp, float hum, float moisture) {
    Serial.println(">>> WIFI MODE <<<");

    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    int wi = 0;
    while (WiFi.status() != WL_CONNECTED && wi < 30) {
        delay(500); Serial.print("."); wi++;
    }
    if (WiFi.status() != WL_CONNECTED) {
        Serial.println("\nWiFi failed");
        return;
    }
    Serial.printf("\nWiFi IP: %s\n", WiFi.localIP().toString().c_str());

    // Check pump
    HTTPClient http;
    http.begin(String(SERVER_URL) + "/plants/" + String(PLANT_ID) + "/pump");
    http.setTimeout(5000);
    if (http.GET() == 200) {
        StaticJsonDocument<128> doc;
        deserializeJson(doc, http.getString());
        if (doc["pump"] && doc["duration_sec"] > 0) {
            pump_duration = doc["duration_sec"];
            pump_triggered = true;
        }
    }
    http.end();

    if (pump_triggered) {
        runPump(pump_duration);
    } else if (moisture < MOISTURE_DRY) {
        int d = min((int)(MOISTURE_DRY - moisture) / 5 + 2, PUMP_MAX_SEC);
        runPump(d);
    }

    // POST reading
    http.begin(String(SERVER_URL) + "/readings");
    http.addHeader("Content-Type", "application/json");
    http.setTimeout(5000);
    StaticJsonDocument<200> doc;
    doc["plant_id"] = PLANT_ID;
    doc["temperature"] = temp;
    doc["humidity"] = hum;
    doc["moisture"] = moisture;
    doc["mode"] = "wifi";
    String body;
    serializeJson(doc, body);
    Serial.printf("POST → %d\n", http.POST(body));
    http.end();

    WiFi.disconnect(true);
}

// ─────────────────────────────────────────────────
void runPump(int sec) {
    Serial.printf("Pump %ds\n", sec);
    digitalWrite(PUMP_PIN, HIGH);
    delay(sec * 1000);
    digitalWrite(PUMP_PIN, LOW);
}

void goToSleep() {
    Serial.printf("Sleep %ds\n", DEEP_SLEEP_SEC);
    esp_sleep_enable_timer_wakeup(DEEP_SLEEP_SEC * 1000000ULL);
    esp_deep_sleep_start();
}
