/* The engine on a computer, for the tests. test/lib.js builds it; ONLY=keys or WITHOUT=drum turns parts off in "render". */
#define DRIFT_TEST
#include "../port/app/dsp/drift.c"
#include <math.h>
#include <stdlib.h>
#include <time.h>
static const char *const PARTS[6] = {"pad", "keys", "bass", "drone", "drum", "weather"};
static void only(const char *part, int on) { for (int i = 0; i < 6; i++) test_lev[i] = part && (!strcmp(part, PARTS[i])) != on ? 0.0f : 1.0f; }
static void enter(int kind, int num, char **knob, int n)
{
    int i; drift_init(7); for (i = 0; i < DK_N && i < n; i++) D.k[i] = D.ks[i] = (float)atof(knob[i]);
    memset(D.recent, -1, sizeof D.recent); for (i = 0; i < NV; i++) D.v[i].on = 0;
    roll(&D.w, kind, num); D.rs = 99; begin();
}
static void put_out(const float *l, const float *r, int n) { float o[512]; for (int i = 0; i < n; i++) { o[2 * i] = l[i]; o[2 * i + 1] = r[i]; } fwrite(o, 4, 2 * (size_t)n, stdout); }
static void noise(void) { for (int i = 0; i < CH; i++) { D.nz[i] = chance() * 2.0f - 1.0f; D.qn[i] = (int32_t)(D.nz[i] * 16777216.0f); } }
#define NAME_OF(n, i) ((i) < 0 ? "-" : n##_NAME[i])

/* compose KIND NUM STEPS knobs...: every note, hit and chord */
static int compose(int c, char **v) { enter(atoi(v[2]), atoi(v[3]), v + 5, c - 5); logging = 1; for (int i = atoi(v[4]); i > 0; i--) { D.nq = 0; tick(); } return 0; }
/* render KIND NUM SECONDS knobs... > stereo floats */
static int render(int c, char **v)
{
    int n, secs = atoi(v[4]); float l[256], r[256]; clock_t t = clock(); enter(atoi(v[2]), atoi(v[3]), v + 5, c - 5);
    if (getenv("ONLY")) only(getenv("ONLY"), 1); if (getenv("WITHOUT")) only(getenv("WITHOUT"), 0); if (getenv("VOICES")) D.cap = atoi(getenv("VOICES"));
    if (getenv("MONO")) { float q[MK_N]; sscanf(getenv("MONO"), "%f,%f,%f,%f,%f,%f", q, q + 1, q + 2, q + 3, q + 4, q + 5); for (n = 0; n < MK_N; n++) drift_mono_knob(n, q[n]); drift_mono(1); if (getenv("NOTE")) drift_mono_note(atoi(getenv("NOTE"))); }
    D.playing = 1; for (n = 0; n < secs * 44100; n += 256) { drift_render(l, r, 256); put_out(l, r, 256); }
    fprintf(stderr, "%.4f %d\n", (double)(clock() - t) / CLOCKS_PER_SEC / secs, (int)sizeof D); return 0;
}
/* world KIND NUM: what it is made of */
static int world(char **v)
{
    char t[24]; const world_t *w = &D.w; enter(atoi(v[2]), atoi(v[3]), 0, 0); name_world(w->art, t);
    printf("%s|%s|%d|%d|%s|%s|%s|%s|%s|%s|%s|%d|%.4f\n", t, STY_NAME[w->style], w->bar, w->bpm, NAME_OF(KEY, w->keys), NAME_OF(KEY, w->two), PAD_NAME[w->pad], BAS_NAME[w->bass], DRN_NAME[w->drone], GRV_NAME[w->groove], KIT_NAME[w->kit], w->noff, w->haze); return 0;
}
/* score KIND NUM: 26 seconds whole, without drums, drums alone, melody alone, without melody. A line each; levels are above 150 Hz: what a small speaker can play */
static int score(char **v)
{
    static const struct { const char *p; int on; } RUN[5] = {{0, 1}, {"drum", 0}, {"drum", 1}, {"keys", 1}, {"keys", 0}};
    const int secs = 26, skip = 8, n = 256; const double a = 1 - exp(-6.283 * 150 / SR);
    for (int k = 0; k < 5; k++) {
        double sq = 0, all = 0, hi = 0, pv = 0, h1 = 0, h2 = 0, pk = 0; int c = 0, fr = 0, grind = 0, notes = 0, hits = 0, range = 0, i, j, t; uint8_t pit[128] = {0}; float L[256], R[256]; say_t s;
        enter(atoi(v[2]), atoi(v[3]), 0, 0); only(RUN[k].p, RUN[k].on); D.playing = 1;
        for (t = 0; t < secs * 44100; t += n) { int in = t > skip * 44100;
            drift_render(L, R, (uint32_t)n); while (drift_say(&s)) if (in) { if (s.t == SAY_BELL) { notes++; range += !pit[s.a & 127]; pit[s.a & 127] = 1; } if (s.t == SAY_KICK || s.t == SAY_SNARE || s.t == SAY_HAT) hits++; }
            for (i = 0; i < n; i++) { double x = L[i], y, z; h1 += (x - h1) * a; y = x - h1; h2 += (y - h2) * a; z = y - h2; if (!in) { pv = x; continue; } sq += z * z; all += x * x; hi += (x - pv) * (x - pv); pv = x; pk = fmax(pk, fmax(fabs(x), fabs((double)R[i]))); c++; }
            if (in) { int on[NV], m = 0, g = 0; for (i = 0; i < V_KEYS + NKEY; i++) if (D.v[i].on && D.v[i].loud > .25f && !D.v[i].rel) on[m++] = D.v[i].note; for (i = 0; i < m; i++) for (j = i + 1; j < m; j++) { int z = abs(on[i] - on[j]); g |= z == 1 || z == 13; } grind += g; fr++; } }
        printf("%g %g %g %g %g %g %d %g\n", sqrt(sq / c), sqrt(all / c), pk, sqrt(hi / all) * SR / 6.283, (double)grind / fr, notes / (double)(secs - skip), range, hits / (double)(secs - skip) * D.w.bar * 15 / D.w.bpm); }
    return 0;
}
/* hour KIND NUM EVOLUTION: what the world is made of, at the start, after every change ("E seconds ...") and after 5, 10, 30 and 60 minutes ("A minutes ...") */
static void made(const char *tag, double t)
{
    const world_t *w = &D.w; printf("%s %.0f|%d %d %d %d %d %d %d %d %d %d %d|%d,%d,%d,%d|", tag, t, w->keys, w->two, w->pad, w->drone, w->bass, w->line, w->groove, w->kit, w->texture, w->root, w->mode, w->prog[0], w->prog[1], w->prog[2], w->prog[3]);
    printf("%d,%d,%d", w->motif.r, w->motif.rest, w->motif.oct); for (int i = 0; i < 6; i++) printf(",%d", w->motif.c[i]); printf("|%d %d %d %d %d\n", w->bpm, w->style, w->bar, w->dirt, w->song);
}
static int hour(char **v)
{
    char *k[4] = {".5", ".4", ".5", v[4]}; static const int AT[4] = {5, 10, 30, 60}; int next = 0; double t = 0; say_t s; enter(atoi(v[2]), atoi(v[3]), k, 4); D.playing = 1; while (drift_say(&s)) {} made("E", 0);
    while (t < 3601) { int e = 0; tick(); D.nq = 0; t += 15.0 / D.w.bpm; while (drift_say(&s)) e |= s.t == SAY_EVOLVE; if (e) made("E", t); if (next < 4 && t >= AT[next] * 60) made("A", AT[next++]); }
    return 0;
}
/* mutes: keys and the light knob at random while it plays; every note that starts must be in the scale as it is now */
static int mutes(void)
{
    int bad = 0, n = 0, moods = 0, s, i; float l[256], r[256];
    for (s = 0; s < 14; s++) { char *k[4] = {".5", ".85", ".5", "1"}; double t = 0, nx = 3; say_t e; enter(s * 3, 1 + s * 313 % 999, k, 4); D.playing = 1; srand((unsigned)s + 1);
        while (t < 60) { drift_render(l, r, CH); t += CH / SR; while (drift_say(&e)) moods += e.t == SAY_EVOLVE && e.a >= MV_LIFT;
            if (t > nx) { nx += 1.7; drift_key(rand() % 12); if (rand() % 4 == 0) drift_knob(DK_MOOD, (float)(rand() % 1000) / 1000.0f); continue; }   /* a key is answered in the next chunk */
            uint32_t live = live_mask(); if (__builtin_popcount(live) < 4 || !(live >> D.w.root & 1u)) { bad++; puts("FAIL scale"); }
            for (i = 0; i < NV; i++) if (D.v[i].on && !D.v[i].rel && D.v[i].t < 1.5f * CH / SR) { n++; if (!(live >> D.v[i].note % 12 & 1u)) { bad++; printf("FAIL note %d voice %d kind %d second %.1f\n", D.v[i].note, i, D.w.kind, t); } } } }
    printf("%d notes started, %d wrong, %d changes of mood\n", n, bad, moods); return bad != 0 || n < 3000;
}
/* sane: every world, new and long evolved, must be one the synth would load again */
static int sane(void)
{
    int n = 0, bad = 0, j, kind, num; char *k[4] = {".5", ".4", ".5", "1"};
    for (kind = 0; kind < KIND_N; kind++) for (num = 1; num < 1000; num += 3) { enter(kind, num, k, 4); for (j = 0; j < 40; j++) { evolve(); n++; if (!drift_sane(&D.w)) bad++; } }
    printf("%d worlds, %d refused\n", n, bad); return bad != 0;
}
/* tape LIGHT SECONDS > a steady 440 Hz through the effects, without the weather */
static int tape_tone(char **v)
{
    double ph = 0; float l[CH], r[CH]; char *k[4] = {".5", ".4", v[2], ".45"}; int t, i; enter(28, 5, k, 4); D.w.dirt = DIRT_TAPE; D.w.wear = 0.0f; D.fade = 1.0f; test_lev[DP_N] = 0.0f; memset(D.bus, 0, sizeof D.bus);
    for (t = 0; t < atoi(v[3]) * 44100; t += CH) { noise(); for (i = 0; i < CH; i++) { ph += 440.0 / SR; D.bus[0][2][i] = D.bus[0][3][i] = .2f * (float)sin(2 * M_PI * ph); }
        effects(l, r, 0.0f, fclamp(.82f - .72f * D.ks[DK_MOOD], .03f, .95f), 0); put_out(l, r, CH); }
    return 0;
}
/* sound PAD|KEY|DRN|BAS NUMBER SECONDS note:loudness:side:start... > notes of one sound, on their own */
static int sound(int c, char **v)
{
    static const struct { const char *n; const patch_t *p; } B[4] = {{"PAD", PAD}, {"KEY", KEY}, {"DRN", DRN}, {"BAS", BAS}}; const patch_t *m = 0; float l[CH], r[CH]; int b, i, t, used = 0; double at[NV]; int note[NV]; float vel[NV], pan[NV];
    drift_init(7); for (i = 0; i < NV; i++) D.v[i].on = 0; D.w.wear = 0.0f; for (b = 0; b < 4; b++) if (!strcmp(v[2], B[b].n)) m = B[b].p + atoi(v[3]); if (!m) return 2; if (getenv("SEED")) D.rn = (uint32_t)atoi(getenv("SEED")) * 2654435761u;
    for (i = 5; i < c && used < NV; i++) if (sscanf(v[i], "%d:%f:%f:%lf", &note[used], &vel[used], &pan[used], &at[used]) == 4) used++;
    for (t = 0; t < atof(v[4]) * 44100; t += CH) { zero(l, sizeof l); zero(r, sizeof r); noise(); for (i = 0; i < used; i++) { double s = at[i] * 44100; if (s >= t && s < t + CH) v_start(&D.v[i], m, note[i], vel[i], pan[i]); if (D.v[i].on) v_run(&D.v[i], l, r, D.nz, D.qn, 0); } put_out(l, r, CH); }
    return 0;
}
int main(int c, char **v)
{
    static const struct { const char *n; int least; } MODE_[] = {{"compose", 5}, {"render", 5}, {"world", 4}, {"score", 4}, {"hour", 5}, {"mutes", 2}, {"sane", 2}, {"tape", 4}, {"sound", 6}}; int i;
    for (i = 0; i < 9; i++) if (c > 1 && !strcmp(v[1], MODE_[i].n) && c >= MODE_[i].least) switch (i) { case 0: return compose(c, v); case 1: return render(c, v); case 2: return world(v); case 3: return score(v); case 4: return hour(v); case 5: return mutes(); case 6: return sane(); case 7: return tape_tone(v); default: return sound(c, v); }
    fputs("see the notes in test/engine.c\n", stderr); return 2;
}
