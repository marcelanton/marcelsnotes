"""The admin page: sign in, read and manage the notes, manage the news."""
from __future__ import annotations

import secrets
import time

from fastapi import APIRouter, Form, Request
from fastapi.responses import RedirectResponse, Response

from .. import db
from ..auth import admin_marker, check_admin_login, is_admin
from ..templating import fmt_local_input, parse_local_input, templates

router = APIRouter(tags=["admin"])


def _guard(request: Request) -> Response | None:
    """None when signed in, otherwise a redirect to the login page."""
    if is_admin(request):
        return None
    return RedirectResponse("/admin/login", status_code=303)


def _back(next_url: str, fallback: str = "/admin") -> str:
    """Only ever redirect to a path on this site."""
    if next_url.startswith("/") and not next_url.startswith("//"):
        return next_url
    return fallback


# ---------------------------------------------------------------- sign in / out


@router.get("/admin/login")
def login_form(request: Request) -> Response:
    if is_admin(request):
        return RedirectResponse("/admin", status_code=303)
    return templates.TemplateResponse(request, "login.html", {"error": None})


@router.post("/admin/login")
def login(request: Request, username: str = Form(""), password: str = Form("")) -> Response:
    if check_admin_login(username, password):
        request.session["admin"] = admin_marker()
        return RedirectResponse("/admin", status_code=303)
    return templates.TemplateResponse(
        request, "login.html", {"error": "Wrong user or password"}, status_code=401
    )


@router.post("/admin/logout")
def logout(request: Request) -> Response:
    request.session.clear()
    return RedirectResponse("/admin/login", status_code=303)


# ---------------------------------------------------------------- notes


@router.get("/admin")
def notes_page(request: Request, q: str = "", archived: int = 0, trash: int = 0) -> Response:
    guard = _guard(request)
    if guard:
        return guard

    where, args = [], []
    if trash:
        where.append("deleted_at IS NOT NULL")
    else:
        where.append("deleted_at IS NULL")
        if not archived:
            where.append("archived = 0")
    if q.strip():
        where.append("(text LIKE ? OR id LIKE ?)")
        like = "%" + q.strip() + "%"
        args += [like, like]

    sql = (
        "SELECT * FROM notes WHERE " + " AND ".join(where)
        + " ORDER BY COALESCE(NULLIF(created, 0), received_at) DESC LIMIT 500"
    )
    with db.db() as con:
        rows = [dict(r) for r in con.execute(sql, args).fetchall()]
        counts = {
            "active": con.execute(
                "SELECT COUNT(*) FROM notes WHERE deleted_at IS NULL AND archived = 0"
            ).fetchone()[0],
            "archived": con.execute(
                "SELECT COUNT(*) FROM notes WHERE deleted_at IS NULL AND archived = 1"
            ).fetchone()[0],
            "trash": con.execute("SELECT COUNT(*) FROM notes WHERE deleted_at IS NOT NULL").fetchone()[0],
        }

    return templates.TemplateResponse(
        request,
        "notes.html",
        {"nav": "notes", "notes": rows, "counts": counts, "q": q, "archived": archived, "trash": trash},
    )


@router.post("/admin/notes/{note_id}/delete")
def note_delete(request: Request, note_id: str, next: str = Form("/admin")) -> Response:
    guard = _guard(request)
    if guard:
        return guard
    now = int(time.time())
    with db.db() as con:
        con.execute(
            "UPDATE notes SET deleted_at = ?, updated_at = ? WHERE id = ? AND deleted_at IS NULL",
            (now, now, note_id),
        )
    return RedirectResponse(_back(next), status_code=303)


@router.post("/admin/notes/{note_id}/restore")
def note_restore(request: Request, note_id: str, next: str = Form("/admin")) -> Response:
    guard = _guard(request)
    if guard:
        return guard
    now = int(time.time())
    with db.db() as con:
        con.execute(
            "UPDATE notes SET deleted_at = NULL, updated_at = ? WHERE id = ?",
            (now, note_id),
        )
    return RedirectResponse(_back(next), status_code=303)


@router.post("/admin/notes/{note_id}/purge")
def note_purge(request: Request, note_id: str, next: str = Form("/admin")) -> Response:
    guard = _guard(request)
    if guard:
        return guard
    with db.db() as con:
        con.execute("DELETE FROM notes WHERE id = ?", (note_id,))
    return RedirectResponse(_back(next), status_code=303)


# ---------------------------------------------------------------- news


@router.get("/admin/news")
def news_page(request: Request) -> Response:
    guard = _guard(request)
    if guard:
        return guard
    with db.db() as con:
        rows = [dict(r) for r in con.execute("SELECT * FROM news ORDER BY published DESC, created_at DESC").fetchall()]
    return templates.TemplateResponse(request, "news.html", {"nav": "news", "news": rows})


@router.get("/admin/news/new")
def news_new(request: Request) -> Response:
    guard = _guard(request)
    if guard:
        return guard
    item = {"id": "", "title": "", "summary": "", "source": "", "published": int(time.time()), "url": ""}
    item["published_input"] = fmt_local_input(item["published"])
    return templates.TemplateResponse(
        request, "news_form.html", {"nav": "news", "item": item, "action": "/admin/news/new", "editing": False}
    )


@router.post("/admin/news/new")
def news_create(
    request: Request,
    title: str = Form(""),
    summary: str = Form(""),
    source: str = Form(""),
    published: str = Form(""),
    url: str = Form(""),
) -> Response:
    guard = _guard(request)
    if guard:
        return guard
    now = int(time.time())
    news_id = "n" + secrets.token_hex(4)
    with db.db() as con:
        con.execute(
            "INSERT INTO news (id, title, summary, source, published, url, created_at, updated_at)"
            " VALUES (?,?,?,?,?,?,?,?)",
            (news_id, title.strip(), summary.strip(), source.strip(), parse_local_input(published, now), url.strip(), now, now),
        )
    return RedirectResponse("/admin/news", status_code=303)


@router.get("/admin/news/{news_id}/edit")
def news_edit(request: Request, news_id: str) -> Response:
    guard = _guard(request)
    if guard:
        return guard
    with db.db() as con:
        row = con.execute("SELECT * FROM news WHERE id = ?", (news_id,)).fetchone()
    if not row:
        return RedirectResponse("/admin/news", status_code=303)
    item = dict(row)
    item["published_input"] = fmt_local_input(item["published"])
    return templates.TemplateResponse(
        request,
        "news_form.html",
        {"nav": "news", "item": item, "action": "/admin/news/" + news_id + "/edit", "editing": True},
    )


@router.post("/admin/news/{news_id}/edit")
def news_update(
    request: Request,
    news_id: str,
    title: str = Form(""),
    summary: str = Form(""),
    source: str = Form(""),
    published: str = Form(""),
    url: str = Form(""),
) -> Response:
    guard = _guard(request)
    if guard:
        return guard
    now = int(time.time())
    with db.db() as con:
        con.execute(
            "UPDATE news SET title=?, summary=?, source=?, published=?, url=?, updated_at=? WHERE id=?",
            (title.strip(), summary.strip(), source.strip(), parse_local_input(published, now), url.strip(), now, news_id),
        )
    return RedirectResponse("/admin/news", status_code=303)


@router.post("/admin/news/{news_id}/delete")
def news_delete(request: Request, news_id: str) -> Response:
    guard = _guard(request)
    if guard:
        return guard
    with db.db() as con:
        con.execute("DELETE FROM news WHERE id = ?", (news_id,))
    return RedirectResponse("/admin/news", status_code=303)
