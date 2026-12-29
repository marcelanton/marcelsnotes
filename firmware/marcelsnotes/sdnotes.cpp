#include "sdnotes.h"

#include <Arduino.h>
#include <dirent.h>
#include <stdio.h>
#include <sys/stat.h>

#include "card.h"
#include "dates.h"
#include "notes.h"

static const char *NOTES_DIR = CARD_ROOT "/Notes";
static const char *DELETED_DIR = CARD_ROOT "/Notes/deleted";

static void ensureDir(const char *path) {
  struct stat st;
  if (stat(path, &st) != 0) mkdir(path, 0777);
}

static String noteFileName(const Note &n) {
  return String(dateText(n.created, "%Y-%m-%d")) + "-" + n.id + ".md";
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

static bool idIsLive(const String &id) {
  for (auto &n : notesAll()) if (n.id == id) return true;
  return false;
}

static void mirror() {
  ensureDir(NOTES_DIR);
  ensureDir(DELETED_DIR);
  int written = 0;
  for (auto &n : notesAll()) {
    if (writeFile(String(NOTES_DIR) + "/" + noteFileName(n), noteMarkdown(n))) written++;
  }
  // A file whose note is gone (deleted) moves to Notes/deleted: a backup, not a delete.
  int moved = 0;
  DIR *d = opendir(NOTES_DIR);
  if (d) {
    struct dirent *e;
    while ((e = readdir(d))) {
      String name = e->d_name;
      if (name == "." || name == ".." || name == "deleted" || !name.endsWith(".md")) continue;
      String base = name.substring(0, name.length() - 3);
      if (base.length() < 8) continue;
      if (idIsLive(base.substring(base.length() - 8))) continue;
      String from = String(NOTES_DIR) + "/" + name, to = String(DELETED_DIR) + "/" + name;
      if (rename(from.c_str(), to.c_str()) == 0) moved++;
    }
    closedir(d);
  }
  Serial.printf("sd: notes mirrored (%d written, %d moved to deleted)\n", written, moved);
}

void sdNotesTick() {
  static uint32_t mirrored = (uint32_t)-1;   // mirror once on the first tick: a fresh backup each start
  static uint32_t nextTry = 0;
  uint32_t v = notesVersion();
  if (v == mirrored) return;
  uint32_t t = millis();
  if (t < nextTry) return;
  if (!cardMount()) { nextTry = t + 5000; return; }   // no card: try again in 5 s, don't hammer the bus
  mirror();
  mirrored = v;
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
