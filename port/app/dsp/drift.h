/* Drift: a generative ambient instrument. The engine's public face: no screen, no buttons in here.
 * The synth and the browser page both run this. The sounds, beats and kinds of world are written in src/sounds.js. */
#pragma once
#include <stdint.h>

#define DRIFT_CH 32                      /* frames per chunk: controls move this often */

enum { DK_BEAT, DK_BUSY, DK_MOOD, DK_DRIFT, DK_N };   /* the four knobs */
enum { DP_PAD, DP_KEYS, DP_BASS, DP_DRONE, DP_DRUM, DP_N };

typedef struct { uint8_t r, rest, oct, c[6]; } motif_t;
typedef struct {                         /* a world: everything that is saved */
    uint32_t art;
    float time, swing, haze, wear, grit[DP_N], tune, ring, harm;
    uint16_t num, hue;
    uint8_t kind, own, root, mode, prog[4], chorus[4], bpm, bar;
    int8_t keys, two, pad, drone, bass, style, texture, kit, groove;   /* two: -1 nobody */
    uint8_t dirt, kick, song, lock, fig, line, noff, off[12];
    motif_t motif, hook;
} world_t;
typedef struct { uint8_t b, t[4], minor, maj; } chord_t;   /* bass note, four pitch classes, and how it is spelled */

/* what happened, for the screen */
enum { SAY_WORLD, SAY_EVOLVE, SAY_SCALE, SAY_CHORD, SAY_BELL, SAY_KICK, SAY_SNARE, SAY_HAT, SAY_REFUSE };
enum { MV_KEYS, MV_TWO, MV_PAD, MV_DRONE, MV_BASS, MV_GROOVE, MV_MOTIF, MV_TEXTURE, MV_N, MV_CHORDS = MV_N, MV_ONE, MV_HOME, MV_LIFT, MV_DARK };
enum { NO_SCALE, NO_HOME, NO_FEWER };
typedef struct { uint8_t t, a, b; } say_t;

void drift_init(uint32_t seed);
void drift_render(float *l, float *r, uint32_t n);              /* audio interrupt; n a multiple of DRIFT_CH */
/* the main loop asks; the audio does it at its next chunk */
void drift_knob(int k, float v);
void drift_play(int on);
void drift_go(int kind, int num);                               /* kind -1: anywhere new */
void drift_load(const world_t *w);
int drift_look(int kind, int *n);                                /* how it is drawn: LOOK_ in looks.h, and a number to draw it by */
int drift_sane(const world_t *w);                               /* a stored world this version can play */
void drift_groove(int groove);
void drift_key(int pc);
int drift_say(say_t *s);                                        /* the next thing that happened, 0 none */
const world_t *drift_world(void);
const chord_t *drift_chord(void);
int drift_turn(void);                                            /* which of the round's four chords */
float drift_progress(void);                                     /* 0..1 towards the next change */
void drift_lesson(void); void drift_voice(int on, float level, int tongue); int drift_reciting(void);
void drift_octave(int by);                                       /* the melody, whole octaves up or down */
void drift_voices(int most);                                    /* at most this many sound at once, the quietest dropped */
int drift_sounding(void);
uint32_t drift_spent(int k);                                    /* clock ticks since last asked: 0 voices, 1 the rest */
void drift_players(int most);                                   /* at most this many players a string or choir note (6: all) */
int drift_bright(void);                                          /* the scale the light knob asks for */
int drift_chorus(void);                                         /* 1 chorus, 0 verse, -1 no song form */
int drift_next(chord_t *c);                                     /* the chord after this one, 0 when things may change */
/* the delay on the FX button: a small one-voice ribbon synth and its echo, on top of the world */
enum { MK_RATE, MK_CUT, MK_TIME, MK_FEED, MK_INT, MK_MIX, MK_N };
void drift_mono(int on);
void drift_mono_knob(int k, float v);
void drift_mono_shape(int square);
void drift_mono_note(int note);                                  /* where the finger is; -1 lifted */
float drift_mono_lfo(void);                                      /* -1..1, for the lamp */
void drift_parallel(int (*run)(void (*fn)(uint32_t), uint32_t arg), int (*wait)(void));   /* a second core */
