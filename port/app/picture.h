/* The picture: the music's own state, drawn. 240 x 240 in five strips.
 * A ring with the twelve notes round it in fifths. It bulges at the chord's notes, sits level at the rest of the scale,
 * dents where a note is off. A melody note plucks it and the ripple travels. Its recent past flows outward as layers.
 * Kick: pulse. Snare: twist. Hats: sparks. Light: the colours. Busy: how many layers. Drift: how fast it turns. */
enum { PP = 96, PAST = 10, SPARKS = 16 };
typedef struct { float a[PP], rot, tw; } layer_t;
typedef struct { float a, v, s; uint32_t t; uint16_t life; uint8_t two, on; } spark_t;
static struct { float cur[PP], dsp[PP], vel[PP], grain[PP], grain_to[PP], now[PP], phase, open, spin, twist, kick, T, hue, R, sq; layer_t past[PAST]; int head, npast, nsp; spark_t sp[SPARKS]; uint32_t last; uint16_t mid[5], ink, soft, tone[PAST + 2], tone2[PAST + 2], ring, core; float tl, ll, tc, lc; int dark; } pic PLAT_POOL;
#define PCX 120.0f
#define PCY 128.0f

static float pic_mix(float a, float b, float t) { return a + (b - a) * t; }
static uint16_t oklch(float l, float c, float h)             /* colour as the eye orders it: lightness, strength, hue in degrees */
{
    float a = c * fm_cosf(h * .01745329f), b = c * fm_sinf(h * .01745329f), x = l + .3963378f * a + .2158038f * b, y = l - .1055613f * a - .0638542f * b, z = l - .0894842f * a - 1.2914855f * b, v[3]; int i, q[3];
    x = x * x * x; y = y * y * y; z = z * z * z;
    v[0] = 4.0767417f * x - 3.3077116f * y + .2309699f * z; v[1] = -1.2684380f * x + 2.6097574f * y - .3413194f * z; v[2] = -.0041961f * x - .7034186f * y + 1.7076147f * z;
    for (i = 0; i < 3; i++) { float s = v[i] <= .0031308f ? 12.92f * fm_maxf(0.0f, v[i]) : 1.055f * fm_powf(fm_minf(1.0f, v[i]), 1.0f / 2.4f) - .055f; q[i] = (int)(s * 255.0f + .5f); }
    return RGB(q[0], q[1], q[2]);
}
static float pic_at(int n) { return (float)(n * 7 % 12 * 8); }
static void pic_grain(void) { const uint8_t *c = drift_world()->motif.c; for (int i = 0; i < PP; i++) { float v = 0.0f; for (int k = 0; k < 6; k++) v += ((float)c[k] / 6.0f - .4f) * fm_sinf((float)i / PP * 6.2831853f * (float)(k + 2) + (float)c[(k + 1) % 6]) / (float)(k + 2); pic.grain_to[i] = v * .3f; } }
static void pic_world(void) { const world_t *w = drift_world(); pic.open = 0.0f; if (pic.R == 0.0f) { for (int i = 0; i < PP; i++) pic.cur[i] = 1.0f; pic.hue = w->hue; } pic.T = w->time; pic_grain(); }
static void pic_spark(float a, float v, float s, int two, int life) { spark_t *q = &pic.sp[pic.nsp++ % SPARKS]; q->a = a; q->v = v; q->s = s; q->two = (uint8_t)two; q->life = (uint16_t)life; q->t = plat_ms(); q->on = 1; }
static void pic_note(int n, int two) { float c = pic_at(n); for (int i = -11; i <= 11; i++) pic.vel[((int)c + i + PP) % PP] += (two ? -.045f : .06f) * fm_expf(-(float)(i * i) / 24.0f); pic_spark(c / PP, .1f + (float)(n - 50) / 260.0f, two ? 1.8f : 2.6f, two, two ? 2400 : 3200); }
static void pic_hat(void) { static uint32_t r = 7; r = r * 1664525u + 1013904223u; pic_spark((float)(r >> 8) * 0x1p-24f, .3f, 1.0f, 0, 1300); }

static void pic_step(void)               /* everything that moves, once a picture */
{
    static const float DAY[8][6] = {{0,.62f,.08f,.87f,.08f,.42f},{.12f,.74f,.08f,.92f,.04f,.5f},{.3f,.72f,.09f,.91f,.05f,.48f},{.48f,.6f,.11f,.82f,.12f,.38f},{.6f,.36f,.09f,.52f,.11f,.84f},{.75f,.18f,.05f,.32f,.08f,.86f},{.9f,.28f,.07f,.46f,.1f,.88f},{1,.62f,.08f,.87f,.08f,.42f}};
    const world_t *w = drift_world(); const chord_t *c = drift_chord(); uint32_t now = plat_ms(), live = scale_on(); float dt = fm_minf(.1f, (float)(now - pic.last) * .001f), d, go = ui.playing ? 1.0f : .15f, D[6], f, m, L[PP]; int i, n, k, dark, N;
    pic.last = now;
    d = w->time - pic.T; d -= fm_floorf(d + .5f); pic.T += d * fm_minf(1.0f, dt * .12f); if (pic.T < 0.0f) pic.T += 1.0f; if (pic.T >= 1.0f) pic.T -= 1.0f;
    d = (float)w->hue - pic.hue; d -= 360.0f * fm_floorf(d / 360.0f + .5f); pic.hue += d * fm_minf(1.0f, dt * .8f);
    pic.kick *= fm_expf(-dt * 5.0f); pic.twist *= fm_expf(-dt * 1.1f); pic.spin += dt * go * (.002f + .0143f * ui.k[DK_DRIFT]); if (pic.spin >= 1.0f) pic.spin -= 1.0f;
    for (i = 0; i < PP; i++) { float to = 1.0f + pic.grain[i]; pic.grain[i] += (pic.grain_to[i] - pic.grain[i]) * dt * .3f;
        for (n = 0; n < 12; n++) { float q = (float)i - pic_at(n); int on = live >> n & 1u, in = n == c->t[0] || n == c->t[1] || n == c->t[2] || n == c->t[3] || n == c->b % 12; if (q > 48.0f) q -= 96.0f; if (q < -48.0f) q += 96.0f; if (q > 12.0f || q < -12.0f) continue; to += (in && on ? .3f : on ? .03f : -.13f) * fm_expf(-q * q / 14.0f); }
        pic.cur[i] += (to - pic.cur[i]) * fm_minf(1.0f, dt * .9f); }
    for (k = 0; k < 2; k++) {                                /* ripples: a wave running round the ring */
        for (i = 0; i < PP; i++) pic.vel[i] = (pic.vel[i] + (pic.dsp[(i + 1) % PP] + pic.dsp[(i + PP - 1) % PP] - 2.0f * pic.dsp[i]) * .16f - pic.dsp[i] * .006f) * .985f;
        for (i = 0; i < PP; i++) pic.dsp[i] += pic.vel[i] * .5f;
        memcpy(L, pic.dsp, sizeof L); for (i = 0; i < PP; i++) pic.dsp[i] = L[i] * .9f + (L[(i + 1) % PP] + L[(i + PP - 1) % PP]) * .05f; }
    for (i = 0; i < PP; i++) pic.now[i] = fm_maxf(.3f, pic.cur[i] + pic.dsp[i]);
    { static const float OPEN[4] = {.45f, .75f, 1.0f, .2f}; pic.open += (OPEN[drift_turn()] - pic.open) * fm_minf(1.0f, dt * go * 1.1f); }   /* chord by chord, and home again */
    pic.phase += dt * go * (float)w->bpm / 120.0f;
    if (pic.phase >= 1.0f || !pic.npast) { pic.phase -= fm_floorf(pic.phase); pic.head = (pic.head + PAST - 1) % PAST; if (pic.npast < PAST) pic.npast++; memcpy(pic.past[pic.head].a, pic.now, sizeof pic.now); pic.past[pic.head].rot = pic.spin; pic.past[pic.head].tw = pic.twist; }
    /* colours */
    for (i = 0; i < 6 && DAY[i + 1][0] < pic.T; i++) {}
    f = (pic.T - DAY[i][0]) / (DAY[i + 1][0] - DAY[i][0]); for (k = 0; k < 6; k++) D[k] = pic_mix(DAY[i][k], DAY[i + 1][k], f);
    m = (ui.k[DK_MOOD] - .5f) * .16f; dark = D[1] < .5f; pic.tl = D[1] + m; pic.tc = D[2]; pic.ll = fm_minf(.96f, D[3] + m); pic.lc = D[4];
    N = 4 + (int)(ui.k[DK_BUSY] * 6.0f + .5f); if (N > PAST) N = PAST;
    for (i = 0; i <= N; i++) { float u = fm_minf(1.0f, ((float)i + pic.phase) / (float)N), v = fm_maxf(0.0f, u - .22f), g = D[5] + m * .4f, bg = pic_mix(pic.tl, pic.ll, .6f); pic.tone[i] = oklch(pic_mix(g, bg, u), pic_mix(.13f, D[4], u), pic.hue + pic_mix(70.0f, 10.0f, u)); pic.tone2[i] = oklch(pic_mix(g, bg, v), pic_mix(.13f, D[4], v), pic.hue + pic_mix(70.0f, 10.0f, v)); }
    pic.ring = oklch(dark ? .95f : .97f, .07f, pic.hue + 65.0f); pic.core = oklch(pic_mix(D[5] + m * .4f, pic_mix(pic.tl, pic.ll, .6f), .12f), .12f, pic.hue + 63.0f);
    for (k = 0; k < 5; k++) { f = (float)k * .25f; pic.mid[k] = oklch(pic_mix(dark ? .95f : .97f, pic_mix(D[5] + m * .4f, pic_mix(pic.tl, pic.ll, .6f), .12f), f), pic_mix(.07f, .13f, f), pic.hue + 65.0f); }
    pic.ink = pic.tl + pic.ll < 1.2f ? RGB(255, 246, 234) : oklch(.2f, .04f, pic.hue); pic.soft = pic.tl + pic.ll < 1.2f ? oklch(.84f, .05f, pic.hue + 40.0f) : oklch(.36f, .05f, pic.hue);
    pic.dark = pic.tl + pic.ll < 1.2f;
    pic.R = 45.0f * (1.0f + .13f * pic.kick * ui.k[DK_BEAT]);
}

/* ------------------------------------------------------------- shapes --- */
/* The picture is drawn with the colours' bytes in the processor's order, two pixels a word, and turned round for the screen
 * once at the end (pic_done). */
static inline void pic_dab(uint16_t *p, uint16_t c, int a)   /* a of 32 parts c */
{
    uint32_t b = *p, x, y; if (a <= 0) return; if (a >= 32) { *p = c; return; }
    x = (b | b << 16) & 0x07E0F81Fu; y = ((uint32_t)c | (uint32_t)c << 16) & 0x07E0F81Fu; x = (x * (uint32_t)(32 - a) + y * (uint32_t)a) >> 5 & 0x07E0F81Fu; *p = (uint16_t)(x | x >> 16);
}
static void pic_span(int y, float x0, float x1, uint16_t c, int alpha)
{
    uint16_t *row = cv_px + (uint32_t)y * 240u; int a, b, i; const uint32_t cc = (uint32_t)c | (uint32_t)c << 16, half = (cc & 0xF7DEF7DEu) >> 1;
    x0 = fm_maxf(x0, 0.0f); x1 = fm_minf(x1, 240.0f); if (x1 <= x0) return;
    a = (int)x0; b = (int)x1; if (a == b) { if (a < 240) pic_dab(row + a, c, (int)((x1 - x0) * (float)alpha)); return; }
    pic_dab(row + a, c, (int)((1.0f - (x0 - (float)a)) * (float)alpha)); if (b < 240) pic_dab(row + b, c, (int)((x1 - (float)b) * (float)alpha));
    i = a + 1; if (alpha < 32 && alpha != 16 && alpha < 31) { for (; i < b; i++) pic_dab(row + i, c, alpha); return; }
    if ((i & 1) && i < b) { pic_dab(row + i, c, alpha); i++; }
    { uint32_t *w = (uint32_t *)(void *)(row + i), *e = w + ((b - i) >> 1);
      if (alpha == 16) while (w < e) { *w = ((*w & 0xF7DEF7DEu) >> 1) + half; w++; } else while (w < e) *w++ = cc; }
    if (i < b && ((b - i) & 1)) pic_dab(row + b - 1, c, alpha);
}
static void pic_done(int32_t h) { uint32_t *w = (uint32_t *)(void *)cv_px, *e = w + (uint32_t)h * 120u; for (; w < e; w++) *w = (*w & 0x00FF00FFu) << 8 | (*w >> 8 & 0x00FF00FFu); }
static void pic_poly(const float (*p)[2], int n, float top, int h, uint16_t c, int alpha)
{
    static float x[48][16]; static uint8_t cnt[48]; int i, j, y, y0, y1, lo = h, hi = 0;
    for (y = 0; y < h; y++) cnt[y] = 0;
    for (i = 0, j = n - 1; i < n; j = i++) {                 /* each edge marks only the rows it crosses */
        const float *a = p[i], *b = p[j]; float dx, v, s; if (a[1] > b[1]) { const float *t = a; a = b; b = t; }
        s = a[1] - top - .5f; y0 = s <= 0.0f ? 0 : (int)s + ((float)(int)s < s); s = b[1] - top - .5f; if (s <= 0.0f) continue; y1 = (int)s + ((float)(int)s < s); if (y1 > h) y1 = h; if (y0 >= y1) continue;
        dx = (b[0] - a[0]) / (b[1] - a[1]); v = a[0] + (top + (float)y0 + .5f - a[1]) * dx; if (y0 < lo) lo = y0; if (y1 > hi) hi = y1;
        for (y = y0; y < y1; y++, v += dx) if (cnt[y] < 16) { int q = cnt[y]++; float *r = x[y]; for (; q > 0 && r[q - 1] > v; q--) r[q] = r[q - 1]; r[q] = v; }
    }
    for (y = lo; y < hi; y++) for (i = 0; i + 1 < cnt[y]; i += 2) pic_span(y, x[y][i], x[y][i + 1], c, alpha);
}
static void pic_dot(float x, float y, float r, float top, int h, uint16_t c, int alpha) { int i, y0 = (int)fm_maxf(0.0f, y - r - top), y1 = (int)fm_minf((float)h, y + r - top + 1.0f); if (x + r < 0.0f || x - r > 240.0f) return; for (i = y0; i < y1; i++) { float q = top + (float)i + .5f - y, z = r * r - q * q; if (z > 0.0f) { z = fm_sqrtf(z); pic_span(i, x - z, x + z, c, alpha); } } }
static void pic_line(float x0, float y0, float x1, float y1, float wd, float top, int h, uint16_t c) { float dx = x1 - x0, dy = y1 - y0, n = dx * dx + dy * dy, p[4][2]; if (n < .01f) return; n = wd * .5f * fm_rsqrtf(n); dx *= n; dy *= n; p[0][0] = x0 - dy; p[0][1] = y0 + dx; p[1][0] = x1 - dy; p[1][1] = y1 + dx; p[2][0] = x1 + dy; p[2][1] = y1 - dx; p[3][0] = x0 + dy; p[3][1] = y0 - dx; pic_poly((const float (*)[2])p, 4, top, h, c, 32); }
static void pic_pt(float *p, float turn, float r, float cx) { p[0] = cx + fm_sinf(turn * 6.2831853f) * r; p[1] = PCY - fm_cosf(turn * 6.2831853f) * r; }
static int pic_out(float (*p)[2], const float *a, float r, float rot, float cx, int step)
{
    float t = rot * 6.2831853f, d = 6.2831853f * (float)step / PP, sn = fm_sinf(t), cs = fm_cosf(t), ds = fm_sinf(d), dc = fm_cosf(d), q; int n = 0;
    for (int i = 0; i < PP; i += step) { p[n][0] = cx + sn * r * a[i]; p[n++][1] = PCY - cs * r * a[i]; q = sn * dc + cs * ds; cs = cs * dc - sn * ds; sn = q; }   /* turning a hand, not working out each angle */
    return n;
}

/* The centre is geometry: 3 to 8 sides, one of four figures, a pair for each kind of world. The music moves its corners. */
static int pic_gon(float (*p)[2], const float *a, float r, float rot, float cx, int s, float star)
{
    int i, n = star > 0.0f ? 2 * s : s; for (i = 0; i < n; i++) { float t = (float)i / (float)n; pic_pt(p[i], t + rot, r * pic_mix(1.0f, a[i * PP / n], .5f) * (star > 0.0f && (i & 1) ? star : 1.0f), cx); } return n;
}
static void pic_tri(const float *a, const float *b, const float *c, float top, int h)   /* one cut face, lit from the upper left */
{
    float t[3][2] = {{a[0], a[1]}, {b[0], b[1]}, {c[0], c[1]}}, x = (a[0] + b[0] + c[0]) / 3.0f - PCX, y = (a[1] + b[1] + c[1]) / 3.0f - PCY, q = (x * .6f + y * .8f) * fm_rsqrtf(x * x + y * y + .01f);
    pic_poly((const float (*)[2])t, 3, top, h, pic.mid[(int)(2.5f + 2.3f * q)], 32);
}
static int pic_sides(int kind) { return 3 + kind * 5 % 6; }
static int pic_figure(int kind) { return (kind + kind / 7) % 4; }
/* It unfolds: panels hinged on the sides swing out a little further with each chord and close again as the round comes home.
 * A hinge seen from above: folded in -1, on edge 0, flat out 1. */
static float pic_hinge(float open, float late) { float f = fm_clampf(open * 1.7f - .7f * late, 0.0f, 1.0f); return -fm_cosf(3.1415927f * f * f * (3.0f - 2.0f * f)); }
static uint16_t pic_face(float c, int odd) { return pic.mid[c < 0.0f ? (c < -.5f ? 2 : 3) : c < .35f ? 4 : c < .8f ? 2 - odd : 1 - odd]; }   /* the back, on edge, the front */
static void pic_quad(const float *a, const float *b, const float *c, const float *d, float top, int h, uint16_t col, int alpha) { float t[4][2] = {{a[0], a[1]}, {b[0], b[1]}, {c[0], c[1]}, {d[0], d[1]}}; pic_poly((const float (*)[2])t, 4, top, h, col, alpha); }
static void pic_centre(int kind, int solid, float top, int h)   /* solid: filled layers behind, so the middle needs a shade of its own */
{
    float v[8][2], t[8][2], ap[8][2], o[2] = {PCX, PCY}, R = pic.R, open = fm_clampf(pic.open + .1f * pic.kick, 0.0f, 1.0f); int S = pic_sides(kind), fig = pic_figure(kind), i, j, k;
    pic_gon(v, pic.now, R * (fig == 3 ? .6f : .74f), 2.0f * pic.spin - pic.twist * .3f, PCX, S, 0.0f);
    if (fig == 2) for (i = 0; i < S; i++) pic_tri(v[i], v[(i + 1) % S], o, top, h); else pic_poly((const float (*)[2])v, S, top, h, pic.mid[fig == 3 ? 3 : solid ? 2 : 4], 32);
    for (i = 0; i < S; i++) {
        const float *a = v[i], *b = v[k = (i + 1) % S]; float mx = (a[0] + b[0]) * .5f, my = (a[1] + b[1]) * .5f, nx = b[1] - a[1], ny = a[0] - b[0], q = fm_rsqrtf(nx * nx + ny * ny + .01f), c = pic_hinge(open, (float)i / (float)S), c2 = pic_hinge(open * 1.25f - .25f, (float)i / (float)S), e;
        nx *= q; ny *= q; if (nx * (mx - PCX) + ny * (my - PCY) < 0.0f) { nx = -nx; ny = -ny; }
        ap[i][0] = mx + nx * R * .72f * c; ap[i][1] = my + ny * R * .72f * c;
        switch (fig) {
        case 0: { float f[3][2] = {{a[0], a[1]}, {b[0], b[1]}, {ap[i][0], ap[i][1]}}; pic_poly((const float (*)[2])f, 3, top, h, pic_face(c, i & 1), 32); break; }          /* triangles: a star opens */
        case 1: { float p[4][2]; e = R * .42f * c; p[0][0] = pic_mix(a[0], b[0], .1f) + nx * e; p[0][1] = pic_mix(a[1], b[1], .1f) + ny * e; p[1][0] = pic_mix(a[0], b[0], .9f) + nx * e; p[1][1] = pic_mix(a[1], b[1], .9f) + ny * e;   /* a paper strip: two folds */
            e = R * .5f * c2; p[2][0] = pic_mix(a[0], b[0], .7f) + nx * (R * .42f * c + e); p[2][1] = pic_mix(a[1], b[1], .7f) + ny * (R * .42f * c + e); p[3][0] = pic_mix(a[0], b[0], .3f) + nx * (R * .42f * c + e); p[3][1] = pic_mix(a[1], b[1], .3f) + ny * (R * .42f * c + e);
            pic_quad(a, b, p[1], p[0], top, h, pic_face(c, i & 1), 32); pic_quad(p[0], p[1], p[2], p[3], top, h, pic_face(c2, !(i & 1)), 32); break; }
        case 2: { float m[2] = {mx, my}; if (c < 0.0f) { float f[3][2] = {{a[0], a[1]}, {b[0], b[1]}, {ap[i][0], ap[i][1]}}; pic_poly((const float (*)[2])f, 3, top, h, pic_face(c, i & 1), 16); } else { pic_tri(a, m, ap[i], top, h); pic_tri(m, b, ap[i], top, h); } break; }   /* cut faces */
        default: for (j = 0; j < S; j++) { e = -((v[j][0] - mx) * nx + (v[j][1] - my) * ny); t[j][0] = v[j][0] + nx * e * (1.0f + c); t[j][1] = v[j][1] + ny * e * (1.0f + c); }                       /* the whole shape again, over each side: a solid laid flat */
            pic_poly((const float (*)[2])t, S, top, h, pic_face(c, i & 1), 16); for (j = 0; j < S; j++) pic_line(t[j][0], t[j][1], t[(j + 1) % S][0], t[(j + 1) % S][1], 1.4f, top, h, pic.mid[0]);
        }
        (void)k;
    }
    if (fig == 0 || fig == 2) for (i = 0; i < S; i++) {      /* then the corners between them */
        const float *l = ap[(i + S - 1) % S], *r = ap[i], *a = v[i]; float c = pic_hinge(open * 1.6f - .6f, (float)i / (float)S), x[2], y[2], z[2], dx = a[0] - PCX, dy = a[1] - PCY, q = R * .62f * fm_rsqrtf(dx * dx + dy * dy + .01f); if (c < 0.0f) continue;
        x[0] = (a[0] + l[0]) * .5f; x[1] = (a[1] + l[1]) * .5f; y[0] = (a[0] + r[0]) * .5f; y[1] = (a[1] + r[1]) * .5f; z[0] = a[0] + dx * q * c; z[1] = a[1] + dy * q * c; pic_quad(a, x, z, y, top, h, pic_face(c, 1), 32); }
    if (fig != 2) { k = pic_gon(t, pic.now, R * (.26f + .1f * pic.kick), -2.0f * pic.spin, PCX, S, 0.0f); pic_poly((const float (*)[2])t, k, top, h, pic.mid[0], 32); }
}
/* The tape shows too: as Light goes down the lines wander sideways, and now and then a band of bad tracking climbs the picture. */
static void pic_tape(int32_t y, int32_t h)
{
    float worn = fm_clampf(1.15f - 1.6f * ui.k[DK_MOOD], 0.0f, 1.0f), t = (float)(plat_ms() % 600000u) * .001f, band = 270.0f - (t - 11.0f * fm_floorf(t / 11.0f)) * 60.0f; static uint32_t r = 5; int i, j; if (worn <= 0.0f) return;
    for (i = 0; i < h; i++) { float q = (float)(y + i), b = q - band, s = worn * (1.6f * fm_sinf(q * .045f + t * 1.9f) + .9f * fm_sinf(q * .21f - t * 5.3f)); uint16_t *w = cv_px + i * 240; int d;
        if (b > 0.0f && b < 16.0f) { r = r * 1664525u + 1013904223u; s += worn * (5.0f + (float)(r >> 29)); }
        d = (int)(s + (s < 0.0f ? -.5f : .5f)); if (!d) continue;
        if (d > 0) { for (j = 239; j >= d; j--) w[j] = w[j - d]; for (; j >= 0; j--) w[j] = w[d]; } else { for (j = 0; j < 240 + d; j++) w[j] = w[j - d]; for (; j < 240; j++) w[j] = w[239 + d]; } }
}
static float turns_(float x) { return x - fm_floorf(x); }
static void pic_strip(int32_t y, int32_t h)
{
    static float p[PP][2]; const world_t *w = drift_world(); float top = (float)y, R = pic.R, star = pic_figure(w->kind) == 1 ? .72f : 0.0f; int LN, look = drift_look(w->kind, &LN), S = pic_sides(w->kind), i, j, n, N = 4 + (int)(ui.k[DK_BUSY] * 6.0f + .5f); uint32_t now = plat_ms();
    for (i = 0; i < h; i++) { float t = (top + (float)i) / 240.0f; static uint32_t cc; uint32_t *row = (uint32_t *)(void *)(cv_px + i * 240); if (!(i & 1)) { cc = oklch(pic_mix(pic.tl, pic.ll, t), pic_mix(pic.tc, pic.lc, t), pic.hue + 48.0f * t); cc |= cc << 16; } for (j = 0; j < 120; j++) row[j] = cc; }
    if (N > PAST) N = PAST;
    for (j = (N < pic.npast ? N : pic.npast) - 1; j >= 0; j--) {
        const layer_t *q = &pic.past[(pic.head + j) % PAST]; float u = fm_minf(1.0f, ((float)j + pic.phase) / (float)N), g = (float)j + pic.phase, rr = R * (1.12f + g * (look == LOOK_LINES ? .34f : .44f)), rot = q->rot + q->tw * u; uint16_t c = pic.tone[j];
        switch (look) {
        case LOOK_LINES: n = pic_gon(p, q->a, rr, 2.0f * q->rot + (float)j * .035f + q->tw * u, PCX, S, star); for (i = 0; i < n; i++) pic_line(p[i][0], p[i][1], p[(i + 1) % n][0], p[(i + 1) % n][1], 1.0f + 2.0f * (1.0f - u), top, h, c); break;
        case LOOK_GRASS: for (i = 0; i < PP; i += LN) { float t = (float)i / PP + rot + (float)(j % 2) * .005f, r0 = rr * q->a[i], a[2], b[2]; pic_pt(a, t, r0, PCX); pic_pt(b, t + .025f + pic.twist * .3f, r0 * 1.32f, PCX); pic_line(a[0], a[1], b[0], b[1], 1.6f, top, h, c); } break;
        case LOOK_BARS: for (i = 0; i < 24; i++) { float v = q->a[i * 4], t = (float)i / 24.0f + (j % 2 ? pic.spin : -pic.spin), r1 = rr + R * .36f * fm_maxf(.08f, (v - .72f) * 1.5f), wd = .38f / 24.0f; pic_pt(p[0], t - wd, rr, PCX); pic_pt(p[1], t + wd, rr, PCX); pic_pt(p[2], t + wd, r1, PCX); pic_pt(p[3], t - wd, r1, PCX); pic_poly((const float (*)[2])p, 4, top, h, c, 32); } break;
        case LOOK_BEADS: for (i = 0; i < LN; i++) { float v = q->a[i * PP / LN], a[2]; pic_pt(a, ((float)i + (float)(j % 2) * .5f) / (float)LN + rot, rr * pic_mix(1.0f, v, .6f), PCX); pic_dot(a[0], a[1], fm_maxf(.8f, R * 4.2f / (float)LN * (v - .45f) * (1.0f + u * .8f)), top, h, c, 32); } break;
        case LOOK_FACETS: n = pic_out(p, q->a, rr, rot + (float)j * .003f, PCX, PP / LN); pic_poly((const float (*)[2])p, n, top, h, c, 32); for (i = 0; i < n; i++) pic_line(p[i][0], p[i][1], p[(i + 1) % n][0], p[(i + 1) % n][1], 1.2f, top, h, pic.tone2[j]); break;
        case LOOK_POOLS: { int k; for (k = 0; k < (LN > 1 ? 2 : 1); k++) { float sd = k ? 1.0f : -1.0f, a[2]; a[0] = PCX + sd * R * .16f * (float)LN * (1.0f + u); n = pic_gon(p, q->a, rr * .92f, k ? 2.0f * q->rot : .5f - 2.0f * q->rot, LN > 1 ? a[0] : PCX, S, 0.0f); pic_poly((const float (*)[2])p, n, top, h, k ? c : pic.tone[j + 1 > N ? N : j + 1], 16); } break; }
        case LOOK_DASHES: for (i = 0; i < 32; i++) { float a[2], b[2]; if ((i + j * LN) % 8 > 4) continue; pic_pt(a, (float)i / 32.0f + (j % 2 ? rot : -rot), rr * q->a[i * 3], PCX); pic_pt(b, (float)(i + 1) / 32.0f + (j % 2 ? rot : -rot), rr * q->a[(i + 1) % 32 * 3], PCX); pic_line(a[0], a[1], b[0], b[1], 1.2f + 2.4f * (1.0f - u), top, h, c); } break;
        case LOOK_FLAKES: for (i = 0; i < LN; i++) { float a[2]; pic_pt(a, turns_((float)(i + j * 5) * .618034f + rot), rr * (.8f + .5f * turns_((float)(i * 7 + j) * .618034f)), PCX); pic_dot(a[0], a[1] + u * u * 40.0f, (1.0f - u * .6f) * (1.4f + 2.2f * (q->a[i * PP / LN] - .4f)), top, h, c, 32); } break;
        case LOOK_TWIGS: for (i = 0; i < LN; i++) { float t = (float)i / (float)LN + rot + (float)j * .031f, l = R * .2f * q->a[i * PP / LN], a[2], b[2]; int k; pic_pt(a, t, rr, PCX); pic_pt(b, t, rr + l, PCX); pic_line(a[0], a[1], b[0], b[1], 2.4f * (1.0f - u) + .8f, top, h, c); for (k = -1; k < 2; k += 2) { float e[2]; pic_pt(e, t + (float)k * (.018f + pic.twist * .1f), rr + l * 2.1f, PCX); pic_line(b[0], b[1], e[0], e[1], 1.4f, top, h, c); } } break;
        case LOOK_ORBITS: { float r0 = R * (1.35f + .42f * (float)j), a[2], v; for (i = 0; i < 48; i += LN > 2 ? 2 : 1) { float b[2]; pic_pt(a, (float)i / 48.0f, r0, PCX); pic_pt(b, (float)(i + 1) / 48.0f, r0, PCX); pic_line(a[0], a[1], b[0], b[1], 1.0f, top, h, c); }
            for (i = 0; i < 1 + (j + LN) % 3; i++) { v = turns_((float)(now % 600000u) / (9000.0f + 5200.0f * (float)j) + (float)i * .382f + (float)j * .618f); pic_pt(a, v, r0, PCX); pic_dot(a[0], a[1], R * (.06f + .13f * q->a[(int)(v * 95.0f)] * (1.0f - u * .5f)), top, h, pic.tone[0], 32); } break; }
        case LOOK_SUNFLOWER: if (j == 0) for (i = 0; i < LN; i++) { float g0 = ((float)i + pic.phase) / (float)LN, a[2], r0 = R * (1.1f + 2.1f * fm_sqrtf(g0)); int at = (int)(turns_((float)i * .381966f) * 95.0f), k = (int)(g0 * (float)N); pic_pt(a, turns_((float)i * .381966f + pic.spin), r0, PCX); pic_dot(a[0], a[1], (1.2f + 5.2f * g0) * fm_maxf(.3f, pic.now[at] - .3f), top, h, pic.tone[k > N ? N : k], 32); } break;
        default: n = pic_gon(p, q->a, rr * 1.1f, 2.0f * q->rot + (float)j * .035f + q->tw * u, PCX, S, star); pic_poly((const float (*)[2])p, n, top, h, c, 32);
        }
    }
    pic_centre(w->kind, look == LOOK_FACETS || look == LOOK_POOLS || look == LOOK_BLOB, top, h);
    for (i = 0; i < SPARKS; i++) { spark_t *q = &pic.sp[i]; float a, b[2], f; if (!q->on) continue; a = (float)(now - q->t) / (float)q->life; if (a >= 1.0f) { q->on = 0; continue; } f = fm_minf(1.0f, a * 16.0f) * (1.0f - a) * fm_sqrtf(1.0f - a); pic_pt(b, q->a + pic.spin + a * .056f, R * (1.15f + a * 9.0f * q->v), PCX); pic_dot(b[0], b[1], q->s * (1.0f + a), top, h, q->two ? oklch(.95f, .07f, pic.hue + 200.0f) : pic.ring, (int)(f * 32.0f)); }
}
