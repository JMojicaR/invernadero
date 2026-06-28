import aiosqlite
from datetime import datetime

DB_PATH = "plant_monitor.db"


async def get_db() -> aiosqlite.Connection:
    db = await aiosqlite.connect(DB_PATH)
    db.row_factory = aiosqlite.Row
    await db.execute("PRAGMA journal_mode=WAL")
    await db.execute("PRAGMA foreign_keys=ON")
    return db


async def init_db():
    db = await get_db()
    await db.executescript("""
        CREATE TABLE IF NOT EXISTS plants (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            name TEXT NOT NULL,
            location TEXT DEFAULT '',
            optimal_temp_min REAL DEFAULT 18.0,
            optimal_temp_max REAL DEFAULT 28.0,
            optimal_humidity_min REAL DEFAULT 40.0,
            optimal_humidity_max REAL DEFAULT 70.0,
            created_at TEXT DEFAULT (datetime('now'))
        );

        CREATE TABLE IF NOT EXISTS readings (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            plant_id INTEGER NOT NULL,
            temperature REAL NOT NULL,
            humidity REAL NOT NULL,
            moisture REAL NOT NULL,
            battery_v REAL,
            mode TEXT DEFAULT 'wifi',
            recorded_at TEXT DEFAULT (datetime('now')),
            FOREIGN KEY (plant_id) REFERENCES plants(id) ON DELETE CASCADE
        );

        CREATE TABLE IF NOT EXISTS pump_queue (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            plant_id INTEGER NOT NULL UNIQUE,
            duration_sec INTEGER NOT NULL DEFAULT 5,
            queued_at TEXT DEFAULT (datetime('now')),
            FOREIGN KEY (plant_id) REFERENCES plants(id) ON DELETE CASCADE
        );

        CREATE INDEX IF NOT EXISTS idx_readings_plant ON readings(plant_id, recorded_at);
        CREATE INDEX IF NOT EXISTS idx_pump_queue_plant ON pump_queue(plant_id);
    """)
    await db.commit()
    await db.close()


# ── Plants CRUD ──────────────────────────────────

async def create_plant(data: dict) -> dict:
    db = await get_db()
    cur = await db.execute(
        "INSERT INTO plants (name, location, optimal_temp_min, optimal_temp_max, "
        "optimal_humidity_min, optimal_humidity_max) VALUES (?,?,?,?,?,?)",
        (data["name"], data.get("location", ""),
         data.get("optimal_temp_min", 18), data.get("optimal_temp_max", 28),
         data.get("optimal_humidity_min", 40), data.get("optimal_humidity_max", 70))
    )
    await db.commit()
    plant_id = cur.lastrowid
    await db.close()
    return await get_plant(plant_id)


async def get_all_plants() -> list[dict]:
    db = await get_db()
    rows = await db.execute_fetchall("SELECT * FROM plants ORDER BY id")
    await db.close()
    return [dict(r) for r in rows]


async def get_plant(plant_id: int) -> dict | None:
    db = await get_db()
    row = await db.execute_fetchall("SELECT * FROM plants WHERE id=?", (plant_id,))
    if not row:
        await db.close()
        return None
    plant = dict(row[0])
    # Latest reading
    r = await db.execute_fetchall(
        "SELECT * FROM readings WHERE plant_id=? ORDER BY recorded_at DESC LIMIT 1",
        (plant_id,))
    plant["latest_reading"] = dict(r[0]) if r else None
    # Pump queue
    p = await db.execute_fetchall(
        "SELECT * FROM pump_queue WHERE plant_id=?", (plant_id,))
    plant["pump_queued"] = {"duration_sec": dict(p[0])["duration_sec"]} if p else None
    await db.close()
    return plant


async def update_plant(plant_id: int, data: dict) -> dict | None:
    plant = await get_plant(plant_id)
    if not plant:
        return None
    db = await get_db()
    fields = []
    values = []
    for key in ["name", "location", "optimal_temp_min", "optimal_temp_max",
                "optimal_humidity_min", "optimal_humidity_max"]:
        if key in data and data[key] is not None:
            fields.append(f"{key}=?")
            values.append(data[key])
    if fields:
        values.append(plant_id)
        await db.execute(f"UPDATE plants SET {','.join(fields)} WHERE id=?", values)
        await db.commit()
    await db.close()
    return await get_plant(plant_id)


async def delete_plant(plant_id: int) -> bool:
    db = await get_db()
    cur = await db.execute("DELETE FROM plants WHERE id=?", (plant_id,))
    await db.commit()
    deleted = cur.rowcount > 0
    await db.close()
    return deleted


# ── Readings ─────────────────────────────────────

async def add_reading(data: dict) -> dict:
    db = await get_db()
    cur = await db.execute(
        "INSERT INTO readings (plant_id, temperature, humidity, moisture, battery_v, mode) "
        "VALUES (?,?,?,?,?,?)",
        (data["plant_id"], data["temperature"], data["humidity"],
         data["moisture"], data.get("battery_v"), data.get("mode", "wifi"))
    )
    await db.commit()
    rid = cur.lastrowid
    await db.close()
    return {"id": rid, "status": "ok"}


# ── Pump Queue ───────────────────────────────────

async def queue_pump(plant_id: int, duration_sec: int) -> dict:
    db = await get_db()
    await db.execute(
        "INSERT INTO pump_queue (plant_id, duration_sec) VALUES (?,?) "
        "ON CONFLICT(plant_id) DO UPDATE SET duration_sec=?, queued_at=datetime('now')",
        (plant_id, duration_sec, duration_sec))
    await db.commit()
    await db.close()
    return {"plant_id": plant_id, "duration_sec": duration_sec, "status": "queued"}


async def get_and_clear_pump(plant_id: int) -> dict | None:
    db = await get_db()
    row = await db.execute_fetchall(
        "SELECT * FROM pump_queue WHERE plant_id=?", (plant_id,))
    if not row:
        await db.close()
        return None
    cmd = dict(row[0])
    await db.execute("DELETE FROM pump_queue WHERE plant_id=?", (plant_id,))
    await db.commit()
    await db.close()
    return {"duration_sec": cmd["duration_sec"]}


# ── Dashboard ────────────────────────────────────

async def get_dashboard() -> list[dict]:
    db = await get_db()
    plants = await db.execute_fetchall("SELECT * FROM plants ORDER BY id")
    result = []
    for p in plants:
        plant = dict(p)
        r = await db.execute_fetchall(
            "SELECT * FROM readings WHERE plant_id=? ORDER BY recorded_at DESC LIMIT 1",
            (plant["id"],))
        reading = dict(r[0]) if r else None
        pq = await db.execute_fetchall(
            "SELECT * FROM pump_queue WHERE plant_id=?", (plant["id"],))

        entry = {
            "id": plant["id"],
            "name": plant["name"],
            "location": plant["location"],
            "temperature": reading["temperature"] if reading else None,
            "humidity": reading["humidity"] if reading else None,
            "moisture": reading["moisture"] if reading else None,
            "battery_v": reading["battery_v"] if reading else None,
            "mode": reading["mode"] if reading else "unknown",
            "temp_status": _status(reading["temperature"] if reading else None,
                                   plant["optimal_temp_min"], plant["optimal_temp_max"]),
            "humidity_status": _status(reading["humidity"] if reading else None,
                                       plant["optimal_humidity_min"], plant["optimal_humidity_max"]),
            "moisture_status": _moisture_status(reading["moisture"] if reading else None),
            "pump_queued": len(pq) > 0,
            "pump_duration": dict(pq[0])["duration_sec"] if pq else 0,
            "updated_at": reading["recorded_at"] if reading else None,
        }
        result.append(entry)
    await db.close()
    return result


def _status(value, lo, hi):
    if value is None:
        return "unknown"
    if lo <= value <= hi:
        return "ok"
    if abs(value - lo) < 5 or abs(value - hi) < 5:
        return "warning"
    return "critical"


def _moisture_status(value):
    if value is None:
        return "unknown"
    if value >= 40:
        return "ok"
    if value >= 25:
        return "warning"
    return "critical"
