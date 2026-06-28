# WiFi-Based Plant Monitoring System

## Architecture

```
┌──────────────┐     HTTP POST /readings      ┌──────────────────┐
│  Plant Node 1│──────────────────────────────▶│                  │
│  ESP32-S3    │                               │   FastAPI Server │
│  + Moisture  │     HTTP POST /readings      │   + SQLite       │
│  + DHT11     │◀──────────────────────────────│   + Dashboard    │
│  + Pump      │     GET /plants/{id}/pump     │                  │
└──────────────┘                               └───────┬──────────┘
       │                                               │
       │  WiFi 2.4 GHz                                 │ HTTP
       │                                               │
┌──────────────┐     HTTP POST /readings              │
│  Plant Node 2│───────────────────────────────────────┤
│  ESP32-S3    │                                       │
│  + sensors   │                               ┌───────▼──────────┐
│  + pump      │                               │  Web Dashboard   │
└──────────────┘                               │  (browser)       │
       │                                       └──────────────────┘
       │
      ... up to N plants (limited by WiFi router capacity,
          typically 32+ devices on modern routers)
```

## Protocol

- **Transport:** HTTPS (optional, plain HTTP for LAN)
- **Data format:** JSON
- **Node → Server:** `POST /readings` with `{plant_id, temperature, humidity, moisture, battery_v}`
- **Server → Node:** Poll-based — node calls `GET /plants/{id}/pump` to check for queued pump commands
- **Polling interval:** 30 seconds (configurable)
- **Power saving:** ESP32 deep sleep between readings; wakes via RTC timer

## Component List

| Component | Quantity per plant | Specs |
|-----------|-------------------|-------|
| ESP32-S3 SuperMini | 1 | Dual-core 240MHz, WiFi 4, BLE 5.0, 8MB PSRAM |
| Capacitive soil moisture sensor v1.2 | 1 | 3.3V analog, corrosion-resistant |
| DHT11 temp/humidity sensor | 1 | 3.3-5V, digital one-wire |
| Micro peristaltic pump 6V | 1 | 6V DC, ~100mL/min |
| IRLZ44N MOSFET | 1 | Logic-level N-channel, pump driver |
| 1N4007 flyback diode | 1 | Pump back-EMF protection |
| 10KΩ resistor | 1 | MOSFET gate pull-down |
| 5V/6V power supply | 1 | External for pump (ESP32 3.3V can't drive pump) |

## Wiring

```
ESP32-S3 SuperMini          Peripheral
─────────────────────       ─────────────────
GPIO 4  ─────────────────── DHT11 DATA
GPIO 5  ─────────────────── Moisture sensor OUT (analog)
GPIO 6  ─────────────────── MOSFET Gate → Pump
3.3V   ─────────────────── DHT11 VCC
3.3V   ─────────────────── Moisture VCC
GND    ─────────────────── DHT11 GND
GND    ─────────────────── Moisture GND

MOSFET Circuit:
GPIO 6 ──[10KΩ]──┬── GATE (IRLZ44N)
                 └── GND
PUMP + ─── 6V PSU +ve
PUMP - ─── DRAIN (IRLZ44N)
SOURCE (IRLZ44N) ─── GND (common with PSU)
Flyback diode: cathode → PUMP+, anode → PUMP-
```

## Pros & Cons

### ✅ Advantages
- **Simple:** One connection type, direct HTTP, easy to debug
- **Range:** WiFi covers entire house (20-50m indoors with walls)
- **Infrastructure:** Uses existing home WiFi, no extra hub hardware
- **Scalable:** Modern routers handle 32-64+ clients easily
- **Secure:** WPA3/WPA2 encryption built-in
- **Familiar:** HTTP/JSON is the universal web standard
- **Remote access:** Via port forwarding or cloud tunnel (Tailscale/Cloudflare)
- **OTA updates:** ESP32 supports over-the-air firmware updates via WiFi

### ❌ Disadvantages
- **Power:** WiFi radio draws 150-300mA active, 50-100mA idle → harder to battery-power
- **Router dependency:** If WiFi goes down, system is blind
- **Interference:** 2.4GHz congestion in dense urban areas
- **Setup:** Each node needs WiFi credentials configured
- **IP management:** DHCP leases, static IPs, or mDNS needed for reliable addressing

## Power Budget (WiFi mode)

| State | Duration | Current | Energy per cycle |
|-------|----------|---------|------------------|
| Deep sleep | 30s | 10µA | 0.3 mAs |
| Wake + sensor read | 2s | 80mA | 160 mAs |
| WiFi connect + POST | 3s | 200mA | 600 mAs |
| Check pump command | 1s | 150mA | 150 mAs |
| **Total per 30s cycle** | | | **~910 mAs** |

Battery estimate: 3000mAh LiPo → ~3.3 hours continuous WiFi, or ~4 days with 30s deep sleep cycles.

## Scaling Notes

- **Up to ~20 plants** on a typical consumer router before WiFi congestion becomes noticeable
- Server runs on any Linux box, Raspberry Pi, or cloud VPS
- SQLite handles up to ~100K readings before any performance consideration
- Add a retention policy: delete readings older than 30 days automatically
