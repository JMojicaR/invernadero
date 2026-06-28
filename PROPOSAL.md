# Hybrid (WiFi + BLE) Plant Monitoring System

## Architecture

```
                   PRIMARY MODE (BLE)                  FALLBACK MODE (WiFi)
              ┌─────────────────────────┐        ┌─────────────────────────┐
              │                         │        │                         │
Plant Node ●──▶ BLE Advertise ──▶ Hub ──▶ Server │   OR   ●──▶ HTTP POST ──▶ Server
              │  (low power)            │        │  (hub unreachable)       │
              │                         │        │                         │
              └─────────────────────────┘        └─────────────────────────┘


┌──────────────┐  BLE ADV   ┌──────────────────┐  HTTP POST  ┌──────────────────┐
│  Plant Node 1│───────────▶│                  │────────────▶│                  │
│  DUAL MODE   │            │  BLE Hub         │             │  FastAPI Server   │
│  BLE ↔ WiFi  │◀─GATT cmd──│  ESP32-S3        │◀────────────│  + SQLite         │
└──────┬───────┘            │  (or any plant   │  pump cmd   │  + Dashboard      │
       │                    │   can be hub)    │             └────────┬─────────┘
       │ WiFi fallback      └──────────────────┘                      │
       └─────────────────────────────(direct)────────────────────────▶│
                                                                      │
┌──────────────┐  BLE ADV                                            │
│  Plant Node 2│───────────▶  Hub  ──▶ Server                        ▼
│  DUAL MODE   │                                          ┌──────────────────┐
└──────────────┘                                          │  Web Dashboard   │
                                                          └──────────────────┘
```

## Mode Switching State Machine

```
        ┌──────────┐
        │  START   │
        └────┬─────┘
             │
             ▼
    ┌────────────────┐     Hub found (RSSI > -75)     ┌────────────────┐
    │  BLE MODE      │────────────────────────────────▶│  BLE MODE      │
    │  (scan for hub)│◀────────────────────────────────│  (advertising) │
    └───────┬────────┘   Hub lost for 3+ cycles        └───────┬────────┘
            │                                                   │
            │ Hub NOT found after 5 scans                       │ periodic hub
            │ (3 cycles without hub detection)                  │ health check
            ▼                                                   │
    ┌────────────────┐     Hub rediscovered (RSSI > -75)       │
    │  WIFI MODE     │────────────────────────────────────────▶ │
    │  (direct POST) │                                           │
    │                │◀──────────────────────────────────────────┘
    └────────────────┘
```

**Fallback logic:**
1. On boot: scan for hub's BLE advertisement for 5 seconds
2. Hub found → BLE mode (advertise readings, listen for GATT pump commands)
3. Hub not found → WiFi mode (POST readings direct to server, poll for pump commands)
4. In BLE mode: if hub RSSI drops below -75dBm for 3 consecutive cycles → switch to WiFi
5. In WiFi mode: every 10 cycles, briefly scan for hub; if found → switch back to BLE
6. Mode is reported to server so dashboard shows connectivity type

## BLE Advertisement Format

Same as Bluetooth proposal, with one extra byte for mode flag:
```
Byte 9: mode flag (0x00=BLE, 0x01=WiFi, 0x02=hybrid-hub)
```

## Component List

Same as other proposals (1 ESP32-S3 + sensors + pump per plant, plus 1 hub ESP32-S3).

## Mesh / Multi-Role Capability

Any plant node:
- **Can become a hub** — if configured with `HUB_MODE=true`, it also scans BLE and forwards to server
- **Can be a repeater** — BLE 5 mesh relay extends range through nodes
- **Self-healing** — if the designated hub fails, another node can be promoted

## Pros & Cons

### ✅ Advantages
- **Best power efficiency:** BLE mode when hub is available, WiFi only as fallback
- **Automatic failover:** No single point of failure — if hub or WiFi fails, nodes adapt
- **Flexible deployment:** Nodes work anywhere — near hub (BLE) or far (WiFi)
- **Graceful degradation:** System keeps working partially even when components fail
- **Multi-role:** Any node can be promoted to hub, no dedicated hardware lock-in
- **Power-aware:** Server can command nodes to switch mode based on battery level
- **Future-proof:** As your home grows, add hubs to extend BLE mesh, not rewire

### ❌ Disadvantages
- **Complexity:** Dual-mode firmware is larger, harder to debug, more edge cases
- **Flash usage:** Both BLE and WiFi stacks compiled in → ~1.2MB flash (vs 800KB for single mode)
- **Mode-switching latency:** 30-90 seconds to detect hub loss and switch to WiFi
- **Duplicate readings:** Brief window where both BLE hub and direct WiFi post the same reading (server deduplication needed)
- **Testing burden:** Need to test BLE mode, WiFi mode, transitions, and error recovery
- **OTA updates harder:** Must ensure both stacks are updated; partial update = broken node

## Power Budget (Hybrid)

| Mode | Energy per 30s cycle | Battery (3000mAh) |
|------|---------------------|-------------------|
| BLE mode (primary) | ~200 mAs | ~15 days |
| WiFi mode (fallback) | ~910 mAs | ~4 days |
| **Typical (90% BLE, 10% WiFi)** | **~271 mAs** | **~11 days** |

## Scaling Notes

- **Up to 15 nodes per hub** in BLE, unlimited in WiFi
- Multiple hubs can be placed for coverage, all reporting to same server
- Hub role is configurable per node → deploy hubs anywhere
- Server deduplication: readings with same `(plant_id, timestamp)` are merged
