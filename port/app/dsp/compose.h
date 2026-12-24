/* What to play. A numbered world must always be the same one, so the order of the rnd() calls matters: test/notes.js
 * checks it. After a change on purpose: node test/notes.js --keep. */
#ifndef LOG
#define LOG(...) ((void)0)
#endif

/* -------------------------------------------------------------- chance --- */
static uint32_t r32(void)
{
    uint32_t t = D.rs += 0x6D2B79F5u;
    t = (t ^ t >> 15) * (1u | t);
    t ^= t + (t ^ t >> 7) * (61u | t);
    return t ^ t >> 14;
}
static float rnd(void) { return (float)(r32() >> 8) * 0x1p-24f; }
static __attribute__((noinline)) uint32_t hi32(uint32_t a, uint32_t b) { return (uint32_t)((uint64_t)a * b >> 32); }   /* on its own: the FM-1 can spoil a register when a long multiply sits beside a load */
static uint32_t below(uint32_t n) { return hi32(r32(), n); }   /* floor(rnd() * n), exactly */
static float rnf(void) { D.rf = D.rf * 1664525u + 1013904223u; return (float)(D.rf >> 8) * 0x1p-24f; }
static int from(const list_t *l) { return l->x[below(l->n)]; }

static void say(int t, int a, int b)
{
    uint32_t w = D.sayw;
    if (w - D.sayr >= SAYS) return;
    D.says[w % SAYS] = (say_t){(uint8_t)t, (uint8_t)a, (uint8_t)b};
    BARRIER(); D.sayw = w + 1u;
}

/* --------------------------------------------------------------- scale --- */
static int in_off(int pc) { for (int i = 0; i < D.w.noff; i++) if (D.w.off[i] == pc) return 1; return 0; }
static uint32_t scale_mask(void) { uint32_t m = 0; for (int i = 0; i < 7; i++) m |= 1u << ((MODE[D.w.mode].s[i] + D.w.root) % 12); return m; }
static uint32_t live_mask(void) { uint32_t m = scale_mask(); for (int i = 0; i < D.w.noff; i++) m &= ~(1u << D.w.off[i]); return m; }
static int deg(int d) { return D.w.root + MODE[D.w.mode].s[d % 7] + 12 * (d / 7); }
static int zone0(void) { float m = D.k[DK_MOOD]; return (m >= .18f) + (m >= .38f) + (m >= .55f) + (m >= .72f); }
static int has(const uint8_t *t, int pc) { return t[0] == pc || t[1] == pc || t[2] == pc || t[3] == pc; }
static int chorus_now(void) { return D.w.song && D.cycle % 4 > 1; }
static const uint8_t *chords(void) { return chorus_now() ? D.w.chorus : D.w.prog; }
static void tidy_off(int most)           /* after a change of scale: forget notes that left it */
{
    uint32_t sc = scale_mask(); int n = 0;
    for (int i = 0; i < D.w.noff; i++) if ((sc >> D.w.off[i] & 1u) && D.w.off[i] != D.w.root) D.w.off[n++] = D.w.off[i];
    D.w.noff = (uint8_t)imin(n, most);
}

static chord_t chord(int d)
{
    static const uint8_t FILL[7] = {0, 4, 5, 2, 1, 6, 3};
    chord_t c; int b = deg(d), t[4], n = 0, i, j;
    for (i = 0; i < 4; i++) t[i] = deg(d + 2 + 2 * i);
    if (t[3] - b != 14) t[3] = b + 12;                       /* no flat ninths */
    c.minor = t[0] - b == 3; c.maj = t[2] - b == 11;
    for (i = 0; i < 4; i++) { int pc = t[i] % 12; if (in_off(pc)) continue; for (j = 0; j < n && c.t[j] != pc; j++) {} if (j == n) c.t[n++] = (uint8_t)pc; }
    for (i = 0; i < 7; i++) {                                /* muted notes give way to the friendliest ones still on */
        int x = FILL[i], z = deg(d + x), pc = z % 12;
        if (n >= 4 || in_off(pc)) continue;
        for (j = 0; j < n && c.t[j] != pc; j++) {}
        if (j == n && !(x == 1 && z - b == 1)) c.t[n++] = (uint8_t)pc;
    }
    while (n < 4) c.t[n++] = D.w.root;
    c.b = D.w.root;
    for (i = 0; i < 5; i += 2) if (!in_off(deg(d + i) % 12)) { c.b = (uint8_t)deg(d + i); break; }
    return c;
}

static void voicing(const chord_t *ch, uint8_t *best)       /* every octave placement: keep the smoothest, least clashing */
{
    uint8_t opt[4][3]; int no[4], i, j, bc = 1 << 30, x[4], prev[4];
    for (i = 0; i < 4; i++) { prev[i] = D.voiced ? D.vc[i] : (int[]){55, 60, 64, 69}[i]; no[i] = 0; for (j = 50; j <= 74; j++) if (j % 12 == ch->t[i]) opt[i][no[i]++] = (uint8_t)j; }
    for (x[0] = 0; x[0] < no[0]; x[0]++) for (x[1] = 0; x[1] < no[1]; x[1]++) for (x[2] = 0; x[2] < no[2]; x[2]++) for (x[3] = 0; x[3] < no[3]; x[3]++) {
        int v[4], cost = 0;
        for (i = 0; i < 4; i++) { int z = opt[i][x[i]]; for (j = i; j > 0 && v[j - 1] > z; j--) v[j] = v[j - 1]; v[j] = z; }
        for (i = 0; i < 4; i++) { cost += iabs(v[i] - prev[i]); for (j = i + 1; j < 4; j++) { int z = v[j] - v[i]; cost += z == 0 ? 20 : z == 1 ? 9 : z == 13 ? 14 : 0; } }
        if (v[1] - v[0] < 4) cost += 5;
        if (v[3] < 64) cost += 5;
        if (v[0] > 60) cost += 6;
        if (cost < bc) { bc = cost; for (i = 0; i < 4; i++) best[i] = (uint8_t)v[i]; }
    }
}
static int low(int b) { b = 36 + b % 12; return b > 43 ? b - 12 : b; }

/* -------------------------------------------------------------- worlds --- */
static motif_t motif(void)
{
    motif_t m; int p, i;
    m.r = (uint8_t)below(RHY_N); p = 1 + (int)below(3);
    for (;;) {                                               /* a tune, not a drone */
        uint32_t all = 0, first = 0;
        for (i = 0; i < 6; i++) { p = iclamp(p + (int)below(5) - 2, 0, 6); m.c[i] = (uint8_t)p; all |= 1u << p; if (i < 3) first |= 1u << p; }
        if (__builtin_popcount(all) >= 4 && __builtin_popcount(first) >= 3) break;
    }
    m.rest = (uint8_t)below(4); m.oct = rnd() < .3f ? 12 : 0;
    return m;
}
static void gaps(world_t *w)             /* a scale with gaps: the notes a kind of world leaves out */
{
    const int8_t *g = GAPS[KIND[w->kind].sc][w->mode == MODE_AEOLIAN || w->mode == MODE_DORIAN]; w->noff = 0;
    for (int i = 0; i < 2; i++) if (g[i] >= 0) w->off[w->noff++] = (uint8_t)((w->root + MODE[w->mode].s[g[i]]) % 12);
}
static void drumtone(world_t *w)
{
    static const uint8_t K[8] = {KICK_ROUND, KICK_MUTED, KICK_MUTED, KICK_THUMP, KICK_THUMP, KICK_THUD, KICK_HEART, KICK_BOX};
    w->kick = K[below(8)]; w->tune = .84f + rnd() * .36f; w->ring = .55f + rnd() * .75f;
}
static void make(world_t *w, int kind)
{
    static const int8_t STEP[4] = {-1, 0, 0, 1};
    const kind_t *K = &KIND[kind]; int i, n; int8_t c[10];
    memset(w, 0, sizeof *w);
    for (i = 0; i < 7; i++) D.recent[i] = D.recent[i + 1]; D.recent[7] = (int8_t)kind;
    w->kind = (uint8_t)kind;
    w->mode = BRIGHT[iclamp(zone0() + STEP[below(4)] + K->mo, 0, 4)]; w->keys = (int8_t)from(&K->keys); w->bar = K->bar[below(K->nbar)];
    w->art = below(1000000000u); w->time = rnd(); w->hue = (uint16_t)below(360);
    w->root = (uint8_t)below(12); memcpy(w->prog, MODE[w->mode].p[below(MODE[w->mode].np)], 4);
    w->bpm = (uint8_t)(lerp(K->bpm0, K->bpm1, rnd()) + .5f); w->swing = .51f + rnd() * K->sw;
    for (i = n = 0; i < K->two.n; i++) if (K->two.x[i] != w->keys) c[n++] = K->two.x[i];
    w->two = c[below((uint32_t)n)]; w->pad = (int8_t)from(&K->pad); w->drone = (int8_t)from(&K->drone); w->bass = (int8_t)from(&K->bass); w->style = (int8_t)from(&K->style);
    w->texture = (int8_t)from(&K->texture); w->kit = (int8_t)from(&K->kit);
    w->groove = (int8_t)(w->bar == 12 ? (below(2) ? GRV_SLOW_SWAY : GRV_WALTZ) : from(&K->groove));
    w->motif = motif(); w->fig = (uint8_t)below(3); w->haze = K->haze + (rnd() - .5f) * .3f; gaps(w);
}
static void dress(world_t *w)            /* dirt, worn players and song form */
{
    static const uint8_t SIX[3] = {GRV_LILTING_KICK, GRV_SWAYING_CLAPS, GRV_ROLLING_HANDS}, KT[3] = {KIT_SOFT, KIT_BRUSH, KIT_HAND};
    static const float ODDS[3] = {.2f, .2f, .2f}, HOW[5] = {1.0f, .9f, .7f, .6f, 1.1f};
    const kind_t *K = &KIND[w->kind]; float x, y, h; int i;
    { const list_t *W[3] = {&K->wkeys, &K->wtwo, &K->wpad}; int8_t *slot[3] = {&w->keys, &w->two, &w->pad};
      for (i = 0; i < 3; i++) { int z; x = rnd(); z = from(W[i]); if (x < ODDS[i] && (i != 1 || w->two >= 0)) *slot[i] = (int8_t)z; } }
    if (w->two == w->keys) w->two = -1;
    w->dirt = (uint8_t)below(3); w->wear = fclamp(K->grit * (.3f + rnd()), 0.0f, .8f);
    for (i = 0; i < 5; i++) w->grit[i] = fclamp(K->grit * (.7f + rnd() * 1.4f), 0.0f, 1.0f) * HOW[i];
    w->song = rnd() < K->song; memcpy(w->chorus, MODE[w->mode].c[below(MODE[w->mode].nc)], 4); w->hook = motif();
    x = rnd();
    if (x < K->pipes) {
        if (x < K->pipes * .4f && (w->style == STY_MELODY || w->style == STY_CHORDS)) { w->keys = KEY_PANPIPE; w->style = STY_RIFF; if (w->two == KEY_TAPE_FLUTE) w->two = -1; }
        else w->two = KEY_PANPIPE;
    }
    y = rnd(); i = w->bar == 12 ? SIX[below(3)] : from(&K->perc);
    { int k2 = KT[below(3)]; if (y < K->perc_odds) { w->groove = (int8_t)i; w->kit = (int8_t)k2; } }
    drumtone(w);
    h = rnd(); y = rnd(); w->harm = h < .25f ? 0.0f : .35f + .65f * y;
    w->line = (uint8_t)below(LINE_N);
}
static void roll(world_t *w, int kind, int num)
{
    uint32_t keep; int i, n;
    if (kind < 0) { int8_t c[KIND_N]; for (i = n = 0; i < KIND_N; i++) { int k, no = D.recent[7] >= 0 && D.recent[7] / 7 == i / 7; for (k = 0; k < 8; k++) no |= D.recent[k] == i; if (!no) c[n++] = (int8_t)i; } kind = c[below((uint32_t)n)]; num = 0; }
    if (!num) num = 1 + (int)below(999);
    keep = r32(); D.rs = (uint32_t)(kind + 1) * 100003u + (uint32_t)num * 7919u; for (i = 0; i < 4; i++) r32();
    make(w, kind); dress(w); w->num = (uint16_t)num; D.rs = keep;
}

/* ---------------------------------------------- a beat is a set of hits --- */
static int at_hit(const beat_t *m, int i, int st) { for (int k = 0; k < m->n; k++) if (m->h[k].i == i && m->h[k].st == st) return k; return -1; }
static void put(beat_t *m, hit_t h) { int k = at_hit(m, h.i, h.st); if (k >= 0) m->h[k] = h; else if (m->n < HITS) m->h[m->n++] = h; }
static void drop(beat_t *m, int k) { for (m->n--; k < m->n; k++) m->h[k] = m->h[k + 1]; }
static void hits(beat_t *m, int g) { m->n = GRV[g].n; memcpy(m->h, GRV[g].h, m->n * sizeof(hit_t)); }
static void vary(beat_t *o)              /* move, add or drop a quiet hit; the backbone is left alone */
{
    int bar = D.w.bar, n;
    if (!o->n) return;
    for (n = 1 + (int)below(3); n > 0; n--) {
        int8_t soft[HITS]; int ns = 0, i, k = -1; float x;
        for (i = 0; i < o->n; i++) if (o->h[i].th > .32f && o->h[i].st > 0) soft[ns++] = (int8_t)i;
        x = rnd(); if (ns) k = soft[below((uint32_t)ns)];
        if (k >= 0 && x < .4f) { hit_t h = o->h[k]; int st = (h.st + (rnd() < .5f ? 1 : bar - 1)) % bar; if (st && at_hit(o, h.i, st) < 0) { drop(o, k); h.st = (uint8_t)st; h.v *= .9f; put(o, h); } }
        else if (k >= 0 && x < .6f) drop(o, k);
        else { hit_t h; h.i = o->h[below(o->n)].i; h.st = (uint8_t)(1 + (int)below((uint32_t)bar - 1u));
            if (at_hit(o, h.i, h.st) < 0 && !(h.i == 0 && at_hit(o, 1, h.st) >= 0)) { h.v = h.i == 0 ? .4f : .25f; h.th = .3f + rnd() * .35f; put(o, h); } }
    }
}
static void shift_beat(void)             /* once a bar, go a quarter of the way to where the beat is heading */
{
    beat_t *a = &D.pat; const beat_t *b = &D.goal; struct { uint8_t i, st; } d[HITS * 2]; int nd = 0, i, n;
    for (i = 0; i < a->n; i++) { int k = at_hit(b, a->h[i].i, a->h[i].st); if (k < 0 || b->h[k].v != a->h[i].v || b->h[k].th != a->h[i].th) { d[nd].i = a->h[i].i; d[nd++].st = a->h[i].st; } }
    for (i = 0; i < b->n; i++) if (at_hit(a, b->h[i].i, b->h[i].st) < 0) { d[nd].i = b->h[i].i; d[nd++].st = b->h[i].st; }
    for (n = (nd + 3) / 4; n > 0; n--) {
        int x = (int)below((uint32_t)nd), k = at_hit(b, d[x].i, d[x].st);
        if (k >= 0) put(a, b->h[k]); else drop(a, at_hit(a, d[x].i, d[x].st));
        for (nd--; x < nd; x++) d[x] = d[x + 1];
    }
}
static void set_groove(int g)
{
    if (g < 0 || g >= GRV_N || (g >= GRV_SWAY) != (D.w.bar == 12)) return;
    D.w.groove = (int8_t)g; D.w.lock = 1; hits(&D.pat, g); hits(&D.goal, g); D.beat = D.beat_to = 1.0f; D.fresh = 0; say(SAY_SCALE, 0, 0);
}

/* -------------------------------------------------------- how it moves --- */
static void plan(void)                   /* how many times round before things evolve: about a minute mid-knob */
{
    float secs = 170.0f * fm_powf(26.0f / 170.0f, D.k[DK_DRIFT]), cyc = 4.0f * (float)D.w.bar * 30.0f / (float)D.w.bpm;
    D.cycles = imax(1, (int)(secs / cyc + .5f));
    if (D.w.song) D.cycles = D.cycles > 5 ? 8 : 4;           /* verse verse chorus chorus, then things may change */
}
static void set_drone(void)
{
    const patch_t *m = &DRN[D.w.drone]; int i, fifth = in_off((D.w.root + 7) % 12);
    for (i = 0; i < NDRONE; i++) if (D.v[V_DRONE + i].on) v_stop(&D.v[V_DRONE + i]);
    D.home = low(D.w.root);
    if (!m->plucked) for (i = 0; i < m->nshape; i++) { int o = (int)m->shape[i][0]; v_start(v_alloc(DP_DRONE), m, D.home + (fifth && o % 12 ? o + 5 : o), m->shape[i][1], m->shape[i][2]); }
}
static void settle(void);                /* in sound.h */
static COLD void begin(void)
{
    D.step = -1; D.to_step = 0.0f; D.ci = -1; D.cycle = 0; D.fresh = 1;
    D.old_keys = D.old_pad = D.old_kit = -1; D.morph = 1.0f; hits(&D.pat, D.w.groove); hits(&D.goal, D.w.groove); D.beat = D.beat_to = 0.0f; D.voiced = 0; D.nq = 0; plan();
    D.zone = zone0(); D.new_mode = -1; D.have = 0; settle(); set_drone(); say(SAY_WORLD, 0, 0);
}
static int8_t *slot_of(world_t *w, int m) { return m == MV_KEYS ? &w->keys : m == MV_TWO ? &w->two : m == MV_PAD ? &w->pad : m == MV_DRONE ? &w->drone : m == MV_BASS ? &w->bass : m == MV_GROOVE ? &w->groove : m == MV_TEXTURE ? &w->texture : &w->kit; }
#define SW_KIT 100
static int swap(int slot)                /* another sound from this world; now and then a visitor from elsewhere */
{
    const world_t *w = &D.w; int away = rnd() < .08f + .2f * D.k[DK_DRIFT] && slot != MV_TEXTURE, k = away ? (int)below(KIND_N) : w->kind, i, n = 0, cur = *slot_of(&D.w, slot);
    const kind_t *K = &KIND[k], *W = K; int8_t c[24]; const list_t *l[2] = {0, 0};
    if (slot == MV_GROOVE && rnd() < KIND[w->kind].perc_odds) return from(&KIND[w->kind].perc);
    switch (slot) {
    case MV_KEYS: l[0] = &K->keys; l[1] = &W->wkeys; break;
    case MV_TWO: l[0] = &K->two; l[1] = &W->wtwo; break;
    case MV_PAD: l[0] = &K->pad; l[1] = &W->wpad; break;
    case MV_DRONE: l[0] = &K->drone; break;
    case MV_BASS: l[0] = &K->bass; break;
    case MV_GROOVE: l[0] = &K->groove; break;
    case MV_TEXTURE: l[0] = &K->texture; break;
    default: l[0] = &K->kit;
    }
    for (int j = 0; j < 2; j++) if (l[j]) for (i = 0; i < l[j]->n; i++) c[n++] = l[j]->x[i];
    if (slot == MV_TWO && KIND[w->kind].pipes > 0.0f) c[n++] = KEY_PANPIPE;
    { int m = 0, lead = slot == MV_KEYS || slot == MV_TWO; for (i = 0; i < n; i++) if (c[i] >= 0 && c[i] != cur && (!lead || (c[i] != w->keys && c[i] != w->two))) c[m++] = c[i]; n = m; }
    return n ? c[below((uint32_t)n)] : cur;
}
static void evolve(void)
{
    world_t *w = &D.w; const scale_t *M = &MODE[w->mode]; float d = D.k[DK_DRIFT]; int i, n, said = -1; uint8_t mv[MV_N]; int nm = MV_N;
#define SAID(x) (said = said < 0 ? (x) : said)
    D.old_keys = D.old_pad = D.old_kit = -1; D.morph = 0.0f;
    if (rnd() < .35f + d) {                                  /* harmony: one move, except when the knob says to stay still */
        float x = rnd();
        if (x < .45f) { uint8_t c[8]; for (i = n = 0; i < M->np; i++) if (memcmp(M->p[i], w->prog, 4)) c[n++] = (uint8_t)i; memcpy(w->prog, M->p[c[below((uint32_t)n)]], 4); SAID(MV_CHORDS); }
        else if (x < .75f) {                                 /* swap one chord for a neighbour that shares most of its notes */
            int at = 1 + (int)below(3), z, c[2]; n = 0;
            z = (w->prog[at] + 2) % 7; if (z != M->dim && z != w->prog[at - 1]) c[n++] = z;
            z = (w->prog[at] + 5) % 7; if (z != M->dim && z != w->prog[at - 1]) c[n++] = z;
            if (n) { w->prog[at] = (uint8_t)c[below((uint32_t)n)]; SAID(MV_ONE); }
            else { memcpy(w->prog, M->p[below(M->np)], 4); SAID(MV_CHORDS); }
        } else {                                             /* move home: same notes, or a fifth away */
            if (x < .9f) { w->root = (uint8_t)((w->root + M->reloff) % 12); w->mode = M->rel; } else w->root = (uint8_t)((w->root + (below(2) ? 7 : 5)) % 12);
            M = &MODE[w->mode]; memcpy(w->prog, M->p[below(M->np)], 4); memcpy(w->chorus, M->c[below(M->nc)], 4); if (!w->own) gaps(w); set_drone(); SAID(MV_HOME);
        }
    }
    for (i = 0; i < MV_N; i++) mv[i] = (uint8_t)i;
    n = 1 + (int)(rnd() * 1.2f + d + .5f);
    for (i = 0; i < n; i++) {
        int j = (int)below((uint32_t)nm), m = mv[j], was;
        for (nm--; j < nm; j++) mv[j] = mv[j + 1];
        if (m == MV_MOTIF) { w->motif = motif(); w->fig = (uint8_t)below(3); SAID(m); continue; }
        if (m == MV_GROOVE) {
            if (!w->lock) {
                if (w->bar == 12) { int c[GRV_N], nc = 0; for (j = GRV_SWAY; j < GRV_N; j++) if (j != w->groove) c[nc++] = j; w->groove = (int8_t)c[below((uint32_t)nc)]; } else w->groove = (int8_t)swap(MV_GROOVE);
                D.old_kit = w->kit; w->kit = (int8_t)swap(SW_KIT); drumtone(w);
            }
            hits(&D.goal, w->groove); vary(&D.goal); SAID(m); continue;
        }
        if (m == MV_BASS) w->line = (uint8_t)below(LINE_N);
        was = *slot_of(w, m); *slot_of(w, m) = (int8_t)swap(m); if (*slot_of(w, m) == was) continue;
        if (m == MV_KEYS) D.old_keys = (int8_t)was;
        if (m == MV_PAD) D.old_pad = (int8_t)was;
        if (m == MV_DRONE) set_drone();
        SAID(m);
    }
    w->time += .03f + rnd() * .09f; if (w->time >= 1.0f) w->time -= 1.0f;
    { int by = (int)below(7) - 3; if (d > .2f) w->bpm = (uint8_t)iclamp((int)w->bpm + by, (int)KIND[w->kind].bpm0, (int)KIND[w->kind].bpm1); }   /* the pulse wanders, inside what this kind allows */
    tidy_off(3);
    plan(); say(SAY_EVOLVE, said < 0 ? MV_MOTIF : said, 0);
#undef SAID
}

/* ------------------------------------------ once per sixteenth note --- */
static qev_t *later(int type, int d) { qev_t *e; if (D.nq >= QS) return &D.spill; e = &D.q[D.nq++]; e->type = (uint8_t)type; e->d = d; e->pair = 0; return e; }
static float T_late, T_sp;               /* this step's swing and length, in frames */
static void play(int two, int n, float v, float pan, float d, int pair)
{
    qev_t *e; int at;
    if (n < 40) return;
    at = (int)(T_late + rnd() * SR * .007f * 1.6f + d);
    LOG("P %d %d %d %.4f %.4f %d %d\n", D.step, two, n, v, pan, at, pair);
    e = later(Q_KEY, at); e->two = (uint8_t)two; e->note = (uint8_t)n; e->v = v; e->pan = pan; e->pair = (uint8_t)pair;
}
static int pool_notes(int lo, int hi, uint8_t *p) { int n = 0; for (; lo <= hi; lo++) if (has(D.ch.t, lo % 12)) p[n++] = (uint8_t)lo; return n; }
static void tune(int two, float shy, int oct, float busy, int chorus, int lift, int s32, int LN)
{   /* melody: same shape over each chord, so it is recognisable; one chord per round is left empty */
    const motif_t *m = chorus ? &D.w.hook : &D.w.motif; int rest = D.ci == m->rest, i;
    if (D.w.song) shy += chorus ? -.12f : .05f;
    for (i = 0; i < 6; i++) {
        uint8_t p[16]; int np, wob = 0; float v;
        if (RHY[m->r][i].st * LN / 32 != s32 || RHY[m->r][i].th + shy > busy || (rest && (i || shy != 0.0f))) continue;
        np = pool_notes(62 + lift, 86 + lift, p);
        if (rnd() < .12f + .2f * D.k[DK_DRIFT]) wob = rnd() < .5f ? -1 : 1;
        v = .45f + rnd() * .3f;
        play(two, p[iclamp(m->c[i] + wob, 0, np - 1)] + oct, v, (rnd() - .5f) * 1.1f, 0.0f, D.duet);
    }
}
static int wave(int x, int p) { return iabs(2 * (x % p) - p) * 100 / p; }      /* a slow up and down, 0 to 100, in whole numbers */
static int near_tone(int lo, int hi) { for (; lo <= hi; lo++) if (has(D.ch.t, (D.bn + lo) % 12)) return lo; return 0; }
static void bass_note(int bn, float bv)
{
    int note = D.bn + bn; qev_t *e;
    if (!(live_mask() >> (note % 12) & 1u)) note = D.bn;
    LOG("B %d %d %.4f\n", D.step, note, bv);
    e = later(Q_BASS, (int)T_late); e->note = (uint8_t)note; e->v = bv; e->two = (uint8_t)D.w.bass;
}

static COLD void tick(void)
{
    world_t *w = &D.w; int LN = w->bar * 2, s, s32, half = LN / 2, chorus, lift, i, j, last; float sp = SR * 15.0f / (float)w->bpm, busy, bk, db; const patch_t *dn;
    static const float FILL8[8] = {0, .5f, .24f, .6f, .1f, .55f, .3f, .42f};
    D.step++; s = D.step % w->bar; s32 = D.step % LN;
    chorus = chorus_now(); busy = fclamp(D.ks[DK_BUSY] + (chorus ? .2f : 0.0f), 0.0f, 1.0f);
    if (s32 == 0) {
        uint8_t v[4]; voice_t *was[NPAD]; int nw = 0, morphing;
        D.ci++;
        if (D.new_mode >= 0 && D.new_mode != w->mode) {      /* the mood knob moved: same home note, lighter or darker scale */
            int up = MODE[D.new_mode].bright > MODE[w->mode].bright; const scale_t *M = &MODE[D.new_mode];
            w->mode = (uint8_t)D.new_mode; memcpy(w->prog, M->p[below(M->np)], 4); memcpy(w->chorus, M->c[below(M->nc)], 4); if (!w->own) gaps(w); D.ci = 0; D.cycle = 0;
            tidy_off(3); set_drone(); say(SAY_EVOLVE, up ? MV_LIFT : MV_DARK, 0);
        }
        D.new_mode = -1;
        if (D.ci >= 4) { D.ci = 0; D.cycle++; if (D.cycle >= D.cycles) { D.cycle = 0; evolve(); } }
        D.ch = chord(chords()[D.ci]); voicing(&D.ch, v); memcpy(D.vc, v, 4); D.voiced = 1; D.have = 1;
        morphing = D.old_pad >= 0;
        for (i = 0; i < NPAD; i++) { voice_t *x = &D.v[V_PAD + i]; if (x->on && !x->rel) { was[nw++] = x; if (morphing || !has(v, x->note)) v_stop(x); } }
        for (i = 0; i < 4; i++) {
            float wait = rnd(); int keep = 0; qev_t *e;
            for (j = 0; j < nw; j++) if (was[j]->note == v[i] && was[j]->t < 24.0f) keep = 1;
            if (!morphing && keep) continue;
            for (j = 0; j < nw; j++) if (was[j]->note == v[i]) v_stop(was[j]);
            e = later(Q_PAD, (int)((float)i * sp * .7f * wait)); e->note = v[i]; e->pan = ((float)i - 1.5f) * .45f;
        }
        for (i = 0; i < NKEY; i++) {                         /* notes still ringing bow out if they would grind against this chord */
            voice_t *x = &D.v[V_KEYS + i]; int a = 0, b = 0;
            if (!x->on || x->rel) continue;
            for (j = 0; j < 4; j++) { int z = iabs(v[j] - x->note); if (z % 12 == 1 || z % 12 == 11) a = 1; if (z == 1 || z == 13) b = 1; }
            if (a && (!has(D.ch.t, x->note % 12) || b)) v_stop(x);
        }
        D.bn = low(D.ch.b);
        LOG("C %d %d %d %d %d %d %d %d %d\n", D.step, v[0], v[1], v[2], v[3], D.bn, D.ci, D.cycle, D.cycles);
        D.duet = rnd() < (chorus_now() ? w->harm + .35f : w->harm * (.3f + .8f * busy));
        say(SAY_CHORD, 0, 0);
        /* the beat sits out for a chord now and then; it always arrives with the second bar */
        if (!D.fresh) D.beat_to = D.ci == 0 && D.cycle > 0 && rnd() < .05f + .3f * D.k[DK_DRIFT] ? 0.0f : 1.0f;
        if (D.ci % 2 == 0 && D.step > 0 && rnd() < .35f + .6f * D.k[DK_DRIFT]) { hits(&D.goal, w->groove); vary(&D.goal); }
        if (D.old_pad >= 0 || D.old_keys >= 0 || D.old_kit >= 0) { D.morph += .3f; if (D.morph >= 1.0f) D.old_pad = D.old_keys = D.old_kit = -1; }
    }
    dn = &DRN[w->drone];
    if (dn->plucked && s32 % (LN / 4) == 0) { static const float PN[4] = {.35f, -.3f, .1f, 0.0f}; int k = s32 / (LN / 4); qev_t *e = later(Q_DRONE, (int)(rnd() * sp * .3f)); e->two = (uint8_t)w->drone; e->note = (uint8_t)dn->pluck[k]; e->pan = PN[k]; }
    T_late = s % 2 ? (w->swing - .5f) * 2.0f * sp : 0.0f; T_sp = sp;
    if (D.fresh && D.step == w->bar) { D.fresh = 0; D.beat = D.beat_to = 1.0f; }

    /* bass: each has its own way of moving */
    if (s32 == 0) bass_note(0, .85f);
    else if (w->bass == BAS_PULSE) { if (s % 2 == 0 && (busy > .3f || s % 4 == 0) && busy > .12f) bass_note(s == half - 2 && busy > .6f ? 12 : 0, s % 4 ? .5f : .68f); }
    else if (w->bass == BAS_BOWED) { if (s32 == half && busy > .7f) bass_note(0, .6f); }
    else { int bn = 0, go = 0; float bv = 0.0f;
        for (i = 0; i < LINE_LEN[w->line]; i++) { const line_t *l = &LINE[w->line][i];
            if (!l->st || l->st * LN / 32 != s32 || !(busy > l->th)) continue;
            go = 1; bv = l->v; bn = l->what == 1 ? near_tone(5, 8) : l->what == 2 ? 12 : l->what == 3 ? near_tone(3, 4) : 0;
            if (l->what == 4) { chord_t nx = chord(chords()[(D.ci + 1) % 4]); int to = low(nx.b), dir = D.bn > to ? 1 : -1, k; uint32_t sc = live_mask();
                for (k = 1; k < 4; k++) if (sc >> ((to + dir * k + 12) % 12) & 1u) { bn = to + dir * k - D.bn; break; } } }
        if (go) bass_note(bn, bv); }

    lift = (int)fm_floorf((D.ks[DK_MOOD] - .5f) * 9.0f + .5f) + KIND[w->kind].reg;
#define TUNE(t, shy, oct) tune(t, shy, oct, busy, chorus, lift, s32, LN)
#define UP(n) ((n) + 12 * ((n) + lift < 60 ? 1 : 0))
    { const uint8_t *vc = D.vc; float fill = FILL8[s32 / 2 % 8]; int two = w->two >= 0;
    switch (w->style) {
    case STY_MELODY: TUNE(0, 0.0f, w->motif.oct && lift < 3 ? 12 : 0); if (two && D.ci % 2) TUNE(1, .3f, 0); break;
    case STY_RIFF:
        for (i = 0; i < 8; i++) { int st = RIFF[w->fig % 3][i].st, np; const motif_t *m = chorus ? &w->hook : &w->motif; uint8_t p[16];
            if (st * LN / 32 != s32 || RIFF[w->fig % 3][i].th > busy || (D.ci % 2 && st >= 16)) continue;
            np = pool_notes(67 + lift, 90 + lift, p); play(0, p[iclamp(m->c[(i * 5 + (i >> 2)) % 6], 0, np - 1)], s % 4 ? .46f : .62f, i % 2 ? .18f : -.12f, 0.0f, D.duet); }
        if (two) TUNE(1, .3f, -12);
        break;
    case STY_CHORDS:                                         /* whole soft chords, gently rolled */
        if (s32 == 0 || (s32 == half + 2 && busy > .3f) || (s32 == half - 2 && busy > .65f)) for (i = 0; i < 4; i++) play(0, vc[i], s32 ? .34f : .48f, ((float)i - 1.5f) * .3f, (float)i * SR * .022f, 0);
        TUNE(two, .12f, 0); break;
    case STY_PICK: {                                         /* finger-picked pattern through the chord */
        int v = PICKS[(w->fig + (D.ci % 4 == 3 ? 1 : 0)) % 3][s32 % 16], hi = lift > 2 ? 12 : 0;
        if (v >= 0 && (s32 == 0 || (busy >= fill * .85f && rnd() > .07f))) { float a;
            if (rnd() < .07f && s32) play(0, vc[(v + 1) % 4] + hi, .3f, 0.0f, sp * .5f, 0);
            a = (s % 4 ? .34f : .54f) + rnd() * .24f; play(0, vc[v] + hi, a, ((float)v - 1.5f) * .28f, rnd() * SR * .012f, 0); }
        if (two) TUNE(1, .2f, 0);
        break; }
    case STY_ARP: {                                          /* a running line that opens and closes */
        static const uint8_t SQ[3][8] = {{0,1,2,3,4,5,4,2},{0,2,1,3,2,4,3,5},{5,3,4,2,3,1,2,0}}; int every = busy > .72f ? 1 : 2;
        if (s32 % every == 0 && (s32 == 0 || busy >= fill * .8f)) { int q = SQ[w->fig % 3][s32 / every % 8]; play(0, UP(vc[q % 4]) + (q > 3 ? 12 : 0), s % 4 ? .38f : .56f, fm_sin_turns(turns((float)D.step * .063661977f)) * .6f, 0.0f, 0); }
        if (two) TUNE(1, .25f, 0);
        break; }
    case STY_STAB: {                                         /* off-beat chords thrown into the echo */
        static const uint8_t AT[3][3] = {{4,20,20},{6,22,22},{3,14,19}}; const uint8_t *a = AT[w->fig % 3];
        if ((s32 == a[0] || s32 == a[1] || s32 == a[2]) && (s32 < half || busy > .25f)) for (i = 1; i < 4; i++) play(0, vc[i], .6f, (float)(i - 2) * .4f, 0.0f, 0);
        if (s32 == LN - 2 && busy > .6f) play(0, vc[3], .45f, .5f, 0.0f, 0);
        if (two) TUNE(1, .22f, 0);
        break; }
    case STY_WEAVE: {                                        /* two small patterns of different length, crossing */
        static const uint8_t A[5] = {0,2,1,3,2}, B[3] = {3,1,2};
        if (s32 % 2 == 0 && (s32 == 0 || busy >= fill * .8f)) play(0, UP(vc[A[D.step / 2 % 5]]), .5f + (s % 4 ? 0.0f : .12f), -.45f, 0.0f, 0);
        if (two && s32 % 3 == 0 && busy > .28f && (busy > .6f || s32 % 6 == 0)) play(1, UP(vc[B[D.step / 3 % 3]]) + 12, .36f, .5f, 0.0f, 0);
        break; }
    /* ----- the ways of nature: whole numbers only, so that this plays the very same notes as the browser ----- */
#define TONES(lo, hi) np = pool_notes((lo) + lift, (hi) + lift, p)
    case STY_RIPPLE: {                                       /* three waves of Fibonacci lengths; notes sound where the water is high */
        static const uint8_t F[3][3] = {{13,21,34},{21,34,55},{8,21,34}}; const uint8_t *f = F[w->fig % 3]; int fl = wave(D.step, f[1]) + wave(D.step + 7, f[2]), np; uint8_t p[16];
        if (s32 % (busy > .7f ? 1 : 2) == 0 && (s32 == 0 || (float)fl > 165.5f - busy * 150.0f)) { TONES(62, 88); play(0, p[(wave(D.step, f[0]) + wave(D.step, f[2])) * (np - 1) / 200], .3f + (float)fl * .0014f, (float)(wave(D.step, 89) - 50) * .013f, 0.0f, 0); }
        if (two) TUNE(1, .25f, 0);
        break; }
    case STY_FALL: {                                         /* flakes: high, sinking a step at a time, softer and slower */
        static const uint8_t S0[3] = {0,11,6}, G[5] = {0,2,5,10,18}; static const float FT[3] = {0,.28f,.58f}, JT[5] = {0,0,0,.22f,.36f}, PN[3] = {-.5f,.42f,0}; int f, np; uint8_t p[16];
        for (f = 0; f < 3; f++) { if (busy < FT[f] || (f && D.ci == w->motif.rest)) continue;
            for (j = 0; j < 5; j++) if ((S0[f] + G[j]) * LN / 32 == s32 && busy >= JT[j]) { TONES(64, 91); play(f == 1 && two, p[imax(0, np - 1 - w->motif.c[(D.ci + f * 2) % 6] % 3 - j)], .56f - (float)j * .07f, PN[f] + (float)j * .08f, 0.0f, D.duet && !j); } }
        break; }
    case STY_BRANCH: {                                       /* one phrase that forks: two notes, four, eight, sixteen */
        int g = imin(imin(1 + D.ci, 1 + (int)(busy * 3.3f)), 4), n = 1 << g, np, b; uint8_t p[16];
        if (s32 * n % LN == 0) { int k = s32 * n / LN, at; TONES(60, 90); at = np >> 1;
            for (b = 0; b < g; b++) { int u = k >> (g - 1 - b) & 1; if (b == g - 1 && (D.cycle & 1)) u ^= 1; at += (u ? 1 : -1) * (b == 0 ? 2 : b == 1 ? 1 + w->motif.c[1] % 2 : 1); }
            play(0, p[iclamp(at, 0, np - 1)], k % 2 ? .38f : .54f, ((float)(2 * k + 1) / (float)n - 1.0f) * .6f, 0.0f, 0); }
        if (two) TUNE(1, .3f, 0);
        break; }
    case STY_ORBIT: {                                        /* a few notes, each going round in its own time */
        static const uint8_t R[3][6] = {{19,23,29,31,37,41},{17,21,26,34,39,47},{22,27,31,35,43,53}}; int m = imin(6, 3 + (int)(busy * 3.2f));
        for (i = 0; i < m; i++) { int t = R[w->fig % 3][i]; if ((D.step + i * 7 + 2) % t == 0) play(two && i % 3 == 2, UP(vc[i % 4]) + (i > 3 ? 12 : 0), .52f - (float)i * .03f, (float)(wave(D.step, t * 3) - 50) * .016f, 0.0f, D.duet && i < 2); }
        break; }
    case STY_SPIRAL:                                         /* long and short as Fibonacci lays them out, each note a golden turn on */
        if (s32 % 2 == 0) { int n = D.step / 2 % 987, on = 1, k, np; uint8_t p[16];
            for (k = busy > .66f ? 1 : busy > .33f ? 2 : 3; k && on; k--) { int a = n * 610 / 987; on = (n + 1) * 610 / 987 > a; n = a; }
            if (on || s32 == 0) { TONES(62, 87); play(0, p[(n + w->fig * 5) * 610 % 987 * np / 987], s % 4 ? .42f : .56f, (float)(n * 377 % 987 - 493) * .0011f, 0.0f, D.duet && s % 4 == 0); } }
        if (two) TUNE(1, .25f, 0);
        break;
    case STY_DRIP: {                                         /* a drop that bounces: the same note, closer and softer */
        static const uint8_t AT[3][2] = {{0,16},{3,19},{0,12}}, G[6] = {0,7,12,15,17,18}; static const float V[6] = {.6f,.46f,.37f,.3f,.24f,.2f}; int q, np; uint8_t p[16];
        for (q = 0; q < 2; q++) { if (q && busy < .28f) continue; TONES(66, 92);
            for (j = 0; j < 6; j++) if ((AT[w->fig % 3][q] + G[j]) * LN / 32 == s32 && (float)j <= 2.1f + busy * 4.0f) play(0, p[imin(np - 1, w->motif.c[(D.ci * 2 + q + D.cycle) % 6] + (D.cycle & 1) + (j > 3))], V[j], q ? .45f : -.4f, 0.0f, 0); }
        if (two) TUNE(1, .18f, 0);
        break; }
    case STY_CALL: {                                         /* small birds: a few quick notes, and an answer from the other side */
        static const uint8_t A0[3] = {2,6,0}, Q[3] = {0,12,21}; static const float T[3] = {0,.2f,.55f}, PN[3] = {-.6f,.6f,.1f}; int q, np; uint8_t p[16];
        for (q = 0; q < 3; q++) { if (busy < T[q] || (q && D.ci == w->motif.rest)) continue; j = s32 - (A0[w->fig % 3] + Q[q]) * LN / 32;
            if (j >= 0 && j < (busy > .6f ? 4 : 3)) { TONES(66, 93); play(q == 1 && two, p[iclamp(w->motif.c[(q * 2 + j) % 6] + (D.ci % 2 ? j : -j) + 1 + q % 2, 0, np - 1)], .36f + (float)j * .06f, PN[q], 0.0f, D.duet && !j); } }
        break; }
    case STY_ACCRUE: {                                       /* grows like moss: two notes round and round, then four, six, eight */
        int n = D.step / 2 % (2 + 2 * D.ci), np; uint8_t p[16];
        if (s32 % 2 == 0 && (s32 == 0 || busy >= fill * .8f)) { TONES(60, 86); play(0, p[imin(np - 1, w->motif.c[n % 6] + (n > 5 ? 2 : 0))], n ? .4f : .58f, ((float)(n % 4) - 1.5f) * .25f, 0.0f, 0); }
        if (two) TUNE(1, .28f, 0);
        break; }
    case STY_FIREFLY: {                                      /* four lights blinking apart, closer every chord, until they flash as one */
        int gap = 3 - D.ci % 4, z = s32 % half;
        if (s32 < half || busy > .25f) for (i = 0; i < 4; i++) if (z == i * gap || (busy > .6f && z == i * gap + half / 2)) play(0, UP(vc[(i * (w->fig == 1 ? 3 : 1) + w->fig) % 4]) + (i == 3 ? 12 : 0), .46f - (float)i * .02f, ((float)i - 1.5f) * .4f, 0.0f, 0);
        if (two) TUNE(1, .2f, 0);
        break; }
    case STY_SURGE: {                                        /* a wave: climbs and swells, breaks at the top, slides back thinner */
        int top = LN * 5 / 8, rise = s32 <= top, np, at; uint8_t p[16]; TONES(60, 90); at = rise ? s32 * (np - 1) / top : (LN - s32) * (np - 1) / (LN - top);
        if (s32 % (busy > .55f ? 2 : 4) == 0 && !(D.ci == w->motif.rest && busy < .8f) && (rise || busy > .3f)) play(0, p[imax(0, at - (w->fig == 1 && s32 % 8 == 4 ? 1 : 0))], rise ? .28f + (float)s32 * .3f / (float)top : .34f, (float)(s32 * 2 - LN) * .6f / (float)LN, 0.0f, D.duet && s32 % 8 == 0);
        if (two) TUNE(1, .2f, 0);
        break; }
#undef TONES
    case STY_SWELL:                                          /* long notes that arrive and leave */
        if (s32 == 0 || (s32 == half + 4 && busy > .25f)) { int q = w->motif.c[(D.ci * 2 + (s32 ? 1 : 0) + D.cycle) % 6]; play(0, UP(vc[q % 4]) + (q < 1 || q > 4 ? 12 : 0), .55f, s32 ? .4f : -.35f, 0.0f, D.duet); }
        if (two) TUNE(1, .1f, 0);
        break;
    } }
    /* sustained players let go before the next note */
    if (s32 % 4 == 0) for (i = 0; i < NKEY; i++) { voice_t *x = &D.v[V_KEYS + i]; if (x->on && !x->rel && x->m->s > .3f && x->m->ks == 0.0f && x->t > (w->style == STY_SWELL || w->style == STY_ORBIT ? 3.0f : x->m->hold)) v_stop(x); }

    /* drums fill in sooner than melodies do, and the last bar of a round gets a small fill */
    bk = D.ks[DK_BEAT] > .03f ? fclamp(D.ks[DK_BEAT] + (chorus ? .15f : 0.0f), 0.0f, 1.0f) : 0.0f; db = .1f + .9f * bk; last = D.ci == 3 && s32 >= half;
    if (last && bk > .25f && s >= w->bar - 4 && rnd() < bk * .6f) {
        uint8_t k[8]; int n = 0;
        for (i = 0; i < D.pat.n; i++) { int z = D.pat.h[i].i; if (!z) continue; for (j = 0; j < n && k[j] != z; j++) {} if (j == n) k[n++] = (uint8_t)z; }
        if (n) { qev_t *e = later(Q_HIT, (int)(T_late + rnd() * SR * .007f)); e->two = k[s % 2 % n]; e->v = .3f + (float)(s - w->bar + 4) * .12f; }
    }
    if (s == 0) shift_beat();
    if (bk > .03f) for (i = 0; i < D.pat.n; i++) { const hit_t *h = &D.pat.h[i]; float vel; int at; qev_t *e;
        if (h->st != s || db < h->th) continue;
        vel = h->v * fclamp((db - h->th) / .08f, .45f, 1.0f) * (.85f + rnd() * .2f); at = (int)(T_late + (h->i == 1 ? SR * .009f : 0.0f) + rnd() * SR * .007f);
        LOG("H %d %d %.4f %d\n", D.step, h->i, vel, at);
        e = later(Q_HIT, at); e->two = h->i; e->v = vel; }
#undef TUNE
#undef UP
}

/* ------------------------------------------------------------ the keys --- */
static void toggle(int pc)               /* take a note out of the scale, or put it back */
{
    world_t *w = &D.w; int i, j; chord_t c; uint8_t v[4]; voice_t *was[NPAD]; int nw = 0;
    if (!(scale_mask() >> pc & 1u)) { say(SAY_REFUSE, pc, NO_SCALE); return; }
    if (pc == w->root) { say(SAY_REFUSE, pc, NO_HOME); return; }
    w->own = 1; if (!in_off(pc)) { if (__builtin_popcount(live_mask()) <= 4) { say(SAY_REFUSE, pc, NO_FEWER); return; } w->off[w->noff++] = (uint8_t)pc; }
    else { for (i = 0; w->off[i] != pc; i++) {} for (w->noff--; i < w->noff; i++) w->off[i] = w->off[i + 1]; }
    if (D.have) {                                            /* answer straight away, without waiting for the next chord */
        c = D.ch = chord(chords()[D.ci]); voicing(&c, v); memcpy(D.vc, v, 4);
        for (i = 0; i < NPAD; i++) { voice_t *x = &D.v[V_PAD + i]; if (x->on && !x->rel) { was[nw++] = x; if (!has(v, x->note)) v_stop(x); } }
        for (i = 0; i < NKEY; i++) if (D.v[V_KEYS + i].on && in_off(D.v[V_KEYS + i].note % 12)) v_stop(&D.v[V_KEYS + i]);
        for (i = 0; i < 4; i++) { for (j = 0; j < nw && was[j]->note != v[i]; j++) {} if (j == nw) v_start(v_alloc(DP_PAD), pad_tone(), v[i], .7f, ((float)i - 1.5f) * .45f); }
        D.bn = low(D.ch.b);
        for (i = 0; i < NBASS; i++) if (D.v[V_BASS + i].on && in_off(D.v[V_BASS + i].note % 12)) v_stop(&D.v[V_BASS + i]);
        say(SAY_CHORD, 0, 0);
    }
    set_drone(); say(SAY_SCALE, pc, in_off(pc) ? 1 : 2);
}
