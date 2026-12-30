# Changelog

All notable changes to Marcel's Notes are documented here.
The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Added
- The **News** screen shows the feed the server sends: fetched when the board wakes
  and the last fetch is over an hour old, kept on the microSD card (`/sd/News/news.json`),
  one item a tap, with the link as a QR code.
- Notes are pushed to your own server (one-way, text only), set up on `marcel.local`
  under Settings → Server; a deleted note's deletion goes too, and a failed push is
  retried. The recordings stay on the board.
- `server/`: an optional self-hosted service (FastAPI + SQLite, Docker) for the notes
  the board will push and the news feed it will fetch, with an admin page to read and
  manage both. The board side is still to come.
- A menu the lock screen opens (a tap): **Notes**, **News**, **Settings**, full-width
  rows. Up/Down move the ring, OK opens; News is a placeholder until the feed is added.
- The note's recording is copied to the microSD card next to its text
  (`<date>-<id>.wav` beside `<date>-<id>.md`), a chunk at a time so the board
  stays responsive; a deleted note's recording moves to `/sd/Notes/deleted` too.

### Changed
- The top bar (title and back arrow) is larger: a 72 px bar with an 18 pt title.
- Idle at 80 MHz (240 MHz only for the display refresh and TLS); Wi-Fi modem sleep
  enabled; the lock screen redraws for a climate change only past 0.5 °C or 2 %; the
  microSD mirror rewrites only the notes that changed; `sleep.min` default is 1 minute.

### Fixed
- The clock is taken from the network only once NTP has really answered. Before, a
  stale RTC time counted as "the clock is known", so the board could stay months off
  and the RTC was never corrected.
- The mDNS hostname is `marcel.local` (it was still `brain.local`).

## [0.2.0] - 2026-12-29

### Added
- The lock screen shows the room's temperature and humidity from the SHT40
  (`21.4 °C · 45 %`), refreshed with the battery each minute and once more
  just before the board sleeps.
- The battery reading and the note count on the lock screen are larger (18 pt).
- A small month calendar on the lock screen, under the date: the current month,
  Monday first, with today inverted.
- Notes are mirrored to the microSD card (`card.cpp`, `sdnotes.cpp`): one
  Markdown file per note in `/sd/Notes` (`<date>-<id>.md`), rewritten when the
  note changes; a note that is deleted is moved to `/sd/Notes/deleted` (a
  backup). Serial commands `sdls` (list) and `sdread <name>` (read one).

## [0.1.0] - 2026-12-29

### Added
- Forked from [BrainOS](https://github.com/carcaralivre/brainos) (MIT) by Carcará Livre,
  which is itself built on [Sticky OS](https://github.com/Sticky-OS/sticky-os) (MIT).
- Rebranded to **Marcel's Notes**: product name, `marcel.local` hostname, build/release
  artifacts (`marcelsnotes.bin`, `marcelsnotes-full.bin`) and the sketch folder
  (`firmware/marcelsnotes/`).
- Introduced versioning: `VERSION` file as the single source of truth, the
  `MARCELSNOTES_VERSION` build variable, and this changelog.

[Unreleased]: https://github.com/marcelanton/marcelsnotes/compare/v0.2.0...HEAD
[0.2.0]: https://github.com/marcelanton/marcelsnotes/releases/tag/v0.2.0
[0.1.0]: https://github.com/marcelanton/marcelsnotes/releases/tag/v0.1.0
