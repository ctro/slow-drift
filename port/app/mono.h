/* The FX screen: a little ribbon synth with a delay. Drawn in the picture's strips, words after. */
#define M_BACK RGB(20, 18, 22)
#define M_LINE RGB(226, 222, 206)
#define M_DIM RGB(96, 92, 92)
#define M_HOT RGB(255, 122, 40)
static const float MX[4] = {32.0f, 90.0f, 150.0f, 208.0f};       /* the four knobs under your hands, in their order */
/* The ribbon is four octaves, C2 to C6, whatever the 27 keys under your fingers say: each is a place on it. */
enum { RIB_LOW = 36, RIB_N = 49 };
static int mono_place(int k) { return (k * (RIB_N - 1) + (NKEYS - 1) / 2) / (NKEYS - 1); }
static float mono_key(int k) { return 10.0f + 220.0f * ((float)k + .5f) / (float)RIB_N; }
static void mono_dial(float x, float y, float r, float v, int hot_, float top, int h)
{
    float a[2], b[2]; int i;
    for (i = 0; i < 11; i++) { float t = -.375f + .075f * (float)i, s = fm_sinf(t * 6.2831853f), c = -fm_cosf(t * 6.2831853f); pic_dot(x + s * (r + 6.0f), y + c * (r + 6.0f), 1.3f, top, h, (float)i <= v * 10.0f + .5f ? M_HOT : M_DIM, 32); }
    pic_dot(x, y, r, top, h, hot_ ? M_HOT : M_LINE, 32); pic_dot(x, y, r - 2.5f, top, h, RGB(38, 35, 40), 32);
    { float t = (-.375f + .75f * v) * 6.2831853f, s = fm_sinf(t), c = -fm_cosf(t); a[0] = x + s * r * .25f; a[1] = y + c * r * .25f; b[0] = x + s * (r - 3.0f); b[1] = y + c * (r - 3.0f); pic_line(a[0], a[1], b[0], b[1], 3.0f, top, h, M_LINE); }
}
static void mono_strip(int32_t y, int32_t h)
{
    float top = (float)y, l = drift_mono_lfo(), g, x; int i, k; uint32_t *w = (uint32_t *)(void *)cv_px, c = (uint32_t)M_BACK | (uint32_t)M_BACK << 16;
    for (i = 0; i < h * 120; i++) w[i] = c;
    /* lamp, wave, and how deep the wobble goes */
    pic_dot(14.0f, 50.0f, 5.0f, top, h, l > 0.0f ? M_HOT : RGB(70, 34, 20), 32);
    if (ui.square) { pic_line(30, 56, 30, 44, 2, top, h, M_LINE); pic_line(30, 45, 40, 45, 2, top, h, M_LINE); pic_line(40, 44, 40, 56, 2, top, h, M_LINE); pic_line(40, 55, 50, 55, 2, top, h, M_LINE); }
    else { pic_line(28, 56, 36, 44, 2, top, h, M_LINE); pic_line(36, 44, 44, 56, 2, top, h, M_LINE); pic_line(44, 56, 52, 44, 2, top, h, M_LINE); }
    mono_dial(98.0f, 50.0f, 8.0f, ui.mk[MK_INT], ui.mhot == MK_INT, top, h); mono_dial(180.0f, 50.0f, 8.0f, ui.mk[MK_MIX], ui.mhot == MK_MIX, top, h);
    for (i = 0; i < 4; i++) mono_dial(MX[i], 100.0f, 17.0f, ui.mk[i], ui.mhot == i, top, h);
    /* the echoes you will get: how far apart, and how they die away or do not */
    for (i = 0, g = 1.0f, x = 12.0f; i < 40 && x < 232.0f && g > .06f; i++) { float t = fm_minf(1.0f, g) * 11.0f; pic_line(x, 158.0f - t, x, 158.0f + t, 3.0f, top, h, i ? M_DIM : M_HOT); g *= 1.2f * ui.mk[MK_FEED]; x += 5.0f * fm_exp2f(ui.mk[MK_TIME] * 4.49f) * .7f + 2.0f; }
    /* the ribbon */
    if (top + (float)h > 178.0f) {
        pic_line(8, 209, 232, 209, 62, top, h, M_LINE); pic_line(10, 209, 230, 209, 58, top, h, M_BACK);
        for (k = 0; k < RIB_N; k++) { int pc = k % 12, black = pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10; x = mono_key(k); if (black) pic_line(x, 181, x, 212, 3.2f, top, h, M_LINE); else if (k && (pc == 0 || pc == 5)) pic_line(x - 2.2f, 181, x - 2.2f, 237, pc ? .9f : 1.4f, top, h, pc ? M_DIM : M_LINE); }
        if (ui.finger >= 0) { x = mono_key(mono_place(ui.finger)) + l * ui.mk[MK_INT] * 12.0f; pic_dot(x, 224.0f, 9.0f, top, h, M_HOT, 16); pic_dot(x, 224.0f, 5.0f, top, h, M_HOT, 32); }
    }
}
static void mono_words(void)
{
    static const char *const N[4] = {"RATE", "CUTOFF", "TIME", "FEEDBACK"}; char t[24]; int i;
    cv_text(10, 8, &FONT_B, "mono delay", M_HOT); world_name(drift_world(), t, sizeof t); cv_text(230 - text_w(&FONT_XS, t), 12, &FONT_XS, t, M_DIM);
    cv_text(114, 45, &FONT_XS, "INT", M_LINE); cv_text(196, 45, &FONT_XS, "MIX", M_LINE);
    for (i = 0; i < 4; i++) cv_text((int32_t)MX[i] - text_w(&FONT_XS, N[i]) / 2, 128, &FONT_XS, N[i], ui.mhot == i ? M_HOT : M_LINE);
    if (plat_ms() < ui.knob_until) { cv_rect(0, 143, 240, 32, M_BACK); { int32_t x = 10; if (ui.p_title[0]) { cv_text(x, 148, &FONT_B, ui.p_title, M_HOT); x += text_w(&FONT_B, ui.p_title) + 8; } cv_text(x, 148, &FONT_B, ui.p_sub, M_LINE); } }
}
