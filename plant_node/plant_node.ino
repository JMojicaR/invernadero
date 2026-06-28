#include "config.h"
#include <WiFi.h>
#include <HTTPClient.h>
#include <DHT.h>
#include <ArduinoJson.h>
#include "esp_sleep.h"

DHT dht(DHT_PIN, DHT11);
RTC_DATA_ATTR int boot_count = 0;

// ─────────────────────────────────────────────────
void setup() {
    Serial.begin(115200);
    boot_count++;
    Serial.printf("\n=== Plant Node %d — Boot #%d ===\n", PLANT_ID, boot_count);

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

    Serial.printf("Temp: %.1f°C  Hum: %.1f%%  Moist: %d raw (%.0f%%)\n",
                  temp, hum, raw_moisture, moisture);

    // Connect WiFi
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    int wi = 0;
    while (WiFi.status() != WL_CONNECTED && wi < 30) {
        delay(500); Serial.print("."); wi++;
    }
    if (WiFi.status() != WL_CONNECTED) {
        Serial.println("\nWiFi failed — sleeping");
        goToSleep();
        return;
    }
    Serial.printf("\nWiFi OK. IP: %s\n", WiFi.localIP().toString().c_str());

    // Check for pump command first (so we water this cycle)
    int pump_sec = checkPump();

    // If moisture is below threshold, auto-water (unless pump already queued)
    if (pump_sec == 0 && moisture < MOISTURE_DRY) {
        pump_sec = min((int)(MOISTURE_DRY - moisture) / 5 + 2, PUMP_MAX_SEC);
        Serial.printf("Auto-watering: moisture %.0f%% below %d%% — pump %ds\n",
                      moisture, MOISTURE_DRY, pump_sec);
    }

    // Run pump
    if (pump_sec > 0) {
        runPump(pump_sec);
    }

    // POST sensor reading
    postReading(temp, hum, moisture);

    // Disconnect and sleep
    WiFi.disconnect(true);
    goToSleep();
}

void loop() {
    // Unused: everything runs in setup() with deep sleep
}

// ─────────────────────────────────────────────────
int checkPump() {
    HTTPClient http;
    String url = String(SERVER_URL) + "/plants/" + String(PLANT_ID) + "/pump";
    http.begin(url);
    http.setTimeout(5000);
    int code = http.GET();

    if (code == 200) {
        StaticJsonDocument<128> doc;
        deserializeJson(doc, http.getString());
        bool has_pump = doc["pump"];
        int dur = doc["duration_sec"];
        http.end();
        if (has_pump && dur > 0) {
            Serial.printf("Pump command received: %ds\n", dur);
            return dur;
        }
    } else {
        Serial.printf("Pump check HTTP %d\n", code);
    }
    http.end();
    return 0;
}

// ─────────────────────────────────────────────────
void runPump(int seconds) {
    Serial.printf("Running pump for %d seconds...\n", seconds);
    digitalWrite(PUMP_PIN, HIGH);
    delay(seconds * 1000);
    digitalWrite(PUMP_PIN, LOW);
    Serial.println("Pump done.");
}

// ─────────────────────────────────────────────────
void postReading(float temp, float hum, float moisture) {
    HTTPClient http;
    String url = String(SERVER_URL) + "/readings";
    http.begin(url);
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

    int code = http.POST(body);
    Serial.printf("POST /readings → HTTP %d\n", code);
    if (code != 200) {
        Serial.println(http.getString());
    }
    http.end();
}

// ─────────────────────────────────────────────────
void goToSleep() {
    Serial.printf("Deep sleep for %d seconds... zzz\n", DEEP_SLEEP_SEC);
    esp_sleep_enable_timer_wakeup(DEEP_SLEEP_SEC * 1000000ULL);
    esp_deep_sleep_start();
}
