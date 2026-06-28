from fastapi import FastAPI, HTTPException
from fastapi.staticfiles import StaticFiles
from fastapi.middleware.cors import CORSMiddleware
from contextlib import asynccontextmanager
import os

from database import init_db, create_plant, get_all_plants, get_plant, update_plant
from database import delete_plant, add_reading, queue_pump, get_and_clear_pump, get_dashboard
from models import PlantCreate, PlantUpdate, ReadingCreate, PumpCommand


@asynccontextmanager
async def lifespan(app: FastAPI):
    await init_db()
    yield


app = FastAPI(title="Plant Monitor API", version="1.0.0", lifespan=lifespan)

app.add_middleware(
    CORSMiddleware,
    allow_origins=["*"],
    allow_methods=["*"],
    allow_headers=["*"],
)

FRONTEND_DIR = os.path.join(os.path.dirname(__file__), "..", "frontend")


# ── Health ───────────────────────────────────────
@app.get("/health")
async def health():
    return {"status": "ok"}


# ── Readings ─────────────────────────────────────
@app.post("/readings")
async def post_reading(reading: ReadingCreate):
    await add_reading(reading.model_dump())
    return {"status": "ok", "plant_id": reading.plant_id}


# ── Plants CRUD ──────────────────────────────────
@app.get("/plants")
async def list_plants():
    return await get_all_plants()


@app.post("/plants")
async def add_plant(plant: PlantCreate):
    return await create_plant(plant.model_dump())


@app.get("/plants/{plant_id}")
async def read_plant(plant_id: int):
    plant = await get_plant(plant_id)
    if not plant:
        raise HTTPException(404, "Plant not found")
    return plant


@app.put("/plants/{plant_id}")
async def edit_plant(plant_id: int, data: PlantUpdate):
    plant = await update_plant(plant_id, data.model_dump(exclude_none=True))
    if not plant:
        raise HTTPException(404, "Plant not found")
    return plant


@app.delete("/plants/{plant_id}")
async def remove_plant(plant_id: int):
    if not await delete_plant(plant_id):
        raise HTTPException(404, "Plant not found")
    return {"status": "deleted"}


# ── Pump ─────────────────────────────────────────
@app.post("/plants/{plant_id}/pump")
async def trigger_pump(plant_id: int, cmd: PumpCommand):
    plant = await get_plant(plant_id)
    if not plant:
        raise HTTPException(404, "Plant not found")
    return await queue_pump(plant_id, cmd.duration_sec)


@app.get("/plants/{plant_id}/pump")
async def check_pump(plant_id: int):
    """Called by ESP32 nodes to check for queued pump commands."""
    plant = await get_plant(plant_id)
    if not plant:
        raise HTTPException(404, "Plant not found")
    cmd = await get_and_clear_pump(plant_id)
    return {"pump": cmd is not None, "duration_sec": cmd["duration_sec"] if cmd else 0}


# ── Dashboard ────────────────────────────────────
@app.get("/dashboard")
async def dashboard():
    return await get_dashboard()


# ── Static frontend ──────────────────────────────
if os.path.isdir(FRONTEND_DIR):
    app.mount("/", StaticFiles(directory=FRONTEND_DIR, html=True), name="frontend")
