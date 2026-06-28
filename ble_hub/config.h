#ifndef CONFIG_H
#define CONFIG_H

// ── WiFi ────────────────────────────────────────
#define WIFI_SSID     "YOUR_SSID"
#define WIFI_PASSWORD "YOUR_PASSWORD"
#define SERVER_URL    "http://192.168.1.100:8000"

// ── BLE Scan ────────────────────────────────────
#define SCAN_DURATION_SEC  10   // scan window per cycle
#define SCAN_INTERVAL_SEC  30   // time between scan cycles

// ── BLE UUIDs (must match plant nodes) ──────────
#define MANUFACTURER_ID    0xFFFF
#define SERVICE_UUID       "19B10000-E8F2-537E-4F6C-D104768A1214"
#define PUMP_CHAR_UUID     "19B10001-E8F2-537E-4F6C-D104768A1214"

#endif
