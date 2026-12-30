"""SQLite storage: the notes the board pushes and the news it fetches.

One file in the data directory. A connection per request (SQLite is fast and
this service is small); WAL keeps reads from blocking the occasional write.
"""
from __future__ import annotations

import sqlite3
import time
from contextlib import contextmanager

from . import config

SCHEMA = """
CREATE TABLE IF NOT EXISTS notes (
  id          TEXT PRIMARY KEY,
  text        TEXT    NOT NULL DEFAULT '',
  created     INTEGER NOT NULL DEFAULT 0,
  modified    INTEGER NOT NULL DEFAULT 0,
  pinned      INTEGER NOT NULL DEFAULT 0,
  archived    INTEGER NOT NULL DEFAULT 0,
  deleted_at  INTEGER,                 -- NULL: live; a timestamp: in the trash
  received_at INTEGER NOT NULL,
  updated_at  INTEGER NOT NULL
);
CREATE INDEX IF NOT EXISTS notes_live ON notes (deleted_at, archived, created);

CREATE TABLE IF NOT EXISTS news (
  id         TEXT PRIMARY KEY,
  title      TEXT    NOT NULL DEFAULT '',
  summary    TEXT    NOT NULL DEFAULT '',
  source     TEXT    NOT NULL DEFAULT '',
  published  INTEGER NOT NULL DEFAULT 0,
  url        TEXT    NOT NULL DEFAULT '',
  created_at INTEGER NOT NULL,
  updated_at INTEGER NOT NULL
);
CREATE INDEX IF NOT EXISTS news_published ON news (published DESC);
"""


def connect() -> sqlite3.Connection:
    con = sqlite3.connect(config.DB_PATH, timeout=15)
    con.row_factory = sqlite3.Row
    con.execute("PRAGMA journal_mode=WAL")
    con.execute("PRAGMA foreign_keys=ON")
    con.execute("PRAGMA busy_timeout=15000")
    return con


@contextmanager
def db():
    con = connect()
    try:
        yield con
        con.commit()
    finally:
        con.close()


DEMO_NEWS = [
    {
        "title": "Welcome to Marcel's Notes",
        "summary": "This is a demo item. Replace it on the admin page at /admin/news.",
        "source": "Marcel's Notes",
        "url": "",
    },
    {
        "title": "How the news feed works",
        "summary": "The board fetches this feed when you wake it and the last fetch is more than an hour old.",
        "source": "Marcel's Notes",
        "url": "",
    },
    {
        "title": "Add your own",
        "summary": "Open /admin/news to add, edit or delete items. Later the server can aggregate RSS feeds.",
        "source": "Marcel's Notes",
        "url": "",
    },
]


def _seed_demo_news(con: sqlite3.Connection) -> None:
    if con.execute("SELECT COUNT(*) FROM news").fetchone()[0]:
        return
    now = int(time.time())
    for i, item in enumerate(DEMO_NEWS):
        con.execute(
            "INSERT INTO news (id, title, summary, source, published, url, created_at, updated_at)"
            " VALUES (?,?,?,?,?,?,?,?)",
            (
                "demo-%d" % (i + 1),
                item["title"],
                item["summary"],
                item["source"],
                now - i * 3600,
                item["url"],
                now,
                now,
            ),
        )


def init() -> None:
    with db() as con:
        con.executescript(SCHEMA)
        if config.SEED_DEMO_NEWS:
            _seed_demo_news(con)
