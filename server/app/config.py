"""Settings, read once from the environment.

Everything the service needs comes from environment variables so the same image
runs anywhere. Only two are required: DEVICE_TOKEN (what the board sends) and
ADMIN_PASSWORD (the /admin login). A session secret is generated and kept in the
data directory when SESSION_SECRET is not set, so logins survive a restart.
"""
from __future__ import annotations

import os
import secrets
from pathlib import Path

DATA_DIR = Path(os.environ.get("DATA_DIR", "./data")).expanduser().resolve()
DATA_DIR.mkdir(parents=True, exist_ok=True)

DB_PATH = DATA_DIR / "marcelsnotes.sqlite3"
SECRET_PATH = DATA_DIR / "session.key"

DEVICE_TOKEN = os.environ.get("DEVICE_TOKEN", "").strip()
ADMIN_USER = os.environ.get("ADMIN_USER", "admin").strip() or "admin"
ADMIN_PASSWORD = os.environ.get("ADMIN_PASSWORD", "")

TZ = os.environ.get("TZ", "Europe/Berlin").strip() or "Europe/Berlin"

# Seed a few demo news items on the first start (only while the news table is empty).
SEED_DEMO_NEWS = os.environ.get("SEED_DEMO_NEWS", "1").strip().lower() not in ("0", "false", "no", "off", "")

# Mark the session cookie Secure. Keep 1 behind an HTTPS proxy; set 0 for plain
# http:// on localhost while developing.
COOKIE_SECURE = os.environ.get("COOKIE_SECURE", "1").strip().lower() not in ("0", "false", "no", "off", "")


def _session_secret() -> str:
    env = os.environ.get("SESSION_SECRET", "").strip()
    if env:
        return env
    if SECRET_PATH.exists():
        kept = SECRET_PATH.read_text(encoding="utf-8").strip()
        if kept:
            return kept
    made = secrets.token_hex(32)
    SECRET_PATH.write_text(made, encoding="utf-8")
    try:
        SECRET_PATH.chmod(0o600)
    except OSError:
        pass
    return made


SESSION_SECRET = _session_secret()


def require_config() -> None:
    """Fail fast, with a clear message, when a required setting is missing."""
    missing = []
    if not DEVICE_TOKEN:
        missing.append("DEVICE_TOKEN")
    if not ADMIN_PASSWORD:
        missing.append("ADMIN_PASSWORD")
    if missing:
        raise SystemExit(
            "Missing required environment variable(s): "
            + ", ".join(missing)
            + ".\nSee server/.env.example for what to set."
        )
