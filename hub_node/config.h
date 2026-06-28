#ifndef CONFIG_H
#define CONFIG_H

// ── WiFi ────────────────────────────────────────
#define WIFI_SSID     "YOUR_SSID"
#define WIFI_PASSWORD "YOUR_PASSWORD"
#define SERVER_URL    "http://192.168.1.100:8000"

// ── Hub Identity ────────────────────────────────
#define HUB_BLE_NAME  "PlantHub"

// ── BLE Scan ────────────────────────────────────
#define SCAN_DURATION_SEC  10
#define SCAN_INTERVAL_SEC  30
#define MANUFACTURER_ID    0xFFFF
#define SERVICE_UUID       "19B10000-E8F2-537E-4F6C-D104768A1214"
#define PUMP_CHAR_UUID     "19B10001-E8F2-537E-4F6C-D104768A1214"

// ── Optional: hub monitors its own plant ────────
#define HUB_IS_PLANT  false
#define HUB_PLANT_ID  99
#define DHT_PIN       4
#define MOISTURE_PIN  5
#define PUMP_PIN      6
#define MOISTURE_AIR  2800
#define MOISTURE_WATER 1400

#endif
