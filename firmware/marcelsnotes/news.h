// The news feed: fetched from the server when the board wakes and the last fetch is over an
// hour old, kept on the microSD card (the board's own flash is spared), and shown on the
// News screen. The fetch happens once per run, on the loop, after Wi-Fi is up.
#pragma once
#include <Arduino.h>
#include <vector>

struct NewsItem {
  String id, title, summary, source, url;
  uint32_t published = 0;
};

void newsBegin();                              // once, in setup()
void newsTick();                               // call from loop(): fetches when it is due
bool newsLoad(std::vector<NewsItem> &out);     // read the feed from the card
String newsStatus();                           // a line for the page and the serial port
void newsFetchNow();                           // ask for a fetch on the next tick
