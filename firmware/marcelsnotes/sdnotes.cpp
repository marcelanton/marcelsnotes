#include "sdnotes.h"

#include <Arduino.h>
#include <LittleFS.h>
#include <dirent.h>
#include <stdio.h>
#include <sys/stat.h>
#include <utility>

#include "card.h"
#include "dates.h"
#include "notes.h"

static const char *NOTES_DIR = CARD_ROOT "/Notes";
static const char *DELETED_DIR = CARD_ROOT "/Notes/deleted";

static void ensureDir(const char *path) {
  struct stat st;
  if (stat(path, &st) != 0) mkdir(path, 0777);
}

static String noteBase(const Note &n) {   // "2026-12-29-5a0ac029"
  return String(dateText(n.created, "%Y-%m-%d")) + "-" + n.id;
}

static String noteMarkdown(const Note &n) {
  String s = "# " + dateText(n.created, "%Y-%m-%d %H:%M");
  String flags;
  if (n.pinned) flags += "pinned";
  if (n.asked) flags += flags.length() ? ", chat" : "chat";
  if (flags.length()) s += "  (" + flags + ")";
  s += "\n\n" + n.text + "\n";
  return s;
}

static bool writeFile(const String &path, const String &body) {
  FILE *f = fopen(path.c_str(), "w");
  if (!f) return false;
  size_t w = fwrite(body.c_str(), 1, body.length(), f);
  fclose(f);
  return w == body.length();
}

static bool readFile(const String &path, String &out) {
  FILE *f = fopen(path.c_str(), "r");
  if (!f) return false;
  out = "";
  char buf[256];
  size_t n;
  while ((n = fread(buf, 1, sizeof(buf), f)) > 0) out.concat(buf, n);
  fclose(f);
  return true;
}

static bool idIsLive(const String &id) {
  for (auto &n : notesAll()) if (n.id == id) return true;
  return false;
}

// ---- the text: a hash per note, so only what really changed is written again ----
static std::vector<std::pair<String, uint32_t>> writtenHashes;

static uint32_t fnv1a(const String &s) {
  uint32_t h = 2166136261u;
  for (size_t i = 0; i < s.length(); i++) { h ^= (uint8_t)s[i]; h *= 16777619u; }
  return h;
}
static bool hashMatches(const String &id, uint32_t h) {
  for (auto &w : writtenHashes) if (w.first == id) return w.second == h;
  return false;
}
static bool hashKnown(const String &id) {
  for (auto &w : writtenHashes) if (w.first == id) return true;
  return false;
}
static void setHash(const String &id, uint32_t h) {
  for (auto &w : writtenHashes) if (w.first == id) { w.second = h; return; }
  writtenHashes.push_back({id, h});
}

// ---- the recording: copied next to the text, a chunk per loop (a note's audio is up to ~1 MB) ----
static std::vector<std::pair<String, String>> copiedAudio;   // id -> the source path that was copied
static const size_t AUDIO_CHUNK = 16384;
static uint8_t audioBuf[AUDIO_CHUNK];
static struct {
  bool active;
  String id, src, dst;
  File in;
  FILE *out;
  size_t total, done;
} audioJob;

static bool audioCopied(const String &id, const String &src) {
  for (auto &c : copiedAudio) if (c.first == id) return c.second == src;
  return false;
}
static void setAudioCopied(const String &id, const String &src) {
  for (auto &c : copiedAudio) if (c.first == id) { c.second = src; return; }
  copiedAudio.push_back({id, src});
}
static bool audioPending() {
  for (auto &n : notesAll()) if (n.audio.length() && !audioCopied(n.id, n.audio)) return true;
  return false;
}
static void audioCopyStart(const Note &n) {
  String dst = String(NOTES_DIR) + "/" + noteBase(n) + ".wav";
  File in = LittleFS.open(n.audio, "r");
  if (!in) return;
  FILE *out = fopen(dst.c_str(), "w");
  if (!out) { in.close(); return; }
  audioJob.active = true;
  audioJob.id = n.id;
  audioJob.src = n.audio;
  audioJob.dst = dst;
  audioJob.in = in;
  audioJob.out = out;
  audioJob.total = in.size();
  audioJob.done = 0;
  Serial.printf("sd: copying %s -> %s (%u bytes)\n", n.audio.c_str(), dst.c_str(), (unsigned)audioJob.total);
}
static void audioCopyStep() {
  if (!audioJob.active) return;
  size_t want = min(AUDIO_CHUNK, audioJob.total - audioJob.done);
  size_t got = audioJob.in.read(audioBuf, want);
  if (got != want || fwrite(audioBuf, 1, got, audioJob.out) != got) {
    Serial.printf("sd: audio copy of %s failed\n", audioJob.src.c_str());
    audioJob.in.close();
    fclose(audioJob.out);
    remove(audioJob.dst.c_str());
    audioJob.active = false;
    return;
  }
  audioJob.done += got;
  if (audioJob.done >= audioJob.total) {
    audioJob.in.close();
    fclose(audioJob.out);
    setAudioCopied(audioJob.id, audioJob.src);
    Serial.printf("sd: wrote %s (%u bytes)\n", audioJob.dst.c_str(), (unsigned)audioJob.total);
    audioJob.active = false;
  }
}

static void mirror() {
  ensureDir(NOTES_DIR);
  ensureDir(DELETED_DIR);
  int written = 0;
  for (auto &n : notesAll()) {
    String path = String(NOTES_DIR) + "/" + noteBase(n) + ".md";
    String body = noteMarkdown(n);
    uint32_t h = fnv1a(body);
    if (hashMatches(n.id, h)) continue;   // unchanged since it was written this run
    if (!hashKnown(n.id)) {   // first look this run: if the card already holds this exact text, keep it (a wake is a restart)
      String existing;
      if (readFile(path, existing) && fnv1a(existing) == h) { setHash(n.id, h); continue; }
    }
    if (writeFile(path, body)) { setHash(n.id, h); written++; }
  }
  // A file whose note is gone (deleted) moves to Notes/deleted: a backup, not a delete.
  int moved = 0;
  DIR *d = opendir(NOTES_DIR);
  if (d) {
    struct dirent *e;
    while ((e = readdir(d))) {
      String name = e->d_name;
      if (name == "." || name == ".." || name == "deleted") continue;
      bool isWav = name.endsWith(".wav");
      if (!isWav && !name.endsWith(".md")) continue;
      String base = name.substring(0, name.length() - (isWav ? 4 : 3));
      if (base.length() < 8) continue;
      if (idIsLive(base.substring(base.length() - 8))) continue;
      String from = String(NOTES_DIR) + "/" + name, to = String(DELETED_DIR) + "/" + name;
      if (rename(from.c_str(), to.c_str()) == 0) moved++;
    }
    closedir(d);
  }
  // forget ids that are gone, so the lists don't grow without end
  for (size_t i = writtenHashes.size(); i-- > 0;) if (!idIsLive(writtenHashes[i].first)) writtenHashes.erase(writtenHashes.begin() + i);
  for (size_t i = copiedAudio.size(); i-- > 0;) if (!idIsLive(copiedAudio[i].first)) copiedAudio.erase(copiedAudio.begin() + i);
  // the recording, next to the text: one at a time, a chunk per loop
  if (!audioJob.active) for (auto &n : notesAll()) if (n.audio.length() && !audioCopied(n.id, n.audio)) { audioCopyStart(n); break; }
  Serial.printf("sd: notes mirrored (%d written, %d moved to deleted)\n", written, moved);
}

void sdNotesTick() {
  if (audioJob.active) { audioCopyStep(); return; }   // finish a copy first
  static uint32_t mirrored = (uint32_t)-1;   // mirror once on the first tick: a fresh backup each start
  static uint32_t nextTry = 0;
  uint32_t v = notesVersion();
  if (v == mirrored && !audioPending()) return;
  uint32_t t = millis();
  if (t < nextTry) return;
  if (!cardMount()) { nextTry = t + 5000; return; }   // no card: try again in 5 s, don't hammer the bus
  mirror();
  if (!audioJob.active) mirrored = v;   // caught up (no copy running)
}

void sdNotesList() {
  if (!cardMount()) { Serial.println("sd: no card"); return; }
  for (const char *dir : {NOTES_DIR, DELETED_DIR}) {
    DIR *d = opendir(dir);
    if (!d) { Serial.printf("sd: %s: not found\n", dir); continue; }
    int n = 0;
    struct dirent *e;
    while ((e = readdir(d))) {
      String name = e->d_name;
      if (name == "." || name == "..") continue;
      struct stat st;
      long sz = (stat((String(dir) + "/" + name).c_str(), &st) == 0) ? (long)st.st_size : -1;
      Serial.printf("  %s/%s  %ld bytes\n", dir, name.c_str(), sz);
      n++;
    }
    closedir(d);
    Serial.printf("sd: %s: %d file(s)\n", dir, n);
  }
}

void sdNotesRead(const char *name) {
  if (!cardMount()) { Serial.println("sd: no card"); return; }
  String path = String(NOTES_DIR) + "/" + name;
  FILE *f = fopen(path.c_str(), "r");
  if (!f) { Serial.printf("sd: %s: not found\n", path.c_str()); return; }
  Serial.printf("sd: %s:\n", path.c_str());
  char buf[256];
  size_t n;
  while ((n = fread(buf, 1, sizeof(buf) - 1, f)) > 0) { buf[n] = 0; Serial.print(buf); }
  fclose(f);
  Serial.println("\nsd: end");
}
