/* SPDX-License-Identifier: MPL-2.0 */
/* Drift on the FM-1: knobs, keys, lights, saving. The music is dsp/drift.c, the picture picture.h.
 *
 *   K1 light   K2 complexity   K3 beat   K4 evolution
 *   biggest change first: SELECT the kind of world   PRESETS another world of that kind   ALGORITHM the drum pattern
 *   PLAY pause   HOME a new world   ARP back to the last one   SAVE keep this one
 *   REC rolls the dice: K1 to K4 land anywhere, the world stays
 *   SEL steps through the saved worlds; SAVE held on a saved one deletes it
 *   OCT- OCT+ the melody down or up, two octaves each way   FX the mono delay over the world, and off again
 *   with FX on: K1 to K4 wobble speed, filter, delay time, feedback; SELECT wobble depth, PRESETS dry or echo, ALGORITHM the wobble's shape; keys the ribbon
 *   keys: take a note out of the scale, or put it back */
#include "fastmath.h"
#include "dsp/drift.h"
#include "dsp/names.h"

#define SET_MAGIC 0x44524632u            /* "DRF2" */
#define NSAVED 16
#define WORLD_BYTES 116
typedef struct { world_t w; float k[DK_N]; } keep_t;
static struct { uint32_t magic; float k[DK_N]; uint32_t n; keep_t s[NSAVED]; } set;
_Static_assert(sizeof set <= PLAT_STORE_MAX, "too many saved worlds for one store object");

static struct {
    char msg[2][28]; uint32_t touched, msg_until, keys, btn, save_t, k_moved, want_t, knob_until, count; int knob, at, saving, playing, want, kind, num, counted, noted[12]; float k[DK_N]; keep_t last; int have_last; uint32_t ago[12];
    float frame; char p_title[20], p_sub[40]; int p_val, oct; int bells, kicks, evolves, refused, rolls; uint32_t dice; int fx, ghost, square, mhot, finger, moct; float mk[MK_N];
} ui;

/* --------------------------------------------------------------- audio --- */
static float gain_now;
static int cores;
static struct { int rest, cap; uint32_t warm, calm, rests, top, us; } hot = {0, 12, 0, 0, 0, 0, 0};
static int run2(void (*fn)(uint32_t), uint32_t arg) { return plat_cpu2_on() && plat_cpu2_run(fn, arg); }
static int wait2(void) { return plat_cpu2_wait(); }
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    static float l[APP_BLOCK], r[APP_BLOCK]; uint32_t i, pkt; int port; float gain = (float)master_q12 / 4096.0f * 8300000.0f;
    while (plat_midi_in(&pkt, &port)) {}
#ifndef PLAT_HOST
    /* The guard. Audio interrupts everything else, so a render that takes all the time stops the screen, the USB and in the
     * end the watchdog restarts the synth. Over time: rest one block and drop voices. With room again: a voice back. */
    {
        const uint32_t budget = n * 1000u / 44u * PLAT_TICKS_PER_US; uint32_t t = plat_ticks24();
        if (hot.rest) { hot.rest = 0; hot.rests++; for (i = 0; i < 2u * n; i++) lr[i] = 0; return; }
        drift_render(l, r, n); t = plat_ticks24() - t; hot.us = t / PLAT_TICKS_PER_US;
        if (t > hot.top) hot.top = t;
        if (t > budget * 95u / 100u) { hot.rest = 1; hot.calm = 0; if (hot.cap > 4) drift_voices(--hot.cap); }
        else if (t > budget * 74u / 100u) { if (++hot.warm > 40u) { hot.warm = 0; hot.calm = 0; if (hot.cap > 4) drift_voices(--hot.cap); } }   /* the screen and the knobs need the rest */
        else if (t > budget * 62u / 100u) hot.calm = 0;
        else if (++hot.calm > 340u && hot.cap < 34) { hot.calm = 170u; drift_voices(++hot.cap); }
    }
#else
    drift_render(l, r, n);
#endif
    for (i = 0; i < n; i++) { gain_now += (gain - gain_now) * .004f; lr[2 * i] = (int32_t)(l[i] * gain_now); lr[2 * i + 1] = (int32_t)(r[i] * gain_now); }
}
void app_panic(void) { drift_play(0); gain_now = 0.0f; }

/* --------------------------------------------------------------- words --- */
static void cat(char *d, const char *s, uint32_t max) { uint32_t n = 0; while (d[n]) n++; while (*s && n + 1u < max) d[n++] = *s++; d[n] = 0; }
static void num(char *d, int v, uint32_t max) { char t[8]; int n = 7; t[7] = 0; if (v < 0) v = 0; do t[--n] = (char)('0' + v % 10); while ((v /= 10) && n); cat(d, t + n, max); }
void app_say(const char *a, const char *b)
{
    char t[64] = "";
    ui.msg[0][0] = ui.msg[1][0] = 0; cat(ui.msg[0], a ? a : "", sizeof ui.msg[0]); cat(ui.msg[1], b ? b : "", sizeof ui.msg[1]); ui.msg_until = plat_ms() + 2200u;
    if (ann_on()) { cat(t, ui.msg[0], sizeof t); cat(t, " ", sizeof t); cat(t, ui.msg[1], sizeof t); ann_say(t, 0, ANN_NOW); }
}
/* what you did is answered in a panel; what the music does by itself is said quietly over the picture (app_say) */
static void tell(const char *title, const char *sub, int val) { ui.p_title[0] = ui.p_sub[0] = 0; cat(ui.p_title, title, sizeof ui.p_title); cat(ui.p_sub, sub, sizeof ui.p_sub); ui.p_val = val; ui.knob_until = plat_ms() + 1800u;
    if (ann_on() && val < 0) { char t[64] = ""; cat(t, title, sizeof t); cat(t, " ", sizeof t); cat(t, sub, sizeof t); ann_say(t, 0, ANN_NOW); } }
#define DICE -2                          /* the panel shows all four knobs */
static void answer(const char *a, const char *b) { tell(a, b, -1); }
static void world_name(const world_t *w, char *t, uint32_t max) { char n[24]; name_world(w->art, n); t[0] = 0; cat(t, n, max); }
static void chord_name(const chord_t *c, char *t, uint32_t max) { t[0] = 0; cat(t, name_note(c->b % 12), max); if (c->minor) cat(t, "m", max); cat(t, c->maj ? "maj7" : "7", max); }

/* -------------------------------------------------------------- saving --- */
static void snap(keep_t *s) { int i; world_t a; do { a = *drift_world(); s->w = *drift_world(); } while (memcmp(&a, &s->w, sizeof a)); for (i = 0; i < DK_N; i++) s->k[i] = ui.k[i]; }   /* (the audio may change it meanwhile) */
static void knobs(const float *k) { for (int i = 0; i < DK_N; i++) { ui.k[i] = k[i]; drift_knob(i, k[i]); } }
static int keep_all(void) { memcpy(set.k, ui.k, sizeof set.k); ui.k_moved = 0; return plat_store_save(OBJ_SETTINGS, &set, sizeof set) == 0; }
/* What is on the synth already has this shape. Change it and every saved world is lost: write a reader for the old one first. */
_Static_assert(sizeof(world_t) == WORLD_BYTES, "the saved world changed shape");
static void load(void)
{
    static const float K[DK_N] = {.5f, .4f, .5f, .45f}; uint32_t i; int ok = plat_store_load(OBJ_SETTINGS, &set, sizeof set) == (int)sizeof set && set.magic == SET_MAGIC && set.n <= NSAVED;
    if (ok) { uint32_t n = 0; for (i = 0; i < set.n; i++) if (drift_sane(&set.s[i].w)) set.s[n++] = set.s[i]; set.n = n; }     /* a bad one goes, the rest stay */
    if (!ok) { memset(&set, 0, sizeof set); set.magic = SET_MAGIC; memcpy(set.k, K, sizeof K); }
    for (i = 0; i < DK_N; i++) { ui.k[i] = set.k[i] >= 0.0f && set.k[i] <= 1.0f ? set.k[i] : K[i]; }
}
/* the voice's switch and volume, in a place of their own: the saved worlds keep their shape */
#define VOICE_MAGIC 0x34434F56u          /* "VOC4": a new number starts everyone from the defaults */
static struct { struct { uint32_t magic; int32_t on; float level; int32_t tongue; } k; uint32_t moved; int used; } vo;
static void voice_load(void) { if (plat_store_load(OBJ_VOICE, &vo.k, sizeof vo.k) != (int)sizeof vo.k || vo.k.magic != VOICE_MAGIC || vo.k.tongue < 0 || vo.k.tongue > 2 || !(vo.k.level >= 0.0f && vo.k.level <= 1.0f)) { vo.k.magic = VOICE_MAGIC; vo.k.on = 0; vo.k.level = .15f; vo.k.tongue = 0; } vo.k.on = vo.k.on != 0; vo.moved = 0; }
void app_init(void)
{
    static const float M[MK_N] = {.35f, .88f, .62f, .5f, .15f, .5f};
    voice_load(); load(); ui.at = ui.finger = ui.mhot = -1; memcpy(ui.mk, M, sizeof M);
    if (plat_store_load(OBJ_COUNT, &ui.count, sizeof ui.count) != (int)sizeof ui.count) ui.count = 0;
    drift_init(ui.count * 2654435761u + 0x51F15EEDu);        /* every power-on is somewhere else */
    drift_voice(vo.k.on, vo.k.level, vo.k.tongue); knobs(ui.k); cores = plat_cpu2_set(1) == 0 ? 2 : 1;
    if (cores == 2) drift_parallel(run2, wait2);
#ifndef PLAT_HOST
    drift_voices(hot.cap);                                   /* few at first; more as the guard finds room */
#endif
    ui.playing = 1; drift_play(1);
}

#include "looks.h"
#include "picture.h"
#include "mono.h"

/* ------------------------------------------------------------ controls --- */
static const char *const KNOB[DK_N] = {"Beat", "Complexity", "Light", "Evolution"};
static const uint8_t ORDER[DK_N] = {DK_MOOD, DK_BUSY, DK_BEAT, DK_DRIFT};   /* K1 to K4, left to right */
static const char *const BRIEF[DK_N] = {"Light", "Complex", "Beat", "Evolve"};   /* the same four, small */
/* what a turn does to the music, in words: five steps along each knob */
static const char *const FEEL[DK_N][5] = {
    {"no beat", "a faint pulse", "soft beat", "steady beat", "beat up front"}, {"one thing at a time", "sparse", "flowing", "full", "everyone plays"},
    {"worn tape, dark", "hazy tape", "warm, some wobble", "open", "bright and clean"}, {"stays put", "changes slowly", "changes each minute", "restless", "never the same"}};
static int iclamp_(int x, int a, int b) { return x < a ? a : x > b ? b : x; }
static void leave(void) { snap(&ui.last); ui.have_last = 1; }
static void start(void) { if (!ui.playing) { ui.playing = 1; drift_play(1); } }
static void visit(const keep_t *s) { keep_t t = *s; knobs(t.k); drift_load(&t.w); start(); }
/* the delay's knobs, in words: five steps along each */
static const char *const MFEEL[MK_N][5] = {{"slow swell", "breathing", "pulsing", "shaking", "buzzing"}, {"underwater", "muffled", "warm", "open", "biting"}, {"a flutter", "slapback", "walking", "wide apart", "far canyon"}, {"one echo", "a few", "long trail", "never ends", "howls"}, {"steady", "a little wobble", "seasick", "swooping", "wild"}, {"hardly any echo", "echo behind", "even", "mostly echo", "only echo"}};
static void mono_turn_knob(int k, int32_t e) { ui.mk[k] = fm_clampf(ui.mk[k] + (float)e * .025f, 0.0f, 1.0f); ui.mhot = k; drift_mono_knob(k, ui.mk[k]); tell("", MFEEL[k][(int)fm_minf(4.0f, ui.mk[k] * 5.0f)], -1); }
/* not in the guide */
static void ghost(int on)
{
    static const float G[MK_N] = {.02f, .8f, 1.0f, .68f, .35f, .4f}; int i; if (ui.fx || ui.ghost == on) return;
    ui.ghost = on; for (i = 0; i < MK_N; i++) drift_mono_knob(i, on ? G[i] : ui.mk[i]); drift_mono_shape(on ? 0 : ui.square); drift_mono(on); if (on) app_say("not alone", "");
}
static int32_t turned(int en) { int32_t e = plat_enc(en); if (e) { ui.touched = plat_ms() | 1u; if (ui.ghost) ghost(0); } return e; }
static void mono_input(uint32_t keys)    /* the newest key is where the finger is; let go and it slides back to one still held */
{
    static const uint8_t EN[4] = {EN_K1, EN_K2, EN_K3, EN_K4}; uint32_t fresh = keys & ~ui.keys, k; int32_t e; int i, was = ui.finger;
    for (i = 0; i < 4; i++) if ((e = turned(EN[i])) != 0) mono_turn_knob(i, e);
    if ((e = turned(EN_SELECT)) != 0) mono_turn_knob(MK_INT, e);
    if ((e = turned(EN_PRESET)) != 0) mono_turn_knob(MK_MIX, e);
    if ((e = turned(EN_ALGO)) != 0) { ui.square = e > 0; ui.mhot = -1; drift_mono_shape(ui.square); tell("", ui.square ? "square wobble" : "smooth wobble", -1); }
    if (ui.finger >= 0 && !(keys >> ui.finger & 1u)) ui.finger = -1;
    for (k = 0; k < NKEYS; k++) if (fresh >> k & 1u) ui.finger = (int)k;
    if (ui.finger < 0) for (k = 0; k < NKEYS; k++) if (keys >> k & 1u) ui.finger = (int)k;
    if (ui.finger != was) drift_mono_note(ui.finger < 0 ? -1 : RIB_LOW + mono_place(ui.finger) + 12 * ui.moct);
}
/* The knobs turn without end and carry on from wherever the dice left them, so nothing jumps when one is turned after. The sound glides there (drift.c, ks). */
static void dice(void)
{
    uint32_t now = plat_ms(); float k[DK_N]; int i; ui.dice ^= now * 2654435761u + ui.count;
    for (i = 0; i < DK_N; i++) { ui.dice = ui.dice * 1664525u + 1013904223u; k[i] = (float)((ui.dice >> 16) * 41u >> 16) * .025f; }      /* the steps a turn has, both ends too */
    knobs(k); ui.rolls++; ui.k_moved = now | 1u; pic.kick = 1.0f; tell("Dice", "four new knobs", DICE);
}
static void press(uint32_t b)
{
    char t[28], u[28]; int i;
    switch (b) {
    case B_PLAY: ui.playing = !ui.playing; drift_play(ui.playing); answer(ui.playing ? "Playing" : "Resting", ""); break;
    case B_FX: ui.fx = !ui.fx; ui.finger = -1; ui.mhot = -1; drift_mono(ui.fx); ui.knob_until = 0; if (ui.fx) tell("", "echo over the world", -1); break;
    case B_REC: dice(); break;
    case B_HOME: leave(); drift_go(-1, 0); start(); ui.at = -1; break;
    case B_ARP: if (!ui.have_last) answer("Nothing before", "this is the first world"); else { keep_t to = ui.last; leave(); visit(&to); ui.at = -1; answer("Back", ""); } break;
    case B_OCTDN: case B_OCTUP:
        if (ui.fx) { ui.moct = iclamp_(ui.moct + (b == B_OCTUP ? 1 : -1), -2, 2); if (ui.finger >= 0) drift_mono_note(RIB_LOW + mono_place(ui.finger) + 12 * ui.moct); tell("", ui.moct > 1 ? "two octaves up" : ui.moct > 0 ? "an octave up" : ui.moct < -1 ? "two octaves down" : ui.moct < 0 ? "an octave down" : "middle octave", -1); break; }
        ui.oct = b == B_OCTUP ? (ui.oct < 2 ? ui.oct + 1 : 2) : (ui.oct > -2 ? ui.oct - 1 : -2); drift_octave(ui.oct);
        tell("Melody", ui.oct > 1 ? "two octaves up" : ui.oct > 0 ? "an octave up" : ui.oct < -1 ? "two octaves down" : ui.oct < 0 ? "an octave down" : "where it was", -1); break;
    case B_SEL:
        if (!set.n) { answer("No saved worlds", "SAVE keeps one"); break; }
        if (ui.at < 0) leave();
        i = ui.at < 0 ? 0 : (ui.at + 1) % (int)set.n;
        ui.at = i; visit(&set.s[i]); t[0] = 0; cat(t, "Saved ", sizeof t); num(t, i + 1, sizeof t); cat(t, "/", sizeof t); num(t, (int)set.n, sizeof t); world_name(&set.s[i].w, u, sizeof u); answer(t, u); break;
    default: break;
    }
}
static void save_tap(void)
{
    char t[28];
    if (set.n >= NSAVED) { answer("All 16 are full", ui.at < 0 ? "SEL to one to delete" : "hold SAVE to delete"); return; }
    snap(&set.s[set.n]); world_name(&set.s[set.n].w, t, sizeof t);
    if (ui.at >= 0 && !memcmp(&set.s[ui.at].w, &set.s[set.n].w, sizeof(world_t))) { answer("Already saved", t); return; }
    set.n++; if (keep_all()) { ui.at = (int)set.n - 1; answer("Saved", t); } else { set.n--; answer("Save failed", ""); }
}
static void save_hold(void)
{
    char t[28]; uint32_t i;
    if (ui.at < 0) { answer("Not a saved world", set.n ? "SEL finds yours" : ""); return; }
    world_name(&set.s[ui.at].w, t, sizeof t); for (i = (uint32_t)ui.at; i + 1u < set.n; i++) set.s[i] = set.s[i + 1u];
    set.n--; ui.at = -1; answer(keep_all() ? "Deleted" : "Not deleted", t);
}
/* not in the guide. SEQ: the voice on (it says something at once) or off. Held while one of the four knobs turns: how loud; while SELECT turns: Pali, English or both */
static void voice_input(uint32_t btn, uint32_t now)
{
    static const char *const HOW[5] = {"a whisper", "below the music", "in the room", "close by", "out front"}; static const char *const TONGUE[3] = {"Pali", "English", "Pali and English"}; int32_t e = 0, s = 0; int held = btn >> B_SEQ & 1u, was = ui.btn >> B_SEQ & 1u, i;
    if (held && !was) vo.used = 0;
    if (held) { for (i = 0; i < 4; i++) e += turned((int)EN_K1 + i); s = turned(EN_SELECT); }
    if (s) { vo.used = 1; vo.k.tongue = iclamp_(vo.k.tongue + (s > 0 ? 1 : -1), 0, 2); vo.k.on = 1; drift_voice(1, vo.k.level, vo.k.tongue); drift_lesson(); vo.moved = now | 1u; tell("Voice", TONGUE[vo.k.tongue], -1); }
    if (e) { vo.used = 1; vo.k.level = fm_clampf(vo.k.level + (float)e * .025f, 0.0f, 1.0f); vo.k.on = 1; drift_voice(1, vo.k.level, vo.k.tongue); drift_lesson(); vo.moved = now | 1u; tell("Voice", HOW[(int)fm_minf(4.0f, vo.k.level * 5.0f)], (int)(vo.k.level * 220.0f + .5f)); }
    if (!held && was && !vo.used) { vo.k.on = !vo.k.on; drift_voice(vo.k.on, vo.k.level, vo.k.tongue); if (vo.k.on) { start(); drift_lesson(); } vo.moved = now | 1u; answer(vo.k.on ? "Voice on" : "Voice off", ""); }
    if (vo.moved && (int32_t)(now - vo.moved) > 5000) { vo.moved = 0; plat_store_save(OBJ_VOICE, &vo.k, sizeof vo.k); }      /* remembered once left alone */
}
static void input(void)
{
    uint32_t keys = plat_keys(), btn = plat_buttons(), now = plat_ms(), k; int32_t e; char t[28]; const world_t *w = drift_world();
    voice_input(btn, now);
    if (ui.fx) mono_input(keys);
    else for (k = 0; k < NKEYS; k++) if ((keys >> k & 1u) && !(ui.keys >> k & 1u)) drift_key((int)(53u + k) % 12);
    if (ui.ghost && (keys & ~ui.keys || btn & ~ui.btn)) ghost(0);
    for (k = 0; k < NB; k++) if ((btn >> k & 1u) && !(ui.btn >> k & 1u)) { if (k == B_PLAY && (btn >> B_HOME & 1u) && !ui.fx) { start(); ghost(1); continue; } if (k == B_SAVE) { ui.saving = 1; ui.save_t = now; } else press(k); }
    if (ui.saving) { if (!(btn >> B_SAVE & 1u)) { ui.saving = 0; save_tap(); } else if (now - ui.save_t > 1200u) { ui.saving = 0; save_hold(); } }
    if (btn != ui.btn || keys != ui.keys || !ui.touched) { ui.touched = now | 1u; }
    else if (!ui.ghost && ui.playing && (int32_t)(now - ui.touched) > 3600000) ghost(1);
    ui.keys = keys; ui.btn = btn;
    if (ui.want && now - ui.want_t > 450u) { ui.want = 0; leave(); ui.at = -1; drift_go(ui.kind, ui.num); start(); }
    if (ui.k_moved && (int32_t)(now - ui.k_moved) > 20000) keep_all();      /* the knobs left alone a while: they come back like this */
    if (ui.fx) return;                                       /* the world's own knobs wait where they were */
    for (uint32_t at = 0; at < DK_N; at++) if (k = ORDER[at], (e = turned((int)(EN_K1 + at))) != 0) { ui.k[k] = fm_clampf(ui.k[k] + (float)e * .025f, 0.0f, 1.0f); drift_knob((int)k, ui.k[k]); ui.knob = (int)k; ui.k_moved = now ? now : 1u;
        t[0] = 0; tell(KNOB[k], FEEL[k][(int)fm_minf(4.0f, ui.k[k] * 5.0f)], (int)(ui.k[k] * 220.0f + .5f)); if (k == DK_MOOD) { cat(ui.p_sub, ", ", sizeof ui.p_sub); cat(ui.p_sub, name_mode(drift_bright()), sizeof ui.p_sub); }
        if (k == DK_BEAT) pic.kick = 1.0f; else if (k == DK_DRIFT) pic.twist += (float)e * .012f; else if (k == DK_BUSY) pic_hat(); }
    if ((e = turned(EN_ALGO)) != 0) {                    /* the groove: every one that fits the bar */
        int six = w->bar == 12, lo = six ? GROOVE_SIX : 0, n = (six ? GROOVE_COUNT : GROOVE_SIX) - lo, g = ((w->groove - lo + e) % n + n) % n + lo; drift_groove(g); tell("Pattern", name_groove(g), -1); }
    { int32_t a = turned(EN_SELECT), p = turned(EN_PRESET);
      if (a || p) {
        if (!ui.want) { ui.want = 1; ui.kind = w->kind; ui.num = w->num ? w->num : 1; }
        ui.kind = ((ui.kind + a) % KIND_COUNT + KIND_COUNT) % KIND_COUNT; ui.num = ((ui.num - 1 + p) % 999 + 999) % 999 + 1; ui.want_t = now;
        if (a) ui.num = 1 + (int)((now * 2654435761u >> 12) % 999u);          /* another kind: anywhere in it, with its own drum pattern */
        t[0] = 0; cat(t, name_family(ui.kind), sizeof t); cat(t, ", ", sizeof t); num(t, ui.num, sizeof t); tell(name_kind(ui.kind), t, -1); } }
}
/* the synth's own measure of itself: percent of the time it has, dropouts, cores, voices; for tools/fm1_remote.py screen */
static int peak_pct;
static void health(char *t, uint32_t max)
{
    t[0] = 0; cat(t, "Load ", max); num(t, (int)plat_cpu_pct(), max); cat(t, " top ", max); num(t, peak_pct, max); cat(t, " late ", max); num(t, (int)plat_xruns(), max);
    cat(t, " cores ", max); num(t, plat_cpu2_on() ? 2 : 1, max); cat(t, " rests ", max); num(t, (int)hot.rests, max); cat(t, " worst ", max); num(t, (int)(hot.top / PLAT_TICKS_PER_US), max); hot.top = 0;
    cat(t, " frame ", max); num(t, (int)ui.frame, max); cat(t, "ms cap ", max); num(t, hot.cap, max); cat(t, " of ", max); num(t, drift_sounding(), max);
    { static const char *const W[5] = {" voices ", " drums ", " waiting ", " fx ", " speech "}; static uint32_t was; uint32_t now = plat_ms(), ms = now - was + 1u; was = now;
      for (int i = 0; i < 5; i++) { cat(t, W[i], max); num(t, (int)(i == 4 ? drift_spent(i) * 10u / PLAT_TICKS_PER_US / ms : drift_spent(i) / (PLAT_TICKS_PER_US * 10u) / ms), max); } }
}
static void speak(void)
{
    char t[270], u[32]; const world_t *w = drift_world();
    if (!ann_on() || !ann_where()) return;
    world_name(w, t, sizeof t); cat(t, ", ", sizeof t); cat(t, name_kind(w->kind), sizeof t); cat(t, " ", sizeof t); num(t, w->num, sizeof t); cat(t, ". ", sizeof t); chord_name(drift_chord(), u, sizeof u); cat(t, u, sizeof t); cat(t, ". ", sizeof t);
    { char h[250];
#ifdef DRIFT_BENCH
      { int drift_bench(char *, int); t[0] = 0; drift_bench(h, 230); }
#elif defined(__wasm__)
      h[0] = 0;                                    /* on the web a person reads this */
#else
      health(h, 180);
#endif
      cat(t, h, sizeof t); } peak_pct = 0; ann_say(t, 0, ANN_NOW);
}
static void listen(void)                 /* what the music did, for the picture, the lights and the words */
{
    static const char *const SAID[] = {"New lead", "Someone joins in", "New pads", "The drone turns", "New bass", "The beat turns", "New melody", "Different weather", "New chords", "One chord turns", "Moving home", "The mood lifts", "The mood darkens"};
    static const char *const WHY[] = {"is not in this scale", "is home, it stays", "stays: four is the least"};
    say_t s; char t[28];
    while (drift_say(&s)) switch (s.t) {
        case SAY_WORLD: world_name(drift_world(), t, sizeof t); app_say(t, ""); pic_world(); break;
        case SAY_EVOLVE: ui.evolves++; if (plat_ms() >= ui.msg_until) app_say(SAID[s.a], ""); pic_grain(); break;
        case SAY_BELL: ui.bells++; ui.ago[s.a % 12] = plat_ms() | 1u; pic_note(s.a, s.b); break;
        case SAY_KICK: ui.kicks++; pic.kick = 1.0f; break;
        case SAY_SNARE: pic.twist += .035f; break;
        case SAY_HAT: pic_hat(); break;
        case SAY_REFUSE: ui.refused++; answer(name_note(s.a), WHY[s.b]); break;
        case SAY_SCALE: if (s.b) answer(name_note(s.a), s.b == 1 ? "taken out" : "back in"); break;
        default: break;
        }
}
static int key_pc(uint32_t k) { return ui.fx ? (RIB_LOW + mono_place((int)k)) % 12 : (int)(53u + k) % 12; }   /* with FX on the keys are places on the ribbon */
static uint32_t keys_of(const chord_t *c, uint32_t live)
{
    uint32_t m = 0, k; for (k = 0; k < NKEYS; k++) { int pc = key_pc(k); if ((live >> pc & 1u) && (pc == c->t[0] || pc == c->t[1] || pc == c->t[2] || pc == c->t[3] || pc == c->b % 12)) m |= 1u << k; }
    return m;
}
static void lights(void)                 /* the chord lit, what the next one adds half lit, the rest of the scale a glow; a melody note blinks its key */
{
    uint32_t live = scale_on(), on = keys_of(drift_chord(), live), mid = 0, dim = 0, k, now = plat_ms(); chord_t nx;
    for (k = 0; k < NKEYS; k++) { int pc = key_pc(k); if (live >> pc & 1u) dim |= 1u << k; if (ui.ago[pc] && now - ui.ago[pc] <= 90u) on ^= 1u << k; }
    if (drift_next(&nx)) mid = keys_of(&nx, live) & ~on;
    if (!ui.playing) { on = mid = 0; }
    if (ui.fx && ui.finger >= 0) { on = 1u << ui.finger; }
    /* a button that does something is half lit, one that is switched on fully, the rest dark (the plain glow is under 2%: too faint by day) */
    plat_lights((ui.playing ? 1u << B_PLAY : 0u) | (vo.k.on ? 1u << B_SEQ : 0u) | (ui.fx ? 1u << B_FX : 0u) | (ui.at >= 0 ? 1u << B_SAVE | 1u << B_SEL : 0u) | (ui.oct > 0 ? 1u << B_OCTUP : ui.oct < 0 ? 1u << B_OCTDN : 0u), on, 0, dim, 2);
    plat_lights_mid(1u << B_PLAY | 1u << B_HOME | 1u << B_SAVE | 1u << B_SEL | 1u << B_FX | 1u << B_OCTDN | 1u << B_OCTUP | 1u << B_REC | (ui.have_last ? 1u << B_ARP : 0u), mid);
}

/* -------------------------------------------------------------- screen --- */
static void words(int32_t top)           /* what is written over the picture, for one strip */
{
    char t[40]; uint32_t now = plat_ms(); const world_t *w = drift_world(); int32_t x, i; uint16_t ink = pic.ink, soft = pic.soft; chord_t nx;
    cv_oy = -top;
    if (now < ui.msg_until) { cv_text(10, 8, &FONT_B, ui.msg[0], ink); if (ui.msg[1][0]) cv_text(10, 30, &FONT_B, ui.msg[1], soft); }
    else { chord_name(drift_chord(), t, sizeof t); cv_text(230 - text_w(&FONT_B, t), 8, &FONT_B, t, ink); { char nm[24]; world_name(w, nm, sizeof nm); cv_text(10, 11, &FONT_XS, nm, soft); } if (drift_chorus() >= 0) cv_text(10, 30, &FONT_XS, drift_chorus() ? "Chorus" : "Verse", soft); if (drift_next(&nx)) { chord_name(&nx, t, sizeof t); cv_text(230 - text_w(&FONT_XS, t), 30, &FONT_XS, t, soft); } }
    if (now < ui.knob_until) {                               /* a panel, big enough to read from where you play */
        uint16_t back = pic.dark ? RGB(28, 22, 26) : RGB(255, 248, 238), fore = pic.dark ? RGB(255, 246, 234) : RGB(40, 30, 34);
        cv_rect(0, 158, 240, 82, back); cv_text(10, 164, &FONT_L, ui.p_title, fore);
        if (ui.p_val == DICE) for (i = 0; i < DK_N; i++) { int k = ORDER[i]; x = 10 + 57 * i; cv_text(x, 206, &FONT_XS, BRIEF[i], pic.dark ? pic.ring : pic.core); cv_rect(x, 229, 49, 5, pic.soft); cv_rect(x, 226, (int32_t)(ui.k[k] * 49.0f + .5f), 11, fore); }
        else cv_text(10, ui.p_val >= 0 ? 200 : 206, &FONT_B, ui.p_sub, pic.dark ? pic.ring : pic.core);
        if (ui.p_val >= 0) { cv_rect(10, 229, 220, 5, pic.soft); cv_rect(10, 226, ui.p_val, 11, fore); } }
    else { t[0] = 0; cat(t, name_note(w->root), sizeof t); cat(t, " ", sizeof t); cat(t, name_mode(w->mode), sizeof t); cv_text(10, 218, &FONT_XS, t, soft); if (!ui.playing) { x = 230 - text_w(&FONT_XS, "Resting"); cv_text(x, 218, &FONT_XS, "Resting", soft); }
        i = (int32_t)(drift_progress() * 240.0f); cv_rect(0, 237, i, 3, soft); }
}
static void draw(void) { pic_step(); for (int32_t y = 0; y < 240; y += 48) { cv_begin(240, 48, 0); if (ui.fx) mono_strip(y, 48); else { pic_strip(y, 48); pic_tape(y, 48); } pic_done(48); if (ui.fx) { cv_oy = -y; mono_words(); } else words(y); cv_oy = 0; cv_blit(0, (uint32_t)y); } }

void app_ui_init(void) { pic_world(); }
void app_input_only(void) { input(); listen(); }
void app_frame(void)
{
    static uint32_t last; uint32_t now = plat_ms();
    if (!ui.counted) { uint32_t n = ui.count + 1u; ui.counted = 1; plat_store_save(OBJ_COUNT, &n, sizeof n); }
    input(); listen(); lights(); if ((int)plat_cpu_pct() > peak_pct) peak_pct = (int)plat_cpu_pct(); speak(); ann_tick(now);
    if (now - last < 40u) return;                            /* 25 pictures a second */
    last = now; draw(); ui.frame += ((float)(plat_ms() - now) - ui.frame) * .1f;
}

#ifdef PLAT_HOST                         /* the simulator's checks */
int app_expect(const char *what, int *got)
{
    const world_t *w = drift_world();
#define IS(n, v) if (!strcmp(what, n)) { *got = (int)(v); return 1; }
    IS("kind", w->kind) IS("num", w->num) IS("groove", w->groove) IS("off", w->noff) IS("playing", ui.playing) IS("saved", set.n) IS("at", ui.at) IS("oct", ui.oct) IS("bells", ui.bells) IS("kicks", ui.kicks) IS("evolves", ui.evolves) IS("refused", ui.refused) IS("rolls", ui.rolls)
    IS("beat", ui.k[DK_BEAT] * 100.0f + .5f) IS("complexity", ui.k[DK_BUSY] * 100.0f + .5f) IS("light", ui.k[DK_MOOD] * 100.0f + .5f) IS("evolution", ui.k[DK_DRIFT] * 100.0f + .5f) IS("cores", cores) IS("fx", ui.fx) IS("ghost", ui.ghost) IS("reciting", drift_reciting()) IS("voice", vo.k.on) IS("tongue", vo.k.tongue) IS("volume", vo.k.level * 100.0f + .5f) IS("feedback", ui.mk[MK_FEED] * 100.0f + .5f) IS("finger", ui.finger) IS("root", w->root) IS("mode", w->mode)
#undef IS
    return 0;
}
#endif
