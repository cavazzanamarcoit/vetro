/* SPDX-License-Identifier: GPL-3.0-only */
/* Altre scene di vetro-sfondo: pixel art, anime, mitologia, kawaii, animazioni 2D.
 * Tutto e disegnato dal codice, creature comprese: nessuna immagine da caricare. */

/* ---------- attrezzi ---------- */
static void rett(float x, float y, float w, float h, uint32_t c, float a)
{
    int x0 = x < 0 ? 0 : (int)(x + .5f), y0 = y < 0 ? 0 : (int)(y + .5f), x1 = (int)fminf(x + w + .5f, larg), y1 = (int)fminf(y + h + .5f, alt);
    for (int j = y0; j < y1; j++) striscia(x0, x1, j, c, a);
}
static void trian(float x0, float y0, float x1, float y1, float x2, float y2, uint32_t c, float a)
{
    float ar = (x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0); if (ar < 0) { float t = x1; x1 = x2; x2 = t; t = y1; y1 = y2; y2 = t; }
    float l0 = hypotf(x1 - x0, y1 - y0) + 1e-3f, l1 = hypotf(x2 - x1, y2 - y1) + 1e-3f, l2 = hypotf(x0 - x2, y0 - y2) + 1e-3f;
    RIQUADRO(fminf(x0, fminf(x1, x2)) - 1, fminf(y0, fminf(y1, y2)) - 1, fmaxf(x0, fmaxf(x1, x2)) + 1, fmaxf(y0, fmaxf(y1, y2)) + 1) {
        float d0 = ((x1 - x0) * (py - y0) - (y1 - y0) * (px - x0)) / l0, d1 = ((x2 - x1) * (py - y1) - (y2 - y1) * (px - x1)) / l1, d2 = ((x0 - x2) * (py - y2) - (y0 - y2) * (px - x2)) / l2, k = fminf(d0, fminf(d1, d2)) + .5f;
        if (k > 0) tinta(px, py, c, a * stringi(k));
    }
}
static void arco(float x, float y, float r, float a0, float a1, float w, uint32_t c, float a)
{
    int n = 7; for (int i = 0; i < n; i++) { float p = a0 + (a1 - a0) * i / n, q = a0 + (a1 - a0) * (i + 1) / n; tratto(x + cosf(p) * r, y + sinf(p) * r, x + cosf(q) * r, y + sinf(q) * r, w, w, c, a); }
}
/* una palla con luce in alto a sinistra: a grappoli fa cumuli, chiome, cespugli */
static void palla(float x, float y, float r, uint32_t lu, uint32_t om, float a)
{
    RIQUADRO(x - r - 1, y - r - 1, x + r + 1, y + r + 1) { float u = (px - x) / r, v = (py - y) / r, d = sqrtf(u * u + v * v), k = (1 - d) * r + .5f; if (k > 0) tinta(px, py, mescola(om, lu, liscio(.52f - .42f * u - .75f * v)), a * stringi(k / (1 + r * .05f))); }
}
static void cumulo(float x, float y, float w, float h, int s, uint32_t lu, uint32_t om, float a)
{
    int n = 46; for (int i = 0; i < n; i++) { float f = 1 - (float)i / n, g = cas(i, s) * 2 - 1, r = h * (.16f + .16f * cas(i, s + 1)) * (1.15f - .45f * f); palla(x + g * w * .5f * (1 - .62f * f * f), y - f * h * (.55f + .45f * cas(i, s + 2)) * (1 - .55f * g * g), r, lu, mescola(om, lu, .35f * f), a); }
}
static int chiusi(double t, int i) { return parte(t / (3.6 + 1.9 * cas(i, 301)) + cas(i, 302)) < .04f; }
static void viso(float x, float y, float s, int occhi_chiusi, float q)      /* faccina kawaii */
{
    for (int l = -1; l <= 1; l += 2) {
        ellisse(x + l * 21 * s, y + 7 * s, 6.5f * s, 4 * s, 0, 0xff8fa8, .55f * q);
        if (occhi_chiusi) arco(x + l * 13 * s, y - 2 * s, 4.5f * s, .3f, PI - .3f, 2 * s, 0x4a3344, q);
        else { ellisse(x + l * 13 * s, y - 1 * s, 4 * s, 5.2f * s, 0, 0x3a2838, q); disco(x + l * 13 * s - 1.3f * s, y - 3 * s, 1.6f * s, 0xffffff, q); }
    }
    arco(x - 2.7f * s, y + 5 * s, 2.7f * s, .1f, PI - .1f, 1.7f * s, 0x4a3344, q); arco(x + 2.7f * s, y + 5 * s, 2.7f * s, .1f, PI - .1f, 1.7f * s, 0x4a3344, q);
}
static void micio(float x, float y, float s, uint32_t c, double t, int i, float q)      /* gatto acciambellato */
{
    float b = 1 + .03f * sinf(t * 1.6 + i); uint32_t om = mescola(c, 0x2a1c30, .22f), lu = mescola(c, 0xffffff, .25f);
    for (int k = 0; k < 12; k++) { float a = 2.9f - k * .16f; disco(x + 44 * s + cosf(a + .25f * sinf(t * .9 + i) * k / 12) * -26 * s, y - 14 * s - k * 1.2f * s + sinf(a) * 10 * s, (7.5f - k * .2f) * s, om, q); }
    ellisse(x + 8 * s, y - 20 * s * b, 44 * s, 24 * s * b, 0, c, q); ellisse(x + 14 * s, y - 28 * s * b, 28 * s, 11 * s, .1f, lu, .5f * q);
    for (int k = 0; k < 3; k++) tratto(x + (14 + 10 * k) * s, y - 43 * s * b + k * 2 * s, x + (17 + 10 * k) * s, y - 31 * s * b, 4 * s, 2 * s, om, .8f * q);
    float hx = x - 30 * s, hy = y - 20 * s; trian(hx - 21 * s, hy - 6 * s, hx - 17 * s, hy - 29 * s, hx - 3 * s, hy - 16 * s, c, q); trian(hx + 21 * s, hy - 6 * s, hx + 17 * s, hy - 29 * s, hx + 3 * s, hy - 16 * s, c, q);
    trian(hx - 17 * s, hy - 11 * s, hx - 15 * s, hy - 23 * s, hx - 7 * s, hy - 16 * s, 0xf6a5b5, .8f * q); trian(hx + 17 * s, hy - 11 * s, hx + 15 * s, hy - 23 * s, hx + 7 * s, hy - 16 * s, 0xf6a5b5, .8f * q);
    ellisse(hx, hy, 24 * s, 19 * s, 0, c, q); viso(hx, hy + 1 * s, .72f * s, 1, q); ellisse(x - 10 * s, y - 4 * s, 12 * s, 5.5f * s, 0, lu, q);
}

/* ---------- pixel art: una griglia di quadratini grandi, alta circa 270 ---------- */
static int PX = 4, PW = 480, PH = 270;
static void px_ini(void) { PX = (int)(alt / 270.f + .5f); if (PX * 340 > larg) PX = larg / 340;      /* schermi stretti: quadratini piu piccoli, scena intera */
    if (PX < 1) PX = 1; PW = (larg + PX - 1) / PX; PH = (alt + PX - 1) / PX; }
static void qp(int x, int y, int w, int h, uint32_t c, float a)
{
    int x0 = x < 0 ? 0 : x * PX, y0 = y < 0 ? 0 : y * PX, x1 = (x + w) * PX, y1 = (y + h) * PX; if (x1 > larg) x1 = larg; if (y1 > alt) y1 = alt;
    for (int j = y0; j < y1; j++) striscia(x0, x1, j, c, a);
}
static inline float retino(int x, int y) { return (bayer[y & 7][x & 7] + .5f) / 64; }
static void cielo_px(int y0, int y1, const uint32_t *c, int n)      /* sfumatura a retino, pochi colori */
{
    for (int y = y0; y < y1; y++) for (int x = 0; x < PW; x++) { int i = (int)((float)(y - y0) / (y1 - y0) * (n - 1) + retino(x, y) * .96f); qp(x, y, 1, 1, c[i < 0 ? 0 : i >= n ? n - 1 : i], 1); }
}
typedef struct { float x, y, rx, ry; uint32_t c; } Pezzo;
static void corpo(const Pezzo *p, int n, float ox, float oy, float s, int verso, uint32_t bordo, float a)      /* ellissi a tre toni con contorno: una creatura */
{
    for (int passo = 0; passo < 2; passo++) for (int i = 0; i < n; i++) {
        int minuto = p[i].rx * s < 1.6f || p[i].ry * s < 1.1f; if (!passo && minuto) continue;
        float cx = ox + verso * p[i].x * s, cy = oy + p[i].y * s, rx = p[i].rx * s + (passo ? 0 : 1), ry = p[i].ry * s + (passo ? 0 : 1);
        for (int y = (int)floorf(cy - ry); y <= cy + ry; y++) for (int x = (int)floorf(cx - rx); x <= cx + rx; x++) {
            float u = (x + .5f - cx) / rx, v = (y + .5f - cy) / ry; if (u * u + v * v > 1) continue;
            float l = -.45f * u - .8f * v; qp(x, y, 1, 1, !passo ? bordo : minuto ? p[i].c : l > .42f ? mescola(p[i].c, 0xffffff, .26f) : l < -.42f ? mescola(p[i].c, bordo, .34f) : p[i].c, a);
        }
    }
}
#define CORPO(p, x, y, s, v, b, a) corpo(p, (int)(sizeof(p) / sizeof *(p)), x, y, s, v, b, a)
static void disco_px(float cx, float cy, float r, uint32_t c, float a) { for (int y = (int)(cy - r); y <= cy + r; y++) for (int x = (int)(cx - r); x <= cx + r; x++) if ((x + .5f - cx) * (x + .5f - cx) + (y + .5f - cy) * (y + .5f - cy) < r * r) qp(x, y, 1, 1, c, a); }
static void albero_px(int x, int y, float s, uint32_t c) { const Pezzo p[] = { { 0, -3, 2.6f, 5, 0x8a5a3c }, { -5, -11, 6, 6, c }, { 5, -11, 6, 6, c }, { 0, -17, 7.5f, 7, c }, { 0, -10, 6, 5, c } }; CORPO(p, x, y, s, 1, 0x1f3a34, 1); }

/* villaggio visto dall'alto */
static int laghetto(int x, int y, float m) { float u = (x - .79f * PW) / (64 + m), v = (y - .76f * PH) / (34 + m); return u * u + v * v + .10f * sinf(atan2f(v, u) * 3) < 1; }
static int sentiero(int x, int y) { float a = y - .56f * PH - 5 * sinf(x * .021f), b = x - .47f * PW - 5 * sinf(y * .045f); return fabsf(a) < 10 || (fabsf(b) < 9 && a < 0) || (fabsf(x - .22f * PW - 3 * sinf(y * .06f)) < 7 && a > 0); }
static void casa_px(int x, int y, uint32_t tetto)      /* x, y: angolo in basso a sinistra; 58 x 50 */
{
    const uint32_t B = 0x33283c, M = 0xf3e4c4; uint32_t sc = mescola(tetto, B, .3f), ch = mescola(tetto, 0xffffff, .28f);
    qp(x - 2, y, 62, 3, 0x3f7a46, .55f); qp(x, y - 26, 58, 26, B, 1); qp(x + 1, y - 26, 56, 25, M, 1); qp(x + 1, y - 26, 56, 4, 0xc9b28e, 1); qp(x + 1, y - 5, 56, 4, 0xd8c39c, 1);
    for (int r = 0; r < 26; r++) { int in = r < 6 ? 6 - r : 0; qp(x - 3 + in, y - 50 + r, 64 - 2 * in, 1, B, 1); qp(x - 2 + in, y - 50 + r, 62 - 2 * in, 1, r == 25 || r == 0 ? B : r % 6 == 5 ? sc : r % 6 == 0 ? ch : tetto, 1); if (r % 6 != 5 && r > 0 && r < 25) for (int k = in + (r / 6 & 1) * 5; k < 60 - in; k += 10) qp(x - 2 + k, y - 50 + r, 1, 1, sc, 1); }
    qp(x + 42, y - 58, 9, 11, B, 1); qp(x + 43, y - 57, 7, 9, 0xb8a596, 1); qp(x + 43, y - 57, 7, 2, 0xe0d2c0, 1);
    qp(x + 23, y - 19, 12, 19, B, 1); qp(x + 24, y - 18, 10, 18, 0x9a6038, 1); qp(x + 25, y - 17, 8, 7, 0xb87a48, 1); qp(x + 31, y - 9, 2, 2, 0xf4d060, 1);
    for (int k = 0; k < 2; k++) { int f = x + 6 + k * 34; qp(f, y - 19, 12, 11, B, 1); qp(f + 1, y - 18, 10, 9, 0x8fd4f0, 1); qp(f + 1, y - 18, 10, 3, 0xd6f3fb, 1); qp(f + 5, y - 18, 2, 9, 0xf8f4ea, 1); qp(f - 1, y - 8, 14, 3, 0x8a5a3c, 1); for (int j = 0; j < 4; j++) qp(f + j * 3 + 1, y - 9, 2, 2, j & 1 ? 0xffe070 : 0xf26d7d, 1); }
}
static void d_villaggio(void)
{
    px_ini();
    for (int y = 0; y < PH; y++) for (int x = 0; x < PW; x++) {
        float n = fbm2(x / 34.f, y / 26.f, 3, 3); uint32_t c = n + (retino(x, y) - .5f) * .12f > .52f ? 0x86cf62 : 0x79c35a;
        if (laghetto(x, y, 4)) c = laghetto(x, y, 0) ? (laghetto(x, y - 4, 0) ? (fbm2(x / 20.f, y / 9.f, 8, 2) > .55f ? 0x62b4ee : 0x55a6e6) : 0x3d7fc4) : laghetto(x, y, 2) ? 0xb99a62 : 0xe4cd92;
        else if (sentiero(x, y)) c = !sentiero(x, y - 2) || !sentiero(x - 2, y) || !sentiero(x + 2, y) ? 0xc9a868 : !sentiero(x, y + 2) ? 0xf4e2ae : cas(x * 7 + y * 911, 2) > .97f ? 0xcdb07a : 0xe6cd92;
        else if (cas(x / 5 * 131 + y / 4 * 7177, 5) > .86f && ((x % 5 == 1 && y % 4 > 1) || (x % 5 == 3 && y % 4 > 0) || (x % 5 == 2 && y % 4 == 3))) c = 0x5faa4c;
        qp(x, y, 1, 1, c, 1);
    }
    for (int r = 0; r < 3; r++) for (int x = -4 + (r & 1) * 9; x < PW + 10; x += 18) if (fabsf(x - .47f * PW) > 21 && cas(x, r) > .06f * r) albero_px(x, 12 + r * 12, 1.15f, r & 1 ? 0x3f9a52 : 0x4aa85a);
    casa_px((int)(.27f * PW), (int)(.49f * PH), 0xd8584e); casa_px((int)(.60f * PW), (int)(.47f * PH), 0x4f7fd0); casa_px((int)(.80f * PW), (int)(.50f * PH), 0xe39a3c); casa_px((int)(.06f * PW), (int)(.50f * PH), 0x7d62b8);
    for (int i = 0; i < 13; i++) { int x = (int)(.30f * PW) + i * 8, y = (int)(.66f * PH); qp(x, y, 4, 9, 0x5a4030, 1); qp(x + 1, y + 1, 2, 7, 0xf5ead2, 1); qp(x - 2, y + 3, 9, 2, 0xf5ead2, 1); qp(x - 2, y + 5, 9, 1, 0x9c8468, 1); }
    for (int i = 0; i < 26; i++) { int x = (int)(cas(i, 11) * PW), y = (int)(PH * (.66f + .36f * cas(i, 12))); if (!laghetto(x, y - 6, 24) && fabsf(x - .22f * PW) > 17 && !(y < .74f * PH && x > .27f * PW && x < .54f * PW) && !(x > .27f * PW && x < .29f * PW + 112)) albero_px(x, y + 8, 1.2f, cas(i, 13) > .8f ? 0xe58aa6 : 0x46a357); }
}
static void a_villaggio(double t, double dt, float q)
{
    (void)dt; px_ini(); int f2 = (int)(t * 2) & 1;
    for (int i = 0; i < 46; i++) { int x = (int)(PW * (.68f + .22f * cas(i, 21))), y = (int)(PH * (.64f + .25f * cas(i, 22))), l = 3 + (int)(5 * cas(i, 23)), k = (int)(t * 1.5 + 9 * cas(i, 24)) % 5; if (k < 2 && laghetto(x - 2, y - 5, -3) && laghetto(x + l, y, -3)) qp(x + k, y, l, 1, k ? 0xa9dcf8 : 0xe2f6ff, q); }
    for (int i = 0; i < 70; i++) {      /* erba alta e fiori */
        int x = (int)(PW * .29f) + i % 14 * 7, y = (int)(PH * .74f) + i / 14 * 9, o = sinf(t * 2.2 - x * .06f) > .35f; qp(x + o, y, 1, 3, 0x2f7d46, q); qp(x + 2 + o, y - 2, 1, 5, 0x3f9450, q); qp(x + 4 + o, y, 1, 3, 0x2f7d46, q); qp(x + 1, y + 3, 4, 3, 0x2f7d46, q);
    }
    for (int i = 0; i < 40; i++) { int x = (int)(cas(i, 31) * PW), y = (int)(PH * (.40f + .57f * cas(i, 32))); if (sentiero(x, y + 2) || laghetto(x, y, 6) || y < .51f * PH || (x > .27f * PW && x < .52f * PW && y > .62f * PH)) continue; int o = (f2 + i) & 1; uint32_t c = i % 3 ? i % 3 == 1 ? 0xffe36a : 0xffffff : 0xf77d92; qp(x + 1, y + 2, 1, 3, 0x3f8a48, q); qp(x, y - o, 3, 3, c, q); qp(x + 1, y + 1 - o, 1, 1, 0xe79a2c, q); }
    for (int c = 0; c < 4; c++) for (int i = 0; i < 6; i++) { float f = parte(t * .17 + i / 6.f + c * .3f), cx[] = { .27f, .60f, .80f, .06f }, cy[] = { .49f, .47f, .50f, .50f }; disco_px((int)(cx[c] * PW) + 46 + 9 * f + 2 * sinf(t + i), (int)(cy[c] * PH) - 60 - 26 * f, 1.5f + 3 * f, 0xf6f4f0, q * .75f * (1 - f)); }
    double giro = t * .013; int v = (int)floor(giro) & 1 ? -1 : 1; float g = parte(giro), x = (v > 0 ? g : 1 - g) * (PW + 60) - 30; int p = (int)(t * 6) & 3; float pa = p == 1 ? 1.5f : p == 3 ? -1.5f : 0;
#define SUOLO(x) (.56f * PH + 5 * sinf((x) * .021f) + 4)
    float y = SUOLO(x), xc = x - v * 20, yc = SUOLO(xc), salto = fabsf(sinf(t * 7)) * 3;
    qp((int)x - 5, (int)y - 1, 10, 2, 0x8a7040, .5f * q); const Pezzo om[] = { { -1.5f + pa, -2, 1.9f, 2.4f, 0x3c4a78 }, { 1.5f - pa, -2, 1.9f, 2.4f, 0x3c4a78 }, { -3.4f, -7, 2.4f, 3.4f, 0xf0c040 }, { 0, -7, 3.6f, 3.8f, 0xd84f4a }, { 0, -13.5f, 5, 4.6f, 0xf7cfa8 }, { -1, -16, 5.4f, 3.2f, 0x3f8fd0 }, { 4, -15, 3, 1.2f, 0x2f6fb0 }, { 2.6f, -12.6f, .9f, 1.3f, 0x2a2030 } }; CORPO(om, x, y, 1.15f, v, 0x2a2030, q);
    qp((int)xc - 4, (int)yc - 1, 8, 2, 0x8a7040, .5f * q); const Pezzo am[] = { { -6, -5, 3, 1.8f, 0xf2a848 }, { -2, -11, 1.6f, 3.4f, 0xf2a848 }, { 2.6f, -11, 1.6f, 3.4f, 0xf2a848 }, { 0, -5, 5, 4.6f, 0xfbc85c }, { 1.5f, -3.4f, 2.6f, 2.2f, 0xfff0c8 }, { 2.8f, -6, .9f, 1.2f, 0x2a2030 } }; CORPO(am, xc, yc - salto, 1.05f, v, 0x4a2c20, q);
}

/* incontro fra creature */
static void piattaforma(float cx, float cy, float rx, float ry) { for (int y = (int)(cy - ry); y <= cy + ry + 3; y++) for (int x = (int)(cx - rx); x <= cx + rx; x++) { float u = (x - cx) / rx, v = (y - cy) / ry, w = (y - 3 - cy) / ry; if (u * u + v * v < 1) qp(x, y, 1, 1, u * u + v * v < .62f ? (retino(x, y) > .5f ? 0xc9e88c : 0xbfe080) : 0x9fd069, 1); else if (u * u + w * w < 1) qp(x, y, 1, 1, 0x5f9a4c, 1); } }
static void d_incontro(void)
{
    px_ini(); cielo_px(0, (int)(.42f * PH), (uint32_t[]){ 0x5aa7e8, 0x7dbdf0, 0xa6d6f6, 0xd3edf9, 0xf4f8ec }, 5);
    for (int i = 0; i < 5; i++) { float x = PW * (.08f + .22f * i), y = PH * (.09f + .10f * cas(i, 1)); for (int k = 0; k < 6; k++) disco_px(x + (k - 2.5f) * 8, y - 5 * sinf(k * .63f) * (1 + cas(i * 7 + k, 2)), 6 + 3 * cas(i * 7 + k, 3), 0xffffff, 1); qp((int)x - 26, (int)y + 5, 52, 3, 0xdceefa, 1); }
    for (int l = 0; l < 3; l++) for (int x = 0; x < PW; x++) { int h = (int)(PH * (.42f - (.15f - .045f * l) * fbm1(x / (46.f - 9 * l), 20 + l * 5, 4))); uint32_t c = (uint32_t[]){ 0x9fbfe0, 0x7fb59c, 0x5fa468 }[l]; for (int y = h; y < PH * .45f; y++) qp(x, y, 1, 1, y - h < 2 ? mescola(c, 0xffffff, .3f) : c, 1); }
    cielo_px((int)(.42f * PH), PH, (uint32_t[]){ 0x7cc460, 0x8fd46c, 0xa2de78, 0xb2e684 }, 4);
    for (int i = 0; i < 300; i++) { float z = cas(i, 5); int y = (int)(PH * (.44f + .56f * z)), x = (int)(cas(i, 6) * PW); qp(x, y, 1, 1 + (int)(2 * z), 0x6bb452, 1); qp(x + 2, y - 1, 1, 2 + (int)(2 * z), 0x6bb452, 1); }
    piattaforma(.71f * PW, .56f * PH, 82, 17); piattaforma(.28f * PW, .86f * PH, 104, 23);
}
static void barra_vita(int x, int y, float v, uint32_t c, float q) { qp(x, y, 104, 22, 0x33404a, q); qp(x + 1, y + 1, 102, 20, 0xf8f4de, q); qp(x + 2, y + 18, 100, 2, 0xd6cfae, q); disco_px(x + 11, y + 10, 6, 0x33404a, q); disco_px(x + 11, y + 10, 5, c, q); qp(x + 24, y + 5, 40, 2, 0x8a9298, q); qp(x + 22, y + 10, 76, 6, 0x33404a, q); qp(x + 23, y + 11, 74, 4, 0x6a7680, q); qp(x + 23, y + 11, (int)(74 * v), 4, v > .5f ? 0x54cf6a : v > .22f ? 0xf0c03c : 0xe8574a, q); qp(x + 23, y + 11, (int)(74 * v), 1, 0xffffff, .4f * q); }
static void a_incontro(double t, double dt, float q)
{
    (void)dt; px_ini(); double giro = t / 6; int n = (int)floor(giro), turno = n & 1; float f = parte(giro), at = f < .34f ? f / .34f : -1, colpo = f > .30f && f < .45f; int su = (int)(sinf(t * 2.4) * 1.6f), giu = (int)(sinf(t * 2.1 + 2) * 1.6f);
    float ax = .28f * PW, ay = .86f * PH + 4, bx = .71f * PW, by = .56f * PH + 3; int oa = chiusi(t, 1), ob = chiusi(t, 2);
    float sa = !turno && at >= 0 && at < .3f ? sinf(at / .3f * PI) * 9 : 0, sb = turno && at >= 0 && at < .3f ? -sinf(at / .3f * PI) * 9 : 0; if (colpo) { if (turno) sa = ((int)(t * 24) & 1) * 3 - 1; else sb = ((int)(t * 24) & 1) * 3 - 1; }
    /* un tassetto di brace, di tre quarti */
    float c1 = 2 * sinf(t * 3), c2 = 3 * sinf(t * 3 + .6); const Pezzo brace[] = { { -19, -15 + c1, 7, 4.5f, 0xe8683a }, { -25, -22 + c1, 5.5f, 6, 0xf79a3a }, { -26 + .4f * c2, -30 + c2, 4, 6, 0xffd95a }, { -8, -4, 5, 5, 0xc9502e }, { 8, -4, 5, 5, 0xc9502e }, { 0, -15 + su * .4f, 14, 12.5f, 0xe8683a }, { 4, -11 + su * .4f, 8.5f, 8.5f, 0xffe2b0 }, { 0, -47 + su, 4, 8, 0xe8683a }, { 15, -46 + su, 4, 8, 0xe8683a }, { 0, -46 + su, 1.8f, 5, 0xffb79a }, { 15, -45 + su, 1.8f, 5, 0xffb79a }, { 8, -34 + su, 14, 11.5f, 0xee7644 }, { 14, -29 + su, 7, 5, 0xffe2b0 }, { 17, -31.5f + su, 1.5f, 1, 0x3a2028 }, { 8, -51 + su, 2.4f, 5, 0xffd95a }, { 13, -12 + su * .4f, 3.2f, 5, 0xc9502e } };
    qp((int)ax - 26, (int)ay - 2, 52, 5, 0x6fa84e, .8f * q); CORPO(brace, ax + sa, ay, 1.45f, 1, 0x3a1c24, q);
    for (int k = 0; k < 2; k++) { int ex = (int)(ax + sa + (k ? 21 : 9) * 1.45f), ey = (int)(ay + (-37 + su) * 1.45f); if (oa) qp(ex, ey + 3, 4, 1, 0x3a1c24, q); else { qp(ex, ey, 4, 6, 0x2a1820, q); qp(ex, ey, 2, 2, 0xffffff, q); } }
    /* un draghetto germoglio */
    const Pezzo foglia[] = { { 17, -6, 8, 4, 0x3fa886 }, { 25, -11, 4.5f, 5, 0x9be07a }, { -7, -4, 5, 4.5f, 0x2f8f78 }, { 7, -4, 5, 4.5f, 0x2f8f78 }, { 0, -14 + giu * .4f, 13, 12, 0x46b896 }, { -4, -11 + giu * .4f, 8, 9, 0xe8f6c4 }, { -5, -33 + giu, 14.5f, 12, 0x4fc4a0 }, { -13, -28 + giu, 7.5f, 5, 0xe8f6c4 }, { -10, -51 + giu, 7, 3.6f, 0x8fd860 }, { 4, -52 + giu, 7, 3.6f, 0x9be07a }, { -3, -47 + giu, 1.6f, 4, 0x5a9a48 }, { -17, -29.5f + giu, 1.2f, .9f, 0x1c4a48 }, { -12, -14 + giu * .4f, 3, 4.6f, 0x2f8f78 } };
    qp((int)bx - 22, (int)by - 2, 46, 4, 0x6fa84e, .8f * q); CORPO(foglia, bx + sb, by, 1.15f, 1, 0x143a3c, q);
    for (int k = 0; k < 2; k++) { int ex = (int)(bx + sb + (k ? -3 : -15) * 1.15f), ey = (int)(by + (-37 + giu) * 1.15f); if (ob) qp(ex, ey + 3, 4, 1, 0x143a3c, q); else { qp(ex, ey, 3, 5, 0x0e2a30, q); qp(ex, ey, 1, 2, 0xffffff, q); } }
    if (at > .25f && at < 1) { float k = (at - .25f) / .75f, x0 = turno ? bx - 24 : ax + 38, y0 = turno ? by - 34 : ay - 46, x1 = turno ? ax + 18 : bx - 12, y1 = turno ? ay - 34 : by - 26; for (int j = 0; j < 9; j++) { float z = k - j * .035f; if (z < 0) continue; float x = x0 + (x1 - x0) * z, y = y0 + (y1 - y0) * z - 34 * sinf(PI * z) + 3 * sinf(j * 2 + t * 20); disco_px(x, y, 6 - j * .55f, turno ? (j < 2 ? 0xf2ffd0 : 0x7fd858) : (j < 2 ? 0xfff2b0 : j < 5 ? 0xffb43c : 0xee5a30), q * (1 - j * .08f)); } }
    if (colpo) { float k = (f - .30f) / .15f, x = turno ? ax + 14 : bx - 8, y = turno ? ay - 34 : by - 26; for (int j = 0; j < 10; j++) { float a = j * .628f; for (int z = 0; z < 4; z++) qp((int)(x + cosf(a) * (8 + 26 * k + z * 2)), (int)(y + sinf(a) * (8 + 26 * k + z * 2)), 2, 2, j & 1 ? 0xffffff : 0xffe25a, q * (1 - k)); } }
    int r = n % 10; float va = 1 - .16f * (r / 2 + (r & 1 && f > .34f)), vb = 1 - .16f * ((r + 1) / 2 + (!(r & 1) && f > .34f)); barra_vita((int)(.40f * PW), (int)(.17f * PH), vb, 0x4fc4a0, q); barra_vita((int)(.54f * PW), (int)(.76f * PH), va, 0xee7644, q);
}

/* falo nel bosco */
static void pino_px(int x, int y, int h, uint32_t c) { for (int k = 0; k < h; k++) { int w = 1 + (int)((k % (h / 4 + 1)) * .42f + k * .16f); qp(x - w, y - h + k, 2 * w + 1, 1, c, 1); if (w > 2) qp(x - w, y - h + k, 1 + w / 3, 1, mescola(c, 0x9ab8d8, .14f), 1); } }
static void d_falo(void)
{
    px_ini(); cielo_px(0, (int)(.72f * PH), (uint32_t[]){ 0x0b1030, 0x121a44, 0x1c2a5c, 0x2c4074, 0x4a5f8c }, 5);
    for (int i = 0; i < 150; i++) qp((int)(cas(i, 1) * PW), (int)(cas(i, 2) * PH * .55f), 1, 1, 0xdfe8ff, .25f + .7f * cas(i, 3));
    for (int i = 0; i < 700; i++) { float u = cas(i, 4), g = cas(i, 5) + cas(i, 6) - 1; qp((int)(u * PW), (int)(PH * (.06f + .42f * u + .11f * g)), 1, 1, i % 3 ? 0x5f6fb0 : 0xa8a6e0, .16f + .3f * cas(i, 7)); }
    float mx = .80f * PW, my = .19f * PH; disco_px(mx, my, 24, 0x2a3a70, .6f); disco_px(mx, my, 16, 0xf6efd2, 1); disco_px(mx - 5, my - 3, 3, 0xdcd2b0, 1); disco_px(mx + 5, my + 5, 2.4f, 0xdcd2b0, 1); disco_px(mx + 4, my - 7, 1.6f, 0xdcd2b0, 1);
    for (int l = 0; l < 3; l++) for (int x = -6; x < PW + 8; x += 7 + 3 * l) { int j = x + (int)(cas(x, l) * 6); pino_px(j, (int)(PH * (.66f + .035f * l) + 4 * sinf(j * .03f + l)), (int)((34 + 17 * l) * (.65f + .6f * cas(x, 10 + l))), (uint32_t[]){ 0x24365c, 0x182848, 0x0f1b32 }[l]); }
    for (int y = (int)(.70f * PH); y < PH; y++) for (int x = 0; x < PW; x++) { float u = (x - .5f * PW) / (.34f * PW), v = (y - .84f * PH) / (.17f * PH), k = 1.15f - sqrtf(u * u + v * v) + (retino(x, y) - .5f) * .34f; if (y < .715f * PH + 3 * sinf(x * .05f)) { qp(x, y, 1, 1, 0x0f1b32, 1); continue; } qp(x, y, 1, 1, k > .82f ? 0x9a6a3a : k > .52f ? 0x6a5236 : k > .24f ? 0x3c4a34 : 0x1c2f30, 1); }
    for (int i = 0; i < 260; i++) { int x = (int)(cas(i, 21) * PW), y = (int)(PH * (.74f + .26f * cas(i, 22))); float d = fabsf(x - .5f * PW) / PW; qp(x, y, 1, 2, d < .15f ? 0xb88a48 : 0x2f4a3c, 1); qp(x + 2, y + 1, 1, 1, d < .15f ? 0xb88a48 : 0x2f4a3c, 1); }
    int tx = (int)(.29f * PW), ty = (int)(.86f * PH);      /* tenda */
    for (int k = 0; k < 50; k++) { int w = k * 40 / 50; qp(tx - w - 1, ty - 50 + k, 2 * w + 30 - k / 4, 1, 0x241c30, 1); qp(tx + w, ty - 50 + k, 28 - k / 4, 1, 0x9a4a38, 1); qp(tx - w, ty - 50 + k, 2 * w, 1, k % 12 < 6 ? 0xd8764a : 0xe8925c, 1); if (k > 14) { int a = (k - 14) * 15 / 36; qp(tx - a, ty - 50 + k, 2 * a, 1, 0x3a2434, 1); qp(tx - a, ty - 50 + k, 1, 1, 0xf8c080, 1); qp(tx + a, ty - 50 + k, 1, 1, 0xf8c080, 1); } }
    const Pezzo tr[] = { { 0, 0, 19, 5, 0x7a5034 }, { 19, 0, 4, 5, 0xc99a68 }, { 19, 0, 2, 2.6f, 0xa87848 } }; CORPO(tr, .69f * PW, .87f * PH, 1.2f, 1, 0x241a24, 1);
    for (int i = 0; i < 9; i++) { float a = i * .7f; const Pezzo s[] = { { 0, 0, 4, 3, 0x6f7284 } }; CORPO(s, .5f * PW + cosf(a) * 21, .855f * PH + sinf(a) * 7, 1, 1, 0x20202c, 1); }
}
static void a_falo(double t, double dt, float q)
{
    (void)dt; px_ini(); float fx = .5f * PW, fy = .855f * PH; int passo = (int)(t * 12);
    for (int i = 0; i < 26; i++) { float b = sinf(t * (1 + 2 * cas(i, 31)) + i); if (b > .2f) { int x = (int)(cas(i, 32) * PW), y = (int)(cas(i, 33) * PH * .42f); qp(x, y, 1, 1, 0xffffff, q * b); if (b > .85f) { qp(x - 1, y, 3, 1, 0xffffff, .5f * q); qp(x, y - 1, 1, 3, 0xffffff, .5f * q); } } }
    float lu = .5f + .5f * rum1(t * 7, 40); for (int y = -13; y < 14; y++) for (int x = -52; x < 53; x++) { float d = sqrtf(x * x / 2600.f + y * y / 170.f); if (1 - d + (retino(x + 64, y + 64) - .5f) * .5f > .45f - .2f * lu && d < 1) qp((int)fx + x, (int)fy + y, 1, 1, 0xffb050, .22f * q); }
    qp((int)fx - 12, (int)fy - 1, 24, 4, 0x4a2c20, q); qp((int)fx - 9, (int)fy - 4, 18, 4, 0x6a4028, q); qp((int)fx - 12, (int)fy, 3, 2, 0xc08a58, q); qp((int)fx + 9, (int)fy, 3, 2, 0xc08a58, q);
    static const uint32_t fu[] = { 0xe0452c, 0xf5802e, 0xffc040, 0xfff3b0 };
    for (int l = 0; l < 4; l++) for (int x = -13 + 3 * l; x <= 13 - 3 * l; x++) { float w = 13.5f - 3 * l, k = 1 - x * x / (w * w), h = (32 - 7 * l) * k * (.55f + .75f * rum1(x * .33f + passo * .55f, 50 + l) * rum1(x * .5f - passo * .8f, 60 + l) + .25f); if (h > 0) qp((int)fx + x + (int)(sinf(t * 5 + h * .2f) * h * .05f), (int)(fy - 2 - h), 1, (int)h, fu[l], q); }
    for (int i = 0; i < 26; i++) { double u = t / (1.8 + 1.6 * cas(i, 41)) + cas(i, 42); int e = (int)floor(u) * 37 + i; float f = parte(u); qp((int)(fx + (cas(e, 43) - .5f) * 22 + 12 * f * sinf(t * 2 + i)), (int)(fy - 18 - 78 * f), 1, 1, f < .5f ? 0xffd060 : 0xf07038, q * (1 - f)); }
    float b = sinf(t * 1.5) * .5f; const Pezzo volpe[] = { { 13, -4, 9, 5, 0xe07a3c }, { 18, -7, 5, 4, 0xfff0dc }, { 0, -8 - b, 15, 8 + b, 0xe07a3c }, { -13, -14, 2.4f, 4, 0xe07a3c }, { -5, -14, 2.4f, 4, 0xe07a3c }, { -10, -7, 8, 6, 0xec8a48 }, { -14, -4.6f, 4.5f, 3, 0xfff0dc }, { -18, -5.4f, 1.2f, 1, 0x2a1c28 } }; CORPO(volpe, .635f * PW, .93f * PH, 1.25f, 1, 0x2a1824, q); qp((int)(.635f * PW - 13.5f), (int)(.93f * PH - 9), 4, 1, 0x2a1824, q);
    for (int i = 0; i < 3; i++) { float f = parte(t * .3 + i / 3.f); int x = (int)(.61f * PW - 6 + 9 * f), y = (int)(.93f * PH - 22 - 17 * f), s = 2 + (int)(2 * f); qp(x, y, s + 1, 1, 0xe8ecff, q * (1 - f)); for (int k = 1; k < s; k++) qp(x + s - k, y + k, 1, 1, 0xe8ecff, q * (1 - f)); qp(x, y + s, s + 1, 1, 0xe8ecff, q * (1 - f)); }
    for (int i = 0; i < 12; i++) { float o = sinf(t * (.8 + cas(i, 51)) + i * 2); if (o > .1f) qp((int)(PW * cas(i, 52) + 9 * sinf(t * .4 + i)), (int)(PH * (.62f + .2f * cas(i, 53)) + 5 * sinf(t * .6 + i * 2)), 2, 2, 0xd4f56a, q * o); }
}

/* metropoli sotto la pioggia */
#define STRADA (.80f * PH)
static void d_metropoli(void)
{
    px_ini(); cielo_px(0, (int)STRADA, (uint32_t[]){ 0x0d0b24, 0x1a1238, 0x30194e, 0x552560, 0x8a3a6c }, 5); disco_px(.24f * PW, .21f * PH, 25, 0x5a2f66, .7f); disco_px(.24f * PW, .21f * PH, 18, 0xf7d9c8, 1); disco_px(.24f * PW - 5, .21f * PH + 3, 4, 0xe5b9b2, 1); disco_px(.24f * PW + 6, .21f * PH - 5, 3, 0xe5b9b2, 1);
    for (int l = 0; l < 3; l++) { int x = -(int)(20 * cas(l, 1)); for (int i = 0; x < PW; i++) {
        int w = 22 + (int)(26 * cas(i, 2 + l)) + l * 6, h = (int)(PH * ((.62f - .13f * l) * (.45f + .6f * cas(i, 5 + l)))), y = (int)STRADA - h; uint32_t c = (uint32_t[]){ 0x35204f, 0x221a42, 0x141230 }[l];
        qp(x, y, w, h, c, 1); qp(x, y, 1, h, mescola(c, 0xc070b0, .3f), 1); qp(x, y, w, 1, mescola(c, 0xe08ac0, .4f), 1); if (cas(i, 8 + l) > .5f) { qp(x + w / 2, y - 9, 1, 9, c, 1); qp(x + w / 2, y - 10, 1, 1, 0xff4a5a, 1); } if (cas(i, 9 + l) > .6f) { qp(x + 5, y - 6, 9, 6, c, 1); }
        for (int j = y + 5; j < STRADA - 12; j += 6 + l) for (int k = x + 4; k < x + w - 4; k += 5 + l) if (cas(j * 911 + k + l * 37, 12) > .62f) qp(k, j, 2 + (l > 1), 3, (uint32_t[]){ 0xffd27a, 0xffb070, 0x7fe0f0, 0xf7e6b8 }[(int)(cas(j * 13 + k, 13) * 4)], .35f + .25f * l);
        x += w + (l ? (int)(5 * cas(i, 14)) : 0); } }
    for (int y = (int)STRADA; y < PH; y++) for (int x = 0; x < PW; x++) qp(x, y, 1, 1, y < STRADA + 4 ? 0x3a3458 : mescola(0x1a1734, 0x0f0e22, (y - STRADA) / (PH - STRADA) + (retino(x, y) - .5f) * .3f), 1);
    int v = (int)(.60f * PH); for (int x = 10; x < PW; x += 74) { qp(x, v + 9, 9, (int)STRADA - v - 6, 0x2c2850, 1); qp(x, v + 9, 2, (int)STRADA - v - 6, 0x4c4478, 1); qp(x - 7, v + 8, 23, 5, 0x2c2850, 1); } qp(0, v, PW, 9, 0x3a3464, 1); qp(0, v, PW, 1, 0x6a5c98, 1); qp(0, v + 8, PW, 1, 0x1c1838, 1);
    for (int i = 0; i < 9; i++) { int x = (int)(PW * (.04f + .112f * i)), y = (int)STRADA - 1, w = 40; uint32_t c = (uint32_t[]){ 0xff5a9c, 0x4fe0ea, 0xffc24a, 0x9a7cff }[i & 3]; qp(x, y - 30, w, 31, 0x1c1734, 1); qp(x + 2, y - 20, w - 4, 19, mescola(c, 0xfff0d8, .55f), 1); qp(x + 2, y - 12, w - 4, 1, 0x3a2c48, .5f); for (int k = 0; k < w; k += 5) qp(x + k, y - 27, 5, 6, k / 5 & 1 ? 0xf6ead8 : c, 1); qp(x + 26, y - 18, 9, 18, 0x33284c, 1); for (int k = 0; k < 4; k++) qp(x + 4 + k * 5, y - 10 + (k & 1), 3, 8, mescola(0x4a3a60, c, .35f), 1); }
}
static void a_metropoli(double t, double dt, float q)
{
    (void)dt; px_ini(); int v = (int)(.60f * PH);
    for (int i = 0; i < 9; i++) { uint32_t c = (uint32_t[]){ 0xff5a9c, 0x4fe0ea, 0xffc24a, 0x9a7cff }[i & 3]; float o = parte(t * .23 + cas(i, 31)) < .06f && (int)(t * 17) & 1 ? .3f : 1; int x = (int)(PW * (.04f + .112f * i)), y0 = (int)STRADA + 6; for (int y = y0; y < PH; y += 2) { int w = 17 + (y - y0) / 5, d = (int)(2.2f * sinf(y * .7f + t * 3 + i)); qp(x + 20 - w + d, y, 2 * w, 1, c, q * o * .30f * (1 - (float)(y - y0) / (PH - y0))); }
        if (i % 2 == 0) { int sx = x + 43, sy = (int)(.40f * PH) + (int)(20 * cas(i, 32)); if (sy > v - 50) sy = v - 50; qp(sx, sy, 13, 46, 0x120e28, q); qp(sx + 1, sy + 1, 11, 44, c, q * .22f * o); for (int k = 0; k < 4; k++) for (int j = 0; j < 7; j++) for (int z = 0; z < 7; z++) if (cas(k * 71 + j * 7 + (z > 3 ? 6 - z : z) + i * 501, 33) > .45f) qp(sx + 3 + z, sy + 4 + k * 10 + j, 1, 1, mescola(c, 0xffffff, .35f), q * o); } }
    for (int i = 0; i < 30; i++) if ((int)(t * .3 + cas(i, 34) * 9) % 3 == 0) qp((int)(cas(i, 35) * PW), (int)(PH * (.22f + .34f * cas(i, 36))), 2, 3, 0xffe2a0, .7f * q);
    float f = parte(t * .045) * 1.9f; int tx = (int)(PW * 1.05f - f * (PW * 1.1f + 330));      /* treno sopraelevato */
    if (f < 1.02f) for (int k = 0; k < 4; k++) { int x = tx + k * 82; qp(x, v - 23, 80, 23, 0x141028, q); qp(x + 1, v - 22, 78, 20, 0xe8e6f2, q); qp(x + 1, v - 7, 78, 3, 0xff5a9c, q); for (int j = 0; j < 6; j++) { qp(x + 5 + j * 12, v - 18, 9, 8, 0xffe9a8, q); if (cas(k * 9 + j, 37) > .5f) { qp(x + 8 + j * 12, v - 14, 4, 4, 0x4a3a58, q); qp(x + 9 + j * 12, v - 16, 2, 2, 0x4a3a58, q); } } if (!k) { qp(x + 1, v - 18, 3, 7, 0x4fe0ea, q); qp(x - 14, v - 6, 15, 3, 0xfff4c0, .35f * q); } }
    for (int i = 0; i < 230; i++) { float z = cas(i, 38), y = parte(t * (1.1 + .7 * z) + cas(i, 39)) * (PH + 14) - 7, x = parte(cas(i, 40) - t * .05 * z) * (PW + 30) - y * .12f; qp((int)x, (int)y, 1, 3 + (int)(4 * z), 0xa8b8e8, q * (.16f + .26f * z)); }
    for (int i = 0; i < 34; i++) { double u = t * 2.4 + cas(i, 42); int e = (int)floor(u) * 41 + i; float g = parte(u); int x = (int)(cas(e, 43) * PW), y = (int)(STRADA + 5 + (PH - STRADA - 6) * cas(e, 44)), w = 1 + (int)(4 * g); qp(x - w, y, 2 * w, 1, 0xb8c8f8, q * .5f * (1 - g)); }
    int ox = (int)(PW * (parte(t * .012) * 1.2f - .1f)), oy = (int)(STRADA + 24), p = (int)(t * 5) & 1; const Pezzo uo[] = { { -2.f + p, -2, 1.8f, 3, 0x2a2848 }, { 2.f - p, -2, 1.8f, 3, 0x2a2848 }, { 0, -9, 4, 6, 0xf0b840 }, { 0, -17, 3.6f, 3.6f, 0xf4c8a8 }, { 3, -13, .8f, 9, 0x2a2848 }, { 2, -24, 11, 4, 0xe0446a } }; CORPO(uo, ox, oy, 1.1f, 1, 0x120e24, q);
}

/* fondale marino */
static void d_fondale(void)
{
    px_ini(); cielo_px(0, PH, (uint32_t[]){ 0x7fe0ea, 0x4cc0dc, 0x2c98c8, 0x1f72ae, 0x18508e, 0x12356c }, 6);
    for (int i = 0; i < 8; i++) for (int y = 0; y < .8f * PH; y++) { int w = 5 + (int)(14 * cas(i, 1)) + y / 14, x = (int)(PW * (.05f + .13f * i)) - y / 3; for (int k = 0; k < w; k++) if (retino(x + k + 512, y) > .35f + .65f * y / (.8f * PH)) qp(x + k, y, 1, 1, 0xd8fbf4, .20f); }
    for (int l = 0; l < 2; l++) for (int x = 0; x < PW; x++) { int h = (int)(PH * (.80f - (.30f - .12f * l) * powf(fbm1(x / (40.f - 9 * l), 31 + l * 4, 4), 1.5f))); for (int y = h; y < PH; y++) qp(x, y, 1, 1, l ? 0x1a4f86 : 0x2468a2, 1); }
    for (int x = 0; x < PW; x++) { int h = (int)(PH * .87f + 5 * sinf(x * .023f) + 3 * sinf(x * .061f)); for (int y = h; y < PH; y++) qp(x, y, 1, 1, y < h + 2 ? 0xf6e6b0 : (y - h) % 9 == (int)(4 + 2 * sinf(x * .13f)) ? 0xc8a86c : retino(x, y) > .7f ? 0xd8bc80 : 0xe4cb92, 1); }
    int nx = (int)(.67f * PW), ny = (int)(.90f * PH);      /* rovine: colonne spezzate e un arco */
    for (int k = 0; k < 4; k++) { int x = nx + k * 27, h = (int[]){ 62, 62, 38, 20 }[k]; qp(x - 1, ny - h - 1, 14, h + 2, 0x2c5470, 1); for (int j = 0; j < 12; j++) qp(x + j, ny - h, 1, h, (uint32_t[]){ 0xc8dcd4, 0xa8c4c4, 0x86a8b0 }[j % 4 == 3 ? 2 : j > 6], 1); qp(x - 3, ny - 5, 18, 5, 0xb4ccc8, 1); if (k < 2) qp(x - 3, ny - h - 4, 18, 5, 0xd4e4dc, 1); } qp(nx - 6, ny - 75, 48, 10, 0x2c5470, 1); qp(nx - 5, ny - 74, 46, 8, 0xc0d6d0, 1); qp(nx - 5, ny - 68, 46, 2, 0x86a8b0, 1); for (int i = 0; i < 60; i++) qp(nx - 5 + (int)(95 * cas(i, 3)), ny - 72 + (int)(72 * cas(i, 4) * cas(i, 5)), 3, 2, 0x4f9a7c, .8f);
    for (int i = 0; i < 17; i++) { int x = (int)(PW * cas(i, 6)), y = (int)(PH * (.90f + .07f * cas(i, 7))); uint32_t c = (uint32_t[]){ 0xf2607a, 0xf79a4a, 0xb06ae0, 0xf5cf50 }[i & 3]; if (x > .64f * PW && x < .88f * PW) continue; if (i % 3) for (int b = 0; b < 7; b++) { int h = 9 + (int)(17 * cas(i * 9 + b, 8)), dx = (b - 3) * 4; for (int k = 0; k < h; k++) { int px = x + dx * k / h; qp(px - 1, y - k, 4, 1, mescola(c, 0x3a1c50, .6f), 1); } for (int k = 0; k < h; k++) { int px = x + dx * k / h; qp(px, y - k, 2, 1, k > h - 3 ? mescola(c, 0xffffff, .4f) : c, 1); } } else { const Pezzo s[] = { { -6, -4, 6, 5, c }, { 6, -4, 6, 5, c }, { 0, -8, 7, 6, c } }; CORPO(s, x, y, 1, 1, mescola(c, 0x2a1840, .65f), 1); } }
}
static void a_fondale(double t, double dt, float q)
{
    (void)dt; px_ini();
    for (int i = 0; i < 26; i++) { int x = (int)(PW * cas(i, 21)), h = 18 + (int)(48 * cas(i, 22)); if (x > .64f * PW && x < .88f * PW) h /= 3; uint32_t c = i & 1 ? 0x2f9a68 : 0x4fb85c; for (int k = 0; k < h; k++) { int o = (int)(sinf(t * 1.3 + k * .11f + i) * k * .11f); qp(x + o - (k / 3 & 1), (int)(.95f * PH) - k, 3, 1, k % 6 == 0 ? mescola(c, 0xffffff, .3f) : c, q); } }
    for (int g = 0; g < 4; g++) for (int i = 0; i < 9; i++) { int v = g & 1 ? -1 : 1; float x = parte(cas(g, 23) + v * t * (.010 + .006 * cas(g, 24))) * (PW + 160) - 80 + (cas(g * 9 + i, 25) - .5f) * 86, y = PH * (.17f + .15f * g) + (cas(g * 9 + i, 26) - .5f) * 42 + 3 * sinf(t * 1.4 + i), k = 1.4f * sinf(t * 9 + i); uint32_t c = (uint32_t[]){ 0xffb53c, 0xf26a8a, 0xf8ec7a, 0x8af0d8 }[g]; const Pezzo p[] = { { -5.5f, k * .4f, 2.2f, 2.8f + fabsf(k) * .4f, mescola(c, 0xffffff, .2f) }, { 0, 0, 4.6f, 2.9f, c }, { 2.4f, -.7f, .8f, .8f, 0x14243c } }; CORPO(p, x, y, g == 0 ? 1.25f : 1, v, 0x123458, q); }
    float tx = parte(t * .009 + .3) * (PW + 120) - 60, ty = .42f * PH + 7 * sinf(t * .7), r = 4 * sinf(t * 1.5); const Pezzo ta[] = { { -13, 3 + r * .4f, 5, 2.4f, 0x5fae78 }, { 9, 6 + r, 3.6f, 7, 0x6fc088 }, { 18, -3, 5.4f, 4.4f, 0x7fcf94 }, { 0, 2, 13, 5, 0xe8dca0 }, { 0, -2, 14, 7.5f, 0x8a6a40 }, { -5, -4, 3.4f, 2.6f, 0xb08a54 }, { 3, -5, 3.4f, 2.6f, 0xb08a54 }, { 20, -4, .9f, 1.2f, 0x14243c } }; CORPO(ta, tx, ty, 1.4f, 1, 0x1a3044, q);
    for (int i = 0; i < 5; i++) { float x = PW * (.12f + .2f * i) + 13 * sinf(t * .2 + i), y = PH * (.18f + .3f * cas(i, 27)) - 8 * sinf(t * .9 + i), s = 1 + .16f * sinf(t * 1.8 + i * 2); uint32_t c = i & 1 ? 0xf2a8e4 : 0xb8b4ff; for (int k = -3; k <= 3; k++) for (int j = 0; j < 17; j += 1) qp((int)(x + k * 2.2f + 2 * sinf(j * .4f - t * 2.4 + k)), (int)y + 2 + j, 1, 1, c, q * (.75f - j * .04f)); disco_px(x, y, 9 * s, mescola(c, 0x3060a0, .35f), .55f * q); disco_px(x, y - 1, 7 * s, c, .85f * q); qp((int)x - 4, (int)y - 5, 3, 2, 0xffffff, q); }
    for (int i = 0; i < 44; i++) { double u = t * (.06 + .07 * cas(i, 28)) + cas(i, 29); float f = parte(u); int x = (int)(PW * cas(i % 9, 30) + 4 * sinf(t * 2 + i)), y = (int)(PH * (.93f - f)), s = 1 + (int)(3 * cas(i, 31)); if (s < 3) qp(x, y, s, s, 0xe0fcff, .75f * q); else { qp(x + 1, y, s - 2 + 1, 1, 0xe0fcff, q * .8f); qp(x + 1, y + s, s - 1, 1, 0xe0fcff, q * .6f); qp(x, y + 1, 1, s - 1, 0xe0fcff, q * .8f); qp(x + s, y + 1, 1, s - 1, 0xe0fcff, q * .6f); } }
}

/* ---------- anime: estate ---------- */
static void palo(float x, float y0, float y1, float w) { tratto(x, y0, x, y1, w, w * 1.25f, 0x3b4458, 1); for (int k = 0; k < 2; k++) { float y = y0 + (26 + 34 * k) * S; tratto(x - (58 - 12 * k) * S, y, x + (58 - 12 * k) * S, y, 7 * S, 7 * S, 0x3b4458, 1); for (int j = -1; j <= 1; j += 2) rett(x + j * (46 - 12 * k) * S - 4 * S, y - 14 * S, 8 * S, 12 * S, 0xe8ecf0, 1); } ellisse(x + 13 * S, y0 + 110 * S, 14 * S, 27 * S, 0, 0x6a7688, 1); }
static void d_estate(void)
{
    fascia(0, 1, (uint32_t[]){ 0x0f55b8, 0x2a80dc, 0x62b4f0, 0xc2e8f8, 0xeaf6ee }, (float[]){ 0, .26f, .48f, .66f, .74f }, 5);
    cumulo(.70f * larg, .70f * alt, .62f * larg, .60f * alt, 11, 0xffffff, 0x86aede, 1); cumulo(.62f * larg, .72f * alt, .42f * larg, .26f * alt, 61, 0xffffff, 0x9cc0e8, 1); cumulo(.18f * larg, .70f * alt, .40f * larg, .24f * alt, 31, 0xffffff, 0x9cc0e8, 1); cumulo(.95f * larg, .71f * alt, .30f * larg, .20f * alt, 51, 0xffffff, 0xa6c8ec, 1);
    fascia(.685f, .80f, (uint32_t[]){ 0x3f9ad2, 0x1f6cb0 }, (float[]){ .685f, .80f }, 2); for (int i = 0; i < 500; i++) { float z = cas(i, 1), y = alt * (.688f + .11f * z), x = cas(i, 2) * larg; tratto(x, y, x + (8 + 46 * z) * S, y, 1.5f * S, .6f * S, 0xd8f4ff, .5f); }
    float *p = profilo(); for (int x = 0; x < larg; x++) p[x] = alt * (.66f + .035f * liscio((float)x / larg / .24f) + (x > .24f * larg ? .1f : 0) - .02f * fbm1(x / (30 * S), 9, 3)); sotto(p, 0x3f8f5c, 0x2c7450, 80 * S, 1);
    for (int x = 0; x < larg; x++) { float u = (float)x / larg; p[x] = alt * (.92f - .22f * expf(-powf((u - .10f) / .34f, 2)) + .012f * sinf(u * 14)); } sotto(p, 0x74c04a, 0x2f8038, 260 * S, 1);
    for (int i = 0; i < 9000; i++) { float x = cas(i, 3) * larg, y = p[(int)x] + (alt - p[(int)x]) * cas(i, 4), h = (10 + 22 * (y / alt - .6f)) * S; tratto(x, y, x + (cas(i, 5) - .3f) * 8 * S, y - h, 2.2f * S, .6f * S, mescola(cas(i, 6) < .5f ? 0x4fa040 : 0xa2dc5c, 0x276a34, stringi((y - p[(int)x]) / (330 * S))), .7f); }
    float px_[] = { .055f, .27f, .53f, .86f }, py_[] = { .19f, .33f, .43f, .50f }, sc[] = { 1.5f, 1, .75f, .55f }; for (int i = 0; i < 4; i++) palo(px_[i] * larg, py_[i] * alt, p[(int)(px_[i] * larg)] + 6 * S, 15 * S * sc[i]);
    for (int i = -1; i < 4; i++) for (int k = 0; k < 4; k++) { float d = (k & 1 ? 46 : -46) * S, z = (k / 2) * 34 * S + 12 * S, x0 = i < 0 ? -.2f * larg : px_[i] * larg + d, y0 = i < 0 ? .02f * alt + z : py_[i] * alt + z, x1 = i == 3 ? 1.1f * larg : px_[i + 1] * larg + d, y1 = i == 3 ? .53f * alt + z : py_[i + 1] * alt + z, ax = x0, ay = y0; for (int j = 1; j <= 26; j++) { float f = j / 26.f, x = x0 + (x1 - x0) * f, y = y0 + (y1 - y0) * f + 46 * S * 4 * f * (1 - f); tratto(ax, ay, x, y, 1.8f * S, 1.8f * S, 0x2c3850, .8f); ax = x; ay = y; } }
}
static void a_estate(double t, double dt, float q)
{
    (void)dt;
    for (int i = 0; i < 260; i++) { float x = larg * (i + cas(i, 11)) / 260, h = (46 + 80 * cas(i, 12)) * S, v = (sinf(t * 1.3 - x / (190 * S)) * .6f + .4f * sinf(t * 2.9 + i)) * h * .22f + h * .12f, y = alt + 6 * S; uint32_t c = mescola(0x2f8a3c, 0xa8e060, cas(i, 13)); tratto(x, y, x + v * .4f, y - h * .55f, 5 * S, 4 * S, c, q); tratto(x + v * .4f, y - h * .55f, x + v, y - h, 4 * S, .7f * S, mescola(c, 0xffffff, .15f), q); }
    for (int i = 0; i < 6; i++) { float x = larg * (1.1f - 1.2f * parte(t * .011 + i * .021 + (i > 3) * .4)), y = alt * (.22f + .05f * i + .02f * sinf(t * .5 + i)), k = (13 - i) * S, b = sinf(t * 3.4 + i * 1.3) * .5f; for (int s = -1; s <= 1; s += 2) { tratto(x, y, x + s * k, y - k * (.35f + b * .7f), 3.4f * S, 2.6f * S, 0xffffff, q); tratto(x + s * k, y - k * (.35f + b * .7f), x + s * k * 2.1f, y - k * b, 2.6f * S, .7f * S, 0xe4eef8, q); } }
    for (int i = 0; i < 30; i++) { float f = parte(t * (.02 + .02 * cas(i, 14)) + cas(i, 15)), x = larg * (f * 1.1f - .05f), y = alt * (.9f - .5f * cas(i, 16) * f - .1f * cas(i, 17)) + 14 * S * sinf(t * .8 + i), g = .3f * sinf(t + i); for (int k = -2; k <= 2; k++) tratto(x, y, x + sinf(g + k * .5f) * 9 * S, y - cosf(g + k * .5f) * 9 * S, 1 * S, 1.6f * S, 0xffffff, .8f * q); tratto(x, y, x - sinf(g) * 9 * S, y + cosf(g) * 9 * S, 1.2f * S, 1.8f * S, 0xf4ecd8, .8f * q); }
}

/* ---------- anime: il treno sull'acqua ---------- */
#define ACQUA .66f
static void d_treno(void)
{
    fascia(0, ACQUA, (uint32_t[]){ 0x24306c, 0x5a55a4, 0xb473b4, 0xf08fa0, 0xffc99a, 0xffe8bc }, (float[]){ 0, .16f, .32f, .46f, .58f, ACQUA }, 6); alone(.30f * larg, .60f * alt, 700 * S, 0xfff0c0, .7f); disco(.30f * larg, .575f * alt, 62 * S, 0xfffbe6, 1);
    for (int i = 0; i < 9; i++) { float y = alt * (.10f + .045f * i); for (int k = 0; k < 16; k++) { float x = larg * (cas(i, 1) + (k - 8) * .02f), r = (9 + 26 * cas(i * 20 + k, 2) * (1 - abs(k - 8) / 8.5f)) * S; ellisse(x, y, r * 3.4f, r * .55f, 0, mescola(0xfff0d8, 0xd886b8, i / 9.f), .28f); } }
    cumulo(.80f * larg, .65f * alt, .50f * larg, .38f * alt, 21, 0xffe6d0, 0x9a6cae, 1); cumulo(1.0f * larg, .66f * alt, .34f * larg, .22f * alt, 41, 0xffeeda, 0xb87cb4, 1); cumulo(.05f * larg, .66f * alt, .30f * larg, .16f * alt, 71, 0xfff0dc, 0xc88ab4, 1);
    int h = (int)(ACQUA * alt); for (int y = h; y < alt; y++) { float z = (float)(y - h) / (alt - h); for (int x = 0; x < larg; x++) { int sx = x + (int)((1 + 11 * z) * S * sinf(y / ((2 + 9 * z) * S) + 2 * sinf(x / (140 * S)))), sy = h - 1 - (int)((y - h) * 1.55f + 5 * S * sinf(x / (60 * S) + y * .3f) * z); sx = sx < 0 ? 0 : sx >= larg ? larg - 1 : sx; sy = sy < 0 ? 0 : sy; float *a = tf + ((size_t)y * larg + x) * 3, *b = tf + ((size_t)sy * larg + sx) * 3; for (int k = 0; k < 3; k++) a[k] = b[k] * (.88f - .30f * z) + canale(0x30407c, k) * (.10f + .16f * z); } }
    for (int x = 0; x < larg; x++) for (int k = -2; k <= 1; k++) tinta(x, h + k, 0xfff2d8, .30f);
    float y = .765f * alt; for (float x = 0; x < larg; x += 26 * S) rett(x, y + 3 * S, 13 * S, 4 * S, 0x4a3a66, .9f); rett(0, y, larg, 3 * S, 0x2f2850, 1); for (int i = 0; i < 7; i++) { float x = larg * (.05f + .155f * i); tratto(x, y + 4 * S, x, y - 190 * S, 6 * S, 5 * S, 0x33294f, 1); tratto(x, y - 172 * S, x + 58 * S, y - 172 * S, 4 * S, 3 * S, 0x33294f, 1); tratto(x, y - 146 * S, x + 50 * S, y - 170 * S, 2.5f * S, 2 * S, 0x33294f, 1); for (int k = 0; k < 60; k++) rett(x - 3 * S + 3 * S * sinf(k * .5f), y + (8 + k * 2.6f) * S, 6 * S, 2 * S, 0x33294f, .4f * (1 - k / 60.f)); }
    for (int x = 0; x < larg; x++) for (int k = 0; k < 2; k++) tinta(x, (int)(y - 171 * S + 3 * S * sinf(x / (90 * S))) + k, 0x33294f, .6f);
}
static void a_treno(double t, double dt, float q)
{
    (void)dt; stelline(t, q, 50, .22f, 0xffffff); float y = .765f * alt, f = parte(t * .030) * 1.7f, x0 = larg * (1.02f - 1.55f * f), h = 74 * S, w = 262 * S;
    if (f < 1.02f) for (int k = 0; k < 3; k++) {
        float x = x0 + k * (w + 7 * S); rett(x + 3 * S, y - h - 5 * S, w - 6 * S, 6 * S, 0x4a5078, q); rett(x, y - h, w, h - 9 * S, 0xf4e6cc, q); rett(x, y - 34 * S, w, 14 * S, 0xe0584e, q); rett(x, y - 11 * S, w, 5 * S, 0x4a4266, q); for (int j = 0; j < 4; j++) disco(x + (34 + (j / 2) * 158 + (j & 1) * 34) * S, y - 5 * S, 7 * S, 0x2a2444, q);
        for (int j = 0; j < 6; j++) { rett(x + (13 + j * 41) * S, y - h + 9 * S, 31 * S, 26 * S, 0xfff0b4, q); rett(x + (13 + j * 41) * S, y - h + 9 * S, 31 * S, 8 * S, 0xffd98c, q); if (cas(k * 7 + j, 11) > .55f) { disco(x + (28 + j * 41) * S, y - h + 24 * S, 5 * S, 0x5a4468, q); rett(x + (21 + j * 41) * S, y - h + 29 * S, 14 * S, 6 * S, 0x5a4468, q); } }
        for (int j = 0; j < 34; j++) { float z = j / 34.f, d = (1 + 6 * z) * S * sinf(j * .9f + t * 2.6), yy = y + (9 + j * 3.4f) * S; int fin = j > 16 && j < 27; rett(x + d, yy, w, 2.6f * S, fin ? 0xffe6a0 : j < 12 && j > 5 ? 0xd8605c : 0xdcc4c0, q * .55f * (1 - z)); }
    }
    for (int i = 0; i < 260; i++) { float z = powf(cas(i, 12), 1.4f), yy = alt * (ACQUA + .006f + (1 - ACQUA) * z), o = sinf(t * (1 + 1.6 * cas(i, 13)) + i * 2.1f); if (o < 0) continue; int r = i < 150; float x = r ? .30f * larg + (cas(i, 14) + cas(i, 15) - 1) * (60 + 260 * z) * S : cas(i, 14) * larg, l = (7 + 38 * z) * S; tratto(x - l, yy, x + l, yy, (1 + 1.8f * z) * S, .5f * S, r ? 0xfff6d4 : 0xffd4d4, q * o * (r ? .75f : .35f)); }
}

/* ---------- anime: fuochi d'artificio ---------- */
static void d_fuochi(void)
{
    fascia(0, 1, (uint32_t[]){ 0x070a24, 0x10183f, 0x25306a, 0x4a4584, 0x7a5a90 }, (float[]){ 0, .26f, .50f, .68f, .76f }, 5); float *p = profilo();
    for (int l = 0; l < 2; l++) { for (int x = 0; x < larg; x++) p[x] = alt * (.76f - (.16f - .07f * l) * fbm1(x / ((300 - 90 * l) * S), 5 + l * 7, 4)); sotto(p, l ? 0x141838 : 0x232a58, l ? 0x0f1230 : 0x3a3c70, 120 * S, 1); }
    for (int i = 0; i < 150; i++) { float x = cas(i, 1) * larg, y = alt * (.735f + .022f * cas(i, 2)); uint32_t c = cas(i, 3) < .7f ? 0xffcf82 : 0xffffff; alone(x, y, 9 * S, c, .5f); rett(x, y, 3 * S, 3 * S, c, .95f); for (int k = 0; k < 26; k++) rett(x - 2 * S + 2 * S * sinf(k + i), alt * .775f + k * 5 * S, 5 * S, 2 * S, c, .16f * (1 - k / 26.f)); }
    fascia(.765f, 1, (uint32_t[]){ 0x353a72, 0x141a42, 0x070a20 }, (float[]){ .765f, .85f, 1 }, 3); for (int i = 0; i < 90; i++) { float x = cas(i, 1) * larg; for (int k = 0; k < 24; k++) rett(x - 3 * S + 2 * S * sinf(k * 1.3f + i), alt * .772f + k * 5 * S, (5 + k * .3f) * S, 2 * S, cas(i, 3) < .7f ? 0xffcf82 : 0xe8e8ff, .28f * (1 - k / 24.f)); }
    float tx = .80f * larg, b = 1.01f * alt, h = 430 * S, w = 178 * S; for (int s = -1; s <= 1; s += 2) { tratto(tx + s * w, b, tx + s * w * .90f, b - h, 34 * S, 27 * S, 0x5a1c28, 1); tratto(tx + s * w - 6 * S, b, tx + s * w * .90f - 5 * S, b - h, 8 * S, 6 * S, 0xb03a3c, .8f); rett(tx + s * w - 25 * S, b - 40 * S, 50 * S, 50 * S, 0x14121f, 1); } rett(tx - w * 1.12f, b - h + 82 * S, w * 2.24f, 24 * S, 0x6e2230, 1); rett(tx - w * 1.12f, b - h + 82 * S, w * 2.24f, 5 * S, 0xc04a48, 1); rett(tx - 19 * S, b - h + 14 * S, 38 * S, 70 * S, 0x2a1a28, 1); rett(tx - 13 * S, b - h + 20 * S, 26 * S, 58 * S, 0xd8a850, 1);
    for (int k = -60; k <= 60; k++) { float x = tx + k / 60.f * w * 1.42f, y = b - h - 24 * S + 26 * S * (1 - k * k / 3600.f) - 22 * S * (k * k / 3600.f) * 1.2f; rett(x - 3 * S, y, 7 * S, 21 * S, 0x17141f, 1); rett(x - 3 * S, y + 21 * S, 7 * S, 17 * S, 0x8a2c34, 1); }
}
static void scoppio(float x, float y, float f, int e, float R, float q, int specchio)
{
    static const uint32_t c[] = { 0xff6a8a, 0xffd36a, 0x7fe0ff, 0xb99aff, 0x8affb0, 0xffa25a, 0xffffff }; uint32_t a = c[(int)(cas(e, 1) * 7)], b = c[(int)(cas(e, 2) * 7)]; float o = q * (f < .5f ? 1 : liscio((1 - f) * 2)); int tipo = (int)(cas(e, 3) * 3);
#define DIST(g) (R * (1 - expf(-3.2f * (g))) / .96f)
    if (!specchio && f < .28f) alone(x, y, R * 1.25f, a, .30f * q * (1 - f / .28f));
    int n = specchio ? 30 : 84; for (int i = 0; i < n; i++) { float an = i * 2.39996f + cas(e, 4), v = tipo == 0 ? sqrtf((i + .5f) / n) : tipo == 1 ? (i % 2 ? 1 : .55f) : .8f + .2f * cas(e + i, 5), g0 = f - (tipo == 2 ? .16f : .07f); if (g0 < 0) g0 = 0;
        float r1 = DIST(f) * v, r0 = DIST(g0) * v, x1 = x + cosf(an) * r1, y1 = sinf(an) * r1 + f * f * R * .38f, x0 = x + cosf(an) * r0, y0 = sinf(an) * r0 + g0 * g0 * R * .38f, tr = f > .55f ? .45f + .55f * sinf(f * 90 + i * 3) : 1; uint32_t k = i % 2 ? a : b; if (specchio) { tratto(x0, y - y0 * .35f, x1, y - y1 * .35f, 2 * S, 3 * S, k, .24f * o); continue; } tratto(x0, y + y0, x1, y + y1, .7f * S, 3 * S, k, o * tr * .85f); disco(x1, y + y1, 2 * S, 0xffffff, o * tr * .8f); }
}
static void a_fuochi(double t, double dt, float q)
{
    (void)dt; stelline(t, q, 70, .4f, 0xdfe6ff);
    for (int i = 0; i < 5; i++) { double u = t / (3.8 + .5 * i) + cas(i, 21); int e = (int)floor(u) * 29 + i; float f = parte(u), x = larg * (.08f + .80f * cas(e, 22)), y = alt * (.14f + .24f * cas(e, 23)), R = (120 + 130 * cas(e, 24)) * S; if (f < .26f) { float k = f / .26f, yy = alt * .74f + (y - alt * .74f) * (1 - (1 - k) * (1 - k)); tratto(x + 4 * S * sinf(k * 30), yy + 46 * S * (1 - k), x, yy, .5f, 2.6f * S, 0xffe2a8, q * .9f); } else { float g = (f - .26f) / .74f; scoppio(x, y, g, e, R, q, 0); scoppio(x, alt * .87f, g, e, R, q, 1); } }
    for (int r = 0; r < 2; r++) { float ax = 0, ay = 0; for (int i = 0; i <= 13; i++) { float k = i / 13.f, x = larg * (-.02f + (r ? .62f : .70f) * k), y = alt * ((r ? .16f : .045f) + (.10f + .02f * r) * 4 * k * (1 - k) * .5f - .05f * k * (r ? 2.6f : .6f)) + 2.5f * S * sinf(t * .9 + i * .5); if (i) tratto(ax, ay, x, y, 1.6f * S, 1.6f * S, 0x1a1830, .9f * q); ax = x; ay = y; if (i % 2 == r || !i) continue; float d = .10f * sinf(t * 1.2 + i * .8 + r), lx = x + sinf(d) * 34 * S, ly = y + 34 * S, l = .85f + .15f * sinf(t * 3 + i * 2); uint32_t c = i % 4 < 2 ? 0xff5f4a : 0xffb347; alone(lx, ly, 74 * S, c, .34f * l * q); ellisse(lx, ly, 19 * S, 23 * S, -d, c, q); ellisse(lx, ly + 2 * S, 11 * S, 15 * S, -d, 0xffe6a4, .85f * l * q); rett(lx - 9 * S, ly - 25 * S, 18 * S, 5 * S, 0x2a1a24, q); rett(lx - 8 * S, ly + 20 * S, 16 * S, 5 * S, 0x2a1a24, q); tratto(lx, ly + 24 * S, lx + d * 30 * S, ly + 40 * S, 2.4f * S, 1.4f * S, 0xffc46a, q); } }
}

/* ---------- anime: la stanza con la pioggia ---------- */
#define FX0 (.30f * larg)
#define FX1 (.88f * larg)
#define FY0 (.07f * alt)
#define FY1 (.70f * alt)
static void d_stanza(void)
{
    fascia(0, 1, (uint32_t[]){ 0x2c2440, 0x3c2f4c, 0x2a2038 }, (float[]){ 0, .6f, 1 }, 3); alone(.17f * larg, .46f * alt, 640 * S, 0xffb060, .62f);
    for (int y = (int)FY0; y < FY1; y++) for (int x = (int)FX0; x < FX1; x++) tinta(x, y, mescola(0x141a3c, 0x4a4a80, (y - FY0) / (FY1 - FY0)), 1);
    for (int l = 0; l < 3; l++) { float x = FX0 - 20 * S; for (int i = 0; x < FX1; i++) { float w = (56 + 70 * cas(i, 1 + l)) * S, h = (110 + 330 * cas(i, 4 + l) - 70 * l) * S, x0 = fmaxf(x, FX0), x1 = fminf(x + w, FX1); if (x1 > x0) rett(x0, FY1 - h, x1 - x0, h, (uint32_t[]){ 0x343a6c, 0x252a56, 0x181c40 }[l], 1); for (float yy = FY1 - h + 12 * S; yy < FY1 - 14 * S; yy += 17 * S) for (float xx = x + 9 * S; xx < x + w - 14 * S; xx += 15 * S) if (xx > FX0 && xx < FX1 - 8 * S && cas((int)xx * 31 + (int)yy, 8) > .66f) rett(xx, yy, 7 * S, 9 * S, cas((int)xx + (int)yy, 9) < .75f ? 0xffcc80 : 0x8fd8f0, .35f + .2f * l); x += w + 6 * S; } }
    for (int i = 0; i < 40; i++) { float r = (12 + 30 * cas(i, 11)) * S, x = FX0 + r + (FX1 - FX0 - 2 * r) * cas(i, 12), y = FY1 - r - (FY1 - FY0) * .5f * cas(i, 13); disco(x, y, r, (uint32_t[]){ 0xffb060, 0xff7a9a, 0x7fd0f0, 0xffe2a0 }[i & 3], .13f); }
    const uint32_t L = 0x8a5c48, Lc = 0xb07c5c; float g = 17 * S; rett(FX0 - g, FY0 - g, FX1 - FX0 + 2 * g, g, L, 1); rett(FX0 - g, FY0 - g, g, FY1 - FY0 + 2 * g, L, 1); rett(FX1, FY0 - g, g, FY1 - FY0 + 2 * g, L, 1); rett(FX0 - g, FY0 - g, FX1 - FX0 + 2 * g, 4 * S, Lc, 1); rett(FX0 - 46 * S, FY1, FX1 - FX0 + 92 * S, 26 * S, Lc, 1); rett(FX0 - 46 * S, FY1 + 26 * S, FX1 - FX0 + 92 * S, 7 * S, 0x5a3a38, 1);
    for (int s = 0; s < 2; s++) { float x0 = s ? FX1 - 30 * S : FX0 - 100 * S; for (int x = 0; x < 130 * S; x++) { float k = .5f + .5f * sinf(x / (9 * S) + 1.4f * sinf(x / (31 * S))); for (int y = 0; y < FY1 + 70 * S; y++) tinta((int)x0 + x, y, mescola(0x7a3f58, 0xc87a80, k * (s ? .55f : 1)), 1); } } rett(FX0 - 130 * S, 20 * S, FX1 - FX0 + 260 * S, 9 * S, 0x4a3034, 1);
    float d = .875f * alt; rett(0, d, larg, alt - d, 0x6a4238, 1); rett(0, d, larg, 9 * S, 0xa06a50, 1); for (int i = 0; i < 26; i++) { float y = d + (14 + 120 * cas(i, 14)) * S, x = larg * cas(i, 15); tratto(x, y, x + 300 * S, y + 3 * S, 2 * S, 1 * S, 0x4c2e2c, .4f); }
    float bx = .055f * larg; uint32_t lib[] = { 0x4f7a9a, 0xd8785a, 0xe8c070, 0x6a9a78, 0xa86a94 }; for (int i = 0; i < 5; i++) { float w = (205 - 13 * i + 20 * cas(i, 16)) * S, x = bx + 22 * S * cas(i, 17), y = d - (i + 1) * 27 * S; rett(x, y, w, 25 * S, lib[i], 1); rett(x + 12 * S, y + 4 * S, w - 12 * S, 17 * S, 0xf2e6cc, 1); rett(x, y, w, 5 * S, mescola(lib[i], 0xffffff, .2f), 1); rett(x, y + 20 * S, w, 5 * S, lib[i], 1); rett(x, y, 15 * S, 25 * S, lib[i], 1); }
    float lx = .165f * larg, ly = d - 5 * 27 * S; tratto(lx + 80 * S, d, lx + 80 * S, ly - 190 * S, 8 * S, 7 * S, 0x3a2c38, 1); ellisse(lx + 80 * S, d, 48 * S, 10 * S, 0, 0x3a2c38, 1); for (int y = 0; y < 98 * S; y++) { float w = (40 + y / S * .55f) * S; for (int x = (int)-w; x <= w; x++) tinta((int)(lx + 80 * S) + x, (int)(ly - 270 * S) + y, mescola(0xffe6a8, 0xf5a85a, fabsf(x / w) * .8f), 1); } alone(lx + 80 * S, ly - 190 * S, 420 * S, 0xffc878, .5f);
    float vx = .945f * larg; rett(vx - 50 * S, d - 92 * S, 100 * S, 92 * S, 0xe0ddd2, 1); rett(vx - 57 * S, d - 104 * S, 114 * S, 20 * S, 0xf2efe4, 1); for (int i = 0; i < 26; i++) { float a = -PI * (.08f + .84f * cas(i, 18)), l = (110 + 170 * cas(i, 19)) * S, mx = vx + cosf(a) * l * .5f, my = d - 100 * S + sinf(a) * l * .72f, ex = vx + cosf(a) * l, ey = d - 100 * S + sinf(a) * l * .8f; tratto(vx, d - 100 * S, mx, my, 3 * S, 13 * S, 0x2f6a50, 1); tratto(mx, my, ex, ey, (15 + 12 * cas(i, 20)) * S, 1, i & 1 ? 0x3f8a62 : 0x57a878, 1); }
    float tx = .42f * larg; rett(tx - 34 * S, d - 62 * S, 68 * S, 64 * S, 0xf0e2cc, 1); rett(tx - 34 * S, d - 62 * S, 13 * S, 64 * S, 0xfff6e2, 1); arco(tx + 36 * S, d - 32 * S, 18 * S, -1.5f, 1.5f, 8 * S, 0xe0d0b8, 1); ellisse(tx, d - 62 * S, 34 * S, 7 * S, 0, 0x5a3424, 1); rett(.52f * larg, d - 9 * S, 210 * S, 10 * S, 0xf6f0e2, 1); rett(.52f * larg + 105 * S, d - 11 * S, 2 * S, 12 * S, 0xb8a894, 1); tratto(.665f * larg, d - 5 * S, .72f * larg, d - 4 * S, 7 * S, 6 * S, 0xe8a04a, 1);
}
static void a_stanza(double t, double dt, float q)
{
    (void)dt; float A = FY1 - FY0, L = FX1 - FX0;
    for (int i = 0; i < 150; i++) { float z = cas(i, 31), l = (24 + 42 * z) * S, y = FY0 + parte(t * (.9 + .6 * z) + cas(i, 32)) * (A - l), x = FX0 + 34 * S + (L - 78 * S) * cas(i, 33); tratto(x, y, x - 3 * S, y + l, 1 * S, (1 + z) * S, 0xb4c4f0, q * (.12f + .24f * z)); }
    for (int i = 0; i < 44; i++) { double u = t * (.035 + .05 * cas(i, 34)) + cas(i, 35); int e = (int)floor(u) * 47 + i; float f = parte(u), g = f < .45f ? 0 : powf((f - .45f) / .55f, 1.7f), y0 = FY0 + A * .75f * cas(e, 36), y = y0 + (FY1 - 8 * S - y0) * g, x = FX0 + 40 * S + (L - 86 * S) * cas(e, 37) + 5 * S * sinf(y / (24 * S)), r = (2.4f + 2.8f * cas(e, 38)) * S * fminf(f * 5, 1); if (g > 0) tratto(x, y0 > y - 70 * S ? y0 : y - 70 * S, x, y, .5f * S, r, 0xc4d4f8, .30f * q); disco(x, y, r, 0xd8e4ff, .60f * q); disco(x - r * .3f, y - r * .35f, r * .4f, 0xffffff, q); }
    for (int k = 1; k < 3; k++) rett(FX0 + L * k / 3 - 5 * S, FY0, 10 * S, A, 0x8a5c48, q); rett(FX0 + 30 * S, FY0 + A * .36f, L - 60 * S, 9 * S, 0x8a5c48, q);
    micio(.69f * larg, FY1 + 3 * S, 1.75f * S, 0xe8a468, t, 3, q);
    for (int k = 0; k < 3; k++) { float ax = 0, ay = 0; for (int i = 0; i < 15; i++) { float f = i / 14.f, x = .42f * larg + (k - 1) * 13 * S + (5 + 14 * f) * S * sinf(f * 5 - t * 1.3 + k * 1.9f), y = .875f * alt - 70 * S - f * 105 * S; if (i) tratto(ax, ay, x, y, 5 * S, 5 * S, 0xfff4e4, .20f * q * sinf(PI * f)); ax = x; ay = y; } }
    alone(.165f * larg + 80 * S, .875f * alt - 325 * S, 120 * S, 0xfff0c0, q * (.10f + .05f * sinf(t * 1.1)));
}

/* ---------- mitologia: il drago ---------- */
static void ricciolo(float x, float y, float r, uint32_t lu, uint32_t om) { ellisse(x, y, r * 1.5f, r, 0, om, .95f); ellisse(x, y - r * .08f, r * 1.42f, r * .9f, 0, lu, .95f); float px_ = 0, py_ = 0; for (int i = 0; i < 34; i++) { float a = i * .30f, k = r * (.78f - i * .021f), nx = x + cosf(a) * k, ny = y + sinf(a) * k * .8f; if (i) tratto(px_, py_, nx, ny, r * .07f + 1, r * .06f + 1, om, .85f); px_ = nx; py_ = ny; } }
static void d_drago(void)
{
    fascia(0, 1, (uint32_t[]){ 0x0a1a30, 0x123c50, 0x2a6a70, 0x7fa898, 0xd6cba0 }, (float[]){ 0, .28f, .54f, .78f, 1 }, 5); alone(.5f * larg, .42f * alt, 700 * S, 0xf6e6b0, .45f); disco(.5f * larg, .42f * alt, 235 * S, 0xf6ebc8, .96f); for (int i = 0; i < 16; i++) alone(.5f * larg + (cas(i, 1) - .5f) * 330 * S, .42f * alt + (cas(i, 2) - .5f) * 330 * S, (30 + 60 * cas(i, 3)) * S, 0xd8c794, .35f);
    float *p = profilo(); for (int l = 0; l < 3; l++) { for (int x = 0; x < larg; x++) { float n = fbm1(x / ((290 - 50 * l) * S) + 2, 33 + l * 9, 5), c = 1 - fabsf(2 * n - 1); p[x] = alt * (.90f + .05f * l - (.36f - .10f * l) * c * c * (.35f + 1.2f * fabsf((float)x / larg - .5f) * 1.6f)); } sotto(p, (uint32_t[]){ 0x3f7a7c, 0x22505c, 0x10303c }[l], (uint32_t[]){ 0xa8bfa4, 0x5a8c88, 0x1c4450 }[l], 230 * S, 1); }
    for (int i = 0; i < 40; i++) { int l = i < 14; float x = larg * cas(i, 11), y = alt * (l ? .74f + .1f * cas(i, 12) : .90f + .1f * cas(i, 12)), r = (l ? 26 + 26 * cas(i, 13) : 44 + 52 * cas(i, 13)) * S; if (l && fabsf(x / larg - .5f) < .2f) continue; ricciolo(x, y, r, l ? 0xcfdcc4 : 0xf2ecd2, l ? 0x6a9a98 : 0x9ab8a4); }
}
static void via_drago(double u, float *x, float *y) { *x = larg * (.5f + .37f * sinf(u) + .06f * sinf(2.7 * u)); *y = alt * (.40f + .19f * sinf(2 * u + .6) + .055f * sinf(5 * u)); }
static void a_drago(double t, double dt, float q)
{
    (void)dt; enum { N = 74 }; double u0 = t * .16; float x[N], y[N]; for (int i = 0; i < N; i++) { via_drago(u0 - i * .021, &x[i], &y[i]); y[i] += 5 * S * sinf(t * 2.2 - i * .35f); }
    for (int i = N - 1; i > 0; i--) {
        float k = 1 - (float)i / N, r = (5 + 33 * powf(k, .55f) * (k > .93f ? .82f : 1)) * S, dx = x[i - 1] - x[i], dy = y[i - 1] - y[i], l = hypotf(dx, dy) + .01f, nx = dy / l, ny = -dx / l; if (ny > 0) { nx = -nx; ny = -ny; } dx /= l; dy /= l;
        if (i % 2 == 0) trian(x[i] - dx * r * .5f, y[i] - dy * r * .5f, x[i] + dx * r * .35f, y[i] + dy * r * .35f, x[i] + nx * r * 1.75f - dx * r * .7f, y[i] + ny * r * 1.75f - dy * r * .7f, 0xe8a83c, q);
        if (i == 18 || i == 23 || i == 44 || i == 49) { float g = sinf(t * 1.7 + i) * .3f, kx = x[i] - nx * r * 1.7f - dx * r * (.5f + g), ky = y[i] - ny * r * 1.7f; tratto(x[i], y[i], kx, ky, r * .95f, r * .6f, 0x1f7a70, q); float px_ = kx + dx * r * (.9f + g), py_ = ky + r * .5f; tratto(kx, ky, px_, py_, r * .55f, r * .4f, 0x1f7a70, q); for (int c = -1; c <= 1; c++) tratto(px_, py_, px_ + dx * r * .5f + c * r * .25f, py_ + r * (.45f - .12f * abs(c)), r * .24f, .8f, 0xf6e4b0, q); }
        disco(x[i], y[i], r, i % 2 ? 0x2a9484 : 0x23857a, q); disco(x[i] - nx * r * .42f, y[i] - ny * r * .42f, r * .56f, i % 2 ? 0xf0d890 : 0xdcbf74, q); if (i % 2) arco(x[i] + nx * r * .3f, y[i] + ny * r * .3f, r * .42f, 0, 2 * PI, 1.5f * S, 0x6fd0b4, .5f * q);
    }
    float dx = x[0] - x[3], dy = y[0] - y[3], l = hypotf(dx, dy) + .01f, an, v = dx < 0 ? -1 : 1, s = 1.25f * S; dx /= l; dy /= l; an = atan2f(dy * v, dx * v); float co = cosf(an), se = sinf(an), hx = x[0], hy = y[0];
#define TX(a, b) (hx + ((a) * v * co - (b) * se) * s)
#define TY(a, b) (hy + ((a) * v * se + (b) * co) * s)
    for (int i = 0; i < 9; i++) { float a = 2.2f + i * .23f, o = 6 * sinf(t * 3 + i); tratto(TX(-8, -4), TY(-8, -4), TX(cosf(a) * 62 - 6, -sinf(a - 1.5f) * 52 * (i < 5 ? .5f : -.4f) - 14 + i * 5 + o), TY(cosf(a) * 62 - 6, -sinf(a - 1.5f) * 52 * (i < 5 ? .5f : -.4f) - 14 + i * 5 + o), 20 * s, 2 * s, i & 1 ? 0xf2c45a : 0xd88a30, q); }
    for (int k = 0; k < 2; k++) { float b = k * 9; tratto(TX(-2 + b, -20), TY(-2 + b, -20), TX(-26 + b, -44), TY(-26 + b, -44), 9 * s, 6 * s, 0xf6e8c4, q); tratto(TX(-26 + b, -44), TY(-26 + b, -44), TX(-46 + b, -46), TY(-46 + b, -46), 6 * s, 1.5f * s, 0xf6e8c4, q); tratto(TX(-20 + b, -38), TY(-20 + b, -38), TX(-22 + b, -58), TY(-22 + b, -58), 5 * s, 1.5f * s, 0xf6e8c4, q); }
    ellisse(TX(26, 14), TY(26, 14), 25 * s, 7 * s, an + v * .25f, 0x1c6e66, q); tratto(TX(10, 9), TY(10, 9), TX(46, 11), TY(46, 11), 7 * s, 5 * s, 0x8a2a34, q); ellisse(TX(0, -4), TY(0, -4), 27 * s, 23 * s, an, 0x2a9484, q); ellisse(TX(30, -1), TY(30, -1), 27 * s, 12.5f * s, an, 0x32a490, q); ellisse(TX(51, -7), TY(51, -7), 9 * s, 8 * s, an, 0x3fb89e, q); disco(TX(54, -8), TY(54, -8), 2.4f * s, 0x0f3a3a, q); for (int k = 0; k < 4; k++) trian(TX(20 + k * 9, 7), TY(20 + k * 9, 7), TX(26 + k * 9, 7), TY(26 + k * 9, 7), TX(23 + k * 9, 14), TY(23 + k * 9, 14), 0xfffbe8, q);
    ellisse(TX(12, -13), TY(12, -13), 9 * s, 7 * s, an, 0xffe25a, q); disco(TX(14, -13), TY(14, -13), 3.4f * s, 0x1a1210, q); tratto(TX(2, -22), TY(2, -22), TX(24, -18), TY(24, -18), 6 * s, 3 * s, 0xe8a83c, q);
    for (int k = 0; k < 2; k++) { float ax = TX(50, k * 6), ay = TY(50, k * 6); for (int i = 1; i < 16; i++) { float bx = TX(50 + 24 * sinf(i * .19f) - i * 6.5f, k * 6 + 8 + i * (k ? 3.4f : -2.2f) + i * .8f * sinf(t * 2.6 - i * .4f + k * 2)), by = TY(50 + 24 * sinf(i * .19f) - i * 6.5f, k * 6 + 8 + i * (k ? 3.4f : -2.2f) + i * .8f * sinf(t * 2.6 - i * .4f + k * 2)); tratto(ax, ay, bx, by, (3.6f - i * .19f) * s, (3.4f - i * .19f) * s, 0xf6d070, q); ax = bx; ay = by; } }
    for (int i = 0; i < 40; i++) { float f = parte(t * (.05 + .05 * cas(i, 21)) + cas(i, 22)); disco(larg * cas(i, 23) + 24 * S * sinf(t * .6 + i), alt * (1 - f), (1.2f + 2 * cas(i, 24)) * S, 0xffe6a0, q * .7f * sinf(PI * f)); }
}

/* ---------- mitologia: Olimpo ---------- */
static void isola(float x, float y, float w, float h, int s) { for (int i = (int)-w; i <= w; i++) { float k = 1 - powf(fabsf(i / w), 2.4f), b = h * k * (.62f + .6f * fbm1((x + i) / (34 * S), s, 4)), a = 12 * S * k * fbm1((x + i) / (22 * S), s + 9, 3); for (int j = (int)-a; j < b; j++) { float n = fbm2((x + i) / (26 * S), j / (60 * S), s + 3, 3); tinta((int)x + i, (int)y + j, j < 12 * S * (.7f + n) ? mescola(0xb4d07a, 0x6fa05c, j / (14 * S)) : mescola(mescola(0xe0b89c, 0x9a7494, n * 1.2f + .3f * i / w), 0x6a5684, j / h), stringi(b - j)); } } }
static void d_olimpo(void)
{
    fascia(0, 1, (uint32_t[]){ 0x4a78c8, 0x86a8e0, 0xf2c4b8, 0xffdf9c, 0xfff0cc }, (float[]){ 0, .24f, .52f, .72f, 1 }, 5); float sx = .5f * larg, sy = .36f * alt; alone(sx, sy, 860 * S, 0xfff4c4, .85f);
    for (int y = 0; y < alt; y++) for (int x = 0; x < larg; x++) { float a = atan2f(y - sy, x - sx), d = hypotf(x - sx, y - sy) / (1100 * S), r = .5f + .5f * sinf(a * 22 + 3 * sinf(a * 5)); if (d < 1) tinta(x, y, 0xfff8d8, .24f * r * r * (1 - d) * liscio(d * 5)); }
    cumulo(.10f * larg, .82f * alt, .42f * larg, .34f * alt, 21, 0xfffaf0, 0xe0a8b8, .95f); cumulo(.92f * larg, .84f * alt, .42f * larg, .38f * alt, 41, 0xfffaf0, 0xe0a8b8, .95f);
    isola(.15f * larg, .40f * alt, 120 * S, 120 * S, 5); isola(.86f * larg, .32f * alt, 96 * S, 100 * S, 15); for (int i = 0; i < 2; i++) { float x = (i ? .86f : .15f) * larg, y = (i ? .32f : .40f) * alt; for (int k = -1; k <= 1; k++) { rett(x + k * 34 * S - 7 * S, y - 82 * S, 14 * S, 78 * S, 0xf8ecd8, 1); rett(x + k * 34 * S + 2 * S, y - 82 * S, 5 * S, 78 * S, 0xd0b0b0, 1); } rett(x - 50 * S, y - 94 * S, 100 * S, 13 * S, 0xfff6e6, 1); }
    float cx = sx, cy = .665f * alt; isola(cx, cy, 480 * S, 300 * S, 25);
    for (int k = 0; k < 4; k++) { rett(cx - (322 - 15 * k) * S, cy - (12 + 13 * k) * S, (644 - 30 * k) * S, 14 * S, k & 1 ? 0xf4e4d0 : 0xe2ccc0, 1); rett(cx - (322 - 15 * k) * S, cy - (12 + 13 * k) * S, (644 - 30 * k) * S, 3 * S, 0xfffaf0, 1); }
    float b = cy - 51 * S, h = 236 * S; rett(cx - 230 * S, b - h, 460 * S, h, 0x8c6c8c, 1); alone(cx, b - 90 * S, 210 * S, 0xffd884, .9f); for (int i = 0; i < 8; i++) { float x = cx + (i - 3.5f) * 72 * S, w = 19 * S; for (int j = (int)-w; j <= w; j++) { float n = j / w, k = stringi(.75f - .45f * n) * (.86f + .14f * cosf(n * 15)); rett(x + j, b - h + 16 * S, 1, h - 26 * S, mescola(0xa88098, 0xfffaf0, k), 1); } rett(x - 26 * S, b - h, 52 * S, 11 * S, 0xfff8ec, 1); ellisse(x - 21 * S, b - h + 13 * S, 9 * S, 9 * S, 0, 0xf0dccc, 1); ellisse(x + 21 * S, b - h + 13 * S, 9 * S, 9 * S, 0, 0xdcc0bc, 1); rett(x - 24 * S, b - 11 * S, 48 * S, 11 * S, 0xf4e4d4, 1); }
    rett(cx - 296 * S, b - h - 40 * S, 592 * S, 41 * S, 0xf8ead8, 1); rett(cx - 296 * S, b - h - 14 * S, 592 * S, 5 * S, 0xd8a850, 1); for (int i = 0; i < 18; i++) rett(cx + (i * 33 - 290) * S, b - h - 35 * S, 13 * S, 18 * S, 0xd4bcb8, 1); trian(cx - 322 * S, b - h - 40 * S, cx + 322 * S, b - h - 40 * S, cx, b - h - 146 * S, 0xfffaf0, 1); trian(cx - 256 * S, b - h - 50 * S, cx + 256 * S, b - h - 50 * S, cx, b - h - 132 * S, 0xd8b8b4, 1); disco(cx, b - h - 82 * S, 24 * S, 0xe8b84c, 1); for (int i = 0; i < 12; i++) { float a = i * PI / 6; tratto(cx + cosf(a) * 26 * S, b - h - 82 * S + sinf(a) * 26 * S, cx + cosf(a) * 35 * S, b - h - 82 * S + sinf(a) * 35 * S, 4 * S, 1, 0xe8b84c, 1); }
    for (int s = -1; s <= 1; s += 2) for (int i = 0; i < 4; i++) { float x = cx + s * (350 + 30 * i) * S, hh = (110 - 13 * i + 20 * cas(i, s + 5)) * S; ellisse(x, cy - hh * .5f, 11 * S, hh * .55f, 0, 0x4a7c58, 1); ellisse(x - 3 * S, cy - hh * .55f, 5 * S, hh * .45f, 0, 0x7aa468, .8f); }
}
static uint32_t v_olimpo(double t, int a, int b) { v_foschia(t, a, b, .97f, .17f, 1.15f, .04f); return 0xfff4ea; }
static void a_olimpo(double t, double dt, float q)
{
    (void)dt;
    for (int c = 0; c < 2; c++) { float x0 = (.5f * larg) + (c ? 250 : -270) * S, w = (c ? 24 : 32) * S, y0 = .672f * alt; rett(x0 - w * .5f, y0, w, 270 * S, 0xd8f0fc, .5f * q); for (int i = 0; i < 26; i++) { float f = parte(t * (.55 + .3 * cas(i, 31)) + cas(i, 32)), x = x0 + (cas(i, 33) - .5f) * w; tratto(x, y0 + f * f * 250 * S, x, y0 + (f * f * 250 + 26) * S, 1 * S, 3.4f * S, 0xffffff, .85f * q * (1 - f * .6f)); } }
    float f = parte(t * .017), x = larg * (-.1f + 1.2f * f), y = alt * (.19f - .05f * sinf(PI * f)) + 9 * S * sinf(t * 1.6), s = 1.15f * S, b = sinf(t * 3.4), g = t * 3.4; const uint32_t W = 0xfffdf6, O = 0xd8c4d0;      /* un cavallo alato */
    for (int k = 0; k < 8; k++) tratto(x + 6 * s, y - 10 * s, x + (-12 - 9 * k) * s, y + (-16 - (58 - 5 * k) * b) * s, 9 * s, 3 * s, O, q);
    for (int k = 0; k < 4; k++) { float px_ = x + (k < 2 ? -30 : 27) * s + (k & 1) * 6 * s, a = sinf(g * .8f + k * 1.3f) * .55f + (k < 2 ? -.35f : .55f), kx = px_ + sinf(a) * 21 * s, ky = y + 9 * s + cosf(a) * 21 * s; tratto(px_, y + 8 * s, kx, ky, 9 * s, 6 * s, k & 1 ? O : W, q); tratto(kx, ky, kx - (k < 2 ? 3 : 13) * s, ky + 19 * s, 6 * s, 4 * s, k & 1 ? O : W, q); }
    for (int k = 0; k < 7; k++) tratto(x - 38 * s, y - 4 * s, x + (-72 - 3 * k) * s, y + (-2 + 5 * k + 4 * sinf(t * 3 + k * .6f)) * s, 6 * s, 1.5f * s, 0xf6d890, q);
    ellisse(x, y, 40 * s, 16 * s, -.05f, W, q); tratto(x + 28 * s, y - 4 * s, x + 50 * s, y - 36 * s, 23 * s, 14 * s, W, q); ellisse(x + 59 * s, y - 37 * s, 15 * s, 7.5f * s, .45f, W, q); trian(x + 46 * s, y - 42 * s, x + 54 * s, y - 43 * s, x + 49 * s, y - 55 * s, W, q); disco(x + 57 * s, y - 40 * s, 1.9f * s, 0x4a3048, q); for (int k = 0; k < 7; k++) tratto(x + (47 - 3.4f * k) * s, y + (-46 + 6 * k) * s, x + (32 - 4 * k) * s, y + (-46 + 7 * k + 3 * sinf(t * 4 + k)) * s, 7 * s, 1.5f * s, 0xf6d890, q);
    for (int k = 0; k < 9; k++) tratto(x + 10 * s, y - 9 * s, x + (2 - 11 * k) * s, y + (-14 - (74 - 6 * k) * b) * s, 11 * s, 3.5f * s, k & 1 ? 0xf2e6ee : 0xffffff, q);
    for (int i = 0; i < 46; i++) { float k = parte(t * (.03 + .03 * cas(i, 34)) + cas(i, 35)), o = .5f + .5f * sinf(t * 3 + i * 2); disco(larg * (cas(i, 36) + .02f * sinf(t * .5 + i)), alt * (1 - k), (1.3f + 2 * cas(i, 37)) * S, 0xfffbe0, q * sinf(PI * k) * o); }
}

/* ---------- mitologia: Yggdrasil ---------- */
static float foglie[420][3]; static int n_foglie;
static void ramo_y(float x, float y, float a, float l, float w, int g, int *k)
{
    int n = 6; for (int i = 0; i < n; i++) { a += (cas(++*k, 5) - .5f) * .42f; float nx = x + cosf(a) * l / n, ny = y + sinf(a) * l / n; tratto(x, y, nx, ny, w * (1 - .09f * i), w * (.91f - .09f * i), 0x241c3c, 1); tratto(x - w * .22f, y, nx - w * .2f, ny, w * .2f, w * .16f, 0x4f7a9c, .7f); x = nx; y = ny; if (g < 4 && i > 1) { int id = ++*k; ramo_y(x, y, a + (cas(id, 6) < .5f ? -1 : 1) * (.35f + .5f * cas(id, 7)), l * (.50f + .2f * cas(id, 8)), w * .48f, g + 1, k); } }
    if (g > 1) for (int i = 0; i < 3; i++) { int id = ++*k; float r = (24 + 34 * cas(id, 9)) * S, fx = x + (cas(id, 10) - .5f) * 70 * S, fy = y + (cas(id, 11) - .5f) * 52 * S; if (fx > 0 && fx < larg && fy > 0) { palla(fx, fy, r, mescola(0x7ff0d8, 0xc8f7a0, cas(id, 12)), 0x1f5a7c, .42f); if (n_foglie < 420) { foglie[n_foglie][0] = fx; foglie[n_foglie][1] = fy; foglie[n_foglie++][2] = r; } } }
}
static void d_yggdrasil(void)
{
    fascia(0, 1, (uint32_t[]){ 0x070a22, 0x101c44, 0x1e3a68, 0x2f5f80, 0x18304c }, (float[]){ 0, .32f, .60f, .80f, 1 }, 5);
    for (int x = 0; x < larg; x++) for (int a = 0; a < 3; a++) { float u = (float)x / larg, yc = alt * (.24f + .10f * a + .08f * sinf(u * 5.2f + a * 2) + .03f * sinf(u * 13 + a)), k = .20f * (.5f + .5f * sinf(u * 7 + a * 2.2f)) * (.75f + .25f * sinf(u * 160 + 9 * sinf(u * 21))); for (int y = 0; y < alt * .7f; y++) { float e = (y - yc) / (y < yc ? 210 * S : 30 * S); if (e > -2.4f && e < 2.4f) tinta(x, y, a & 1 ? 0x9a7cf0 : 0x4ff0b8, k * expf(-e * e)); } }
    for (int i = 0; i < 300; i++) disco(cas(i, 1) * larg, cas(i, 2) * alt * .7f, (.6f + .9f * cas(i, 3)) * S, 0xffffff, .2f + .6f * cas(i, 4));
    float *p = profilo(); for (int l = 0; l < 2; l++) { for (int x = 0; x < larg; x++) { float n = fbm1(x / ((240 - 60 * l) * S), 61 + l * 7, 5); p[x] = alt * (.90f - (.30f - .12f * l) * powf(1 - fabsf(2 * n - 1), 1.6f) * (.3f + 1.3f * fabsf((float)x / larg - .5f))); } sotto(p, l ? 0x16304c : 0x2a5070, l ? 0x0e2238 : 0x3f7490, 150 * S, 1); }
    float cx = .5f * larg, b = .86f * alt; alone(cx, .40f * alt, 700 * S, 0x6ff0d0, .34f); for (int x = 0; x < larg; x++) { float u = (x - cx) / larg; p[x] = alt * (.985f - .115f * expf(-u * u * 26)) + 5 * S * sinf(x / (40 * S)); } sotto(p, 0x1f4a44, 0x0a1a24, 110 * S, 1);
    for (int i = -5; i <= 5; i++) { float ai = abs(i), x = cx + i * 11 * S, y = b - 30 * S, a = PI / 2 - i * .27f; for (int k = 0; k < 9; k++) { a += (cas(i * 9 + k + 90, 21) - .5f) * .6f; float l = 26 * S * (1 + ai * .14f), nx = x + cosf(a) * l * (1 + ai * .12f), ny = y + fabsf(sinf(a)) * l * .55f, w = (36 - 3.6f * k) * S; tratto(x, y, nx, ny, w, w * .88f, 0x241c3c, 1); x = nx; y = ny; } }
    for (int y = (int)(.42f * alt); y < b; y++) { float k = (y - .42f * alt) / (b - .42f * alt), w = (46 + 34 * k * k * k + 10 * (1 - k) * (1 - k)) * S, c = cx + 12 * S * sinf(k * 5); for (int x = (int)(c - w); x < c + w; x++) { float n = (x - c) / w, g = .5f + .5f * sinf(n * 13 + 2.5f * sinf(k * 9 + n * 3)); tinta(x, y, mescola(mescola(0x241c3c, 0x3c3458, g), 0x5f9ab4, .45f * stringi(-n - .15f)), stringi(w - fabsf(x - c))); } }
    int k = 3; n_foglie = 0; for (int i = 0; i < 7; i++) ramo_y(cx + (i - 3) * 11 * S, .47f * alt - abs(i - 3) * -7 * S, -PI / 2 + (i - 3) * .40f, (330 + 40 * (i % 2)) * S, (50 - 5 * abs(i - 3)) * S, 1, &k);
}
static uint32_t v_yggdrasil(double t, int a, int b) { v_foschia(t, a, b, .84f, .10f, .42f, .03f); return 0x9fe8dc; }
static void a_yggdrasil(double t, double dt, float q)
{
    (void)dt; for (int i = 0; i < n_foglie; i += 2) { float o = sinf(t * (.5 + .7 * cas(i, 31)) + i); if (o > 0) alone(foglie[i][0], foglie[i][1], foglie[i][2] * .9f, i % 4 ? 0x9ffbe0 : 0xf6ffb0, .42f * o * q); }
    static const float ru[6][4][4] = { { { 0, 0, 0, 1 }, { 0, 0, .6f, .3f }, { .6f, .3f, 0, .5f }, { 0, .5f, .6f, 1 } }, { { 0, 0, 0, 1 }, { 0, .1f, .6f, .4f }, { 0, .4f, .6f, .7f }, { 0, 0, 0, 1 } }, { { .3f, 0, .3f, 1 }, { 0, .3f, .3f, 0 }, { .3f, 0, .6f, .3f }, { .3f, 0, .3f, 1 } }, { { 0, 0, .6f, 1 }, { .6f, 0, 0, 1 }, { 0, 0, .6f, 1 }, { .6f, 0, 0, 1 } }, { { .3f, 0, .6f, .3f }, { .6f, .3f, .3f, .6f }, { .3f, .6f, 0, .3f }, { 0, .3f, .3f, 0 } }, { { 0, 0, 0, 1 }, { .6f, 0, .6f, 1 }, { 0, .35f, .6f, .65f }, { 0, 0, 0, 1 } } };
    for (int i = 0; i < 6; i++) { float x = .5f * larg + (i & 1 ? 8 : -22) * S, y = (.50f + .053f * i) * alt, o = (.35f + .65f * liscio(.5f + .5f * sinf(t * .8 - i * .9f))) * q; alone(x + 8 * S, y + 15 * S, 42 * S, 0x6ff4ff, .35f * o); for (int k = 0; k < 4; k++) tratto(x + ru[i][k][0] * 26 * S, y + ru[i][k][1] * 32 * S, x + ru[i][k][2] * 26 * S, y + ru[i][k][3] * 32 * S, 3.4f * S, 3.4f * S, 0xc4fcff, o); }
    for (int i = 0; i < 90; i++) { float f = parte(t * (.022 + .022 * cas(i, 32)) + cas(i, 33)), x = larg * (.16f + .68f * cas(i, 34)) + 40 * S * sinf(t * .4 + i) - f * 60 * S, y = alt * (.22f + .72f * f), o = q * sinf(PI * f); uint32_t c = i % 3 ? 0x9ff8dc : 0xf4ffb4; alone(x, y, 11 * S, c, .4f * o); ellisse(x, y, 4.5f * S, 2.2f * S, t * .9 + i, c, o); }
}

/* ---------- mitologia: la volpe a nove code ---------- */
static void d_kitsune(void)
{
    fascia(0, 1, (uint32_t[]){ 0x120f2c, 0x2a1f50, 0x5c3868, 0xa05a70, 0x3a2444 }, (float[]){ 0, .30f, .58f, .80f, 1 }, 5); alone(.36f * larg, .36f * alt, 620 * S, 0xffc8a0, .5f); disco(.36f * larg, .36f * alt, 190 * S, 0xffe6c4, .97f); for (int i = 0; i < 12; i++) alone(.36f * larg + (cas(i, 1) - .5f) * 260 * S, .36f * alt + (cas(i, 2) - .5f) * 260 * S, (28 + 46 * cas(i, 3)) * S, 0xeec098, .4f);
    float *p = profilo(); for (int l = 0; l < 2; l++) { for (int x = 0; x < larg; x++) p[x] = alt * (.80f + .05f * l - (.20f - .07f * l) * fbm1(x / ((260 - 60 * l) * S), 71 + l * 5, 5)); for (int x = 0; x < larg; x += (int)(13 * S) + 1) pino(x, p[x] + 9 * S, (34 + 46 * cas(x, 4 + l)) * S, l ? 0x33234c : 0x5a3a62); sotto(p, l ? 0x33234c : 0x5a3a62, l ? 0x21183a : 0x7a4a68, 120 * S, 1); }
    for (int i = 0; i < 7; i++) { float k = 1 - i / 7.f, x = larg * (.90f - .20f * (1 - k) - .015f * i), b = alt * (1.02f - .19f * (1 - k)), s = (.22f + .78f * k * k) * S, h = 620 * s, w = 210 * s; if (1) { uint32_t c = mescola(0xd8402f, 0x7a3a58, 1 - k), o = mescola(0x8a2028, 0x5a3050, 1 - k); for (int d = -1; d <= 1; d += 2) { tratto(x + d * w, b, x + d * w * .9f, b - h, 38 * s, 32 * s, c, 1); tratto(x + d * w + 11 * s, b, x + d * w * .9f + 9 * s, b - h, 12 * s, 10 * s, o, 1); } rett(x - w * 1.12f, b - h * .80f, w * 2.24f, 27 * s, c, 1); rett(x - w * 1.36f, b - h * 1.03f, w * 2.72f, 36 * s, c, 1); rett(x - w * 1.44f, b - h * 1.075f, w * 2.88f, 28 * s, 0x1c1426, 1); } }
    for (int x = 0; x < larg; x++) p[x] = alt * (.90f + .02f * sinf(x / (260 * S)) - .035f * expf(-powf((x - .36f * larg) / (300 * S), 2))); sotto(p, 0x2a2040, 0x0f0c1e, 130 * S, 1); for (int i = 0; i < 1500; i++) { float x = cas(i, 6) * larg, y = p[(int)x] + 130 * S * powf(cas(i, 7), 2); tratto(x, y, x + (cas(i, 8) - .5f) * 14 * S, y - (12 + 24 * cas(i, 9)) * S, 2.4f * S, .5f, mescola(0x4a3560, 0x1a142c, cas(i, 10)), .9f); }
    for (int i = 0; i < 2; i++) { float x = larg * (i ? .59f : .10f), y = p[(int)x] + 12 * S; rett(x - 30 * S, y - 20 * S, 60 * S, 22 * S, 0x5a5468, 1); rett(x - 11 * S, y - 86 * S, 22 * S, 68 * S, 0x6a6478, 1); rett(x - 28 * S, y - 128 * S, 56 * S, 42 * S, 0x5a5468, 1); rett(x - 18 * S, y - 121 * S, 36 * S, 28 * S, 0xffcf7a, 1); trian(x - 46 * S, y - 126 * S, x + 46 * S, y - 126 * S, x, y - 162 * S, 0x4a4458, 1); alone(x, y - 107 * S, 170 * S, 0xffb860, .45f); }
}
static void a_kitsune(double t, double dt, float q)
{
    (void)dt; stelline(t, q, 60, .4f, 0xfff0ff); float x = .37f * larg, y = .875f * alt, s = 1.35f * S; const uint32_t W = 0xfdf6f2, O = 0xd8c2d4, R = 0xe0483c;
    for (int i = 0; i < 9; i++) { int k = i & 1 ? 8 - i / 2 : i / 2; float a = -2.95f + k * .235f, px_ = x - 26 * s, py_ = y - 20 * s; for (int j = 0; j < 15; j++) { float f = j / 14.f, b = a + .34f * sinf(t * .85 + k * .55f - f * 2.4f) * f + .35f * f * (k - 4) * .22f, l = 13.6f * s; px_ += cosf(b) * l; py_ += sinf(b) * l; float r = (6 + 17 * sinf(PI * powf(f, .8f) * .86f)) * s; disco(px_, py_, r + 2.2f * s, 0xc8aac8, .55f * q); disco(px_, py_, r, f > .74f ? mescola(W, R, (f - .74f) * 3.6f) : k & 1 ? W : 0xf0e2ea, q); } }
    ellisse(x - 14 * s, y - 24 * s, 36 * s, 27 * s, -.2f, W, q); ellisse(x + 8 * s, y - 52 * s, 23 * s, 43 * s, .28f, W, q); ellisse(x - 20 * s, y - 14 * s, 25 * s, 17 * s, 0, O, .45f * q); tratto(x + 19 * s, y - 42 * s, x + 25 * s, y - 2 * s, 13 * s, 9 * s, O, q); tratto(x + 9 * s, y - 40 * s, x + 13 * s, y - 1 * s, 14 * s, 10 * s, W, q); ellisse(x + 16 * s, y - 1 * s, 10 * s, 5 * s, 0, W, q); ellisse(x - 8 * s, y - 1 * s, 19 * s, 6 * s, 0, W, q);
    float hx = x + 21 * s, hy = y - 98 * s + 1.5f * s * sinf(t * 1.1); for (int k = 0; k < 2; k++) { float d = k ? 13 * s : -7 * s, m = k * parte(t * .13) > .93f ? 4 * s : 0; trian(hx + d - 10 * s, hy - 11 * s, hx + d + 8 * s, hy - 13 * s, hx + d - 3 * s + m, hy - 46 * s, W, q); trian(hx + d - 6 * s, hy - 15 * s, hx + d + 4 * s, hy - 16 * s, hx + d - 3 * s + m, hy - 38 * s, R, .85f * q); }
    ellisse(hx, hy, 23 * s, 18 * s, .1f, W, q); trian(hx + 6 * s, hy - 9 * s, hx + 5 * s, hy + 14 * s, hx + 44 * s, hy + 10 * s, W, q); disco(hx + 42 * s, hy + 9 * s, 3.2f * s, 0x2a1626, q); if (chiusi(t, 4)) tratto(hx + 6 * s, hy - 1 * s, hx + 17 * s, hy + 1 * s, 2.4f * s, 1.5f * s, 0x3a1c30, q); else { ellisse(hx + 11 * s, hy - 1 * s, 6 * s, 3.6f * s, .3f, 0xffc23c, q); ellisse(hx + 12 * s, hy - 1 * s, 1.7f * s, 3.4f * s, 0, 0x2a1626, q); } tratto(hx + 4 * s, hy - 5 * s, hx + 18 * s, hy - 2 * s, 2.6f * s, 1.4f * s, R, q); tratto(hx - 6 * s, hy + 6 * s, hx + 9 * s, hy + 9 * s, 3 * s, 1 * s, R, .9f * q); disco(hx + 5 * s, hy - 13 * s, 2.8f * s, R, q); tratto(x + 4 * s, y - 79 * s, x + 28 * s, y - 73 * s, 6 * s, 6 * s, R, q); disco(x + 24 * s, y - 68 * s, 5.5f * s, 0xf2c040, q);
    for (int i = 0; i < 9; i++) { float a = t * .22 + i * .698f, fx = x - 30 * s + cosf(a) * (270 + 26 * sinf(i * 3)) * S, fy = y - 150 * S + sinf(a) * 118 * S + 9 * S * sinf(t * 1.4 + i), l = .8f + .2f * sinf(t * 7 + i * 2); alone(fx, fy, 66 * S * l, 0x4fb4ff, .55f * q); for (int k = 0; k < 9; k++) { float f = k / 8.f; disco(fx + 11 * S * sinf(t * 5 + i - f * 4) * f, fy - f * 58 * S * l, (12 * powf(1 - f, .7f) + 1.5f) * S, mescola(0xf0fdff, 0x6a7cff, f), (.85f - .45f * f) * q); } }
}

/* ---------- kawaii: nuvolette ---------- */
static void nuvoletta(float x, float y, float s, uint32_t c, uint32_t om, float a) { static const float n[][3] = { { -62, 4, 30 }, { -28, -18, 40 }, { 18, -24, 46 }, { 58, -2, 34 }, { 0, 10, 40 }, { -34, 14, 30 }, { 34, 14, 30 } }; for (int i = 0; i < 7; i++) disco(x + n[i][0] * s, y + (n[i][1] + 5) * s, n[i][2] * s, om, a); for (int i = 0; i < 7; i++) disco(x + n[i][0] * s, y + n[i][1] * s, n[i][2] * s, c, a); }
static void stellina(float x, float y, float r, float g, uint32_t c, float a) { for (int i = 0; i < 5; i++) { float b = g + i * PI * .4f - PI / 2; tratto(x, y, x + cosf(b) * r * .72f, y + sinf(b) * r * .72f, r * .95f, r * .42f, c, a); } }
static void d_nuvolette(void)
{
    fascia(0, 1, (uint32_t[]){ 0xa8c8ff, 0xd0c8ff, 0xffd0ea, 0xffe8d8, 0xfff6dc }, (float[]){ 0, .28f, .54f, .78f, 1 }, 5); static const uint32_t ar[] = { 0xff9fae, 0xffc78f, 0xfff0a0, 0xb0ecb4, 0xa4d8ff, 0xccb4ff };
    float cx = .5f * larg, cy = 1.02f * alt; for (int y = 0; y < alt; y++) for (int x = 0; x < larg; x++) { float d = (820 * S - hypotf(x - cx, y - cy)) / (34 * S); if (d >= 0 && d < 6) tinta(x, y, ar[(int)d], .72f * stringi(fminf(d, 6 - d) * 12)); }
    for (int i = 0; i < 60; i++) { float x = cas(i, 1) * larg, y = cas(i, 2) * alt * .8f; if (i % 3) disco(x, y, (3 + 4 * cas(i, 3)) * S, 0xffffff, .7f); else stellina(x, y, (9 + 8 * cas(i, 3)) * S, cas(i, 4), 0xffffff, .75f); }
    for (int r = 0; r < 3; r++) for (int i = 0; i < 17; i++) { float x = larg * (i + .5f * (r & 1)) / 15.5f, rr = (74 + 40 * cas(i + r * 20, 5)) * S; disco(x, alt * (.93f + .055f * r), rr, (uint32_t[]){ 0xf4dcf8, 0xfdeaf6, 0xffffff }[r], 1); }
}
static void a_nuvolette(double t, double dt, float q)
{
    (void)dt; static const float po[6][3] = { { .17f, .33f, 1.35f }, { .50f, .50f, 1.75f }, { .82f, .30f, 1.4f }, { .32f, .72f, 1.2f }, { .72f, .70f, 1.25f }, { .50f, .15f, .9f } }; static const uint32_t co[] = { 0xffffff, 0xfff4fb, 0xf2f6ff, 0xffeef4, 0xf4f0ff, 0xffffff }, ga[] = { 0xf8c890, 0xffffff, 0xa8a4b8, 0xf0b0a0, 0x8a86a0, 0 };
    for (int i = 0; i < 26; i++) { float o = .5f + .5f * sinf(t * (1 + cas(i, 11)) + i * 2); stellina(cas(i, 12) * larg, cas(i, 13) * alt * .75f, (6 + 9 * cas(i, 14)) * S * (.6f + .4f * o), .3f * sinf(t + i), i % 3 ? 0xfff3a8 : 0xffffff, q * o); }
    for (int i = 0; i < 6; i++) { float x = larg * po[i][0] + 26 * S * sinf(t * .22 + i * 1.7), y = alt * po[i][1] + 11 * S * sinf(t * .9 + i * 1.3), s = po[i][2] * S; if (i < 5 && i != 1) micio(x + 6 * s, y - 40 * s, 1.0f * s, ga[i], t, i, q); nuvoletta(x, y, s, co[i], mescola(co[i], 0xc4a8e8, .5f), q); if (i == 1) { micio(x - 34 * s, y - 38 * s, .85f * s, 0xf8c890, t, 7, q); micio(x + 40 * s, y - 40 * s, .85f * s, 0xc8c4d8, t, 8, q); } viso(x, y + 2 * s, 1.15f * s, chiusi(t, i + 20), q); }
    for (int i = 0; i < 16; i++) { float f = parte(t * (.035 + .02 * cas(i, 15)) + cas(i, 16)), x = larg * cas(i, 17) + 26 * S * sinf(t * .8 + i), y = alt * (1.02f - 1.0f * f), s = (6 + 8 * cas(i, 18)) * S, o = q * .85f * sinf(PI * f); uint32_t c = i & 1 ? 0xff9fc0 : 0xffb8d8; tratto(x - s * .5f, y - s * .3f, x, y + s * .75f, s * 1.15f, s * .25f, c, o); tratto(x + s * .5f, y - s * .3f, x, y + s * .75f, s * 1.15f, s * .25f, c, o); }
}

/* ---------- kawaii: dolcetti ---------- */
static void d_dolcetti(void)
{
    for (int y = 0; y < alt; y++) for (int x = 0; x < larg; x++) { float k = sinf((x + y) / (52 * S)); uint32_t c = k > 0 ? 0xffe3ea : 0xffd9e3; float *p = tf + ((size_t)y * larg + x) * 3; for (int q = 0; q < 3; q++) p[q] = canale(c, q); }
    for (int j = -1; j < .8f * alt / (138 * S); j++) for (int i = -1; i < larg / (138 * S) + 1; i++) { float x = (i + .5f * (j & 1)) * 138 * S, y = j * 138 * S; int k = (i * 3 + j * 5 + 99) % 4; if (!k) stellina(x, y, 15 * S, .2f, 0xfff4c4, .9f); else if (k == 1) disco(x, y, 8 * S, 0xffffff, .8f); else if (k == 2) { tratto(x - 7 * S, y - 5 * S, x, y + 10 * S, 16 * S, 4 * S, 0xffb4c8, .8f); tratto(x + 7 * S, y - 5 * S, x, y + 10 * S, 16 * S, 4 * S, 0xffb4c8, .8f); } else tratto(x - 7 * S, y + 6 * S, x + 7 * S, y - 6 * S, 5 * S, 5 * S, (uint32_t[]){ 0xa8e0d0, 0xc4b8f4, 0xffcf9c }[(i + j + 9) % 3], .9f); }
    float d = .80f * alt; for (int y = (int)d; y < alt; y++) for (int x = 0; x < larg; x++) { int a = (int)floorf(x / (54 * S)), b = (int)floorf((y - d) / (54 * S)); tinta(x, y, (a & 1) + (b & 1) == 2 ? 0x9cd8d0 : (a ^ b) & 1 ? 0xc8ece4 : 0xf6fffa, 1); } for (float x = 0; x < larg + 40 * S; x += 44 * S) disco(x, d, 23 * S, 0xffffff, 1); rett(0, d - 24 * S, larg, 24 * S, 0xffffff, 1); rett(0, d + 24 * S, larg, 2 * S, 0x7ab8b0, .2f);
}
static void a_dolcetti(double t, double dt, float q)
{
    (void)dt; static const float px_[] = { .10f, .255f, .42f, .585f, .745f, .90f };
    for (int i = 0; i < 6; i++) {
        double u = t * .42 - i * .13; float f = parte(u), su = f < .22f ? sinf(f / .22f * PI) : 0, sc = f > .22f && f < .34f ? sinf((f - .22f) / .12f * PI) * .10f : f > .92f ? (f - .92f) * 1.1f : 0, s = 1.75f * S, x = larg * px_[i], y = .845f * alt - su * 62 * S, a = 1 - sc + .015f * sinf(t * 2 + i), l = 1 + sc; int ch = chiusi(t, i + 40) || su > .7f;
        ellisse(x, .852f * alt, (62 - 16 * su) * s, 9 * s, 0, 0x5a9a94, .30f * q);
#define YY(v) (y - (v) * s * a)
        if (i == 0) { ellisse(x, YY(40), 58 * s * l, 41 * s * a, 0, 0xf4b8cc, q); ellisse(x, YY(44), 56 * s * l, 36 * s * a, 0, 0xffd0de, q); ellisse(x - 20 * s, YY(66), 13 * s, 6 * s, -.3f, 0xffffff, .7f * q); ellisse(x + 10 * s, YY(85), 17 * s, 6 * s, -.5f, 0x7cc07a, q); viso(x, YY(42), 1.2f * s, ch, q); }
        else if (i == 1) { for (int k = 0; k < 3; k++) disco(x + (k - 1) * 33 * s * (k == 1 ? 0 : 1), YY(k == 1 ? 70 : 31), 31 * s, 0xe4e0dc, q); trian(x - 62 * s * l, YY(26), x + 62 * s * l, YY(26), x, YY(106), 0xffffff, q); trian(x - 30 * s, YY(40), x + 30 * s, YY(40), x, YY(100), 0xffffff, q); for (int k = 0; k < 3; k++) disco(x + (k == 1 ? 0 : k - 1) * 31 * s, YY(k == 1 ? 72 : 31), 29 * s, 0xffffff, q); rett(x - 50 * s, YY(28), 100 * s, 28 * s * a, 0xffffff, q); rett(x - 22 * s, YY(25), 44 * s, 26 * s * a, 0x2f4a44, q); rett(x - 22 * s, YY(25), 44 * s, 4 * s, 0x4a6a60, q); viso(x, YY(48), 1.15f * s, ch, q); }
        else if (i == 2) { tratto(x + 18 * s, YY(110), x + 34 * s, YY(182), 13 * s, 13 * s, 0xf27a9c, q); tratto(x + 15 * s, YY(110), x + 31 * s, YY(182), 4 * s, 4 * s, 0xffb8cc, q); for (int j = 0; j < 118; j += 1) { float w = (34 + j * .125f) * s * l; rett(x - w, YY(j + 1), 2 * w, 1.6f * s, j < 92 ? mescola(0xc88a5c, 0xe8b88c, j / 92.f) : 0xf4ecec, q); } for (int k = 0; k < 11; k++) disco(x + ((k % 5) - 2) * 14 * s + (k / 5) * 6 * s - (k > 9 ? 9 * s : 0), YY(9 + k / 5 * 13), 6.5f * s, 0x4a2c30, q); rett(x - 54 * s * l, YY(124), 108 * s * l, 11 * s, 0xffffff, q); rett(x - 38 * s, YY(104), 6 * s, 74 * s * a, 0xffffff, .35f * q); viso(x, YY(66), 1.15f * s, ch, q); }
        else if (i == 3) { rett(x - 58 * s * l, YY(66), 116 * s * l, 66 * s * a, 0xffe6a8, q); rett(x - 58 * s * l, YY(36), 116 * s * l, 12 * s * a, 0xff9cb0, q); rett(x - 58 * s * l, YY(82), 116 * s * l, 24 * s * a, 0xffffff, q); for (int k = 0; k < 6; k++) disco(x + (k - 2.5f) * 20 * s * l, YY(60), 10.5f * s, 0xffffff, q); for (int k = 0; k < 3; k++) disco(x + (k - 1) * 34 * s, YY(90), 13 * s, 0xfff6f8, q); ellisse(x, YY(110), 16 * s, 19 * s, 0, 0xf2485c, q); for (int k = 0; k < 6; k++) disco(x + ((k % 3) - 1) * 8 * s, YY(103 + k / 3 * 11), 1.3f * s, 0xffe08a, q); for (int k = -1; k <= 1; k++) ellisse(x + k * 8 * s, YY(128), 8 * s, 3.4f * s, k * .5f, 0x5cb868, q); viso(x, YY(47), 1.1f * s, ch, q); }
        else if (i == 4) { for (int j = 0; j < 72; j++) { float w = (57 - j * .26f) * s * l; rett(x - w, YY(j + 1), 2 * w, 1.6f * s, 0xffd873, q); } ellisse(x, YY(1), 57 * s * l, 7 * s, 0, 0xf6c45c, q); ellisse(x, YY(72), 38.5f * s * l, 9 * s, 0, 0x9a5230, q); for (int k = 0; k < 5; k++) tratto(x + (k - 2) * 16 * s, YY(70), x + (k - 2) * 16.6f * s, YY(60 - 7 * (k * 2 % 3)), 14 * s, 12 * s, 0x9a5230, q); disco(x, YY(88), 13 * s, 0xffffff, q); disco(x + 2 * s, YY(100), 9 * s, 0xe83a54, q); tratto(x + 3 * s, YY(107), x + 13 * s, YY(122), 2 * s, 2 * s, 0x6a8a4a, q); viso(x, YY(31), 1.2f * s, ch, q); }
        else { for (int j = 0; j < 72; j++) { float w = 46 * (1 - j / 78.f) * s; rett(x - w * .0f - 40 * s * (1 - (72 - j) / 72.f * .0f) * (j / 72.f) * l, YY(j + 1), 80 * s * (j / 72.f) * l, 1.6f * s, (j / 9) & 1 ? 0xe8a860 : 0xf2bc78, q); } disco(x - 23 * s, YY(84), 29 * s, 0xb8ecd4, q); disco(x + 23 * s, YY(84), 29 * s, 0xffc4d8, q); disco(x, YY(110), 32 * s, 0xfff4dc, q); for (int k = 0; k < 9; k++) tratto(x + (cas(k, 21) - .5f) * 40 * s, YY(118 + 18 * cas(k, 22)), x + (cas(k, 21) - .5f) * 40 * s + 5 * s, YY(121 + 18 * cas(k, 22)), 2.6f * s, 2.6f * s, (uint32_t[]){ 0xff7a94, 0x7ac8f0, 0xffd04a }[k % 3], q); viso(x, YY(103), 1.05f * s, ch, q); }
    }
    for (int i = 0; i < 26; i++) { float f = parte(t * (.03 + .02 * cas(i, 23)) + cas(i, 24)); stellina(larg * cas(i, 25) + 18 * S * sinf(t + i), alt * .72f * f, (6 + 8 * cas(i, 26)) * S, t * .6 + i, i % 3 ? i % 3 == 1 ? 0xffffff : 0xfff0a0 : 0xffb0cc, .9f * q * sinf(PI * f)); }
}

/* ---------- 2D: carpe koi ---------- */
static const float NINF[13][3] = { { .10f, .16f, 92 }, { .19f, .27f, 62 }, { .05f, .34f, 54 }, { .90f, .80f, 104 }, { .80f, .90f, 74 }, { .97f, .62f, 60 }, { .86f, .13f, 78 }, { .94f, .22f, 52 }, { .08f, .86f, 84 }, { .18f, .95f, 58 }, { .56f, .05f, 56 }, { .45f, .96f, 62 }, { .70f, .97f, 44 } };
static uint8_t *sopra; static int n_sopra;      /* dove le ninfee coprono i pesci */
static void ninfea(int i, double t, float q)
{
    float x = NINF[i][0] * larg + 4 * S * sinf(t * .35 + i), y = NINF[i][1] * alt + 4 * S * cosf(t * .3 + i * 2), r = NINF[i][2] * S, g = cas(i, 6) * 6 + .04f * sinf(t * .4 + i), cg = cosf(g), sg = sinf(g); uint32_t c = mescola(0x3f9a58, 0x76c062, cas(i, 7));
    RIQUADRO(x - r - 1, y - r - 1, x + r + 1, y + r + 1) { float a = ((px - x) * cg + (py - y) * sg) / r, b = (-(px - x) * sg + (py - y) * cg) / r, d2 = a * a + b * b; if (d2 > 1.02f || (a > 0 && fabsf(b) < a * .24f)) continue; float d = sqrtf(d2), k = fabsf(b) + fabsf(a) * .1f, n = parte(atan2f(b, a) * 2.07f), v = n < .07f || n > .93f ? .24f : 0; (void)k; tinta(px, py, mescola(d > .93f ? mescola(c, 0x1f5a3c, .5f) : mescola(c, 0xc4f09a, .25f * (1 - d)), 0xd4f4a8, v * d), q * stringi((1 - d) * r + .5f)); sopra[(size_t)py * larg + px] = 255 * stringi((1 - d) * r + .5f); }
    if (i % 3 == 0) { RIQUADRO(x - r * .44f, y - r * .44f, x + r * .44f, y + r * .44f) if (hypotf(px - x, py - y) < r * .44f) sopra[(size_t)py * larg + px] = 255; for (int l = 0; l < 3; l++) for (int k = 0; k < 9 - 2 * l; k++) { float a = k * 2 * PI / (9 - 2 * l) + l * .4f, R = r * (.34f - .09f * l); ellisse(x + cosf(a) * R * .8f, y + sinf(a) * R * .8f, R * .75f, R * .32f, a, (uint32_t[]){ 0xf490b4, 0xffb8d0, 0xffe2ec }[l], q); } disco(x, y, r * .085f, 0xffd25a, q); }
}
static void d_koi(void)
{
    for (int y = 0; y < alt; y++) for (int x = 0; x < larg; x++) { float n = fbm2(x / (260 * S), y / (220 * S), 5, 4), u = (float)x / larg - .5f, v = (float)y / alt - .5f; uint32_t c = mescola(mescola(0x2f8f90, 0x125a6c, n * 1.4f - .1f), 0x0a3448, (u * u + v * v) * 1.3f); float *p = tf + ((size_t)y * larg + x) * 3; for (int q = 0; q < 3; q++) p[q] = canale(c, q); }
    for (int i = 0; i < 90; i++) { float x = cas(i, 1) * larg, y = cas(i, 2) * alt, r = (12 + 46 * cas(i, 3)) * S; ellisse(x, y, r * 1.2f, r * .85f, cas(i, 4) * 3, mescola(0x1c6070, 0x3f8c8c, cas(i, 5)), .5f); }
    for (int i = 0; i < 13; i++) ellisse(NINF[i][0] * larg + 16 * S, NINF[i][1] * alt + 26 * S, NINF[i][2] * S, NINF[i][2] * .95f * S, 0, 0x062838, .38f);
    if (n_sopra != larg * alt) { free(sopra); sopra = malloc((size_t)larg * alt); n_sopra = larg * alt; } memset(sopra, 0, n_sopra); for (int i = 0; i < 13; i++) ninfea(i, 0, 1);
}
static void a_koi(double t, double dt, float q)
{
    (void)dt; enum { M = 9, N = 20 };
    for (int i = 0; i < 16; i++) { float a = cas(i, 31) * larg + 60 * S * sinf(t * .2 + i), b = cas(i, 32) * alt, l = (50 + 90 * cas(i, 33)) * S, o = .5f + .5f * sinf(t * .8 + i * 2); for (int k = 0; k < 2; k++) arco(a, b + k * 13 * S, l, 4.2f + .1f * sinf(t + i), 5.2f, 2 * S, 0xb8f0ec, .16f * o * q); }
    for (int om = 1; om >= 0; om--) for (int i = 0; i < M; i++) {
        double u = t * (.10 + .05 * cas(i, 34)) * (i & 1 ? 1 : -1) + i * 2.1; static float pesce[M][2][N]; float *x = pesce[i][0], *y = pesce[i][1], s = (.75f + .5f * cas(i, 35)) * S, ax = .26f + .20f * cas(i, 36), ay = .22f + .20f * cas(i, 37), cx = .5f + .14f * (cas(i, 38) - .5f), cy = .5f + .16f * (cas(i, 39) - .5f), gx = 1, fy = i % 3 ? 1 : 2; double ver = i & 1 ? 1 : -1;
#define KX(w) (larg * (cx + ax * sinf(gx * (w) + i) + .03f * sinf(3 * (w))))
#define KY(w) (alt * (cy + ay * sinf(fy * (w) + i * 1.7f + .9f)))
        if (om) {      /* lo scheletro si calcola una volta: serve all'ombra e poi al pesce */
        x[0] = KX(u); y[0] = KY(u); double w = u; for (int k = 1; k < N; k++) { float ds = 9.6f * s; for (int z = 0; z < 24; z++) { w -= ver * .004; if (hypotf(KX(w) - x[k - 1], KY(w) - y[k - 1]) >= ds) break; } x[k] = KX(w); y[k] = KY(w); float dx = x[k] - x[k - 1], dy = y[k] - y[k - 1], l = hypotf(dx, dy) + .01f; x[k] = x[k - 1] + dx / l * ds; y[k] = y[k - 1] + dy / l * ds; }
        for (int k = 1; k < N; k++) { int k2 = k < N - 1 ? k + 1 : k; float dx = x[k2] - x[k - 1], dy = y[k2] - y[k - 1], l = hypotf(dx, dy) + .01f, o = sinf(t * 4.2 - k * .42f + i) * k * .42f * s; x[k] += -dy / l * o; y[k] += dx / l * o; }
        }
        float ox = om ? 17 * S : 0, oy = om ? 28 * S : 0; uint32_t c0 = (uint32_t[]){ 0xfff8f0, 0xf78a3a, 0xffffff, 0xffc84a, 0xf4f0ec }[i % 5], c1 = (uint32_t[]){ 0xf05a34, 0xffb060, 0xe84030, 0xfff0c0, 0x33303c }[i % 5];
        float da = atan2f(y[N - 1] - y[N - 3], x[N - 1] - x[N - 3]), oo = om ? .28f : 1, wag = .35f * sinf(t * 4.2 - 8 + i); for (int k = -2; k <= 2; k++) { float a = da + k * .19f + wag; tratto(x[N - 1] + ox, y[N - 1] + oy, x[N - 1] + ox + cosf(a) * (46 - 5 * (k == 0) * 2) * s, y[N - 1] + oy + sinf(a) * (46 - 10 * (k == 0)) * s, 5 * s, 13 * s, om ? 0x062838 : mescola(c0, c1, .25f), .55f * oo * q); }
        float db = atan2f(y[5] - y[7], x[5] - x[7]); for (int z = -1; z <= 1; z += 2) { float a = db + z * (2.15f + .18f * sinf(t * 2.4 + i)); ellisse(x[5] + ox + cosf(a) * 27 * s, y[5] + oy + sinf(a) * 27 * s, 21 * s, 9 * s, a, om ? 0x062838 : c0, .6f * oo * q); }
        for (int k = N - 1; k >= 0; k--) { float f = (float)k / (N - 1), r = (k == 0 ? 11 : 6 + 19 * powf(sinf(PI * powf(1 - f, .72f) * .80f + .18f), 1.0f) * (1 - .55f * f)) * s; float n = rum1(k * .42f + i * 9, 41); disco(x[k] + ox, y[k] + oy, r, om ? 0x062838 : n > .5f ? c1 : c0, om ? .20f * q : q); if (!om && k) for (int z = 1; z < 3; z++) disco(x[k] + (x[k - 1] - x[k]) * z / 3, y[k] + (y[k - 1] - y[k]) * z / 3, r, n > .5f ? c1 : c0, q); if (!om && k > 1 && k < N - 4) disco(x[k], y[k], r * .34f, mescola(n > .5f ? c1 : c0, 0xffffff, .5f), .55f * q); }
        if (!om) { float a = atan2f(y[0] - y[2], x[0] - x[2]); for (int z = -1; z <= 1; z += 2) { disco(x[1] + cosf(a + z * 1.25f) * 13 * s, y[1] + sinf(a + z * 1.25f) * 13 * s, 2.8f * s, 0x1a1a24, q); tratto(x[0] + cosf(a + z * .7f) * 9 * s, y[0] + sinf(a + z * .7f) * 9 * s, x[0] + cosf(a + z * .9f) * 23 * s, y[0] + sinf(a + z * .9f) * 23 * s, 1.8f * s, .6f * s, 0xfff0d8, q); } }
    }
    for (int i = 0; i < 5; i++) { double u = t * .16 + i * .2; int e = (int)floor(u) * 13 + i; float f = parte(u), x = larg * (.15f + .7f * cas(e, 42)), y = alt * (.15f + .7f * cas(e, 43)); for (int k = 0; k < 3; k++) { float r = (f * 190 - k * 24) * S; if (r > 2) { int n = 26; for (int z = 0; z < n; z++) { float a = z * 2 * PI / n, b = (z + 1) * 2 * PI / n; tratto(x + cosf(a) * r, y + sinf(a) * r, x + cosf(b) * r, y + sinf(b) * r, 2 * S, 2 * S, 0xd8fbf6, .42f * (1 - f) * q * (1 - k * .25f)); } } } }
    for (int j = 0; j < th; j++) for (int i = 0; i < tw; i++) if (segni[j * tw + i]) for (int y = j * TL; y < (j + 1) * TL && y < alt; y++) for (int x = i * TL; x < (i + 1) * TL && x < larg; x++) {
        size_t z = (size_t)y * larg + x; int m = sopra[z]; if (m) tinta(x, y, quadro[z] & 0xffffff, m / 255.f);
    }
}

/* ---------- 2D: la balena fra le stelle ---------- */
static void d_balena(void)
{
    fascia(0, 1, (uint32_t[]){ 0x0c1038, 0x232266, 0x55409a, 0xa066b4, 0xf0a0b8 }, (float[]){ 0, .30f, .56f, .78f, 1 }, 5); for (int i = 0; i < 420; i++) disco(cas(i, 1) * larg, cas(i, 2) * alt * .85f, (.6f + 1.2f * cas(i, 3) * cas(i, 4)) * S, 0xffffff, .2f + .6f * cas(i, 5));
    for (int i = 0; i < 90; i++) { float u = i / 90.f; alone(larg * u, alt * (.55f - .42f * u + .06f * (cas(i, 6) - .5f)), (50 + 130 * cas(i, 7)) * S, i % 3 ? 0x8a78e0 : 0xe08ad0, .10f); }
    alone(.80f * larg, .22f * alt, 330 * S, 0xfff0c8, .45f); RIQUADRO(.80f * larg - 84 * S, .22f * alt - 84 * S, .80f * larg + 84 * S, .22f * alt + 84 * S) { float a = 78 * S - hypotf(px - .80f * larg, py - .22f * alt), b = hypotf(px - .80f * larg + 34 * S, py - .22f * alt + 17 * S) - 66 * S; tinta(px, py, 0xfff4d0, stringi(fminf(a, b))); }
    for (int r = 0; r < 4; r++) for (int i = 0; i < 24; i++) { float x = larg * (i + .5f * (r & 1)) / 22.f, rr = (56 + 62 * cas(i + r * 30, 8)) * S; palla(x, alt * (.86f + .052f * r), rr, (uint32_t[]){ 0xb07cc8, 0xd094cc, 0xf0b4d0, 0xffd8dc }[r], (uint32_t[]){ 0x7a58ac, 0x9a6cb8, 0xc084c0, 0xe0a0c4 }[r], 1); }
}
static void balena(float x, float y, float s, double t, int i, float q)
{
    const uint32_t C = 0x3f68b8, L = 0x6f9ade, P = 0xe8f0ff; float b = sinf(t * 1.1 + i), cx = x - 150 * s, cy = y - 8 * s; float ax = x - 70 * s, ay = y; for (int k = 1; k < 9; k++) { float f = k / 8.f; cx = x - 70 * s - f * 135 * s; cy = y - f * f * 34 * s + b * f * f * 26 * s; tratto(ax, ay, cx, cy, (92 - 78 * (f - .125f)) * s * .92f, (92 - 78 * f) * s * .92f, C, q); ax = cx; ay = cy; }
    for (int z = -1; z <= 1; z += 2) { tratto(cx + 6 * s, cy, cx - 34 * s, cy + (z * 30 - 14 + b * 9) * s, 17 * s, 21 * s, C, q); tratto(cx - 34 * s, cy + (z * 30 - 14 + b * 9) * s, cx - 58 * s, cy + (z * 44 - 18 + b * 14) * s, 21 * s, 3 * s, C, q); }
    ellisse(x, y, 128 * s, 62 * s, 0, C, q); ellisse(x + 12 * s, y - 24 * s, 96 * s, 28 * s, .03f, L, .35f * q);
    RIQUADRO(x - 128 * s, y + 6 * s, x + 128 * s, y + 63 * s) { float u = (px - x) / (126 * s), v = (py - y) / (60 * s), w = (py - y) / s - 17 - 9 * sinf((px - x) / (74 * s)); if (u * u + v * v < 1 && w > 0) tinta(px, py, parte(w / 9) < .2f ? 0xb4c8f0 : P, q * stringi(w * s) * stringi((1 - sqrtf(u * u + v * v)) * 60 * s)); }
    float a = .75f + .35f * sinf(t * 1.1 + i + .7f); tratto(x + 16 * s, y + 34 * s, x + (16 - 62 * cosf(a)) * s, y + (34 + 62 * sinf(a)) * s, 36 * s, 12 * s, 0x335aa8, q); if (chiusi(t, i + 60)) arco(x + 82 * s, y - 2 * s, 7 * s, .3f, PI - .3f, 3 * s, 0x14204c, q); else { disco(x + 82 * s, y - 1 * s, 8 * s, 0x14204c, q); disco(x + 79 * s, y - 4 * s, 3 * s, 0xffffff, q); } ellisse(x + 74 * s, y + 13 * s, 9 * s, 5 * s, 0, 0xff9cc0, .6f * q); for (int k = 0; k < 7; k++) disco(x + (cas(k, 71) * 130 - 74) * s, y - (20 + 25 * cas(k, 72)) * s, (2 + 3 * cas(k, 73)) * s, 0xd0e4ff, .7f * q);
    for (int k = 0; k < 16; k++) { float f = parte(t * .30 + k / 16.f); int v = k & 1 ? 1 : -1; disco(x + 34 * s + v * 44 * s * f + 3 * s * sinf(k), y - 62 * s - (88 * f - 62 * f * f) * s, (5 - 2.5f * f) * s, k % 3 ? 0xd8ecff : 0xfff2b0, q * (1 - f)); }
}
static void a_balena(double t, double dt, float q)
{
    (void)dt; stelline(t, q, 90, .8f, 0xffffff); float x = larg * (.46f + .13f * sinf(t * .07)), y = alt * (.45f + .035f * sinf(t * .55)); balena(x, y, 1.75f * S, t, 0, q); balena(x - 420 * S, y + 165 * S + 13 * S * sinf(t * .8 + 1), .62f * S, t, 3, q); balena(x + 410 * S, y - 185 * S + 11 * S * sinf(t * .7 + 2), .42f * S, t, 5, q);
    for (int i = 0; i < 46; i++) { float f = parte(t * (.03 + .03 * cas(i, 31)) + cas(i, 32)), xx = larg * (1.05f - 1.1f * f), yy = alt * (.12f + .7f * cas(i, 33)) + 16 * S * sinf(t * .7 + i), o = q * (.5f + .5f * sinf(t * 2 + i * 2)); stellina(xx, yy, (4 + 6 * cas(i, 34)) * S, t * .5 + i, i % 3 ? 0xfff0b0 : 0xffc4e4, o * .9f); }
    double ogni = 7; int k = (int)(t / ogni); float f = (float)((t - k * ogni) / 1.2); if (f < 1) { float x0 = larg * (.2f + .6f * cas(k, 35)), y0 = alt * .18f * cas(k, 36); tratto(x0 - 380 * S * f + 130 * S, y0 + 170 * S * f - 58 * S, x0 - 380 * S * f, y0 + 170 * S * f, .5f, 3.4f * S, 0xffffff, q * sinf(PI * f)); }
}

/* ---------- 2D: mongolfiere ---------- */
static void d_mongolfiere(void)
{
    fascia(0, 1, (uint32_t[]){ 0x3f8fc4, 0x8cc8dc, 0xfbe0b4, 0xffc48c, 0xffb08a }, (float[]){ 0, .26f, .52f, .66f, .8f }, 5); alone(.24f * larg, .52f * alt, 560 * S, 0xfff4c8, .85f); disco(.24f * larg, .50f * alt, 64 * S, 0xfffbe4, 1);
    for (int i = 0; i < 7; i++) { float x = larg * cas(i, 1), y = alt * (.08f + .30f * cas(i, 2)), s = (.7f + .9f * cas(i, 3)) * S; for (int k = 0; k < 6; k++) tratto(x - (90 - 24 * abs(k - 2)) * s, y + k * 9 * s, x + (110 - 20 * abs(k - 3)) * s, y + k * 9 * s, 13 * s, 13 * s, 0xffffff, .5f); }
    float *p = profilo(); static const uint32_t c0[] = { 0xe89c9c, 0xc07a94, 0x8a6490, 0x4f6a88, 0x2f6a6c, 0x1c4a50 }, c1[] = { 0xffc8a0, 0xe8a09c, 0xb07c98, 0x7a7c98, 0x4f8c80, 0x173c44 };
    for (int l = 0; l < 6; l++) { for (int x = 0; x < larg; x++) p[x] = alt * (.60f + .068f * l + (.17f - .018f * l) * (.5f - fbm1(x / ((360 - 34 * l) * S), 81 + l * 7, l < 3 ? 4 : 3))); if (l > 3) for (int x = 0; x < larg; x += (int)((14 + 9 * (l - 3)) * S) + 1) if (cas(x, l) > .35f) pino(x, p[x] + 7 * S, (32 + 40 * (l - 3)) * S * (.5f + .6f * cas(x, 90 + l)), c0[l]); sotto(p, c0[l], c1[l], 150 * S, 1); if (l == 3) for (int i = 0; i < 9; i++) { int x = (int)(larg * (.52f + .035f * i)); float y = p[x] + 5 * S, s = (11 + 7 * cas(i, 5)) * S; rett(x - s * .8f, y - s, s * 1.6f, s * 1.3f, 0xfff0dc, 1); trian(x - s * 1.1f, y - s * .95f, x + s * 1.1f, y - s * .95f, x, y - s * 1.9f, 0xe0604c, 1); rett(x - 2 * S, y - s * .6f, 4 * S, 5 * S, 0xffc45a, 1); } }
}
static uint32_t v_mongolfiere(double t, int a, int b) { v_foschia(t, a, b, .76f, .085f, .55f, .035f); return 0xffe4cc; }
static void a_mongolfiere(double t, double dt, float q)
{
    (void)dt; static const uint32_t co[8][3] = { { 0xe8503c, 0xfff0d4, 0xf6b03c }, { 0x2f7f9c, 0xf8e8c0, 0xf08a4a }, { 0xf6b83c, 0xe0503c, 0xfff4dc }, { 0x7a5aa8, 0xf4c0d0, 0xfff0d4 }, { 0x3f9a78, 0xf8f0c4, 0xe86a50 }, { 0xe07a9a, 0xfff4e0, 0x5a8ac0 }, { 0x3a5a9a, 0xf6d060, 0xf0f0e8 }, { 0xd8443c, 0xf8c85a, 0x3f7a9a } }; static const float po[8][3] = { { .47f, .53f, .34f }, { .92f, .50f, .36f }, { .07f, .40f, .42f }, { .60f, .36f, .56f }, { .33f, .26f, .66f }, { .84f, .28f, .82f }, { .20f, .53f, .30f }, { .52f, .22f, 1.35f } };
    for (int i = 0; i < 8; i++) {
        float s = po[i][2] * S, x = larg * (parte(po[i][0] + t * .0011 * (.5f + po[i][2])) * 1.16f - .08f), y = alt * po[i][1] + 15 * S * sinf(t * .32 + i * 1.9f) + (i == 7 ? 60 * S : 0), R = 100 * s, d = .02f * sinf(t * .6 + i);
        int ya = dentro(floorf(y - R - 1), alt), yb = dentro(ceilf(y + R * 1.55f), alt - 1); for (int py = ya; py <= yb; py++) {
            float v = (py - y) / R, w = v < 0 ? sqrtf(fmaxf(0, 1 - v * v)) : v < 1.5f ? cosf(v * .86f) : 0; if (v > 1.45f || w < .02f) continue;
            float cx = x + d * R * (v + 1), ev = .30f * expf(-(v + .35f) * (v + .35f) * 7), ov = .14f * stringi(v); int cinta = v > .18f && v < .42f, xa = dentro(floorf(cx - R * w - 1), larg), xb = dentro(ceilf(cx + R * w + 1), larg - 1);
            for (int px = xa; px <= xb; px++) { float u = (px - cx) / (R * w + .01f), k = (1 - fabsf(u)) * R * w + .5f; if (k <= 0) continue; float g = asinf(u < -1 ? -1 : u > 1 ? 1 : u) / PI + .5f; uint32_t c = cinta ? ((int)(g * 16) & 1 ? co[i][2] : co[i][1]) : co[i][(int)(g * 8) & 1]; tinta(px, py, mescola(mescola(c, 0x3a2850, .34f * liscio(u * .8f + .35f) + ov), 0xffffff, ev * expf(-(u + .45f) * (u + .45f) * 7)), q * stringi(k)); } }
        float by = y + R * 1.85f, bx = x + d * R * 3; for (int k = -1; k <= 1; k += 2) tratto(x + k * R * .27f + d * R * 2.4f, y + R * 1.42f, bx + k * R * .16f, by, 1.6f * s + .4f, 1.6f * s + .4f, 0x4a3040, q); rett(bx - R * .17f, by, R * .34f, R * .25f, 0x9a6440, q); rett(bx - R * .19f, by, R * .38f, R * .06f, 0x6a4030, q); float fi = parte(t * .19 + i * .37); if (fi < .22f) { alone(bx, by - R * .22f, R * .5f, 0xffc45a, .6f * q * sinf(fi / .22f * PI)); tratto(bx, by - R * .06f, bx + 2 * s * sinf(t * 20), by - R * .32f, R * .10f, 1, 0xfff0a0, q); }
    }
    for (int i = 0; i < 8; i++) { float x = larg * (-.1f + 1.2f * parte(t * .012 + .35)) - (i + 1) / 2 * 24 * S, y = alt * .36f + (i & 1 ? 1 : -1) * ((i + 1) / 2) * 11 * S + 3 * S * sinf(t + i), b = sinf(t * 5 + i) * 6 * S; tratto(x, y, x - 10 * S, y - 3 * S - b, 2.2f * S, .8f * S, 0x3a3450, q); tratto(x, y, x + 10 * S, y - 3 * S - b, 2.2f * S, .8f * S, 0x3a3450, q); }
}
