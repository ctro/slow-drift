/* The voice in the instrument: it recites in the background, on the notes of the chord that is sounding, each phrase from a beat. Its own dice: the music plays what it would have played. */
#include "speak.h"
#include "sayings.h"
static DRIFT_BIG struct {
    speak_t s; float room, g, g_to, wait, hz[SPK_BUZZ], vol[SPK_BUZZ], last, air, held, vib, drift, way, scoop, sung; uint32_t rs, heard; int on, was, speaks, note, step, ci, rounds, hold, said; int8_t recent[8]; volatile int ask, off, tongue; volatile float level, gain; const uint8_t *seen, *from; float breath, lead, hum, swell, size, at_was, drift2, way2;
} VX;
static FAST float vx_rnd(void) { VX.rs = VX.rs * 1664525u + 1013904223u; return (float)(VX.rs >> 8) * 0x1p-24f; }
static COLD int vx_in(int n) { return has(D.ch.t, n % 12) || n % 12 == D.ch.b % 12; }
static COLD int vx_near(int n) { for (int d = 0; d < 12; d++) { if (vx_in(n - d)) return n - d; if (vx_in(n + d)) return n + d; } return n; }
static COLD int vx_step(int n, int dir) { for (int d = 1; d < 9; d++) if (vx_in(n + d * dir)) return n + d * dir; return n; }
/* tried against a speech recogniser */
#ifndef VX_UP
#define VX_UP -5                         /* half steps above the first, low voice */
#endif
#ifndef VX_ROOM
#define VX_ROOM .55f                     /* how far the music steps back */
#endif
#ifndef VX_AIR
#define VX_AIR .8f                       /* the edge of the consonants */
#endif
#ifndef VX_UNDER
#define VX_UNDER .1f                     /* the same an octave down */
#endif
#ifndef VX_TWIN
#define VX_TWIN .15f                     /* a second voice a hair apart: much of it is what makes a robot */
#endif
#ifndef VX_CHOIR
#define VX_CHOIR 0.0f                    /* a chord note below */
#endif
#ifndef VX_BREATH
#define VX_BREATH .5f
#endif
#ifndef VX_SPAN
#define VX_SPAN 9                        /* half steps from its lowest note to its highest */
#endif
#ifndef VX_SLOW
#define VX_SLOW 1.6f                     /* 1 is a talking pace */
#endif
#ifndef VX_REPEAT
#define VX_REPEAT 1                      /* short sayings come round again, like a mantra */
#endif
#define VX_LOW (45 + VX_UP)
#define VX_HIGH (VX_LOW + VX_SPAN)
static COLD void vx_begin(void)
{
    int i, k, n = 0; do { k = VX.tongue == 0 ? (int)(vx_rnd() * (float)SAY_PALI) : VX.tongue == 1 ? SAY_PALI + (int)(vx_rnd() * (float)(SAYINGS - SAY_PALI)) : (int)(vx_rnd() * (float)SAYINGS); for (i = 0; i < 8 && VX.recent[i] != k; i++) {} } while (i < 8 && ++n < 40);
    if (VX.said >= 0) k = VX.said; VX.speaks = k >= SAY_PALI;
    for (i = 7; i > 0; i--) VX.recent[i] = VX.recent[i - 1]; VX.recent[0] = (int8_t)k;
    for (n = 0; SAY[SAY_AT[k] + n] != 255; n++) {}
    VX.rounds = !VX_REPEAT ? 0 : n < 60 ? 2 : n < 115 ? 1 : 0; VX.breath = .2f;       /* a line three times, a sentence twice, a longer one once */
    VX.from = SAY + SAY_AT[k]; spk_start(&VX.s, VX.from, VX_SLOW); VX.on = 1; VX.g_to = 1.0f; VX.hold = 1; VX.held = 0.0f; VX.seen = 0; VX.note = vx_near(VX_LOW + VX_SPAN / 3 + (int)(vx_rnd() * 5.0f));
}
/* The beat: the first sound of a syllable's vowel falls on a step of the music. A short syllable lasts one count, a long one two; the last of a phrase is held to a beat. A count is an eighth, or what comes nearest to VX_COUNT seconds */
#ifndef VX_COUNT
#define VX_COUNT .42f
#endif
#define VX_STEP (15.0f / (float)D.w.bpm)
static FAST float vx_place(void) { return (float)(D.step & 1023) + 1.0f - D.to_step / (SR * VX_STEP); }      /* where the music is, in steps */
static COLD float vx_tail(const uint8_t *p) { float t = 0.0f; for (; *p != 255 && (*p & 63) > SPK_STOP && !((*p & 63) >= SPK_VOWEL && (*p & 63) <= SPK_VOWEL_END); p++) t += spk_len(p, VX_SLOW); return t; }      /* the consonants from here to the next vowel, seconds */
static COLD void vx_hold_vowel(int k, int how)
{
    int u = VX_STEP * 1.5f > VX_COUNT ? 1 : VX_STEP * 3.0f > VX_COUNT ? 2 : 4; float at = vx_place(), here = fm_floorf(at / (float)u + .5f) * (float)u, to, len, tail = vx_tail(VX.s.say + 1);
    if (how == 3) { to = here + 3.0f * (float)u; to = -fm_floorf(-to * .25f) * 4.0f; } else to = here + (float)(how == 2 ? 2 * u : u);
    len = (to - at) * VX_STEP - tail; while (len < .09f) len += (float)u * VX_STEP;
    LOG("V %.3f %d %d %.3f\n", at, u, how, len);
    { int n = VX.s.say[1] & 63; VX.hum = 0.0f; if (how == 2 && n >= SPK_HUM && n <= SPK_HUM_END && (k == 4 || k == 7 || k == 12)) { VX.hum = len * .45f; len -= VX.hum; } }      /* a short vowel before a nasal: the hum takes its part */
    VX.s.len = len; VX.sung = 0.0f; VX.size = len;
}
/* once a chunk: when to speak, and on which notes */
static COLD void vx_turn(void)
{
    const float dt = CH / SR; int beat = 0, c, vowel; float to, k;
    if (D.pending) VX.was = 1; else if (VX.was) { VX.was = 0; VX.on = 0; VX.g = 0.0f; VX.wait = 25.0f; }      /* another world: it falls silent with the old one */
    if (!VX.on) { if (D.playing && !D.pending) VX.wait -= dt; if (D.have && !VX.off && (VX.ask || VX.wait <= 0.0f)) { VX.ask = 0; vx_begin(); } }
    else if (VX.off) { VX.ask = 0; VX.g_to = 0.0f; } else if (VX.tongue != 2 && VX.tongue != VX.speaks) VX.g_to = 0.0f; else VX.ask = 0;      /* the other language now: this saying fades, the next begins */
    VX.g += fclamp(VX.g_to - VX.g, -dt / .4f, dt / .1f); if (VX.on && VX.g_to == 0.0f && VX.g <= 0.0f) { VX.on = 0; VX.wait = 60.0f + 90.0f * vx_rnd(); }
    VX.room += ((VX.on && !VX.hold ? 1.0f - (1.0f - VX_ROOM) * fclamp(VX.level * 2.5f - .5f, 0.0f, 1.0f) : 1.0f) - VX.room) * dt * (VX.on && !VX.hold ? 2.0f : .5f);
    if (!VX.on) return;
    c = *VX.s.say; vowel = c != 255 && (c & 63) >= SPK_VOWEL && (c & 63) <= SPK_VOWEL_END;
    if (VX.hold) { float p = (vx_place() + vx_tail(VX.s.say + ((c & 63) <= SPK_STOP && c != 255)) / VX_STEP) * .25f; p -= fm_floorf(p); beat = p < VX.at_was - .5f; VX.at_was = p; VX.held += dt; if (beat && VX.held > VX.breath) { VX.hold = 0; VX.breath = .2f; if ((c & 63) <= SPK_STOP && c != 255) { VX.s.t = 0.0f; VX.s.say++; VX.s.len = spk_len(VX.s.say, VX.s.slow); c = *VX.s.say; vowel = (c & 63) >= SPK_VOWEL && (c & 63) <= SPK_VOWEL_END; } } }
    if (D.ci != VX.ci) { VX.ci = D.ci; VX.note = vx_near(VX.note); }                      /* the chord turned under it */
    if (VX.s.say != VX.seen) { int before = VX.note; VX.seen = VX.s.say;
        if (vowel && c >> 6 == 3) VX.note = vx_near(VX.note - 2);                        /* a phrase comes to rest a little lower */
        else if (vowel && c >> 6 == 2 && vx_rnd() < .35f) { int up = VX.note < VX_LOW + 3 || (VX.note < VX_HIGH - 2 && vx_rnd() < .5f); VX.note = vx_step(VX.note, up ? 1 : -1); }
        if (VX.note < VX_LOW) VX.note += 12; if (VX.note > VX_HIGH) VX.note = vx_step(VX.note, -1);
        if (vowel) vx_hold_vowel(c & 63, c >> 6); else if (VX.hum > 0.0f) { VX.s.len += VX.hum; VX.hum = 0.0f; }
        if (vowel && c >> 6 > 1 && VX.note == before) VX.scoop = -.4f; }      /* a leaned-on vowel is reached from just below */
    VX.sung += dt; VX.scoop -= VX.scoop * dt / .07f; VX.way += (vx_rnd() - .5f) * .09f - VX.way * .02f; VX.drift += (VX.way - VX.drift) * .03f;      /* no throat holds quite still */
    VX.way2 += (vx_rnd() - .5f) * .09f - VX.way2 * .02f; VX.drift2 += (VX.way2 - VX.drift2) * .03f; VX.s.wob = fclamp(VX.drift2 * 2.0f, -1.0f, 1.0f);
    { float w = vowel ? .75f + .25f * fclamp(VX.sung / .25f, 0.0f, 1.0f) - .35f * fclamp((VX.sung - .3f) / fm_maxf(.4f, VX.size), 0.0f, 1.0f) : .8f; VX.swell += (w - VX.swell) * dt / .06f; }      /* a syllable swells and sinks */
    VX.vib += dt * (5.1f + VX.drift); if (VX.vib >= 1.0f) VX.vib -= 1.0f; k = dt / (.08f + dt);
    { const float bend = VX.scoop + VX.drift * .6f + .14f * fclamp((VX.sung - .5f) * 2.0f, 0.0f, 1.0f) * fm_sin_turns(VX.vib); static const float VOL[SPK_BUZZ] = {.95f, VX_TWIN, VX_UNDER, VX_CHOIR}; int low = vx_step(vx_step(VX.note, -1), -1), n[SPK_BUZZ] = {VX.note, VX.note, VX.note - 12, low};
      for (int i = 0; i < SPK_BUZZ; i++) { to = 440.0f * fm_exp2f(((float)n[i] - 69.0f + (i == 1 ? VX.drift2 : bend)) / 12.0f); VX.hz[i] = VX.hz[i] == 0.0f ? to : VX.hz[i] + (to - VX.hz[i]) * k; VX.vol[i] = VOL[i]; } }
}
/* into the mix: beside the drums' road, so the light knob never muffles it past understanding, but the tape, the echo and the room have it */
#ifndef VX_LEVEL
#define VX_LEVEL .5f
#endif
static HOT void vx_play(float (*bus)[CH], float far)
{
    float o[SPK_N], g = VX_LEVEL * VX.g * VX.swell * D.fade * VX.gain, dry = 1.0f - .3f * far, es = .1f + .35f * far, rs = .45f + .9f * far, y = VX.last; int i, was = *VX.s.say, more;
    if (!VX.hold) { more = spk_render(&VX.s, o, VX.hz, VX.vol, VX_BREATH); if (VX.s.say != VX.seen && ((was & 63) == SPK_COMMA || (was & 63) == SPK_STOP) && *VX.s.say != 255) { VX.hold = 1; VX.held = 0.0f; }      /* after a pause it waits for the beat */
        if (!more && VX.rounds > 0) { VX.rounds--; CALL(spk_start)(&VX.s, VX.from, VX_SLOW); VX.seen = 0; VX.hold = 1; VX.held = 0.0f; VX.breath = 1.6f; }
        else if (!more) VX.g_to = 0.0f; }
    else for (i = 0; i < SPK_N; i++) o[i] = 0.0f;
    for (i = 0; i < SPK_N; i++) { float x = o[i] + (o[i] - VX.air) * VX_AIR, u; x *= g; u = (y + x) * .5f; int a = 2 * i, b = a + 1;
        bus[2][a] += u * dry; bus[3][a] += u * dry; bus[4][a] += u * es; bus[5][a] += u * es; bus[6][a] += u * rs; bus[7][a] += u * rs;
        bus[2][b] += x * dry; bus[3][b] += x * dry; bus[4][b] += x * es; bus[5][b] += x * es; bus[6][b] += x * rs; bus[7][b] += x * rs; y = x; VX.air = o[i]; }
    VX.last = y;
}
/* the volume, in even steps to the ear, against the music: 17 LU under it at .15, 12 at .3, 6 at .5, level with it at .7, 10 over at 1; nothing at 0. The music steps back only from .2 up */
static COLD void vx_volume(float level) { VX.level = level; VX.gain = fm_exp2f(5.316f * level - 4.369f) * fclamp(level * 20.0f, 0.0f, 1.0f); }
static COLD void vx_init(void) { memset(&VX, 0, sizeof VX); memset(VX.recent, -1, sizeof VX.recent); VX.said = -1; vx_volume(.15f); VX.room = 1.0f; VX.wait = 30.0f; VX.ci = -1; VX.rs = D.rn ^ 0xD4A24u; }
void drift_lesson(void) { VX.ask = 1; }                  /* a saying now, if it is silent */
void drift_voice(int on, float level, int tongue) { VX.off = !on; vx_volume(level); VX.tongue = tongue; }      /* tongue: 0 Pali, 1 English, 2 both */
int drift_reciting(void) { return VX.on; }
