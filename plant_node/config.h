#ifndef CONFIG_H
#define CONFIG_H

// ── Plant Identity ──────────────────────────────
#define PLANT_ID      1
#define PLANT_NAME    "Monstera"

// ── Pins ────────────────────────────────────────
#define DHT_PIN       4
#define MOISTURE_PIN  5
#define PUMP_PIN      6

// ── Thresholds ──────────────────────────────────
#define MOISTURE_DRY  30
#define MOISTURE_WET  70
#define PUMP_MAX_SEC  10

// ── Timing (seconds) ────────────────────────────
#define READ_INTERVAL     30
#define DEEP_SLEEP_SEC    30
#define ADV_INTERVAL_MS   100
#define ADV_DURATION_SEC  5

// ── WiFi (for fallback / direct mode) ───────────
#define WIFI_SSID     "YOUR_SSID"
#define WIFI_PASSWORD "YOUR_PASSWORD"
#define SERVER_URL    "http://192.168.1.100:8000"

// ── BLE UUIDs ────────────────────────────────────
#define MANUFACTURER_ID  0xFFFF
#define SERVICE_UUID     "19B10000-E8F2-537E-4F6C-D104768A1214"
#define PUMP_CHAR_UUID   "19B10001-E8F2-537E-4F6C-D104768A1214"

// ── Hub detection ───────────────────────────────
#define HUB_BLE_PREFIX  "PlantHub"
#define HUB_RSSI_THRESHOLD  -75
#define HUB_LOST_CYCLES     3     // cycles before fallback to WiFi

// ── Sensor calibration ──────────────────────────
#define MOISTURE_AIR    2800
#define MOISTURE_WATER  1400

#endif
