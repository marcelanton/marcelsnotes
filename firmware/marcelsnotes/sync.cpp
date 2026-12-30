// One-way sync: every note the board holds is pushed to the server (text only, never the
// recording), and a deleted note's deletion is pushed too. The server upserts by the note's
// id, so a repeat push is harmless. A note carries the `modified` value it was last pushed
// with (`synced`): it is pushed again whenever it changes. Deletions wait in a small file
// (notes.cpp) until they get through.
#include "sync.h"

#include <Arduino.h>
#include <time.h>

#include "config.h"
#include "net.h"
#include "notes.h"
#include "provjson.h"

extern const char *const VERSION;

static uint32_t nextTry;         // a server that is down is not hammered
static String lastError;         // the last failure, for the page
static uint32_t pushed, failed;  // counters since the start

// https://host[:port][/base] — and, in a dev build only, http:// for a server on the LAN.
static bool parseUrl(const String &url, String &host, uint16_t &port, bool &secure, String &base) {
  String u = url; u.trim();
  if (u.startsWith("https://")) { secure = true; u = u.substring(8); }
  else if (u.startsWith("http://")) { secure = false; u = u.substring(7); }
  else return false;
  if (!secure && strncmp(VERSION, "dev", 3)) return false;
  int slash = u.indexOf('/');
  String authority = slash < 0 ? u : u.substring(0, slash);
  base = slash < 0 ? String() : u.substring(slash);
  while (base.endsWith("/")) base.remove(base.length() - 1);
  int colon = authority.indexOf(':');
  if (colon >= 0) { port = (uint16_t)authority.substring(colon + 1).toInt(); host = authority.substring(0, colon); }
  else { port = secure ? 443 : 80; host = authority; }
  return host.length() > 0 && port > 0;
}

static uint32_t retryMs() {
  long m = cfg::num("sync.interval");
  if (m < 1) m = 1;
  return (uint32_t)m * 60000UL;
}

bool syncConfigured() {
  return cfg::flag("sync.enabled") && cfg::str("sync.url").length() && cfg::str("sync.token").length();
}

static bool needsPush(const Note &n) {
  return n.text.length() && !n.busy() && n.synced != n.modified;
}

static int pushNote(const String &host, uint16_t port, bool secure, const String &base, const String &token, const Note &n) {
  String body = "{\"id\":\"" + n.id + "\",\"text\":" + pj::esc(n.text) + ",\"created\":" + String(n.created)
              + ",\"modified\":" + String(n.modified) + ",\"pinned\":" + (n.pinned ? "true" : "false")
              + ",\"archived\":" + (n.archived ? "true" : "false") + "}";
  String headers = "Authorization: Bearer " + token + "\r\nContent-Type: application/json\r\n";
  String path = base + "/api/v1/notes";
  String reply;
  return netRequest("POST", host.c_str(), port, secure, path.c_str(), headers, (const uint8_t *)body.c_str(), body.length(), reply, 20000);
}

static int pushDelete(const String &host, uint16_t port, bool secure, const String &base, const String &token, const String &id) {
  String headers = "Authorization: Bearer " + token + "\r\n";
  String path = base + "/api/v1/notes/" + id;
  String reply;
  return netRequest("DELETE", host.c_str(), port, secure, path.c_str(), headers, nullptr, 0, reply, 20000);
}

void syncBegin() {
  // The pending state lives in the notes and in /sync-del.txt: nothing to load here.
}

void syncNow() { nextTry = 0; }

bool syncServer(String &host, uint16_t &port, bool &secure, String &base) {
  return parseUrl(cfg::str("sync.url"), host, port, secure, base);
}

String syncToken() { return cfg::str("sync.token"); }

void syncTick() {
  if (!syncConfigured() || !netUp()) return;
  if (millis() < nextTry) return;

  String host, base;
  uint16_t port = 0;
  bool secure = true;
  if (!parseUrl(cfg::str("sync.url"), host, port, secure, base)) {
    lastError = "The server URL must start with https://";
    nextTry = millis() + 60000;
    return;
  }
  String token = cfg::str("sync.token");

  // Deletions first. A note that came back (Undo) is simply dropped from the queue.
  if (notesDeletesPending()) {
    String id = notesDeleteFirst();
    if (notesFind(id)) { notesDeleteDone(id); return; }
    int code = pushDelete(host, port, secure, base, token, id);
    if (code == 200 || code == 204 || code == 404) { notesDeleteDone(id); lastError = ""; }
    else { lastError = netFailText("the server", code); failed++; nextTry = millis() + retryMs(); }
    return;
  }

  // One note a tick, so the loop stays responsive.
  for (auto &n : notesAll()) {
    if (!needsPush(n)) continue;
    if (n.modified == 0) n.modified = (uint32_t)time(nullptr);   // made before the clock was known
    int code = pushNote(host, port, secure, base, token, n);
    if (code == 200 || code == 201 || code == 204) { n.synced = n.modified; notesSave(); lastError = ""; pushed++; }
    else { lastError = netFailText("the server", code); failed++; nextTry = millis() + retryMs(); }
    return;
  }
}

String syncStatus() {
  if (!cfg::flag("sync.enabled")) return "Off";
  if (!cfg::str("sync.url").length()) return "No server URL set";
  if (!cfg::str("sync.token").length()) return "No token set";
  int waiting = 0;
  for (auto &n : notesAll()) if (needsPush(n)) waiting++;
  String s = waiting ? String(waiting) + (waiting == 1 ? " note to push" : " notes to push") : String("All notes pushed");
  if (notesDeletesPending()) s += ", a deletion waiting";
  if (lastError.length()) s += " · " + lastError;
  else if (pushed) s += " · " + String(pushed) + " sent";
  return s;
}
