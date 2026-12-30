"""Shared Jinja2 setup and the time helpers the templates use."""
from __future__ import annotations

from datetime import datetime
from pathlib import Path
from zoneinfo import ZoneInfo

from fastapi.templating import Jinja2Templates

from . import config

try:
    TZ = ZoneInfo(config.TZ)
except Exception:  # an unknown TZ name must not stop the service
    TZ = ZoneInfo("UTC")

templates = Jinja2Templates(directory=str(Path(__file__).resolve().parent / "templates"))


def fmt_ts(ts) -> str:
    if not ts:
        return ""
    return datetime.fromtimestamp(int(ts), TZ).strftime("%Y-%m-%d %H:%M")


def fmt_local_input(ts) -> str:
    """A timestamp as the value of a datetime-local input field."""
    if not ts:
        return ""
    return datetime.fromtimestamp(int(ts), TZ).strftime("%Y-%m-%dT%H:%M")


def parse_local_input(value: str, default: int = 0) -> int:
    """Read a datetime-local input value back into a timestamp."""
    value = (value or "").strip()
    if not value:
        return default
    try:
        return int(datetime.fromisoformat(value).replace(tzinfo=TZ).timestamp())
    except ValueError:
        return default


templates.env.filters["ts"] = fmt_ts
