# Marcel's Notes · Server

A small self-hosted service for the board:

- **Notes** — the board pushes each note here (one-way, text only). Read and manage
  them on the admin page.
- **News** — the board fetches this feed when it wakes and the last fetch is over an
  hour old. Write the items on the admin page (later: aggregate RSS).

Python + FastAPI + SQLite. One container, one data file. TLS is handled by a reverse
proxy in front of it.

## Quick start (Docker)

```bash
cd server
cp .env.example .env
# edit .env: set DEVICE_TOKEN and ADMIN_PASSWORD (openssl rand -hex 32 for the token)
docker compose up -d --build
```

The service listens on `127.0.0.1:8000` on the host. Put a reverse proxy in front for
HTTPS (see below), then open `https://your-host/admin`.

The database and the session secret live in `./data` (a Docker volume). Back that
directory up; it is everything.

## Settings (environment)

| Variable | Required | Default | Meaning |
|---|---|---|---|
| `DEVICE_TOKEN` | yes | — | Bearer token the board sends. |
| `ADMIN_PASSWORD` | yes | — | Password for the `/admin` page. |
| `ADMIN_USER` | no | `admin` | User name for the `/admin` page. |
| `SESSION_SECRET` | no | generated in `./data` | Signs the admin session cookie. |
| `TZ` | no | `Europe/Berlin` | Time zone for the admin page's timestamps. |
| `SEED_DEMO_NEWS` | no | `1` | Add a few demo news items on the first start. |
| `COOKIE_SECURE` | no | `1` | Mark the session cookie `Secure`. Keep `1` behind HTTPS. |
| `DATA_DIR` | no | `./data` | Where the SQLite file and session key live. |

## Reverse proxy (Caddy)

The board only speaks HTTPS, so the proxy must terminate TLS with a certificate the
board trusts (a public CA, e.g. Let's Encrypt — Caddy does this automatically).

```caddy
notes.example.com {
    reverse_proxy 127.0.0.1:8000
}
```

nginx works too; forward `Host` and `X-Forwarded-Proto`, and pass the body through
unchanged.

## API (for the board)

All `/api/v1` routes need `Authorization: Bearer <DEVICE_TOKEN>`.

| Method | Path | Body / result |
|---|---|---|
| `POST` | `/api/v1/notes` | `{"id","text","created","modified","pinned","archived"}` — create or update (idempotent over `id`; a push also lifts a soft delete). |
| `DELETE` | `/api/v1/notes/{id}` | Soft-delete (moves the note to the trash). Idempotent. |
| `GET` | `/api/v1/news` | `{"generated": <unix>, "items": [{"id","title","summary","source","published","url"}]}`, newest first. |

`GET /healthz` needs no token (for the container healthcheck).

## Admin page

`/admin` — sign in with `ADMIN_USER` / `ADMIN_PASSWORD`.

- **Notes**: search, filter by Active / Archived / Trash. Trash a note (soft delete),
  restore it, or delete it for good.
- **News**: add, edit and delete the items the board fetches.

## Local development (no Docker)

```bash
cd server
python3 -m venv .venv && . .venv/bin/activate
pip install -r requirements.txt
export DEVICE_TOKEN=devtoken ADMIN_PASSWORD=devpass COOKIE_SECURE=0 DATA_DIR=./data
uvicorn app.main:app --reload --port 8000
```

Then:

```bash
curl -s localhost:8000/healthz
curl -s -H "Authorization: Bearer devtoken" localhost:8000/api/v1/news
curl -s -X POST -H "Authorization: Bearer devtoken" -H "Content-Type: application/json" \
     -d '{"id":"deadbeef","text":"Hallo","created":1735689600}' \
     localhost:8000/api/v1/notes
```

## License

MIT, like the rest of Marcel's Notes. See the repository's `LICENSE`.
