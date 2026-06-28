/**
 * BLE Plant Node — Peripheral
 *
 * Wake → read sensors → advertise data via manufacturer-specific BLE advertisement
 * → listen briefly for GATT pump commands → deep sleep.
 *
 * No WiFi. No pairing. Data is broadcast in advertisement packets.
 * The BLE Hub scans and forwards to the server.
 */

#include "config.h"
#include <DHT.h>
#include <BLEDevice.h>
#include <BLEAdvertising.h>
#include <BLEUtils.h>
#include <BLEServer.h>
#include <BLE2902.h>
#include "esp_sleep.h"

DHT dht(DHT_PIN, DHT11);
RTC_DATA_ATTR int boot_count = 0;
bool pump_triggered = false;
int  pump_duration = 0;

BLEAdvertising *pAdvertising = nullptr;
BLEServer *pServer = nullptr;

// ─────────────────────────────────────────────────
class PumpCallback : public BLECharacteristicCallbacks {
    void onWrite(BLECharacteristic *pChar) override {
        std::string val = pChar->getValue();
        if (val.length() >= 2) {
            pump_duration = (uint8_t)val[0] | ((uint8_t)val[1] << 8);
            pump_triggered = true;
            Serial.printf("Pump command via BLE: %ds\n", pump_duration);
        }
    }
};

// ─────────────────────────────────────────────────
void setup() {
    Serial.begin(115200);
    boot_count++;
    Serial.printf("\n=== BLE Plant Node %d — Boot #%d ===\n", PLANT_ID, boot_count);

    pinMode(PUMP_PIN, OUTPUT);
    digitalWrite(PUMP_PIN, LOW);

    // Read sensors
    dht.begin();
    delay(250);
    float temp = dht.readTemperature();
    float hum  = dht.readHumidity();
    int raw_moisture = analogRead(MOISTURE_PIN);
    float moisture = map(raw_moisture, MOISTURE_AIR, MOISTURE_WATER, 0, 100);
    moisture = constrain(moisture, 0, 100);

    if (isnan(temp)) temp = -99;
    if (isnan(hum))  hum  = -99;

    Serial.printf("Temp: %.1f  Hum: %.1f  Moist: %.0f%%\n", temp, hum, moisture);

    // Encode sensor data into manufacturer advertisement
    // Format: [PlantID(1B)][TempInt(1B)][TempFrac(1B)][Hum(1B)][Moist(1B)]
    uint8_t mfg_data[6];
    mfg_data[0] = PLANT_ID & 0xFF;
    int16_t temp_x10 = (int16_t)(temp * 10);
    mfg_data[1] = (temp_x10 >> 8) & 0xFF;
    mfg_data[2] = temp_x10 & 0xFF;
    mfg_data[3] = (uint8_t)(hum < 0 ? 0 : (hum > 100 ? 100 : hum));
    mfg_data[4] = (uint8_t)moisture;
    mfg_data[5] = 0;  // reserved (battery)

    // BLE setup
    BLEDevice::init("Plant-" + String(PLANT_ID));
    pServer = BLEDevice::createServer();

    // GATT service for pump commands (optional, hub writes here)
    BLEService *pService = pServer->createService(SERVICE_UUID);
    BLECharacteristic *pPumpChar = pService->createCharacteristic(
        PUMP_CHAR_UUID,
        BLECharacteristic::PROPERTY_WRITE
    );
    pPumpChar->setCallbacks(new PumpCallback());
    pService->start();

    // Advertisement
    pAdvertising = BLEDevice::getAdvertising();
    pAdvertising->addServiceUUID(SERVICE_UUID);

    BLEAdvertisementData adv_data;
    adv_data.setManufacturerData(std::string((char*)mfg_data, sizeof(mfg_data)));
    pAdvertising->setAdvertisementData(adv_data);

    BLEAdvertisementData scan_resp;
    scan_resp.setName("Plant-" + String(PLANT_ID));
    pAdvertising->setScanResponseData(scan_resp);

    pAdvertising->setMinInterval(ADV_INTERVAL_MS / 0.625);
    pAdvertising->setMaxInterval((ADV_INTERVAL_MS * 2) / 0.625);
    pAdvertising->start();

    Serial.println("BLE advertising started");

    // Stay awake for SCAN_TIMEOUT seconds to allow GATT pump commands
    unsigned long start = millis();
    while (millis() - start < SCAN_TIMEOUT_SEC * 1000) {
        if (pump_triggered) break;
        delay(100);
    }

    // Run pump if commanded or if soil is dry
    if (pump_triggered) {
        runPump(pump_duration);
    } else if (moisture < MOISTURE_DRY) {
        int auto_dur = min((int)(MOISTURE_DRY - moisture) / 5 + 2, PUMP_MAX_SEC);
        Serial.printf("Auto-watering: %ds\n", auto_dur);
        runPump(auto_dur);
    }

    // Stop advertising and sleep
    if (pAdvertising) pAdvertising->stop();
    BLEDevice::deinit(true);
    goToSleep();
}

void loop() {}

// ─────────────────────────────────────────────────
void runPump(int seconds) {
    Serial.printf("Pump ON for %ds...\n", seconds);
    digitalWrite(PUMP_PIN, HIGH);
    delay(seconds * 1000);
    digitalWrite(PUMP_PIN, LOW);
    Serial.println("Pump OFF");
}

void goToSleep() {
    Serial.printf("Deep sleep %ds...\n", DEEP_SLEEP_SEC);
    esp_sleep_enable_timer_wakeup(DEEP_SLEEP_SEC * 1000000ULL);
    esp_deep_sleep_start();
}
