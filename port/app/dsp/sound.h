/* How it sounds: voices, drums, dirt, echo, reverb, weather. Memory is tight:
 * strings and echo keep 16-bit samples, and the echo (dull anyway) runs at half rate. */
#define TAU 6.2831853f

static FAST float vr(voice_t *v) { v->seed = v->seed * 1664525u + 1013904223u; return (float)(v->seed >> 8) * 0x1p-24f; }
static FAST float chance(void) { D.rn = D.rn * 1664525u + 1013904223u; return (float)(D.rn >> 8) * 0x1p-24f; }
static FAST float keep(float secs) { return 1.0f - fm_expf(-1.0f / (secs * SR)); }        /* a one-pole's step */
static FAST float pole(float hz) { return 1.0f - fm_expf(-TAU * hz / SR); }
static FAST float pole_h(int h, float hz) { return 1.0f - fm_expf(-TAU * hz * (h ? 2.0f : 1.0f) / SR); }
static FAST float svf(float hz) { return 2.0f * fm_sin_turns(.5f * fm_minf(.16f, hz / SR)); }
static FAST int16_t s16(float x) { return (int16_t)(x > 32767.0f ? 32767.0f : x < -32767.0f ? -32767.0f : x); }

/* -------------------------------------------------------------- voices --- */
static COLD void v_stop(voice_t *v) { v->rel = 1; v->att = 0; }
static void v_start(voice_t *v, const patch_t *m, int note, float vel, float pan)
{
    int was = v->on, i;
    v->players = (uint8_t)imin(m->ens, D.most); v->m = m; v->note = (uint8_t)note; v->f = 440.0f * fm_exp2f(((float)note - 69.0f + (chance() - .5f) * D.w.wear * .5f) / 12.0f); v->vel = vel; v->pan = pan;
    v->t = 0.0f; v->rel = 0; v->att = 1; v->on = 0; v->loud = was ? v->loud : 0.0f; if (!was) v->env = 0.0f;
    v->seed = D.rn ^ 0x9E3779B9u * (uint32_t)(v - D.v + 1);
    if (!was) { v->i1 = v->i2 = v->pm = 0.0f; v->p1 = chance(); v->p2 = chance(); v->lfo = chance(); if (m->a < .02f || (m >= BAS && m < BAS + BAS_N)) { v->p1 = 0.0f; v->p2 = .02f; } v->q1 = (uint32_t)(int32_t)(v->p1 * 2147483000.0f) << 1; v->q2 = (uint32_t)(int32_t)(v->p2 * 2147483000.0f) << 1; v->qm = 0; v->z[0] = v->z[1] = 0; }
    if (!was || !m->ens) memset(v->ef, 0, sizeof v->ef);
    if (m->ks > 0.0f) {                                      /* a plucked string needs a line to ring in; borrow the quietest if all are out */
        int best = 0; float q = 1e9f;
        for (i = 0; i < NSTR; i++) { const voice_t *o = D.str_of[i]; float z = !o || !o->on || o->str != i || o == v ? -1.0f : o->loud; if (z < q) { q = z; best = i; } }
        if (q >= 0.0f) D.str_of[best]->on = 0;
        D.str_of[best] = v; v->str = (int8_t)best; v->env = 1.0f; v->si = v->sn = 0; v->sl = v->s2 = v->sf = 0.0f;
        memset(v->en, 0, sizeof v->en); memset(D.str[best], 0, sizeof D.str[best]);
        v->at = (uint16_t)fm_maxf(2.0f, (SR / v->f - .5f) * (.13f + chance() * .06f)); v->touch = .8f + chance() * .45f; v->apart = 1.0008f + chance() * .0016f;
    } else v->str = -1;
    v->rate = 4.0f + chance() * 1.4f; v->tone = .8f + chance() * .45f; v->off1 = 1.0f + (chance() - .5f) * .003f; v->dw = v->dt = 0.0f; v->slow = chance();   /* no two notes the same */
    v->on = 1;
    { float lf = fm_log2f(v->f * (1.0f / 262.0f)); v->lf1 = fm_exp2f(.1f * lf); v->lf3 = m->ens ? fm_exp2f(.3f * lf) : fm_exp2f((vel - .6f) * .8f + .35f * lf); }
}
static voice_t *v_alloc(int pool)
{
    static const uint8_t AT[4] = {V_PAD, V_KEYS, V_BASS, V_DRONE}, N[4] = {NPAD, NKEY, NBASS, NDRONE};
    voice_t *b = 0; float s = 1e9f;
    for (int i = 0; i < N[pool]; i++) { voice_t *v = &D.v[AT[pool] + i]; float q; if (!v->on) return v; q = v->env + (v->rel ? 0.0f : 2.0f); if (q < s) { s = q; b = v; } }
    return b;
}
static const patch_t *pad_tone(void) { return &PAD[D.old_pad >= 0 && rnf() > D.morph ? D.old_pad : D.w.pad]; }
static const patch_t *key_tone(int two) { if (two && D.w.two >= 0) return &KEY[D.w.two]; return &KEY[D.old_keys >= 0 && rnf() > D.morph ? D.old_keys : D.w.keys]; }
static int kind_ok(int n) { if (D.voiced) for (int i = 0; i < 4; i++) { int z = iabs(D.vc[i] - n); if ((z == 1 || z == 13) && !in_off(D.vc[i] % 12)) return 0; }   /* a pad note about to enter counts too */
    for (int i = 0; i < V_KEYS + NKEY; i++) { const voice_t *v = &D.v[i]; int z; if (!v->on || v->rel || (v->loud <= .15f && v->t >= .5f)) continue; z = iabs(v->note - n); if (z == 1 || z == 13) return 0; } return 1; }
static int kind(int n)                   /* a half step from something sounding: the nearest chord note that isn't */
{
    if (kind_ok(n)) return n;
    for (int d = 1; d <= 9; d++) { if (has(D.ch.t, (n - d) % 12) && kind_ok(n - d)) return n - d; if (has(D.ch.t, (n + d) % 12) && kind_ok(n + d)) return n + d; }
    return n;
}

static FAST float blep(float p, float d, float id) { if (p < d) { p *= id; return p + p - p * p - 1.0f; } if (p > 1.0f - d) { p = (p - 1.0f) * id; return p * p + p + p + 1.0f; } return 0.0f; }

static FAST void v_wander(voice_t *v) { v->dw += (vr(v) - .5f) * .25f - v->dw * .01f; v->dt += (v->dw - v->dt) * .02f; }

/* Plucked string. No two plucks match. Two strings a hair apart, a pitch that settles, and a wooden body. */
#define SQ 11000.0f                      /* a string sample of 1.0, in 16 bits */
static HOT void v_string(voice_t *v, float *l, float *r, const float *noise)
{
    static const float BODY[3] = {112.0f, 228.0f, 415.0f};
    const patch_t *m = v->m; int16_t *B = D.str[v->str][0], *C = D.str[v->str][1], *X = D.str_x[v->str]; float *bd = v->ef, bf[3], per = SR / v->f - .5f, kr = keep(m->r * .4f), amp = v->vel * m->lv, peak = 0.0f;
    float gl = amp * fm_cosf((v->pan + 1.0f) * .78539816f), gr = amp * fm_sinf((v->pan + 1.0f) * .78539816f), c = fm_minf(1.0f, m->ks * (.35f + v->vel) * v->touch), ic = fm_rsqrtf(c);
    float fb = v->f < 200.0f ? fm_powf(m->dec, 1.6f) : m->dec, bend = 1.0f - .005f * v->vel * fm_expf(-fm_minf(v->t * 26.0f, 40.0f)) + m->vib * .004f * fm_sinf(v->t * 30.0f), L1, L2, f1, f2, sl = v->sl, s2 = v->s2; int k1, k2, p = v->si, i, j;
    for (j = 0; j < 3; j++) bf[j] = svf(BODY[j]);
    v->att = 0; v->t += CH / SR;
    if (per > STRL - 6) per = STRL - 6;
    L1 = per * bend; L2 = L1 * v->apart; k1 = (int)L1; f1 = L1 - (float)k1; k2 = (int)L2; f2 = L2 - (float)k2;
    for (i = 0; i < CH; i++) {
        int a = p - k1, b = p - k2, a1, b1; float o1, o2, o, w = 0.0f, z;
        if (a < 0) a += STRL;
        if (b < 0) b += STRL;
        a1 = a ? a - 1 : STRL - 1; b1 = b ? b - 1 : STRL - 1;
        o1 = ((float)B[a] * (1.0f - f1) + (float)B[a1] * f1) * (1.0f / SQ); o2 = ((float)C[b] * (1.0f - f2) + (float)C[b1] * f2) * (1.0f / SQ);
        if ((float)v->sn < per) { float h = fm_sin_turns((float)((v->sn + 1) * 9301 % 14400) * (1.0f / 14400.0f)) * 437.585f, ex; int xi = v->sn % STRX; h -= fm_floorf(h);
            v->sf += (.8f * (h * 2.0f - 1.0f) + .3f * noise[i] - v->sf) * c; ex = v->sf * ic; z = v->sn >= v->at ? (float)X[(v->sn - v->at) % STRX] * (1.0f / SQ) : 0.0f; X[xi] = s16(ex * SQ); ex -= .8f * z; v->sn++; B[p] = s16(ex * SQ); C[p] = s16(ex * .8f * SQ); }
        else { B[p] = s16((o1 + sl) * .5f * fb * SQ); C[p] = s16((o2 + s2) * .5f * fb * .9996f * SQ); }
        sl = o1; s2 = o2; if (++p >= STRL) p = 0;
        if (v->rel) v->env -= v->env * kr;
        o = o1 * .62f + o2 * .5f;
        for (j = 0; j < 3; j++) { float *q = bd + j * 2; q[0] += bf[j] * (o - q[0] * .22f - q[1]); q[1] += bf[j] * q[0]; w += q[0]; }
        z = (o + w * m->body * .22f) * v->env; o = fm_fabsf(o); if (o > peak) peak = o;
        l[i] += z * gl; r[i] += z * gr;
    }
    v->si = (uint16_t)p; v->sl = sl; v->s2 = s2; v->loud = fm_minf(1.0f, peak * 2.5f) * v->env;
    if (v->env < .0004f || (v->t > .3f && peak < .0006f)) v->on = 0;
}
#include "fast.h"

/* ------------------------------------------------- dirt and the room --- */
/* tape: soft squash, dull top. sampler: low rate and few bits. amp: lopsided drive, all middle. It listens to how loud the part is. */
static FAST float grime(int p) { return fclamp(D.w.grit[p] * (1.45f - .9f * D.ks[DK_MOOD]), 0.0f, 1.0f); }
static FAST float drive(float a) { return (1.0f + 8.0f * a * a + 2.0f * a) * .25f; }
/* a new world starts as if it had been playing: left as the last one had them, the first notes come out up to six times too loud */
static COLD void settle(void) { for (int p = 0; p < DP_N; p++) { float d = drive(grime(p)); D.gm[p].x = .003f; D.gm[p].y = .6f * d * d / (1.0f + d * d); } }
static HOT void dirty(int p, float *l, float *r, int h)   /* h: these come at half rate */
{
    const int n = CH >> h; const float up = h ? 2.0f : 1.0f;
    grime_t *g = &D.gm[p]; float a = grime(p), ex = 0.0f, ey = 0.0f, drv, bias, tb, back, rate, q, iq, kt, kl, mx, k; int kd = D.w.dirt, i;
    if (a < .04f) return;
    drv = drive(a) / fm_maxf(.018f, fm_sqrtf(g->x)); bias = kd == DIRT_AMP ? .5f * a : .12f * a; tb = fm_tanhf(bias); back = fm_minf(5.0f, fm_sqrtf(g->x / fm_maxf(1e-7f, g->y)));
    rate = lerp(22000.0f, 6500.0f, a) / SR * up; q = fm_exp2f(lerp(9.0f, 5.2f, a)); iq = 1.0f / q; kt = pole_h(h, kd == DIRT_SAMPLER ? lerp(9000.0f, 3600.0f, a) : kd == DIRT_AMP ? 3400.0f : lerp(8500.0f, 3300.0f, a)); kl = (kd == DIRT_AMP ? .028f : .002f) * up; mx = fm_minf(1.0f, .3f + a);
    { float al = g->al, ar = g->ar, bl = g->bl, br = g->br, U[CH], V[CH], dry = 1.0f - mx, wet = back * mx;
    for (i = 0; i < n; i++) { float x = l[i]; ex += x * x; U[i] = fm_tanhf(x * drv + bias) - tb; }
    for (i = 0; i < n; i++) { float x = r[i]; ex += x * x; V[i] = fm_tanhf(x * drv + bias) - tb; }
    if (kd == DIRT_SAMPLER) { float ph = g->ph, hl = g->hl, hr = g->hr; for (i = 0; i < n; i++) { ph += rate; if (ph >= 1.0f) { ph -= 1.0f; hl = fm_floorf(U[i] * q + .5f) * iq; hr = fm_floorf(V[i] * q + .5f) * iq; } U[i] = hl; V[i] = hr; } g->ph = ph; g->hl = hl; g->hr = hr; }
    for (i = 0; i < n; i++) { float u; al += (U[i] - al) * kt; bl += (al - bl) * kl; u = al - bl; ey += u * u; l[i] = l[i] * dry + u * wet; }
    for (i = 0; i < n; i++) { float u; ar += (V[i] - ar) * kt; br += (ar - br) * kl; u = ar - br; ey += u * u; r[i] = r[i] * dry + u * wet; }
    g->al = al; g->ar = ar; g->bl = bl; g->br = br; }
    k = p == DP_DRUM ? .004f : .012f; g->x += (ex / (2 * n) - g->x) * k; g->y += (ey / (2 * n) - g->y) * k;
}
/* Two slow, wandering copies, one per side: a room of players instead of one wire. */
static HOT void widen(int w, int keys, float *l, float *r, int h)
{
    const int N = CH >> h; const float sr = h ? SR * .5f : SR;
    room_t *g = &D.wd[w]; float m = keys ? .45f : .4f, d1, d2, s1, s2;
    g->a += CH / SR * .43f; if (g->a >= 1.0f) g->a -= 1.0f;
    g->b += CH / SR * .31f; if (g->b >= 1.0f) g->b -= 1.0f;
    d1 = sr * (.013f + .0028f * fm_sin_turns(g->a)); d2 = sr * (.017f + .0032f * fm_sin_turns(g->b)); if (g->d1 == 0.0f) { g->d1 = d1; g->d2 = d2; }
    s1 = (d1 - g->d1) / (float)N; s2 = (d2 - g->d2) / (float)N;
    { int i, n0 = g->i, n = n0; float a = g->d1, b = g->d2, X[CH], Y[CH];
    for (i = 0; i < N; i++) { n = (n + 1) & 1023; g->l[n] = l[i]; g->r[n] = r[i]; }
    for (i = 0, n = n0; i < N; i++) { int j, k; float f; n++; a += s1; j = (int)a; f = a - (float)j; k = n - j; X[i] = g->l[k & 1023] * (1.0f - f) + g->l[(k - 1) & 1023] * f; }
    for (i = 0, n = n0; i < N; i++) { int j, k; float f; n++; b += s2; j = (int)b; f = b - (float)j; k = n - j; Y[i] = g->r[k & 1023] * (1.0f - f) + g->r[(k - 1) & 1023] * f; }
    for (i = 0; i < N; i++) { float x = X[i] * m, y = Y[i] * m; l[i] = l[i] * .85f + x * .7f + y * .3f; r[i] = r[i] * .85f + y * .7f - x * .3f; }
    g->i = (n0 + N) & 1023; g->d1 = a; g->d2 = b; }
}

/* --------------------------------------------------------------- drums --- */
typedef struct { float e, m; } fall_t;   /* exp(-t / d), a sample at a time */
static FAST fall_t fall(float t, float d) { fall_t f; f.e = fm_expf(-fm_minf(t / d, 60.0f)); f.m = 1.0f - keep(d); return f; }
#define FALL(f) (f.e *= f.m)
static void hit(int i, float vel)
{
    static const float PAN[7] = {0.0f, -.08f, 0.0f, -.3f, .12f, .35f, .25f};
    float bk = D.ks[DK_BEAT]; drum_t *d; int k;
    if (D.beat < .03f) return;
    vel *= LIFT[D.w.groove] * D.beat * lerp(D.w.lock ? 1.0f : KIND[D.w.kind].beat, 1.0f, bk) * (.2f + 1.15f * (bk > 0.0f ? bk * fm_sqrtf(bk) : 0.0f));
    if (D.nd >= NDRUM) { for (k = 1; k < D.nd; k++) D.d[k - 1] = D.d[k]; D.nd--; }
    d = &D.d[D.nd++]; memset(d, 0, sizeof *d);
    d->i = (uint8_t)i; d->k = &KIT[D.old_kit >= 0 && rnf() > D.morph ? D.old_kit : D.w.kit]; d->q = &KICK[D.w.kick]; d->tn = D.w.tune * (.985f + chance() * .03f); d->rg = D.w.ring; d->vel = vel; d->pan = PAN[i];
    if (i == 0) D.duck = fm_maxf(D.duck, vel);
    say(i == 0 || i == 4 ? SAY_KICK : i == 6 || i == 5 ? SAY_HAT : SAY_SNARE, i, 0);
}
static HOT void drums(float *l, float *r, float *rl, float *rr, const float *nz, float far)
{
    float g = .46f * D.fade, rv = .06f + .7f * far * far; int n, i, w = 0;
    for (n = 0; n < D.nd; n++) {
        drum_t *d = &D.d[n]; const kit_t *k = d->k; float gl = g * d->vel * (1.0f - d->pan), gr = g * d->vel * (1.0f + d->pan), t = d->t, y, tail, Y[CH];
        switch (d->i) {
        case 0: { const kick_t *q = d->q; float dd = q->d * (.6f + .4f * d->rg), nn = q->n * fm_rsqrtf(q->nc); fall_t a = fall(t, q->dt), b = fall(t, dd), c = fall(t, fm_minf(.075f, dd)), e = fall(t, q->nt); tail = dd * 11.0f;
            for (i = 0; i < CH; i++) { float on = fm_minf(1.0f, t * q->on); d->p += (q->f * d->tn + q->drop * a.e) / SR; if (d->p >= 50.0f) d->p -= 50.0f; d->lp += (nz[i] - d->lp) * q->nc; d->hp += (d->lp - d->hp) * q->nc;
                Y[i] = q->lv * on * (fm_tanhf(fm_sin_turns(d->p) * b.e * 2.6f) * .62f + fm_sin_turns(d->p * 2.02f) * c.e * q->h + d->hp * nn * e.e); t += 1.0f / SR; FALL(a); FALL(b); FALL(c); FALL(e); } break; }
        case 1: { fall_t a = fall(t, .01f), b = fall(t, .055f), c = fall(t, fm_maxf(.04f, k->sn) * d->rg); float sc = pole(2600.0f); tail = fm_maxf(.055f, fm_maxf(.04f, k->sn) * d->rg) * 9.0f;
            for (i = 0; i < CH; i++) { d->p += k->sf * d->tn * (1.0f + .3f * a.e) / SR; d->p -= (float)(int)d->p; d->lp += (nz[i] - d->lp) * sc; d->hp += (d->lp - d->hp) * .06f; Y[i] = fm_sin_turns(d->p) * b.e * k->st * .7f + (d->lp - d->hp) * c.e * 1.5f; FALL(a); FALL(b); FALL(c); } t += CH / SR; break; }
        case 2: { float sc = pole(2600.0f) * .7f; tail = .65f;
            for (i = 0; i < CH; i++) { float e = t < .024f ? fm_expf(-(t < .011f ? t : t < .022f ? t - .011f : t - .022f) / .005f) : fm_expf(-(t - .024f) / .065f); d->lp += (nz[i] - d->lp) * sc; d->hp += (d->lp - d->hp) * .09f; Y[i] = (d->lp - d->hp) * 1.9f * e; t += 1.0f / SR; } break; }
        case 3: case 4: { int lo = d->i == 4; float dd = (lo ? .2f : .1f) * d->rg; fall_t a = fall(t, .018f), b = fall(t, .04f), c = fall(t, dd), e = fall(t, .012f); tail = dd * 9.0f;
            for (i = 0; i < CH; i++) { d->p += (lo ? 88.0f : 196.0f) * d->tn * (1.0f + .35f * a.e) / SR; if (d->p >= 100.0f) d->p -= 100.0f; d->lp += (nz[i] - d->lp) * .16f;
                Y[i] = (fm_sin_turns(d->p) + .3f * fm_sin_turns(d->p * 1.59f) * b.e) * c.e * .62f * fm_minf(1.0f, t * 700.0f) + d->lp * e.e * .5f; t += 1.0f / SR; FALL(a); FALL(b); FALL(c); FALL(e); } break; }
        case 5: tail = .36f; for (i = 0; i < CH; i++) { d->lp += (nz[i] - d->lp) * .45f; Y[i] = (nz[i] - d->lp) * .3f * (t < .022f ? t / .022f : fm_expf(-(t - .022f) / .035f)); t += 1.0f / SR; } break;
        default: { fall_t a = fall(t, k->hd * d->rg); float hc = pole(k->hc); tail = k->hd * d->rg * 9.0f; for (i = 0; i < CH; i++) { d->lp += (nz[i] - d->lp) * hc; Y[i] = (nz[i] - d->lp) * a.e * .42f * fm_minf(1.0f, t * 1500.0f); t += 1.0f / SR; FALL(a); } }
        }
        d->t = t;
        for (i = 0; i < CH; i++) { y = Y[i]; l[i] += y * gl; r[i] += y * gr; if (d->i) { rl[i] += y * gl * rv; rr[i] += y * gr * rv; } }
        if (t < fm_minf(tail, 1.6f)) { if (w != n) D.d[w] = *d; w++; }
    }
    D.nd = w;
}

/* ------------------------------------------- echo, reverb, weather --- */
static const uint16_t LINE_N8[8] = {711,889,1069,1239,1451,1635,1819,2047}, AP_N[8] = {113,170,221,278,106,190,209,307};   /* the reverb runs at half rate: it is a dark one */
#define RQ 9000.0f
#define EQ 11000.0f
/* The tape machine: the whole mix runs through it. Coming down from full light it arrives first and quickly.
 * wow: the reel, slow and deep. flutter: the capstan, fast and shallow. dropouts: a moment's level and top lost, with a rush of hiss. */
#define TQ 9000.0f
typedef struct { float step, gl, gr, tk, hs, az; } reel_t;
static FAST float chance2(void) { D.rx = D.rx * 1664525u + 1013904223u; return (float)(D.rx >> 8) * 0x1p-24f; }   /* the effects' own dice: they run on the other core */
static FAST reel_t tape_turn(void)
{
    tape_t *T = &D.tp; reel_t o; float worn = fm_maxf(0.0f, 1.0f - D.ks[DK_MOOD]), tp = (worn > 0.0f ? fm_powf(worn, .65f) : 0.0f) * (D.w.dirt == DIRT_TAPE ? 1.15f : .95f), ds = CH / SR, s2, at, k;
    s2 = fm_sin_turns(turn(&T->b, 1.0f / .19f)); T->v += (chance2() - .5f) * .5f - T->v * .012f; T->w += (T->v - T->w) * .012f;
    at = 260.0f + tp * (100.0f * fm_sin_turns(turn(&T->a, 1.0f / .52f)) + 70.0f * s2 + 14.0f * fclamp(T->w, -3.0f, 3.0f) + (3.4f * fm_sin_turns(turn(&T->c, 1.0f / 6.7f)) + 1.3f * fm_sin_turns(turn(&T->e, 1.0f / 9.4f))) * (.65f + .35f * fm_sin_turns(turns(T->b * 3.0f))));
    o.step = (at - T->at) / CH;
    if (T->left <= 0.0f && chance2() < worn * .4f * ds) { T->to = .3f + .55f * chance2(); T->left = .03f + .16f * chance2(); T->side = chance2(); }
    T->left -= ds; if (T->left <= 0.0f) { T->left = 0.0f; T->to = 0.0f; }
    T->g += (T->to - T->g) * (1.0f - fm_expf(-ds / .012f)); k = T->g; o.gl = 1.0f - k * (T->side < .3f ? .4f : 1.0f); o.gr = 1.0f - k * (T->side > .7f ? .4f : 1.0f);
    o.tk = pole(lerp(17000.0f, 6500.0f, fm_minf(1.0f, tp)) * (1.0f - .75f * k)); o.hs = (.0009f * tp * tp + .007f * k * tp) * D.fade; o.az = 2.2f * tp;
    return o;
}
static FAST void tape(const reel_t *o, float *l, float *r, const float *z, const float *z2)
{
    tape_t *T = &D.tp; int i, n = T->i, p; float at = T->at, x = T->x, h = T->hx, tk = o->tk, hs = o->hs, g = o->gl;
    for (i = 0, p = n; i < CH; i++) { p = (p + 1) & 1023; T->l[p] = l[i]; T->r[p] = r[i]; }
    for (i = 0, p = n; i < CH; i++) { int a, k; float f; p++; at += o->step; a = (int)at; f = at - (float)a; k = p - a; h += (z[i] - h) * .2f; x += (T->l[k & 1023] * (1.0f - f) + T->l[(k - 1) & 1023] * f - x) * tk; l[i] = x * g + (z[i] - h) * hs; }
    T->x = x; T->hx = h; x = T->y; h = T->hy; g = o->gr; at = T->at + o->az;
    for (i = 0, p = n; i < CH; i++) { int a, k; float f; p++; at += o->step; a = (int)at; f = at - (float)a; k = p - a; h += (z2[i] - h) * .2f; x += (T->r[k & 1023] * (1.0f - f) + T->r[(k - 1) & 1023] * f - x) * tk; r[i] = x * g + (z2[i] - h) * hs; }
    T->y = x; T->hy = h; T->at += o->step * CH; T->i = (n + CH) & 1023;
}
/* The delay on the FX button. A sawtooth under a finger that slides, a slow or fast wobble on its pitch, the filter and the delay time.
 * Everything Drift plays goes with it through the filter and into the echo. It borrows Drift's echo: longer, louder, and it may howl. */
typedef struct { float inc, a1, a2, a3, dry, wet, up, dn, mm; } mono_run;
#define MONO_Q .55f
static COLD void mono_turn(mono_run *o, float *et, float *fb)
{
    mono_t *M = &D.mo; float d = CH / SR, x, g, hz; int i;
    M->mix += fclamp((M->on ? 1.0f : 0.0f) - M->mix, -d / .4f, d / .2f); o->mm = M->mix;
    for (i = 0; i < MK_N; i++) M->s[i] += (M->k[i] - M->s[i]) * .03f;
    M->lf += d * .1f * fm_exp2f(M->s[MK_RATE] * 8.0f); if (M->lf >= 1.0f) M->lf -= 1.0f;
    x = M->square ? (M->lf < .5f ? 1.0f : -1.0f) : M->lf < .5f ? 4.0f * M->lf - 1.0f : 3.0f - 4.0f * M->lf; M->lfo += (x - M->lfo) * .5f; x = M->lfo * M->s[MK_INT];
    M->note += (M->to - M->note) * .02f; hz = 440.0f * fm_exp2f((M->note - 69.0f) / 12.0f + x); o->inc = fm_minf(hz / SR, .2f);
    g = fm_tanf(3.14159265f * 60.0f * fm_exp2f(fclamp(M->s[MK_CUT] * 7.6f + x * 1.5f, 0.0f, 7.9f)) / SR); o->a1 = 1.0f / (1.0f + g * (g + MONO_Q)); o->a2 = g * o->a1; o->a3 = g * o->a2;
    o->dry = fm_minf(1.0f, 2.0f - 2.0f * M->s[MK_MIX]); o->wet = fm_minf(1.0f, 2.0f * M->s[MK_MIX]) * M->mix; o->up = 1.0f / (SR * .006f); o->dn = 1.0f / (SR * .12f);
    if (M->on) { *et = fm_minf(SR * .5f * .04f * fm_exp2f(M->s[MK_TIME] * 4.49f) * (1.0f + .05f * x), (float)(ECHO - 4)); }
    *fb = lerp(*fb, 1.2f * M->s[MK_FEED], M->mix);
}
static FAST float mono_lp(const mono_run *o, float *s, float x) { float v3 = x - s[1], v1 = o->a1 * s[0] + o->a2 * v3, v2 = s[1] + o->a2 * s[0] + o->a3 * v3; s[0] = 2.0f * v1 - s[0]; s[1] = 2.0f * v2 - s[1]; return v2; }
static FAST float mono_voice(const mono_run *o)
{
    mono_t *M = &D.mo; float y, t; M->env = fclamp(M->env + (M->gate ? o->up : -o->dn), 0.0f, 1.0f);
    M->ph += o->inc; if (M->ph >= 1.0f) M->ph -= 1.0f; y = 2.0f * M->ph - 1.0f;
    if (M->ph < o->inc) { t = M->ph / o->inc; y -= t + t - t * t - 1.0f; } else if (M->ph > 1.0f - o->inc) { t = (M->ph - 1.0f) / o->inc; y -= t * t + t + t + 1.0f; }
    return mono_lp(o, M->v, y * M->env * M->env * .11f);
}
#ifdef DRIFT_BENCH
static uint32_t stage_t, stage_n[9];
#define STAGE(i) { uint32_t t_ = NOW(); stage_n[i] += t_ - stage_t; stage_t = t_; }
#else
#define STAGE(i)
#endif
static HOT void effects(float *L, float *R, float tide, float far, int old)
{
    const float *tt = TEX[D.w.texture]; float kt = 1.0f - fm_expf(-CH / SR / 5.0f), vy, ra, se, ta, tg, swell, gust, co, g, a1, a2, a3, kd, et, fb, elp, rt, damp, wow, wd, wd0, wds, dg[8], s[24]; int i, j;
    const float *ml = D.bus[old][0], *mr = D.bus[old][1], *bl = D.bus[old][2], *br = D.bus[old][3], *sel = D.bus[old][4], *ser = D.bus[old][5], *srl = D.bus[old][6], *srr = D.bus[old][7], *nz = D.nz;
    for (i = 0; i < 24; i++) s[i] = D.s[i];   /* its own copy: nothing else can point at it */
    for (i = 0; i < 4; i++) D.tex[i] += (tt[i] - D.tex[i]) * kt;
    vy = D.tex[0]; ra = D.tex[1]; se = D.tex[2]; ta = D.tex[3]; tg = 2.2f * PART(DP_N) * D.fade * (.35f + 1.5f * far) * (.36f - .11f * tide);
    swell = .5f + .5f * fm_sin_turns(turn(&D.ph[2], 9.5f)); gust = swell * (.6f + .4f * fm_sin_turns(turn(&D.ph[3], 23.0f)));
    /* the light knob's filter: a blanket over the speaker, or clear */
    co = fclamp(420.0f * fm_exp2f((.12f + .8f * D.ks[DK_MOOD]) * 5.4f + tide * .35f - far * .9f), 200.0f, SR * .42f); g = fm_tanf(3.14159265f * co / SR); a1 = 1.0f / (1.0f + g * (g + 1.35f)); a2 = g * a1; a3 = g * a2; kd = pole(fclamp(co * 2.2f, 900.0f, 18000.0f));
    et = fm_minf(SR * 45.0f / (float)D.w.bpm * .5f, (float)(ECHO - 4)); fb = .12f + .6f * far; elp = 1.0f - fm_expf(-TAU * 2300.0f / (SR * .5f));
    rt = .5f + 10.0f * far * far; damp = 1.0f - fm_expf(-TAU * (2200.0f + 2600.0f * D.ks[DK_MOOD]) / (SR * .5f)); for (j = 0; j < 8; j++) dg[j] = fm_exp2f(-9.965784f * (float)LINE_N8[j] / (rt * SR * .5f));
    const reel_t reel = tape_turn(); mono_run mo; float rest, slew; CALL(mono_turn)(&mo, &et, &fb); rest = 1.0f - mo.mm; slew = D.mo.on ? 1.0f / et : .0004f;   /* as if on a clock: what is in the loop is replayed at the new speed, once round, and stays bent */
    if (mo.mm > 0.0f) elp = lerp(elp, .7f, mo.mm);
    if (D.et == 0.0f) D.et = et;
    /* wow and flutter on everything tonal */
    wow = 1.0f + far * 8.0f;
    { float a = turn(&D.ph[4], 1.0f / .55f), b = turn(&D.ph[5], 1.0f / (.55f * 1.618f)), c = turn(&D.ph[6], 1.0f / 6.1f); wd = 420.0f + wow * (3.0f * fm_sin_turns(a) + 1.4f * fm_sin_turns(b) + .06f * fm_sin_turns(c)); }
    wd0 = D.wd0 == 0.0f ? wd : D.wd0; wds = (wd - wd0) / CH; D.wd0 = wd;
    STAGE(0)
    /* one short loop a stage: the FM-1 has 16 registers, and one long loop spends its time fetching and storing */
    float l[CH], r[CH], z2[CH], e1[CH], e2[CH], xl[CH], xr[CH], dl[CH / 2], dr[CH / 2], fe[CH / 2][2]; int n, k;
    for (i = 0; i < CH; i++) z2[i] = chance2() * 2.0f - 1.0f;
    { int w = D.wi, p; float *a = D.wl, *b = D.wr; for (i = 0; i < CH; i++) { p = (w + 1 + i) & 1023; a[p] = ml[i]; b[p] = mr[i]; }
      for (i = 0; i < CH; i++) { int wx, j2; float wf; wd0 += wds; wx = (int)wd0; wf = wd0 - (float)wx; p = (w + 1 + i - wx) & 1023; j2 = (p - 1) & 1023; l[i] = a[p] * (1.0f - wf) + a[j2] * wf; r[i] = b[p] * (1.0f - wf) + b[j2] * wf; }
      D.wi = (w + CH) & 1023; }
    STAGE(1)
    /* weather: tape hiss, crackle, rain, sea */
    { float a = s[8], b = s[9], q = ta * .018f; for (i = 0; i < CH; i++) { a += (nz[i] - a) * .3f; b += (z2[i] - b) * .3f; xl[i] = a * q; xr[i] = b * q; } s[8] = a; s[9] = b; }
    if (vy > .002f) for (i = 0; i < CH; i++) { if (chance2() < vy * 9.0f / SR) { float q = chance2(); s[0] = (chance2() * 2.0f - 1.0f) * (.1f + .5f * q * q * q * q); } s[1] += (s[0] - s[1]) * .35f; s[0] *= .72f; xl[i] += s[1] * .5f; xr[i] += s[1] * .42f; }
    if (ra > .002f) for (i = 0; i < CH; i++) { float z = nz[i]; if (chance2() < ra * 420.0f / SR) { if (z2[i] > 0.0f) s[2] = z * .22f; else s[3] = z * .22f; } s[4] += (s[2] - s[4]) * .3f; s[5] += (s[3] - s[5]) * .3f; s[2] *= .6f; s[3] *= .6f; xl[i] += s[4] * .4f + z * ra * .006f; xr[i] += s[5] * .4f + z2[i] * ra * .006f; }
    if (se > .002f) { float c = .02f + .05f * gust, a = se * (.05f + .17f * gust), u = s[6], v = s[7]; for (i = 0; i < CH; i++) { u += (nz[i] - u) * c; v += (z2[i] - v) * c; xl[i] += u * a; xr[i] += v * a; } s[6] = u; s[7] = v; }
    STAGE(2)
    /* echo, at half rate: dotted eighth, crossing sides, longer with distance. Read now, written at the end */
    { float t = D.et, f1 = D.f1, f2 = D.f2, h1 = D.h1, h2 = D.h2, o1 = D.e1, o2 = D.e2; n = D.ei;
      for (k = 0; k < CH / 2; k++) { int ex, j1, j2; float ef, a, b; t += (et - t) * slew; if (++n >= ECHO) n = 0; ex = (int)t; ef = (t - (float)ex) * (1.0f / EQ); j1 = n - ex; if (j1 < 0) j1 += ECHO; j2 = j1 ? j1 - 1 : ECHO - 1; a = 1.0f / EQ - ef;
          b = (float)D.echo[j1][1] * a + (float)D.echo[j2][1] * ef; a = (float)D.echo[j1][0] * a + (float)D.echo[j2][0] * ef;
          f1 += (a - f1) * elp; f2 += (b - f2) * elp; h1 += (f1 - h1) * .04f; h2 += (f2 - h2) * .04f; a = f1 - h1; b = f2 - h2; fe[k][0] = a; fe[k][1] = b;
          e1[2 * k] = o1; e2[2 * k] = o2; e1[2 * k + 1] = (o1 + a) * .5f; e2[2 * k + 1] = (o2 + b) * .5f; o1 = a; o2 = b; }
      D.et = t; D.f1 = f1; D.f2 = f2; D.h1 = h1; D.h2 = h2; D.e1 = o1; D.e2 = o2; }
    STAGE(3)
    /* reverb: diffusers, then eight lines feeding each other. Every delay is longer than a chunk, so each takes its chunk at once */
    { float q = .4f * far * rest, sum[CH / 2], ol[CH / 2], orr[CH / 2], o[8][CH / 2];
      for (k = 0; k < CH / 2; k++) { i = 2 * k; dl[k] = (srl[i] + srl[i + 1] + (e1[i] + e1[i + 1]) * q) * .5f + D.hr[old][0][k]; dr[k] = (srr[i] + srr[i + 1] + (e2[i] + e2[i + 1]) * q) * .5f + D.hr[old][1][k]; sum[k] = ol[k] = orr[k] = 0.0f; }
#define RUNS(p, end, len) for (k = 0; k < CH / 2; ) { int n_ = imin(CH / 2 - k, (end) - (p)); float *q_ = b + (p); int t_; for (t_ = 0; t_ < n_; t_++) {
#define RUNS_END(p, end, len) } k += n_; (p) += n_; if ((p) >= (end)) (p) -= (len); }
      for (j = 0; j < 8; j++) { float *b = D.ap[j], *x = j < 4 ? dl : dr; int p = D.api[j], N = AP_N[j]; RUNS(p, N, N) float v = q_[t_], u = x[k + t_] - .6f * v; q_[t_] = u; x[k + t_] = v + .6f * u; RUNS_END(p, N, N) D.api[j] = (uint16_t)p; }
      for (j = 0; j < 8; j++) { float *b = D.rv, *y = o[j], *z = j & 1 ? orr : ol, lp = D.lp[j], g2 = dg[j], sg = j & 2 ? -1.0f : 1.0f; int p = D.rvi[j], e = D.rve[j], N = LINE_N8[j];
          RUNS(p, e, N) float v = q_[t_], x; lp += (v - lp) * damp; x = lp * g2; y[k + t_] = x; sum[k + t_] += x; z[k + t_] += v * sg; RUNS_END(p, e, N) D.lp[j] = fm_flush(lp); }
      for (k = 0; k < CH / 2; k++) { float q2 = sum[k] * .25f; dl[k] = dl[k] * .5f - q2; dr[k] = dr[k] * .5f - q2; }
      for (j = 0; j < 8; j++) { float *b = D.rv; const float *y = o[j], *x = j & 1 ? dr : dl; int p = D.rvi[j], e = D.rve[j], N = LINE_N8[j]; RUNS(p, e, N) q_[t_] = y[k + t_] + x[k + t_]; RUNS_END(p, e, N) D.rvi[j] = p; }
      { float a = D.rn1, b = D.rn2, ew = .8f * rest; for (k = 0; k < CH / 2; k++) { i = 2 * k; l[i] += e1[i] * ew + a * .42f; r[i] += e2[i] * ew + b * .42f; l[i + 1] += e1[i + 1] * ew + (a + ol[k]) * .21f; r[i + 1] += e2[i + 1] * ew + (b + orr[k]) * .21f; a = ol[k]; b = orr[k]; } D.rn1 = a; D.rn2 = b; } }
    STAGE(4)
    { float a = s[10], b = s[11], c = s[14]; for (i = 0; i < CH; i++) { float v3 = l[i] - b, v1 = a1 * a + a2 * v3, v2 = b + a2 * a + a3 * v3; a = v1 + v1 - a; b = v2 + v2 - b; c += (bl[i] + xl[i] * tg - c) * kd; l[i] = v2 + c; } s[10] = a; s[11] = b; s[14] = c; }
    { float a = s[12], b = s[13], c = s[15]; for (i = 0; i < CH; i++) { float v3 = r[i] - b, v1 = a1 * a + a2 * v3, v2 = b + a2 * a + a3 * v3; a = v1 + v1 - a; b = v2 + v2 - b; c += (br[i] + xr[i] * tg - c) * kd; r[i] = v2 + c; } s[12] = a; s[13] = b; s[15] = c; }
    STAGE(5)
    for (i = 0; i < CH; i++) { xl[i] = sel[i] * rest; xr[i] = ser[i] * rest; }
    if (mo.mm > 0.0f) for (i = 0; i < CH; i++) { float v = mono_voice(&mo), a = mono_lp(&mo, D.mo.w, l[i]) + v, b = mono_lp(&mo, D.mo.w + 2, r[i]) + v; xl[i] += a * mo.mm; xr[i] += b * mo.mm; l[i] = l[i] * rest + a * mo.dry * mo.mm + e1[i] * mo.wet; r[i] = r[i] * rest + b * mo.dry * mo.mm + e2[i] * mo.wet; }   /* all of it, through the filter and into the echo */
    n = D.ei; for (k = 0; k < CH / 2; k++) { float a = (xl[2 * k] + xl[2 * k + 1]) * .5f + fe[k][1] * fb, b = (xr[2 * k] + xr[2 * k + 1]) * .5f + fe[k][0] * fb; if (++n >= ECHO) n = 0; if (mo.mm > 0.0f) { a = .28f * fm_tanhf(a * 3.5714f); b = .28f * fm_tanhf(b * 3.5714f); }   /* it may howl, up to here */
        D.echo[n][0] = s16(a * EQ); D.echo[n][1] = s16(b * EQ); } D.ei = n;
    STAGE(6)
    tape(&reel, l, r, nz, z2);
    STAGE(7)
    /* deep bass to the middle (below 110 Hz), a shallow dip round 350 Hz where everything piles up, a rumble filter, a soft limit */
    { float c = s[18]; for (i = 0; i < CH; i++) { c += ((l[i] - r[i]) * .5f - c) * .0155f; l[i] -= c; r[i] += c; } s[18] = c; }
    for (j = 0; j < 2; j++) { float *x = j ? r : l, *y = j ? R : L, a = s[19 + 2 * j], b = s[20 + 2 * j], c = s[16 + j]; for (i = 0; i < CH; i++) { float v = x[i]; a += (v - a) * .0819f; b += (v - b) * .0281f; v -= (a - b) * .5f; c += (v - c) * .0035f; y[i] = fm_tanhf((v - c) * 1.75f); } s[19 + 2 * j] = a; s[20 + 2 * j] = b; s[16 + j] = c; }
    STAGE(8)
    for (i = 0; i < 23; i++) D.s[i] = fm_flush(s[i]);
    for (i = 0; i < 2; i++) { D.mo.v[i] = fm_flush(D.mo.v[i]); D.mo.w[i] = fm_flush(D.mo.w[i]); D.mo.w[i + 2] = fm_flush(D.mo.w[i + 2]); }
}
