/* What each part costs on the synth itself: cycles a sample, of the 8163 a core has. Only in a build with -DDRIFT_BENCH.
 * Runs once at start, before the audio; the results come out of tools/fm1_remote.py screen, a page at a time. */
typedef struct { char n[8]; int v; } bench_t;
static DRIFT_BIG bench_t bench_r[96]; static int bench_n, bench_at; static DRIFT_BIG float bench_f[4][256]; static volatile float bench_sink;
static uint32_t bench_t0; static void b_go(void) { bench_t0 = NOW(); }
static void b_end(const char *s, int samples) { uint32_t t = NOW() - bench_t0; bench_t *b = &bench_r[bench_n++]; int i; for (i = 0; i < 7 && s[i]; i++) b->n[i] = s[i]; b->n[i] = 0; b->v = (int)((float)t * 150.0f / (float)samples + .5f); }  /* tenths of a cycle: 360 MHz over 24 */
#define OPS(name, body) static HOT void name(float *a, float *b, int n) { float x = a[0], y = b[1], z = .3f, w = .7f; int k = 3; (void)k; for (int i = 0; i < n; i++) { body; } a[0] = x + y + z + w + (float)k; }
OPS(op_none, bench_sink = 0.0f)
OPS(op_mul4, x *= .999f; y *= .998f; z *= .997f; w *= .996f)
OPS(op_chain, x = x * .99f + .1f; x = x * .98f + .1f)
OPS(op_div, x = .5f / (x + 1.1f))
OPS(op_conv, k = (int)x; y += (float)k; x = y * .01f)
OPS(op_load, x += a[i & 255]; y += b[i & 255])
OPS(op_add, b[i & 255] += a[i & 255] * .5f)
OPS(op_sin, x += fm_sin_turns(y); y += .001f)
OPS(op_tanh, x = fm_tanhf(x + y))
OPS(op_tab, x += tab_sin(y); y += .001f)
OPS(op_imul, k += MH(k + i, 0x3fffffff); k += MH(k, 0x2fffffff); k += MH(k, 0x1fffffff); k += MH(k, 0x3ffffff))
OPS(op_iadd, k += i; k ^= n; k += 7 * i; k ^= i)
OPS(op_qsin, k += qsin((uint32_t)i * 12345678u))
static DRIFT_BIG float bench_i[2][CH];
static void bench_fast(const char *s, const patch_t *m, int pool, int h)
{
    voice_t *v = &D.v[pool]; int i; void (*f)(voice_t *, float *, float *, const int32_t *, int) = m->ens ? q_section : q_tone; if (m->ks > 0.0f) return;
    v->on = 0; v_start(v, m, 57, .7f, .1f); for (i = 0; i < 20; i++) CALL(v_run)(v, D.vb[0][0][0], D.vb[0][0][1], D.nz, D.qn, 0); v->t = 0.0f; f(v, bench_i[0], bench_i[1], D.qn, h);
    b_go(); for (i = 0; i < 50; i++) f(v, bench_i[0], bench_i[1], D.qn, h); b_end(s, 50 * CH); v->on = 0;
}
static void bench_voice(const char *s, const patch_t *m, int pool)
{
    voice_t *v = &D.v[pool]; int i; float (*b)[CH] = D.vb[0][0];
    v->on = 0; v_start(v, m, 57, .7f, .1f); for (i = 0; i < 4; i++) CALL(v_run)(v, b[0], b[1], D.nz, D.qn, 0);
    b_go(); for (i = 0; i < 50; i++) { v->on = 1; CALL(v_run)(v, b[0], b[1], D.nz, D.qn, 0); } b_end(s, 50 * CH); v->on = 0;
}
static COLD void bench(void)
{
    static const char PN[4] = {'P', 'K', 'D', 'B'}; const patch_t *const T[4] = {PAD, KEY, DRN, BAS}; const int N[4] = {PAD_N, KEY_N, DRN_N, BAS_N}, AT[4] = {V_PAD, V_KEYS, V_DRONE, V_BASS}; int i, j; char s[8]; float (*f)[256] = bench_f; world_t w = D.w;
    for (i = 0; i < 256; i++) { f[0][i] = chance() * .1f; f[1][i] = chance() * .1f; } for (i = 0; i < CH; i++) D.nz[i] = chance();
#define OP(name, s) b_go(); CALL(name)(f[0], f[1], 4096); b_end(s, 4096);
    OP(op_none, "none") OP(op_mul4, "mul4") OP(op_chain, "madd2") OP(op_div, "div") OP(op_conv, "conv") OP(op_load, "load2") OP(op_add, "addto") OP(op_sin, "sin") OP(op_tanh, "tanh") OP(op_tab, "tabsin")
    OP(op_imul, "imul4") OP(op_iadd, "iadd4") OP(op_qsin, "qsin")
    D.playing = 1; D.fade = 1.0f; D.fade_to = 1.0f;
    for (j = 0; j < 3; j++) { D.w.dirt = (uint8_t)j; for (i = 0; i < 5; i++) { D.w.grit[i] = .5f; D.gm[i].x = D.gm[i].y = .003f; } s[0] = 'd'; s[1] = (char)('0' + j); s[2] = 0; b_go(); for (i = 0; i < 40; i++) CALL(dirty)(0, f[0], f[1], 0); b_end(s, 40 * CH); }
    b_go(); for (i = 0; i < 40; i++) CALL(widen)(0, 0, f[0], f[1], 0); b_end("widen", 40 * CH);
    D.w = w; D.fx_l = f[2]; D.fx_r = f[3]; b_go(); for (i = 0; i < 40; i++) { stage_t = NOW(); CALL(effects)(f[2], f[3], .5f, .5f, 0); } b_end("fx", 40 * CH);
    for (i = 0; i < 9; i++) { s[0] = 's'; s[1] = (char)('0' + i); s[2] = 0; b_go(); bench_t0 = NOW() - stage_n[i]; b_end(s, 40 * CH); }
    for (i = 0; i < 4; i++) D.any[0][0][i] = 1; b_go(); for (i = 0; i < 40; i++) CALL(mix)(0); b_end("mix4", 40 * CH);
    for (j = 0; j < 4; j++) for (i = 0; i < N[j] && bench_n < 92; i++) { s[0] = PN[j]; s[1] = (char)('0' + i / 10); s[2] = (char)('0' + i % 10); s[3] = 0; if (T[j][i].ks > 0.0f || i % 3) continue; bench_voice(s, &T[j][i], AT[j]); s[3] = 'f'; s[4] = 0; bench_fast(s, &T[j][i], AT[j], 0); s[3] = 'h'; bench_fast(s, &T[j][i], AT[j], 1); }
    b_go(); CALL(tick)(); b_end("tick", 1);
    memset(D.v, 0, sizeof D.v); memset(D.vb, 0, sizeof D.vb); memset(D.any, 0, sizeof D.any);
}
int drift_bench(char *t, int max)        /* the next page */
{
    int n = 0; if (!bench_n) return 0;
    while (bench_at < bench_n && n < max - 16) { const bench_t *b = &bench_r[bench_at++]; int v = b->v, k = 0; char d[10]; const char *p = b->n; while (*p) t[n++] = *p++; t[n++] = ' '; do d[k++] = (char)('0' + v % 10); while (v /= 10); while (k) t[n++] = d[--k]; t[n++] = ';'; }
    if (bench_at >= bench_n) bench_at = 0;
    t[n] = 0; return n;
}
