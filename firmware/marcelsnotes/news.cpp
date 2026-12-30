// The news feed from the server: fetched once per run when it is due (an hour since the
// last fetch), written to /sd/News/news.json, and read back by the News screen. The board's
// own flash is left alone; the timestamp of the last fetch lives in RTC-RAM, so it survives
// deep sleep without a write.
#include "news.h"

#include <Arduino.h>
#include <time.h>
#include <sys/stat.h>

#include "card.h"
#include "config.h"
#include "dates.h"
#include "net.h"
#include "provjson.h"
#include "sync.h"

static const char *NEWS_DIR = CARD_ROOT "/News";
static const char *NEWS_FILE = CARD_ROOT "/News/news.json";
static const uint32_t FETCH_AFTER_S = 3600;   // an hour

RTC_DATA_ATTR static uint32_t fetchedAt;   // when the feed last arrived (0: never)
static bool triedThisRun;
static String lastError;

void newsBegin() {}

void newsFetchNow() { triedThisRun = false; fetchedAt = 0; }

static void ensureDir(const char *path) {
  struct stat st;
  if (stat(path, &st) != 0) mkdir(path, 0777);
}

void newsTick() {
  if (triedThisRun) return;
  if (!syncConfigured() || !netUp() || !clockKnown()) return;
  if (fetchedAt && (uint32_t)time(nullptr) - fetchedAt < FETCH_AFTER_S) { triedThisRun = true; return; }   // fresh enough

  String host, base;
  uint16_t port = 0;
  bool secure = true;
  if (!syncServer(host, port, secure, base)) return;
  triedThisRun = true;

  String headers = "Authorization: Bearer " + syncToken() + "\r\n";
  String path = base + "/api/v1/news";
  String reply;
  int code = netRequest("GET", host.c_str(), port, secure, path.c_str(), headers, nullptr, 0, reply, 20000);
  if (code != 200) { lastError = netFailText("the server", code); Serial.printf("news: %s\n", lastError.c_str()); return; }

  if (!cardMount()) { lastError = "No card"; Serial.println("news: no card"); return; }
  ensureDir(NEWS_DIR);
  FILE *f = fopen(NEWS_FILE, "w");
  if (!f) { lastError = "Couldn't write the card"; return; }
  size_t w = fwrite(reply.c_str(), 1, reply.length(), f);
  fclose(f);
  if (w != reply.length()) { lastError = "Couldn't write the card"; return; }
  fetchedAt = (uint32_t)time(nullptr);
  lastError = "";
  Serial.printf("news: %u bytes from the server\n", (unsigned)reply.length());
}

bool newsLoad(std::vector<NewsItem> &out) {
  out.clear();
  if (!cardMount()) return false;
  FILE *f = fopen(NEWS_FILE, "r");
  if (!f) return false;
  String body;
  char buf[256];
  size_t n;
  while ((n = fread(buf, 1, sizeof(buf), f)) > 0) body.concat(buf, n);
  fclose(f);

  pj::Val v, items, it, f2;
  long num;
  if (!pj::parse(body.c_str(), body.length(), v)) return false;
  if (!pj::member(v, "items", items) || items.type != pj::ARR) return false;
  for (size_t i = 0; pj::at(items, i, it); i++) {
    NewsItem x;
    if (pj::member(it, "id", f2)) pj::str(f2, x.id);
    if (pj::member(it, "title", f2)) pj::str(f2, x.title);
    if (pj::member(it, "summary", f2)) pj::str(f2, x.summary);
    if (pj::member(it, "source", f2)) pj::str(f2, x.source);
    if (pj::member(it, "url", f2)) pj::str(f2, x.url);
    if (pj::member(it, "published", f2) && pj::num(f2, num)) x.published = (uint32_t)num;
    out.push_back(x);
    if (out.size() >= 40) break;
  }
  return true;
}

String newsStatus() {
  if (!syncConfigured()) return "Off";
  if (lastError.length()) return lastError;
  if (!fetchedAt) return "Not fetched yet";
  return String("Fetched ") + dateText(fetchedAt, "%d %b, %H:%M");
}
