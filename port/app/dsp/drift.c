/* Drift's engine, one unit: the state, the composer, the sound, and a chunk of audio. */
#include "drift.h"
#if defined(DRIFT_TEST) || defined(PLAT_HOST)
#include <string.h>
#else                                    /* the FM-1's toolchain has no headers, only the functions */
void *memcpy(void *, const void *, __SIZE_TYPE__);
void *memset(void *, int, __SIZE_TYPE__);
int memcmp(const void *, const void *, __SIZE_TYPE__);
#endif
#define inline inline __attribute__((always_inline))      /* the hot code may not call into the flash: too far */
#include "fastmath.h"
#undef inline
#include "tables.h"

#ifdef DRIFT_TEST
#include <stdio.h>
static int logging;
#define LOG(...) do { if (logging) printf(__VA_ARGS__); } while (0)
static float test_lev[6] = {1, 1, 1, 1, 1, 1};           /* turns parts off: test/engine.c */
#define PART(p) test_lev[p]
#define DRIFT_BIG
#else
#define PART(p) 1.0f
#include "plat.h"
#define DRIFT_BIG PLAT_POOL              /* the FM-1 keeps big buffers in a region of their own */
#endif

/* The sound runs from RAM on the FM-1: from the flash it is far bigger than the cache, and crawls. */
#if defined(DRIFT_TEST) || defined(PLAT_HOST)
#define HOT
#define NOW() 0u
#else
#define HOT __attribute__((noinline, section(".c1_text")))
#define NOW() plat_ticks24()
#endif
#define FAST inline __attribute__((always_inline))
#define CALL(f) (({ __typeof__(&f) volatile p_ = f; p_; }))   /* a call between RAM and flash: by address */
#define COLD __attribute__((noinline))   /* composing: seldom, so it stays in the flash */

#define SR 44100.0f
#define CH DRIFT_CH
#define SAYS 32u
#define CMDS 16u
enum { NPAD = 12, NKEY = 14, NBASS = 2, NDRONE = 6, V_PAD = 0, V_KEYS = NPAD, V_BASS = V_KEYS + NKEY, V_DRONE = V_BASS + NBASS, NV = V_DRONE + NDRONE,
       NSTR = 16, STRL = 880, STRX = 176, NDRUM = 11, HITS = 28, QS = 48, ECHO = 19860, REVERB = 10860 };
enum { Q_PAD, Q_KEY, Q_PAIR, Q_BASS, Q_DRONE, Q_HIT };
#define BARRIER() __asm__ volatile("" ::: "memory")

typedef struct { const patch_t *m; float f, vel, pan, t, env, loud, p1, p2, pm, i1, i2, lfo, rate, tone, off1, dw, dt, slow, sl, s2, sf, touch, apart, en[48], ef[20]; int32_t z[2]; uint32_t q1, q2, qm, qp[6]; float lf1, lf3; uint32_t seed; uint16_t si, sn, at; int8_t str; uint8_t note, on, rel, att, players; } voice_t;
typedef struct { const kit_t *k; const kick_t *q; float tn, rg, vel, pan, t, p, lp, hp; uint8_t i; } drum_t;
typedef struct { int d; float v, pan; uint8_t type, note, two, pair; } qev_t;
typedef struct { hit_t h[HITS]; int n; } beat_t;
typedef struct { float x, y, ph, hl, hr, al, ar, bl, br; } grime_t;
typedef struct { float a, b, d1, d2; int i; float l[1024], r[1024]; } room_t;
typedef struct { float a, b, c, e, w, v, at, g, to, left, side, x, y, hx, hy; int i; float l[1024], r[1024]; } tape_t;
typedef struct { uint8_t c; int16_t a; float v; } cmd_t;
typedef struct { volatile int on, gate, square; volatile float k[MK_N], to; float s[MK_N], mix, note, env, ph, lf, lfo, v[2], w[4]; } mono_t;

static DRIFT_BIG struct {
    uint32_t rs, rf, rn, rx; float bus[2][8][CH], ral, rar, rn1, rn2, ro1, ro2, fx_t1, fx_t2, fx_td, fx_duck, fx_far, *fx_l, *fx_r; int now; float k[DK_N], ks[DK_N]; world_t w, next; int pending, playing, have, voiced; int8_t recent[8];
    uint32_t spent[5]; int oct, voices, most, cap, step, ci, cycle, cycles, fresh, zone, new_mode, home, bn, duet, nq, nd, old_keys, old_pad, old_kit; float to_step, morph, beat, beat_to, fade, fade_to, duck;
    chord_t ch; uint8_t vc[4]; beat_t pat, goal; qev_t q[QS], spill;
    voice_t v[NV]; voice_t *str_of[NSTR]; drum_t d[NDRUM]; grime_t gm[DP_N]; room_t wd[3]; tape_t tp;
    float ph[8], tex[4], s[24], et, f1, f2, h1, h2, e1, e2, p1, p2, eal, ear, wd0, lp[8]; int wi, ei, rvi[8], rve[8]; uint16_t api[8];
    float nz[CH], vb[2][2][2][CH], hb[2][2][4][2][CH / 2], up[2][2][3], hr[2][2][CH / 2]; int32_t qn[CH];
    int16_t str[NSTR][2][STRL], str_x[NSTR][STRX], echo[ECHO][2]; float rv[REVERB], wl[1024], wr[1024], ap[8][307];
    say_t says[SAYS]; volatile uint32_t sayw, sayr; cmd_t cmd[CMDS]; volatile uint32_t cmdw, cmdr; world_t load;
    int (*run2)(void (*)(uint32_t), uint32_t); int (*wait2)(void); uint8_t share[2][NV]; int nshare[2]; int any[2][2][4]; mono_t mo;
} D;

static FAST int imin(int a, int b) { return a < b ? a : b; }
static FAST int imax(int a, int b) { return a > b ? a : b; }
static FAST int iabs(int a) { return a < 0 ? -a : a; }
static FAST int iclamp(int x, int a, int b) { return x < a ? a : x > b ? b : x; }
static FAST float fclamp(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
static FAST float lerp(float a, float b, float t) { return a + (b - a) * t; }
static FAST float turns(float x) { return x - (float)(int)x; }
static FAST float turn(float *p, float secs) { *p += CH / SR / secs; if (*p >= 1.0f) *p -= 1.0f; return *p; }   /* a slow cycle, in turns */

static void v_stop(voice_t *v);
static void v_start(voice_t *v, const patch_t *m, int note, float vel, float pan);
static voice_t *v_alloc(int pool);
static const patch_t *pad_tone(void);
#include "compose.h"
/* the slower maths once, in the same RAM, for the sound */
static HOT float hot_exp(float x) { return fm_expf(x); }
/* close to tanh (within 2.5%), for a small part of its price: soft clipping does not need the last digit */
static FAST float hot_tanh(float x) { float q; if (x > 3.0f) return 1.0f; if (x < -3.0f) return -1.0f; q = x * x; return x * (27.0f + q) / (27.0f + 9.0f * q); }
#define fm_expf hot_exp
#define fm_tanhf hot_tanh
static DRIFT_BIG float SINT[1025];
/* a sine from a table, for sound: x in turns, down to -8 */
static FAST float tab_sin(float x) { float y = (x + 8.0f) * 1024.0f, f; int i = (int)y; const float *p; f = y - (float)i; p = &SINT[i & 1023]; return p[0] + (p[1] - p[0]) * f; }
#include "sound.h"
#include "voice.h"
#ifdef DRIFT_BENCH
static void bench(void);
#endif
#undef fm_expf
#define fm_expf hot_exp

static int octave(int n) { int o = D.oct; for (; o > 0 && n + 12 <= 103; o--) n += 12; for (; o < 0 && n - 12 >= 38; o++) n -= 12; return n; }   /* whole octaves, as far as the ear goes */
static COLD void fire(const qev_t *e)         /* something queued is due */
{
    int n = e->note, i;
    switch (e->type) {
    case Q_PAD: if (!in_off(n % 12)) { const patch_t *m = pad_tone(); v_start(v_alloc(DP_PAD), m, n, .62f + rnf() * .2f, e->pan); } break;
    case Q_KEY: {
        qev_t p = *e; int h = 0, z; n = kind(n); if (in_off(n % 12)) break;
        v_start(v_alloc(DP_KEYS), key_tone(e->two), octave(n), e->v, e->pan); say(SAY_BELL, n, e->two);
        if (!p.pair) break;
        for (z = n - 3; z >= n - 9 && z > 48; z--) if (has(D.ch.t, z % 12)) { h = z; break; }      /* the next chord note at least a third below */
        if (h) { qev_t *o = later(Q_PAIR, (int)(SR * (.006f + rnf() * .02f))); o->note = (uint8_t)h; o->pair = (uint8_t)n; o->two = p.two; o->v = p.v * .72f; o->pan = fclamp(-p.pan - .25f, -1.0f, 1.0f); }
        break; }
    case Q_PAIR: n = kind(n); if (in_off(n % 12) || n == e->pair) break; v_start(v_alloc(DP_KEYS), key_tone(e->two), octave(n), e->v, e->pan); say(SAY_BELL, n, 1); break;
    case Q_BASS: if (in_off(n % 12)) break; for (i = 0; i < NBASS; i++) if (D.v[V_BASS + i].on) v_stop(&D.v[V_BASS + i]); v_start(v_alloc(DP_BASS), &BAS[e->two], n, e->v, 0.0f); break;
    case Q_DRONE: if (D.w.drone == e->two) v_start(v_alloc(DP_DRONE), &DRN[e->two], D.home + (n % 12 && in_off((D.w.root + 7) % 12) ? 12 : n), .5f + rnf() * .2f, e->pan); break;
    default: hit(e->two, e->v);
    }
}

enum { C_KNOB, C_PLAY = C_KNOB + DK_N, C_GO, C_LOAD, C_GROOVE, C_KEY };
static void ask(int c, int a, float v) { uint32_t w = D.cmdw; if (w - D.cmdr >= CMDS) return; D.cmd[w % CMDS] = (cmd_t){(uint8_t)c, (int16_t)a, v}; BARRIER(); D.cmdw = w + 1u; }
static COLD void obey(void)
{
    while (D.cmdr != D.cmdw) { cmd_t c = D.cmd[D.cmdr % CMDS]; BARRIER(); D.cmdr++;
        switch (c.c) {
        default: D.k[c.c - C_KNOB] = c.v; if (c.c == C_KNOB + DK_MOOD && zone0() != D.zone) { D.zone = zone0(); D.new_mode = BRIGHT[D.zone]; } if (c.c == C_KNOB + DK_DRIFT) { plan(); D.cycles = imax(D.cycles, D.cycle + 1); } break;
        case C_PLAY: D.playing = c.a; break;
        case C_GO: roll(&D.next, c.a, (int)c.v); D.pending = 1; D.fade_to = 0.0f; break;
        case C_LOAD: D.next = D.load; D.pending = 1; D.fade_to = 0.0f; break;
        case C_GROOVE: set_groove(c.a); break;
        case C_KEY: toggle(c.a); break;
        } }
}

/* each core plays its share of the voices into its own buffers */
static FAST void zero(volatile float *p, uint32_t bytes) { for (bytes /= 4u; bytes; bytes--) *p++ = 0.0f; }
static COLD void take_next(void) { D.w = D.next; }
static HOT void part(uint32_t c)         /* the melody at full rate; pads, drones and bass at half: they are dark */
{
    float a[CH], b[CH]; int i, j; zero(&D.vb[D.now][c][0][0], sizeof D.vb[0][c]); zero(&D.hb[D.now][c][0][0][0], sizeof D.hb[0][c]);
    for (i = 0; i < D.nshare[c]; i++) { int n = D.share[c][i], p = n < V_KEYS ? DP_PAD : n < V_BASS ? DP_KEYS : n < V_DRONE ? DP_BASS : DP_DRONE; float *l = D.hb[D.now][c][p][0], *r = D.hb[D.now][c][p][1]; D.any[D.now][c][p] = 1;
        if (p == DP_KEYS) v_run(&D.v[n], D.vb[D.now][c][0], D.vb[D.now][c][1], D.nz, D.qn, 0);
        else if (D.v[n].m->ks > 0.0f) { zero(a, sizeof a); zero(b, sizeof b); v_run(&D.v[n], a, b, D.nz, D.qn, 0); for (j = 0; j < CH / 2; j++) { l[j] += (a[2 * j] + a[2 * j + 1]) * .5f; r[j] += (b[2 * j] + b[2 * j + 1]) * .5f; } }   /* a string's line needs the full rate */
        else v_run(&D.v[n], l, r, D.nz, D.qn, 1); }
}

/* what was made at half rate, back to full: the sample between two is a cubic through four */
static HOT void up2(float *s, const float *a, float *o)
{
    float x0 = s[0], x1 = s[1], x2 = s[2]; int i;
    for (i = 0; i < CH / 2; i++) { float x3 = a[i]; o[2 * i] += x1; o[2 * i + 1] += (x1 + x2) * .5625f - (x0 + x3) * .0625f; x0 = x1; x1 = x2; x2 = x3; }
    s[0] = fm_flush(x0); s[1] = fm_flush(x1); s[2] = fm_flush(x2);
}
/* the voices' parts, dirtied, widened and sent on their way */
static HOT void mix(int o)
{
    static const float LEV[4] = {.3f, .34f, .21f, .15f}, SEND_R[4] = {.55f, .5f, .03f, .3f};
    const world_t *w = &D.w; const float far = D.fx_far, t1 = D.fx_t1, t2 = D.fx_t2, td = D.fx_td, duck = D.fx_duck; float (*bus)[CH] = D.bus[o]; int i, p;
    float hl[2][CH / 2], hr2[2][CH / 2], *hv[2] = {D.hr[o][0], D.hr[o][1]}; zero(hv[0], sizeof D.hr[0]); zero(hl[0], sizeof hl); zero(hr2[0], sizeof hr2);
    for (p = 0; p < 4; p++) {
        int h = p != DP_KEYS, n = CH >> h; float *l = h ? D.hb[o][0][p][0] : D.vb[o][0][0], *r = h ? D.hb[o][0][p][1] : D.vb[o][0][1], g, dry, rs;
        if (!D.any[o][0][p] && !D.any[o][1][p]) continue;
        if (D.any[o][1][p]) { const float *l2 = h ? D.hb[o][1][p][0] : D.vb[o][1][0], *r2 = h ? D.hb[o][1][p][1] : D.vb[o][1][1]; for (i = 0; i < n; i++) { l[i] += l2[i]; r[i] += r2[i]; } }
        dirty(p, l, r, h); if (p != DP_BASS) widen(p == DP_DRONE ? 2 : p, p == DP_KEYS, l, r, h);
        g = PART(p) * LEV[p] * VX.room * D.fade * (p == DP_KEYS ? STY[w->style] * (1.0f - .12f * D.ks[DK_BUSY]) : p == DP_BASS ? BLV[w->bass] : p == DP_PAD ? duck * (1.0f + .22f * td * t1) : duck * (1.0f - .25f * td * t2));
        dry = g * (p == DP_BASS ? 1.0f : 1.0f - .62f * far * far); rs = g * SEND_R[p] * (.02f + 3.0f * far);
        if (h) { float *ol = p == DP_BASS ? hr2[0] : hl[0], *o2 = p == DP_BASS ? hr2[1] : hl[1]; for (i = 0; i < n; i++) { float x = l[i]; ol[i] += x * dry; hv[0][i] += x * rs; } for (i = 0; i < n; i++) { float y = r[i]; o2[i] += y * dry; hv[1][i] += y * rs; } }
        else { float es = g * .4f * (.03f + 1.9f * far); for (i = 0; i < n; i++) { float x = l[i]; bus[0][i] += x * dry; bus[4][i] += x * es; bus[6][i] += x * rs; } for (i = 0; i < n; i++) { float y = r[i]; bus[1][i] += y * dry; bus[5][i] += y * es; bus[7][i] += y * rs; } }
    }
    up2(D.up[0][0], hl[0], bus[0]); up2(D.up[0][1], hl[1], bus[1]); up2(D.up[1][0], hr2[0], bus[2]); up2(D.up[1][1], hr2[1], bus[3]);
}
/* the other core: the mix and the effects, on the chunk before this one, then its share of the voices */
static HOT void helper(uint32_t c)
{
    uint32_t t = NOW(); mix(!D.now); effects(D.fx_l, D.fx_r, D.fx_t1 * D.fx_td, D.fx_far, !D.now); D.spent[3] += NOW() - t;
    part(c);
}
static HOT void chunk(float *L, float *R)
{
    const world_t *w = &D.w; const float dt = CH / SR; float t1, t2, td, far, duck; int i, p, on2 = 0, load[2]; uint32_t c0, c1; float (*bus)[CH];
    CALL(obey)();
    bus = D.bus[D.now = !D.now]; zero(&bus[0][0], sizeof D.bus[0]);
    for (i = 0; i < CH; i++) { D.nz[i] = chance() * 2.0f - 1.0f; D.qn[i] = (int32_t)(D.nz[i] * 16777216.0f); }
    for (i = 0; i < DK_N; i++) D.ks[i] += (D.k[i] - D.ks[i]) * dt * 7.0f;
    D.fade += fclamp((D.playing ? D.fade_to : 0.0f) - D.fade, -dt / .9f, dt / .5f);
    if (D.pending && D.fade <= .001f) { for (i = 0; i < NV; i++) D.v[i].on = 0; D.nd = 0; CALL(take_next)(); D.pending = 0; CALL(begin)(); D.fade_to = 1.0f; }
    if (D.playing) {
        D.to_step -= CH; if (D.to_step <= 0.0f) { CALL(tick)(); D.to_step += SR * 15.0f / (float)w->bpm; }
        for (i = D.nq - 1; i >= 0; i--) { D.q[i].d -= CH; if (D.q[i].d <= 0) { qev_t e = D.q[i]; D.nq--; for (p = i; p < D.nq; p++) D.q[p] = D.q[p + 1]; CALL(fire)(&e); } }
    }
    D.beat += (D.beat_to - D.beat) * dt * 3.0f; D.duck *= fm_expf(-dt / .22f);
    /* slow tides: brightness and swell are never quite still */
    td = .5f + D.ks[DK_DRIFT]; t1 = fm_sin_turns(turn(&D.ph[0], 47.0f)); t2 = fm_sin_turns(turn(&D.ph[1], 31.0f));
    far = fclamp(.82f - .72f * D.ks[DK_MOOD] + w->haze, .03f, .95f); duck = 1.0f - .28f * D.duck;
    /* running hot: the quietest voices go first */
    { int n = 0; for (i = 0; i < NV; i++) n += D.v[i].on != 0; while (n > D.cap) { int q = -1; for (i = 0; i < NV; i++) if (D.v[i].on && (q < 0 || D.v[i].env * D.v[i].vel < D.v[q].env * D.v[q].vel)) q = i; D.v[q].on = 0; n--; } D.voices = n; }
    c0 = NOW();
    /* share the voices out; this core starts behind, it has the effects and drums to do */
    D.nshare[0] = D.nshare[1] = 0; load[0] = 5; load[1] = 18; for (i = 0; i < 4; i++) D.any[D.now][0][i] = D.any[D.now][1][i] = 0;
    for (i = 0; i < NV; i++) if (D.v[i].on) { const patch_t *m = D.v[i].m; int c = D.run2 && load[1] < load[0]; load[c] += m->ens ? 3 + D.v[i].players : 3; D.share[c][D.nshare[c]++] = (uint8_t)i; }
    D.fx_l = L; D.fx_r = R; D.fx_t1 = t1; D.fx_t2 = t2; D.fx_td = td; D.fx_duck = duck; D.fx_far = far;
    if (D.run2) on2 = D.run2(helper, 1);
    part(0);
    c1 = NOW(); D.spent[0] += c1 - c0; c0 = c1;
    if (D.nd) { float a[CH], b[CH]; zero(a, sizeof a); zero(b, sizeof b); drums(a, b, bus[6], bus[7], D.nz, far); dirty(DP_DRUM, a, b, 0); for (i = 0; i < CH; i++) { bus[2][i] += a[i] * PART(DP_DRUM); bus[3][i] += b[i] * PART(DP_DRUM); } }
    c1 = NOW(); D.spent[1] += c1 - c0; c0 = c1;
    CALL(vx_turn)(); if (VX.on) vx_play(bus, far);
    c1 = NOW(); D.spent[4] += c1 - c0; c0 = c1;
    if (!on2 || D.wait2() != 0) helper(1);
    c1 = NOW(); D.spent[2] += c1 - c0;
}

/* ---------------------------------------------------------- the outside --- */
void drift_init(uint32_t seed)
{
    static const float K[DK_N] = {.5f, .4f, .5f, .45f}; int i, at = 0;
    memset(&D, 0, sizeof D);
    D.most = 6; D.cap = NV; D.rs = seed ? seed : 1u; D.rf = 1u; D.rn = seed ^ 0x5EEDu; D.rx = seed ^ 0xF00Du; memcpy(D.k, K, sizeof K); memcpy(D.ks, K, sizeof K);
    memset(D.recent, -1, sizeof D.recent); D.fade_to = 1.0f; D.beat_to = 1.0f; D.tp.at = 260.0f; D.tp.b = .3f; D.ph[0] = rnd(); D.ph[1] = rnd();
    for (i = 0; i < 8; i++) { D.rvi[i] = at; at += LINE_N8[i]; D.rve[i] = at; }
    { static const float M[MK_N] = {.35f, .88f, .62f, .5f, .15f, .5f}; for (i = 0; i < MK_N; i++) D.mo.k[i] = D.mo.s[i] = M[i]; D.mo.note = D.mo.to = 60.0f; }
    for (i = 0; i <= 1024; i++) SINT[i] = fm_sin_turns((float)i * (1.0f / 1024.0f));
    fast_init(); vx_init();
    roll(&D.w, -1, 0); begin();
#ifdef DRIFT_BENCH
    bench();
#endif
}
void drift_render(float *l, float *r, uint32_t n) { for (uint32_t i = 0; i < n; i += CH) CALL(chunk)(l + i, r + i); }
void drift_knob(int k, float v) { ask(C_KNOB + k, 0, v); }
void drift_play(int on) { ask(C_PLAY, on, 0.0f); }
void drift_go(int kind, int num) { ask(C_GO, kind, (float)num); }
void drift_load(const world_t *w) { D.load = *w; ask(C_LOAD, 0, 0.0f); }
static int within(float x, float a, float b) { return x >= a && x <= b; }   /* (false for a NaN) */
int drift_sane(const world_t *w)
{
    int i, ok = w->kind < KIND_N && w->root < 12 && w->mode < MODE_N && w->bpm >= 30 && w->bpm <= 200 && (w->bar == 16 || w->bar == 12) && w->noff <= 7 && w->line < LINE_N && w->fig < 3 && w->motif.r < RHY_N && w->hook.r < RHY_N && w->kick < KICK_N;
#define IN(x, n) ((x) >= 0 && (x) < (n))
    ok = ok && IN(w->keys, KEY_N) && w->two >= -1 && w->two < KEY_N && IN(w->pad, PAD_N) && IN(w->drone, DRN_N) && IN(w->bass, BAS_N) && IN(w->style, STY_N) && IN(w->texture, TEX_N) && IN(w->kit, KIT_N) && IN(w->groove, GRV_N) && (w->groove >= GRV_SWAY) == (w->bar == 12);
#undef IN
    for (i = 0; ok && i < 4; i++) ok = w->prog[i] < 7 && w->chorus[i] < 7;
    for (i = 0; ok && i < w->noff; i++) ok = w->off[i] < 12;
    for (i = 0; ok && i < DP_N; i++) ok = within(w->grit[i], 0.0f, 2.0f);
    return ok && within(w->swing, 0.0f, 1.0f) && within(w->haze, -2.0f, 2.0f) && within(w->wear, -1.0f, 4.0f) && within(w->tune, .1f, 8.0f) && within(w->ring, .05f, 8.0f);
}
int drift_look(int kind, int *n) { *n = KIND[kind % KIND_N].look_n; return KIND[kind % KIND_N].look; }
void drift_groove(int g) { ask(C_GROOVE, g, 0.0f); }
void drift_key(int pc) { ask(C_KEY, pc, 0.0f); }
int drift_say(say_t *s) { if (D.sayr == D.sayw) return 0; *s = D.says[D.sayr % SAYS]; BARRIER(); D.sayr++; return 1; }
const world_t *drift_world(void) { return &D.w; }
const chord_t *drift_chord(void) { return &D.ch; }
int drift_turn(void) { return D.ci < 0 ? 0 : D.ci & 3; }
float drift_progress(void) { return (float)(D.cycle * 4 + (D.ci < 0 ? 0 : D.ci)) / (float)(D.cycles * 4); }
void drift_octave(int by) { D.oct = by; }
void drift_mono(int on) { D.mo.on = on; if (!on) D.mo.gate = 0; }
void drift_mono_knob(int k, float v) { D.mo.k[k] = v; }
void drift_mono_shape(int square) { D.mo.square = square; }
void drift_mono_note(int n) { if (n >= 0) { D.mo.to = (float)n; if (!D.mo.gate && D.mo.env < .01f) D.mo.note = (float)n; } BARRIER(); D.mo.gate = n >= 0; }
float drift_mono_lfo(void) { return D.mo.lfo; }
void drift_players(int most) { D.most = most; }
void drift_voices(int most) { D.cap = most; }
int drift_sounding(void) { return D.voices; }
uint32_t drift_spent(int k) { uint32_t t = D.spent[k]; D.spent[k] = 0; return t; }
int drift_bright(void) { return BRIGHT[zone0()]; }
int drift_chorus(void) { return D.w.song ? D.cycle % 4 > 1 : -1; }
int drift_next(chord_t *c)
{
    int ci = D.ci + 1, cy = D.cycle; if (ci > 3) { ci = 0; cy++; }
    if (cy >= D.cycles) return 0;
    *c = chord((D.w.song && cy % 4 > 1 ? D.w.chorus : D.w.prog)[ci]); return 1;
}
void drift_parallel(int (*run)(void (*)(uint32_t), uint32_t), int (*wait)(void)) { D.run2 = run; D.wait2 = wait; }

#ifdef DRIFT_BENCH
#include "bench.h"
#endif
#include "names.h"
_Static_assert(KIND_COUNT == KIND_N && GROOVE_SIX == GRV_SWAY && GROOVE_COUNT == GRV_N, "names.h is out of date");
static char *stitch(char *t, const char *s, int cap) { for (; *s; s++, cap = 0) *t++ = (char)(cap ? *s - 32 : *s); return t; }
void name_world(uint32_t x, char *t)     /* a name never changes: saved worlds are known by it */
{
    uint32_t a = x % SYL_A, b = 0, two; x /= SYL_A; two = x % 3u; x /= 3u; if (two) { b = x % SYL_B; x /= SYL_B; }
    t = stitch(t, SYL[0][a], 1); if (two) t = stitch(t, SYL[1][b], 0); t = stitch(t, SYL[2][x % SYL_C], 0); x /= SYL_C;
    two = x % 5u < 2u; x /= 5u; if (two) { *t++ = ' '; t = stitch(t, SYL[0][x % SYL_A], 1); x /= SYL_A; t = stitch(t, SYL[2][x % SYL_C], 0); }
    *t = 0;
}
const char *name_note(int pc) { return NN[pc % 12]; }
const char *name_kind(int i) { return KIND_NAME[i % KIND_N]; }
const char *name_family(int i) { return FAMILY_NAME[i % KIND_N / 7]; }
const char *name_groove(int i) { return GRV_NAME[i % GRV_N]; }
const char *name_mode(int i) { return MODE_NAME[i % MODE_N]; }
uint32_t scale_on(void) { return live_mask(); }
