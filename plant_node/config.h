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
#define ADV_INTERVAL_MS    100   // BLE advertising interval
#define SCAN_TIMEOUT_SEC   5     // how long to advertise per wake
#define DEEP_SLEEP_SEC     30

// ── Sensor calibration ──────────────────────────
#define MOISTURE_AIR    2800
#define MOISTURE_WATER  1400

// ── BLE UUIDs ────────────────────────────────────
// Manufacturer data will carry the sensor values
#define MANUFACTURER_ID  0xFFFF

// GATT service for pump commands
#define SERVICE_UUID      "19B10000-E8F2-537E-4F6C-D104768A1214"
#define PUMP_CHAR_UUID    "19B10001-E8F2-537E-4F6C-D104768A1214"

#endif
