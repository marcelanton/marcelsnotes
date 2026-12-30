// The server: the notes are pushed there (one-way, text only) and the news feed is
// fetched. Configured at marcel.local (Settings → Server); nothing happens until it is.
#pragma once
#include <Arduino.h>

void syncBegin();                 // once, in setup()
void syncTick();                  // call from loop(): pushes what waits, one note at a time
bool syncConfigured();            // enabled, with a URL and a token
String syncStatus();              // a line for the page and the serial port
void syncNow();                   // the settings changed: try again at once
bool syncServer(String &host, uint16_t &port, bool &secure, String &base);   // the configured URL, split
String syncToken();               // the configured token
