# Bluetooth/BLE-Based Plant Monitoring System

## Architecture

```
                         BLE Advertisements (one-way broadcast)
┌──────────────┐     ┌─────────────────────────────────────┐
│  Plant Node 1│────▶│  ADV: {ID:1, T:24.3, H:58, M:42}   │
│  ESP32-S3    │     └──────────────┬──────────────────────┘
│  BLE Peripheral                  │
└──────────────┘                   ▼
                         ┌──────────────────┐
┌──────────────┐        │  BLE Hub          │     HTTP POST      ┌──────────────────┐
│  Plant Node 2│───────▶│  ESP32-S3         │───────────────────▶│  FastAPI Server   │
│  BLE Peripheral       │  BLE Central      │                    │  + SQLite         │
└──────────────┘        │  + WiFi Client    │◀───────────────────│  + Dashboard      │
                        └──────────────────┘   pump commands     └────────┬─────────┘
┌──────────────┐                                                    │
│  Plant Node N│                                                   │
│  BLE Peripheral                                                  ▼
└──────────────┘                                         ┌──────────────────┐
                                                         │  Web Dashboard   │
                                                         └──────────────────┘
```

## BLE Advertisement Packet Format

Each plant node broadcasts a **manufacturer-specific advertisement** every 30 seconds (BLE 5 extended advertising, no connection needed for data).

```
Byte offset:  0     1     2     3     4     5     6     7     8
            ┌─────┬─────┬─────┬─────┬─────┬─────┬─────┬─────┬─────┐
            │ AD  │ AD  │MFR  │Plant│Temp │Temp │Hum  │Moist│Bat  │
            │ Len │Type │ ID  │ ID  │ int │ frac│ (%) │ (%) │ (V) │
            │0x02 │0x01 │0xFF │ 1B  │ 1B  │ 1B  │ 1B  │ 1B  │ 1B  │
            └─────┴─────┴─────┴─────┴─────┴─────┴─────┴─────┴─────┘

- Manufacturer ID: 0xFFFF (custom, or register with Bluetooth SIG)
- Temp: signed 8-bit integer + 8-bit fraction (e.g., 24.5 = 0x18 0x32)
- Humidity: 0-100%
- Moisture: 0-100% (inverted from raw ADC: 0=dry, 100=wet)
- Battery: voltage × 10 (e.g., 42 = 4.2V)
```

**Pump command** uses GATT: Plant node exposes a writable characteristic (`UUID: 19B10001-E8F2-537E-4F6C-D104768A1214`). Hub connects briefly, writes `{duration_sec}` as 2 bytes, disconnects.

## Component List

| Component | Quantity | Notes |
|-----------|----------|-------|
| ESP32-S3 SuperMini | 1 per plant + 1 hub | Plant=BLE peripheral, Hub=BLE central+WiFi |
| Capacitive soil moisture sensor v1.2 | 1 per plant | 3.3V analog |
| DHT11 temp/humidity sensor | 1 per plant | Digital one-wire |
| Micro peristaltic pump 6V | 1 per plant | MOSFET-driven |
| IRLZ44N MOSFET + diode + resistor | 1 set per plant | Pump driver circuit |

Wiring is identical to WiFi proposal (same sensor/pump connections).

## Pros & Cons

### ✅ Advantages
- **Ultra-low power:** BLE advertising draws ~20mA peak, 3µA deep sleep → battery-friendly
- **No WiFi per node:** Plant nodes don't need WiFi credentials or IP addresses
- **Auto-discovery:** Hub scans and picks up new plants without configuration
- **Mesh-capable:** BLE 5 supports mesh networking for extended range
- **No router dependency:** System works without WiFi on the plant side
- **Fast setup:** Just power on the plant node — it advertises immediately
- **Privacy:** BLE range is ~10-30m (limited physical attack surface)

### ❌ Disadvantages
- **Range limitations:** BLE range ~10-30m indoors; large homes need multiple hubs
- **Hub as single point of failure:** If hub goes down, all plant data is lost
- **Connection overhead for pump:** Hub must connect → write → disconnect per pump command (~500ms)
- **Threading on hub:** Hub must scan continuously AND forward to server AND handle pump commands
- **No remote access to nodes:** Can't OTA update or ping a node directly
- **Advertisement collisions:** Many nodes → BLE channel congestion above ~20 nodes per hub
- **Debugging harder:** No serial on nodes (headless), need OTA or physical access

## Power Budget (BLE mode)

| State | Duration | Current | Energy per cycle |
|-------|----------|---------|------------------|
| Deep sleep | 30s | 10µA | 0.3 mAs |
| Wake + sensor read | 2s | 80mA | 160 mAs |
| BLE advertise (3 channels) | 0.5s | 20mA | 10 mAs |
| Listen for GATT pump cmd | 1s | 30mA | 30 mAs |
| **Total per 30s cycle** | | | **~200 mAs** |

Battery estimate: 3000mAh LiPo → **~15 days** with 30s cycles — **3.75× better than WiFi**.

## Scaling Notes

- **1 hub per 10-15 plants** (BLE channel capacity)
- Multiple hubs can report to same server (multi-hub architecture)
- Hub placement: central location, elevated, away from metal objects and microwave ovens
- BLE 5 Coded PHY (S=2 or S=8) extends range to ~100m at reduced throughput — good for outdoor/garden plants
