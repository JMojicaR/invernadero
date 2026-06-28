from pydantic import BaseModel, Field
from typing import Optional
from datetime import datetime


class PlantCreate(BaseModel):
    name: str = Field(..., min_length=1, max_length=64)
    location: str = Field(default="", max_length=128)
    optimal_temp_min: float = Field(default=18.0, ge=0, le=50)
    optimal_temp_max: float = Field(default=28.0, ge=0, le=50)
    optimal_humidity_min: float = Field(default=40.0, ge=0, le=100)
    optimal_humidity_max: float = Field(default=70.0, ge=0, le=100)


class PlantUpdate(BaseModel):
    name: Optional[str] = Field(default=None, max_length=64)
    location: Optional[str] = Field(default=None, max_length=128)
    optimal_temp_min: Optional[float] = Field(default=None, ge=0, le=50)
    optimal_temp_max: Optional[float] = Field(default=None, ge=0, le=50)
    optimal_humidity_min: Optional[float] = Field(default=None, ge=0, le=100)
    optimal_humidity_max: Optional[float] = Field(default=None, ge=0, le=100)


class ReadingCreate(BaseModel):
    plant_id: int
    temperature: float
    humidity: float
    moisture: float = Field(ge=0, le=100)
    battery_v: Optional[float] = None
    mode: Optional[str] = "wifi"  # wifi, ble, hybrid


class PumpCommand(BaseModel):
    duration_sec: int = Field(default=5, ge=1, le=120)


class PlantResponse(BaseModel):
    id: int
    name: str
    location: str
    optimal_temp_min: float
    optimal_temp_max: float
    optimal_humidity_min: float
    optimal_humidity_max: float
    created_at: str
    latest_reading: Optional[dict] = None
    pump_queued: Optional[dict] = None


class DashboardPlant(BaseModel):
    id: int
    name: str
    location: str
    temperature: Optional[float] = None
    humidity: Optional[float] = None
    moisture: Optional[float] = None
    battery_v: Optional[float] = None
    mode: Optional[str] = "unknown"
    temp_status: str = "unknown"  # ok, warning, critical
    humidity_status: str = "unknown"
    moisture_status: str = "unknown"
    pump_queued: bool = False
    pump_duration: int = 0
    updated_at: Optional[str] = None
