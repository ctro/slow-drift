/* The voices, for the FM-1. Phases are whole numbers, a turn in 32 bits: they wrap by themselves and index the sine table.
 * One short loop for each thing a sound has, so nothing is asked again every sample; oscillators sum in Q24, filters are float.
 * h: 0 = every sample, 1 = every other one (half the price; for dark sounds, brought back up by up2). */
#define MH(a, b) ((int32_t)(((int64_t)(a) * (b)) >> 32))
#define Q24 16777216.0f
#define TURN 4294967296.0f
static DRIFT_BIG int32_t SINQ[1026];                 /* a sine, Q30 */
static FAST int32_t qsin(uint32_t p) { const int32_t *t = &SINQ[p >> 22]; int32_t a = t[0]; return a + (MH(t[1] - a, (p << 10) >> 1) << 1); }
static FAST int32_t qf(float x) { return (int32_t)x; }
static COLD void fast_init(void) { for (int i = 0; i < 1026; i++) SINQ[i] = qf(fm_sin_turns((float)i * (1.0f / 1024.0f)) * 1073741823.0f); }
/* the corner of a sawtooth, rounded; rare, so it may be float. Q31 */
static FAST int32_t qblep(uint32_t p, uint32_t d, float id)
{
    float t; if (p < d) { t = (float)(int32_t)p * id; return qf((t + t - t * t - 1.0f) * 2147483000.0f); }
    t = (float)(int32_t)p * id; return qf((t * t + t + t + 1.0f) * 2147483000.0f);
}
#define NEAR(p, d) ((p) + (d) < (d) + (d))           /* within d of the wrap, either side */
/* the loudness over a chunk is a straight line: from where it is to where it would be */
static FAST float env_to(voice_t *v, const patch_t *m, float secs, float *from)
{
    float e = v->env; *from = v->att ? e * e : e;
    if (v->att) { e += secs / m->a; if (e >= 1.0f) { e = 1.0f; v->att = 0; } }
    else if (v->rel) e *= fm_expf(-secs / (m->r * .4f)); else e = m->s + (e - m->s) * fm_expf(-secs / (m->d * .5f));
    v->env = v->loud = e; if (!v->att && e < .0004f) v->on = 0;
    return v->att ? e * e : e;
}
static HOT void q_tone(voice_t *v, float *l, float *r, const int32_t *noise, int h)
{
    const patch_t *m = v->m; const int n = CH >> h; const float dt = CH / SR, sr = h ? SR * .5f : SR, isr = 1.0f / sr; int i; int32_t X[CH];
    float age = v->t, sL, vib, f, det, kn, fi, cut, g, a1f, amp, e0, e1, gl, gr;
    v->t += dt; v->lfo += dt * (v->rate + v->dt); if (v->lfo >= 1.0f) v->lfo -= 1.0f;
    sL = fm_sin_turns(v->lfo); vib = m->vib * fclamp((age - .15f) * 1.4f, 0.0f, 1.0f) * sL * (.35f + .2f * v->dt) + v->dt * .05f;
    if (m->scoop > 0.0f && age < .35f) vib -= m->scoop * fm_expf(-age / .035f);
    f = v->f * fm_exp2f(vib * (1.0f / 12.0f)); det = 1.0f + m->det * (.69314718f / 2400.0f);          /* a few cents: the line is the curve */
    kn = m->nz + (m->kn > 0.0f && age < .06f ? m->kn * v->vel * fm_expf(-age / .007f) : 0.0f);
    fi = m->fi > 0.0f ? m->fi * (m->fd > 50.0f ? 1.0f : fm_expf(-fm_minf(age / m->fd, 40.0f))) * (.4f + .7f * v->vel) * v->tone / TAU : 0.0f;
    cut = m->cut * v->tone * (1.0f + .25f * v->dt) * v->lf3; if (m->ce != 0.0f) cut *= fm_exp2f(m->ce * fm_expf(-fm_minf(age / m->cd, 40.0f)));
    cut = fclamp(cut, 60.0f, sr * .4f);
    g = fm_tanf(3.14159265f * cut * isr); a1f = 1.0f / (1.0f + g * (g + 1.3f));
    amp = v->vel * m->lv * (1.0f - m->trem * (.5f + .5f * sL)) * (1.0f + .12f * v->dt);
    if (m->sw > 0.0f) { v->slow += dt * v->rate * .13f / TAU; if (v->slow >= 1.0f) v->slow -= 1.0f; amp *= 1.0f - m->sw * (.5f + .5f * fm_sin_turns(v->slow)); }
    gl = fm_sin_turns((v->pan + 3.0f) * .125f); gr = fm_sin_turns((v->pan + 1.0f) * .125f);
    e1 = env_to(v, m, dt, &e0);
    uint32_t d1 = (uint32_t)(int32_t)(f * det * isr * TURN), d2 = (uint32_t)(int32_t)(f / det * isr * TURN), p1 = (uint32_t)v->q1, p2 = (uint32_t)v->q2;
    if (m->sine > 0.0f) {
        uint32_t a = p1, b = p2; int32_t k = qf(m->sine * .5f * 67108864.0f), y;                            /* Q30 x Q26 >> 32 = Q24 */
        if (fi > .0005f) { uint32_t pm = (uint32_t)v->qm, dm = (uint32_t)(int32_t)(f * m->fr * v->off1 * isr * TURN); int32_t kf = qf(fm_minf(fi, .99f) * 2147483000.0f);
            for (i = 0; i < n; i++) { uint32_t mo; a += d1; b += d2; pm += dm; mo = (uint32_t)MH(qsin(pm), kf) << 3; y = (qsin(a + mo) >> 1) + (qsin(b + mo) >> 1); X[i] = MH(y, k) << 1; } v->qm = pm; }
        else for (i = 0; i < n; i++) { a += d1; b += d2; y = (qsin(a) >> 1) + (qsin(b) >> 1); X[i] = MH(y, k) << 1; }
    } else for (i = 0; i < n; i++) X[i] = 0;
    if (m->tri > 0.0f) { uint32_t a = p1, b = p2; int32_t k = qf(m->tri * 67108864.0f), c = qf(m->tri * 2.0f * Q24);    /* Q30 pairs, x4 */
        for (i = 0; i < n; i++) { int32_t s, t; a += d1; b += d2; s = (int32_t)(a ^ 0x80000000u); t = (int32_t)(b ^ 0x80000000u); s ^= s >> 31; t ^= t >> 31; X[i] += c - (MH((s >> 1) + (t >> 1), k) << 1); } }
    if (m->saw > 0.0f) { uint32_t a = p1, b = p2; int32_t k = qf(m->saw * .5f * 33554432.0f); float i1 = 1.0f / (float)(int32_t)d1, i2 = 1.0f / (float)(int32_t)d2;
        for (i = 0; i < n; i++) { int32_t s, t; a += d1; b += d2; s = (int32_t)(a ^ 0x80000000u); t = (int32_t)(b ^ 0x80000000u); if (NEAR(a, d1)) s -= qblep(a, d1, i1); if (NEAR(b, d2)) t -= qblep(b, d2, i2); X[i] += MH(s, k) + MH(t, k); } }
    if (m->sq > 0.0f) { uint32_t a = p1; int32_t c = qf(m->sq * .6f * Q24), k = qf(m->sq * .6f * 33554432.0f); float i1 = 1.0f / (float)(int32_t)d1;
        for (i = 0; i < n; i++) { uint32_t b; a += d1; b = a + 0x80000000u; X[i] += (int32_t)a >= 0 ? c : -c; if (NEAR(a, d1)) X[i] += MH(qblep(a, d1, i1), k); else if (NEAR(b, d1)) X[i] -= MH(qblep(b, d1, i1), k); } }
    if (kn > .001f) { int32_t k = qf(fm_minf(kn, 7.9f) * 268435456.0f); for (i = 0; i < n; i++) X[i] += MH(noise[i], k) << 4; }
    if (m->br > 0.0f) { float zg = m->br * (.09f + .55f * fm_expf(-fm_minf(age / .045f, 40.0f))), za = m->br * (.012f + .1f * fm_expf(-fm_minf(age / .03f, 40.0f)));
        int32_t c = qf(2.0f * fm_sin_turns(.5f * fm_minf(.16f, f * isr)) * 1073741824.0f), kg = qf(zg * .5f * 1073741824.0f), ka = qf(za * 1073741824.0f), z0 = v->z[0], z1 = v->z[1];
        for (i = 0; i < n; i++) { int32_t y = noise[i] - (z0 >> 4) - z1; z0 += MH(c, y) << 2; z1 += MH(c, z0) << 2; X[i] += (MH(z0, kg) + MH(noise[i], ka)) << 2; } v->z[0] = z0; v->z[1] = z1; }
    v->q1 = p1 + d1 * (uint32_t)n; v->q2 = p2 + d2 * (uint32_t)n;
    {   /* the filter, then loudness and place */
        float a1 = a1f, a2 = g * a1f, a3 = g * a2, s1 = v->i1, s2 = v->i2, e = e0 * amp * (1.0f / Q24), de = (e1 * amp * (1.0f / Q24) - e) / (float)n;
        for (i = 0; i < n; i++) { float v3 = (float)X[i] - s2, u1 = a1 * s1 + a2 * v3, u2 = s2 + a2 * s1 + a3 * v3, y; s1 = u1 + u1 - s1; s2 = u2 + u2 - s2; e += de; y = u2 * e; l[i] += y * gl; r[i] += y * gr; }
        v->i1 = fm_flush(s1); v->i2 = fm_flush(s2); }
}
static HOT void q_section(voice_t *v, float *l, float *r, const int32_t *noise, int h)
{
    const patch_t *m = v->m; const int N = v->players, K = m->nform, n = CH >> h; const float dt = CH / SR, sr = h ? SR * .5f : SR, isr = 1.0f / sr, age = v->t; float *P = v->en, e0, e1;
    float open, up, amp, slide, lean, cut, g, a1, a2, a3, bow, base, bowv, X[CH], Y[CH], A[CH], B[CH], *F = v->ef; int i, j;
    if (age == 0.0f) for (i = 0; i < N; i++) { float *q = P + i * 8, z = N > 1 ? (float)i / (float)(N - 1) - .5f : 0.0f, a = (fclamp(v->pan * .5f + z * 1.5f, -1.0f, 1.0f) + 1.0f) * .78539816f;
        v->qp[i] = (uint32_t)(int32_t)(vr(v) * 2147483000.0f) << 1; q[1] = vr(v); q[2] = 4.7f + vr(v) * 1.5f; q[3] = z * 2.0f * m->det + (vr(v) - .5f) * m->det * .6f; q[4] = 0.0f; q[5] = i ? vr(v) * m->late : 0.0f; q[6] = fm_cosf(a); q[7] = fm_sinf(a); }
    v->t += dt; v->lfo += dt * (v->rate + v->dt); if (v->lfo >= 1.0f) v->lfo -= 1.0f;
    open = fclamp((age - .1f) / (m->a + .5f), 0.0f, 1.0f); up = m->dry > 0.0f ? 1.0f : v->lf1; amp = v->vel * m->lv * fm_rsqrtf((float)N);
    if (m->sw > 0.0f) { v->slow += dt * v->rate * .13f / TAU; if (v->slow >= 1.0f) v->slow -= 1.0f; amp *= 1.0f - m->sw * (.5f + .5f * fm_sin_turns(v->slow)); }
    slide = age < 1.0f ? -.35f * fm_expf(-age / .05f) * (N < 5 ? 1.0f : .3f) : 0.0f; bowv = age < 1.5f ? 2.5f * fm_expf(-age / .09f) : 0.0f;
    lean = fclamp(v->dt * .9f + .22f * fm_sinf(age * 1.9f + v->lfo * TAU), -.6f, .6f);
    cut = fclamp(m->cut * v->tone * (1.0f + lean) * (.45f + .55f * fm_minf(1.0f, v->env * 1.1f)) * (.7f + .5f * v->vel) * v->lf3, 80.0f, sr * .4f);
    g = fm_tanf(3.14159265f * cut * isr); a1 = 1.0f / (1.0f + g * (g + 1.4f)); a2 = g * a1; a3 = g * a2; base = v->f * fm_exp2f(slide / 12.0f) * isr * TURN; bow = m->bow * (1.0f + bowv) * (h ? .7071f : 1.0f);
    { float k = bow * 2.0f / Q24, k2 = bow * 1.6f / Q24; for (i = 0; i < n; i++) { float z = (float)noise[i]; X[i] = z * k; Y[i] = z * k2; } }
    for (j = 0; j < N; j++) { float *q = P + j * 8, st, w0 = fclamp((age - q[5]) / .15f, 0.0f, 1.0f) * (1.0f / 2147483648.0f), id, ka = q[6] * w0, kb = q[7] * w0; uint32_t p = v->qp[j], d;
        q[1] += dt * q[2]; if (q[1] >= 1.0f) q[1] -= 1.0f; q[4] += (vr(v) - .5f) * 1.1f - q[4] * .012f;
        st = ((q[3] + q[4] * .9f) * .01f + m->vib * fclamp((age - .25f - q[5]) * 1.3f, 0.0f, 1.0f) * ((float)qsin((uint32_t)(int32_t)(q[1] * 2147483000.0f) << 1) * (1.0f / 1073741824.0f))) * (.69314718f / 12.0f);   /* under half a tone: the curve's first bend is enough */
        d = (uint32_t)(int32_t)(base * (1.0f + st + .5f * st * st)); id = 1.0f / (float)(int32_t)d;
        for (i = 0; i < n; i++) { float z; p += d; z = (float)(int32_t)(p ^ 0x80000000u); if (NEAR(p, d)) { float t = (float)(int32_t)p * id; z -= (p < d ? t + t - t * t - 1.0f : t * t + t + t + 1.0f) * 2147483648.0f; } X[i] += z * ka; Y[i] += z * kb; }
        v->qp[j] = p; }
    { float f0 = F[0], f1 = F[1], f2 = F[2], f3 = F[3], dry = m->dry;
      for (i = 0; i < n; i++) { float v3 = X[i] - f1, v1 = a1 * f0 + a2 * v3, v2 = f1 + a2 * f0 + a3 * v3; f0 = v1 + v1 - f0; f1 = v2 + v2 - f1; X[i] = v2; A[i] = v2 * dry; }
      for (i = 0; i < n; i++) { float v3 = Y[i] - f3, v1 = a1 * f2 + a2 * v3, v2 = f3 + a2 * f2 + a3 * v3; f2 = v1 + v1 - f2; f3 = v2 + v2 - f3; Y[i] = v2; B[i] = v2 * dry; }
      F[0] = fm_flush(f0); F[1] = fm_flush(f1); F[2] = fm_flush(f2); F[3] = fm_flush(f3); }
    for (j = 0; j < K; j++) { const float *U = m->form[j], *V = m->two_vowels ? m->form2[j] : U; float t = m->two_vowels ? open * .85f : 0.0f, e = 2.0f * lerp(U[1], V[1], t), gn = lerp(U[2], V[2], t) * e, *q = F + 4 + j * 4, q0, q1;
        float x = .5f * fm_minf(.18f * (h ? 1.6f : 1.0f), lerp(U[0], V[0], t) * up * (.96f + .1f * (v->tone - .8f)) * isr) * TAU, c = 2.0f * x * (1.0f - x * x * (1.0f / 6.0f - x * x * (1.0f / 120.0f)));
        q0 = q[0]; q1 = q[1]; for (i = 0; i < n; i++) { q0 += c * (X[i] - q0 * e - q1); q1 += c * q0; A[i] += q0 * gn; } q[0] = fm_flush(q0); q[1] = fm_flush(q1);
        q0 = q[2]; q1 = q[3]; for (i = 0; i < n; i++) { q0 += c * (Y[i] - q0 * e - q1); q1 += c * q0; B[i] += q0 * gn; } q[2] = fm_flush(q0); q[3] = fm_flush(q1); }
    e1 = env_to(v, m, dt, &e0); amp *= 1.0f + lean * .4f;
    { float e = e0 * amp, de = (e1 * amp - e) / (float)n; for (i = 0; i < n; i++) { e += de; l[i] += A[i] * e; r[i] += B[i] * e; } }
}
static HOT void v_run(voice_t *v, float *l, float *r, const float *noise, const int32_t *qn, int h)
{
    v_wander(v);
    if (v->m->ks > 0.0f) v_string(v, l, r, noise); else if (v->m->ens) q_section(v, l, r, qn, h); else q_tone(v, l, r, qn, h);
}
