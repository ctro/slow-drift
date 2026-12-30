/* A voice made from sounds: no recording. A buzz (or breath) goes through five resonances, as in a throat and mouth; each speech sound says where they sit.
 * The numbers are textbook averages for a low voice. It runs at half the synth's rate; sayings.h, made by voice.py, holds what it says. */
#define SPK_SR (SR * .5f)
#define SPK_N (CH / 2)
#ifndef SPK_TRACT
#define SPK_TRACT 1.04f                  /* above 1: a smaller head, every resonance higher */
#endif
/* three resonances, Hz (0: those of the sound after it); voice, breath and hiss 0..1; where the hiss sits and how wide, Hz; how long and how slowly it is reached, ms */
typedef struct { short f1, f2, f3; float av, ah, af; short ff, fw, ms, tr; } sound_t;
/* the order is voice.py's: it reads the names here */
static const sound_t SOUNDS[] = {
    /* _  */ {450, 1400, 2500, 0, 0, 0, 3000, 1000, 120, 40}, /* ,  */ {450, 1400, 2500, 0, 0, 0, 3000, 1000, 260, 60}, /* .  */ {450, 1400, 2500, 0, 0, 0, 3000, 1000, 700, 60},
    /* IY */ {280, 2250, 2950, 1, 0, 0, 3000, 1000, 150, 60}, /* IH */ {400, 1950, 2560, 1, 0, 0, 3000, 1000, 110, 50}, /* EH */ {540, 1830, 2500, 1, 0, 0, 3000, 1000, 130, 50},
    /* AE */ {680, 1720, 2430, 1, 0, 0, 3000, 1000, 165, 60}, /* AH */ {630, 1200, 2450, 1, 0, 0, 3000, 1000, 125, 50}, /* AX */ {500, 1400, 2500, .8f, 0, 0, 3000, 1000, 85, 40},
    /* AA */ {730, 1100, 2450, 1, 0, 0, 3000, 1000, 165, 60}, /* AO */ {570, 850, 2420, 1, 0, 0, 3000, 1000, 165, 60}, /* UW */ {310, 1000, 2250, 1, 0, 0, 3000, 1000, 140, 60}, /* UH */ {440, 1050, 2250, 1, 0, 0, 3000, 1000, 105, 50},
    /* ER */ {470, 1270, 1600, 1, 0, 0, 3000, 1000, 140, 60}, /* E1 */ {480, 1950, 2550, 1, 0, 0, 3000, 1000, 95, 50}, /* O1 */ {500, 900, 2400, 1, 0, 0, 3000, 1000, 100, 60}, /* A1 */ {720, 1200, 2450, 1, 0, 0, 3000, 1000, 115, 60},
    /* I2 */ {330, 2100, 2700, .9f, 0, 0, 3000, 1000, 75, 80}, /* U2 */ {340, 850, 2300, .9f, 0, 0, 3000, 1000, 75, 80},      /* where a gliding vowel ends */
    /* R  */ {340, 1150, 1600, .8f, 0, 0, 3000, 1000, 80, 60}, /* RR */ {440, 1300, 1700, .85f, 0, 0, 3000, 1000, 90, 70}, /* L  */ {360, 1050, 2750, .7f, 0, 0, 3000, 1000, 80, 40}, /* LL */ {450, 830, 2650, .8f, 0, 0, 3000, 1000, 110, 80},
    /* W  */ {290, 640, 2200, .7f, 0, 0, 3000, 1000, 80, 60}, /* Y  */ {270, 2250, 2950, .7f, 0, 0, 3000, 1000, 70, 60},
    /* M  */ {240, 1050, 2200, .58f, 0, 0, 3000, 1000, 95, 14}, /* N  */ {230, 1600, 2600, .55f, 0, 0, 3000, 1000, 95, 12}, /* NG */ {260, 2050, 2650, .6f, 0, 0, 3000, 1000, 95, 26},
    /* NX */ {250, 1300, 2300, .58f, 0, 0, 3000, 1000, 100, 24},      /* the hum that ends a Pali word */
    /* V  */ {270, 1050, 2300, .6f, 0, .09f, 5000, 4000, 70, 26}, /* DH */ {280, 1400, 2600, .45f, 0, .05f, 5500, 4000, 55, 24}, /* Z  */ {290, 1650, 2600, .35f, 0, .32f, 6200, 2600, 95, 26}, /* ZH */ {300, 1850, 2550, .35f, 0, .4f, 2800, 1300, 85, 24},
    /* F  */ {300, 1050, 2300, 0, 0, .16f, 5000, 5000, 110, 26}, /* TH */ {300, 1400, 2600, 0, 0, .14f, 6000, 4500, 105, 26}, /* S  */ {320, 1650, 2600, 0, 0, .55f, 6400, 2600, 125, 28}, /* SH */ {320, 1850, 2550, 0, 0, .55f, 3000, 1500, 125, 28},
    /* HH */ {0, 0, 0, 0, .55f, .03f, 3000, 3000, 70, 40},
    /* a stop is a hush, then a burst, then perhaps breath */
    /* b  */ {200, 850, 2200, .1f, 0, 0, 900, 700, 60, 16}, /* b+ */ {330, 950, 2300, .7f, 0, .25f, 900, 900, 12, 8}, /* d  */ {200, 1700, 2650, .1f, 0, 0, 4000, 1500, 50, 16}, /* d+ */ {300, 1750, 2650, .6f, 0, .4f, 4200, 1800, 14, 8},
    /* g  */ {200, 2000, 2450, .1f, 0, 0, 2200, 700, 60, 16}, /* g+ */ {300, 1950, 2400, .5f, 0, .5f, 2100, 700, 24, 8}, /* p  */ {300, 900, 2250, 0, 0, 0, 900, 700, 70, 14}, /* p+ */ {350, 950, 2300, 0, .1f, .35f, 1000, 1200, 12, 6},
    /* t  */ {300, 1750, 2650, 0, 0, 0, 4500, 1800, 60, 14}, /* t+ */ {350, 1750, 2650, 0, .1f, .7f, 4500, 2200, 18, 6}, /* k  */ {300, 1700, 2350, 0, 0, 0, 1900, 700, 70, 14}, /* k+ */ {350, 1600, 2350, 0, .15f, .7f, 1800, 700, 26, 6},
    /* h+ */ {0, 0, 0, 0, .38f, .04f, 3500, 3000, 34, 20}, /* DX */ {300, 1700, 2600, .25f, 0, 0, 4000, 1500, 28, 14}, /* s+ */ {320, 1850, 2550, 0, 0, .6f, 3000, 1500, 70, 12}, /* z+ */ {300, 1850, 2550, .35f, 0, .5f, 2800, 1300, 55, 16},
};
enum { SPK_COMMA = 1, SPK_STOP = 2, SPK_VOWEL = 3, SPK_VOWEL_END = 16, SPK_GLIDE_END = 18, SPK_HUM = 25, SPK_HUM_END = 28 };
static const float STRETCH[4] = {.75f, 1.0f, 1.35f, 1.8f};       /* the two bits above the sound: hurried, plain, leaned on, last of its phrase */
#define SPK_BUZZ 4
#ifndef SPK_SOFT
#define SPK_SOFT .5f                     /* 1 a hard buzz, less a rounder throat */
#endif
#ifndef SPK_CHANT
#define SPK_CHANT 1.5f                   /* vowels held longer still, as in a chant: the consonants stay crisp */
#endif
typedef struct { float f1, f2, f3, av, ah, af, ff, fw; } mouth_t;
typedef struct { float y1, y2; } res_t;
typedef struct { float a, b, c; } coef_t;
typedef struct { const uint8_t *say; float t, len, slow, wob; mouth_t now; float p[SPK_BUZZ], jit[SPK_BUZZ], tilt, pre, n1, n2; res_t r[5], h; uint32_t rs; } speak_t;      /* say: the sound it is on, 255 the end */
static FAST float spk_len(const uint8_t *say, float slow) { int k = *say & 63; return (float)SOUNDS[k].ms * .001f * STRETCH[*say >> 6] * (SOUNDS[k].ms < 50 ? 1.0f : k >= SPK_VOWEL && k <= SPK_GLIDE_END ? slow * SPK_CHANT : slow); }      /* bursts keep their speed however slow the speaker */
static COLD void spk_start(speak_t *s, const uint8_t *say, float slow) { memset(s, 0, sizeof *s); s->rs = 1; s->slow = slow; s->now = (mouth_t){450, 1400, 2500, 0, 0, 0, 3000, 1000}; s->say = say; s->len = spk_len(s->say, s->slow); }
static FAST coef_t ring_at(float f, float b) { coef_t q; float r = fm_expf(-3.1415927f * b / SPK_SR); q.c = -r * r; q.b = 2.0f * r * fm_sin_turns(f / SPK_SR + .25f); q.a = 1.0f - q.b - q.c; return q; }
/* the mouth moves once a chunk; one short loop a stage. hz: up to four pitches at once, g: how loud each. Returns 1 while there is more */
static HOT int spk_render(speak_t *s, float *o, const float *hz, const float *g, float breathy)
{
    static const sound_t HUSH = {450, 1400, 2500, 0, 0, 0, 3000, 1000, 120, 40};
    const int end = *s->say == 255; const sound_t *a = end ? &HUSH : &SOUNDS[*s->say & 63], *z = end || s->say[1] == 255 ? &HUSH : &SOUNDS[s->say[1] & 63], *fa = a->f1 ? a : z, *fz = z->f1 ? z : a->f1 ? a : &HUSH; mouth_t m; float left = end ? 1.0f : s->len - s->t, k, nz[SPK_N], x[SPK_N], peak = 0.0f; int i, j;
    /* the next sound begins to shape this one before it ends: half the way at the border */
    { float tr = .001f * (float)(z->tr < a->tr ? a->tr : z->tr), w = !end && left < tr * .5f ? fm_maxf(0.0f, .5f - left / tr) : 0.0f;
#define MIX(q, A, Z) m.q = (float)A->q + ((float)Z->q - (float)A->q) * w;
      MIX(f1, fa, fz) MIX(f2, fa, fz) MIX(f3, fa, fz) m.f1 *= SPK_TRACT; m.f2 *= SPK_TRACT; m.f3 *= SPK_TRACT; m.f1 *= 1.0f + .05f * s->wob; m.f2 *= 1.0f - .03f * s->wob;      /* a held vowel is never quite still */ MIX(av, a, z) MIX(ah, a, z) MIX(af, a, z) m.ff = (float)(a->af > .01f ? a->ff : z->ff); m.fw = (float)(a->af > .01f ? a->fw : z->fw); }
#undef MIX
    k = 1.0f - fm_expf(-(float)SPK_N / SPK_SR / (.001f * (float)a->tr * .3f));
#define GO(q) s->now.q += (m.q - s->now.q) * k;
    GO(f1) GO(f2) GO(f3) GO(av) GO(ah) GO(af) s->now.ff = m.ff; s->now.fw = m.fw;
#undef GO
    for (i = 0; i < SPK_N; i++) { s->rs = s->rs * 1664525u + 1013904223u; nz[i] = (float)(int32_t)s->rs * 0x1p-31f; x[i] = 0.0f; }
    for (j = 0; j < SPK_BUZZ; j++) if (hz[j] > 0.0f && g[j] > 0.0f) { float p = s->p[j], d = hz[j] / SPK_SR * (1.0f + s->jit[j]), v = g[j] * 2.2f * (1.0f + 4.0f * s->jit[j]); for (i = 0; i < SPK_N; i++) { p += d; if (p >= 1.0f) { p -= 1.0f; s->jit[j] = s->jit[j] * .4f + nz[i] * .011f; } if (p < .62f) { float q = p * (1.0f / .62f); x[i] += (2.0f * q - 3.0f * q * q) * v; } } s->p[j] = p; }      /* the folds open slowly and shut at once */
    { float t = s->tilt, p = s->pre, v = 1.9f * s->now.av, h = s->now.ah * .5f + s->now.av * breathy * .35f; for (i = 0; i < SPK_N; i++) { t += (x[i] - t) * SPK_SOFT; x[i] = (t - .72f * p) * v + nz[i] * h; p = t; } s->tilt = t; s->pre = p; }
    { const float F[5] = {4500 * SPK_TRACT, 3450 * SPK_TRACT, s->now.f3, s->now.f2, s->now.f1}, B[5] = {320, 230, 130, 85, s->now.av < .5f ? 110.0f : 65.0f};
      for (j = 0; j < 5; j++) { coef_t q = ring_at(F[j], B[j]); float y1 = s->r[j].y1, y2 = s->r[j].y2, y; for (i = 0; i < SPK_N; i++) { y = q.a * x[i] + q.b * y1 + q.c * y2; y2 = y1; y1 = y; x[i] = y; } s->r[j].y1 = fm_flush(y1); s->r[j].y2 = fm_flush(y2); } }
    { coef_t q = ring_at(s->now.ff, s->now.fw); float n1 = s->n1, n2 = s->n2, y1 = s->h.y1, y2 = s->h.y2, y, c = (1.0f + q.c) * .5f, v = s->now.af * .5f; for (i = 0; i < SPK_N; i++) { y = c * (nz[i] - n2) + q.b * y1 + q.c * y2; n2 = n1; n1 = nz[i]; y2 = y1; y1 = y; o[i] = x[i] * .3f + y * v; peak = fm_maxf(peak, fm_fabsf(o[i])); } s->n1 = n1; s->n2 = n2; s->h.y1 = fm_flush(y1); s->h.y2 = fm_flush(y2); }
    if (!end) { s->t += (float)SPK_N / SPK_SR; if (s->t >= s->len) { s->t -= s->len; s->say++; if (*s->say != 255) s->len = spk_len(s->say, s->slow); } }
    return !end || peak > .001f;
}
