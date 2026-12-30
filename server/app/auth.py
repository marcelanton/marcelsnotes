"""Who may call what.

The board authenticates with a bearer token (DEVICE_TOKEN). The admin page uses
a signed session cookie; the login checks ADMIN_USER / ADMIN_PASSWORD.
"""
from __future__ import annotations

import hashlib
import secrets

from fastapi import Header, HTTPException, Request, status

from . import config


def device_auth(authorization: str | None = Header(default=None)) -> None:
    """FastAPI dependency for the /api/v1 routes: a valid bearer token or 401."""
    unauthorized = HTTPException(
        status.HTTP_401_UNAUTHORIZED,
        detail="Invalid or missing token",
        headers={"WWW-Authenticate": "Bearer"},
    )
    if not authorization or not authorization.lower().startswith("bearer "):
        raise unauthorized
    token = authorization[7:].strip()
    if not secrets.compare_digest(token, config.DEVICE_TOKEN):
        raise unauthorized


def admin_marker() -> str:
    """What a signed-in session carries. Tied to the password, so changing the
    password (or the user) signs everyone out."""
    return hashlib.sha256(("admin:" + config.ADMIN_USER + ":" + config.ADMIN_PASSWORD).encode()).hexdigest()


def is_admin(request: Request) -> bool:
    return bool(request.session.get("admin")) and request.session.get("admin") == admin_marker()


def check_admin_login(username: str, password: str) -> bool:
    ok_user = secrets.compare_digest(username or "", config.ADMIN_USER)
    ok_pass = secrets.compare_digest(password or "", config.ADMIN_PASSWORD)
    return ok_user and ok_pass
