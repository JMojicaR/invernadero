#ifndef CONFIG_H
#define CONFIG_H

// ── Plant Identity ──────────────────────────────
#define PLANT_ID      1       // unique per node; change for each plant
#define PLANT_NAME    "Monstera"

// ── WiFi ────────────────────────────────────────
#define WIFI_SSID     "YOUR_SSID"
#define WIFI_PASSWORD "YOUR_PASSWORD"
#define SERVER_URL    "http://192.168.1.100:8000"  // FastAPI server address

// ── Pins ────────────────────────────────────────
#define DHT_PIN       4       // DHT11 data
#define MOISTURE_PIN  5       // Capacitive moisture sensor (analog)
#define PUMP_PIN      6       // MOSFET gate for peristaltic pump

// ── Thresholds ──────────────────────────────────
#define MOISTURE_DRY  30      // below this = needs water (percentage)
#define MOISTURE_WET  70      // above this = fully watered

// ── Timing (seconds) ────────────────────────────
#define READ_INTERVAL    30   // how often to read sensors and POST
#define PUMP_MAX_SEC     10   // maximum pump run per cycle
#define DEEP_SLEEP_SEC   30   // deep sleep duration

// ── Sensor calibration ──────────────────────────
// Moisture sensor: raw ADC → percentage (0=dry, 100=wet)
// Tune these based on your sensor in air vs water:
#define MOISTURE_AIR    2800  // raw ADC value in dry air
#define MOISTURE_WATER  1400  // raw ADC value in water

#endif
