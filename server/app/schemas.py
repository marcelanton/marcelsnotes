"""The JSON shapes the board sends and receives."""
from __future__ import annotations

from pydantic import BaseModel, Field


class NoteIn(BaseModel):
    """A note pushed by the board. `id` is the board's stable 8-hex id."""

    id: str = Field(min_length=1, max_length=64)
    text: str = ""
    created: int = 0
    modified: int = 0
    pinned: bool = False
    archived: bool = False


class NewsItem(BaseModel):
    """One news item, as the board's feed expects it."""

    id: str
    title: str
    summary: str = ""
    source: str = ""
    published: int = 0
    url: str = ""
