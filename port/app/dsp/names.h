/* The engine's words, for the screen. (The tables themselves stay in drift.c.) */
#pragma once
enum { KIND_COUNT = 42, GROOVE_SIX = 17, GROOVE_COUNT = 22 };      /* drift.c checks these against the tables */
void name_world(uint32_t art, char *t);                            /* t: 24 */
 const char *name_note(int pc); const char *name_kind(int i); const char *name_family(int i); const char *name_groove(int i); const char *name_mode(int i);
uint32_t scale_on(void);                                          /* the notes sounding in the scale, bit a pitch class */
