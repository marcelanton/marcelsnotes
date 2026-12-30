"""The board's API: push notes, delete notes, fetch the news feed."""
from __future__ import annotations

import time

from fastapi import APIRouter, Depends

from .. import db
from ..auth import device_auth
from ..schemas import NoteIn

router = APIRouter(prefix="/api/v1", tags=["device"])


@router.post("/notes", dependencies=[Depends(device_auth)])
def upsert_note(note: NoteIn) -> dict:
    """Create or update a note. Idempotent over `id`; a push also lifts a soft delete."""
    now = int(time.time())
    with db.db() as con:
        con.execute(
            """
            INSERT INTO notes (id, text, created, modified, pinned, archived, deleted_at, received_at, updated_at)
            VALUES (?, ?, ?, ?, ?, ?, NULL, ?, ?)
            ON CONFLICT(id) DO UPDATE SET
              text        = excluded.text,
              created     = CASE WHEN excluded.created > 0 THEN excluded.created ELSE notes.created END,
              modified    = excluded.modified,
              pinned      = excluded.pinned,
              archived    = excluded.archived,
              deleted_at  = NULL,
              received_at = excluded.received_at,
              updated_at  = excluded.updated_at
            """,
            (
                note.id,
                note.text,
                note.created,
                note.modified,
                int(note.pinned),
                int(note.archived),
                now,
                now,
            ),
        )
        row = con.execute("SELECT * FROM notes WHERE id = ?", (note.id,)).fetchone()
    return {"ok": True, "note": dict(row)}


@router.delete("/notes/{note_id}", dependencies=[Depends(device_auth)])
def delete_note(note_id: str) -> dict:
    """Soft-delete a note (it stays in the trash). Idempotent."""
    now = int(time.time())
    with db.db() as con:
        cur = con.execute(
            "UPDATE notes SET deleted_at = ?, updated_at = ? WHERE id = ? AND deleted_at IS NULL",
            (now, now, note_id),
        )
        changed = cur.rowcount > 0
        known = changed or con.execute("SELECT 1 FROM notes WHERE id = ?", (note_id,)).fetchone() is not None
    return {"ok": True, "deleted": True, "known": known}


@router.get("/news", dependencies=[Depends(device_auth)])
def get_news() -> dict:
    """The news feed, newest first."""
    with db.db() as con:
        rows = con.execute(
            "SELECT id, title, summary, source, published, url FROM news"
            " ORDER BY published DESC, created_at DESC"
        ).fetchall()
    return {"generated": int(time.time()), "items": [dict(r) for r in rows]}
