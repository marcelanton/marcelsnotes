// The notes mirrored to the microSD card: one Markdown file per note in
// /sd/Notes. A note that is deleted is moved to /sd/Notes/deleted (a backup,
// never thrown away). Called from the loop; does nothing without a card.
#pragma once

void sdNotesTick();   // mirror the notes when they changed and a card is in
void sdNotesList();   // print what is on the card (the serial `sdls` command)
void sdNotesRead(const char *name);   // print one note file (the serial `sdread` command)
