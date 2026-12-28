/* SPDX-License-Identifier: GPL-3.0-only */
/* Scene dipinte di vetro-sfondo (incluso da vetro-sfondo.c).
 * dipingi: il quadro, una volta sola, in virgola mobile. velo: foschia che
 * scorre, su griglia. banda: fondo tutto in movimento,
 * segna in "mossi" le piastrelle che ha rifatto. anima: cio che
 * si muove a ogni fotogramma. S e la scala: 1 su uno schermo alto 1080. */
#define S scala_s      /* unita di misura: sugli schermi piu stretti di 4:3 la detta la larghezza */
#define PI 3.14159265f

/* ---------- caso e rumore ---------- */
static inline float cas(int i, int k) { uint32_t h = (uint32_t)i * 374761393u + (uint32_t)k * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; h ^= h >> 16; return (h & 0xffffff) / 16777216.f; }
static float rum1(float x, int s) { int i = (int)floorf(x); float f = x - i; f = f * f * (3 - 2 * f); return cas(i, s) * (1 - f) + cas(i + 1, s) * f; }
static float fbm1(float x, int s, int o) { float r = 0, a = .5f, n = 0; for (int i = 0; i < o; i++) { r += a * rum1(x, s + i); n += a; x *= 2.03f; a *= .5f; } return r / n; }
static float rum2(float x, float y, int s)
{
    int i = (int)floorf(x), j = (int)floorf(y); float f = x - i, g = y - j; f = f * f * (3 - 2 * f); g = g * g * (3 - 2 * g);
#define C2(a, b) cas((a) + (b) * 57131, s)
    return (C2(i, j) * (1 - f) + C2(i + 1, j) * f) * (1 - g) + (C2(i, j + 1) * (1 - f) + C2(i + 1, j + 1) * f) * g;
}
static float fbm2(float x, float y, int s, int o) { float r = 0, a = .5f, n = 0; for (int i = 0; i < o; i++) { r += a * rum2(x, y, s + i); n += a; x *= 2.03f; y *= 2.03f; a *= .5f; } return r / n; }
static inline float stringi(float x) { return x < 0 ? 0 : x > 1 ? 1 : x; }
static inline float liscio(float x) { x = stringi(x); return x * x * (3 - 2 * x); }
static uint32_t mescola(uint32_t a, uint32_t b, float k)
{
    k = stringi(k); uint32_t r = 0;
    for (int s = 0; s < 24; s += 8) { float x = a >> s & 255, y = b >> s & 255; r |= (uint32_t)(x + (y - x) * k + .5f) << s; }
    return r;
}

/* ---------- forme ---------- */
#define RIQUADRO(xa, ya, xb, yb) for (int X0 = dentro(floorf(xa), larg), X1 = dentro(ceilf(xb), larg - 1), Y1 = dentro(ceilf(yb), alt - 1), py = dentro(floorf(ya), alt); py <= Y1; py++) for (int px = X0; px <= X1; px++)
static inline int dentro(float v, int m) { return v < 0 ? (m == larg || m == alt ? 0 : -1) : v > m ? m : (int)v; }
/* Tratti orizzontali tutti insieme: a schermo sono molto piu rapidi dei singoli punti */
VELOCE static void striscia(int x0, int x1, int y, uint32_t c, float a)
{
    if (x0 < 0) x0 = 0;
    if (x1 > larg) x1 = larg;
    if (x0 >= x1 || y < 0 || y >= alt || a <= 0) return;
    if (tf) { for (int x = x0; x < x1; x++) tinta(x, y, c, a); return; }
    uint32_t *o = vista + (size_t)y * larg; int k = (int)(a * 256), cr = c >> 16 & 255, cg = c >> 8 & 255, cb = c & 255; memset(segni + (y / TL) * tw + x0 / TL, 1, (x1 - 1) / TL - x0 / TL + 1);
    if (k >= 256) { c |= 0xff000000u; for (int x = x0; x < x1; x++) o[x] = c; return; }
    for (int x = x0; x < x1; x++) { int p = o[x], r = p >> 16 & 255, g = p >> 8 & 255, b = p & 255; r += (cr - r) * k >> 8; g += (cg - g) * k >> 8; b += (cb - b) * k >> 8; o[x] = 0xff000000u | (uint32_t)r << 16 | (uint32_t)g << 8 | (uint32_t)b; }
}
static void disco(float x, float y, float r, uint32_t c, float a)
{
    float m = r + .5f, n = r - .5f;
    for (int py = (int)fmaxf(ceilf(y - m), 0); py <= y + m && py < alt; py++) {
        float dy = py - y, h2 = m * m - dy * dy; if (h2 <= 0) continue;
        float h = sqrtf(h2), g2 = n > 0 ? n * n - dy * dy : -1; int x0 = (int)ceilf(x - h), x1 = (int)floorf(x + h) + 1, i0 = x1, i1 = x1;
        if (g2 > 0) { float g = sqrtf(g2); i0 = (int)ceilf(x - g); i1 = (int)floorf(x + g) + 1; if (i1 < i0) i1 = i0; striscia(i0, i1, py, c, a); }
        for (int px = x0; px < i0; px++) tinta(px, py, c, a * stringi(m - sqrtf((px - x) * (px - x) + dy * dy)));
        for (int px = i1; px < x1; px++) tinta(px, py, c, a * stringi(m - sqrtf((px - x) * (px - x) + dy * dy)));
    }
}
VELOCE static void alone(float x, float y, float r, uint32_t c, float a)
{
    int cr = c >> 16 & 255, cg = c >> 8 & 255, cb = c & 255; float ir = 1 / r;
    for (int py = (int)fmaxf(ceilf(y - r), 0); py <= y + r && py < alt; py++) {
        float dy = py - y, h2 = r * r - dy * dy; if (h2 <= 0) continue;
        float h = sqrtf(h2); int x0 = (int)fmaxf(ceilf(x - h), 0), x1 = (int)fminf(floorf(x + h) + 1, larg); if (x0 >= x1) continue;
        if (tf) { for (int px = x0; px < x1; px++) { float k = 1 - sqrtf((px - x) * (px - x) + dy * dy) * ir; if (k > 0) tinta(px, py, c, a * k * k); } continue; }
        uint32_t *o = vista + (size_t)py * larg; memset(segni + (py / TL) * tw + x0 / TL, 1, (x1 - 1) / TL - x0 / TL + 1);
        for (int px = x0; px < x1; px++) { float dx = px - x, k = 1 - sqrtf(dx * dx + dy * dy) * ir; k = k < 0 ? 0 : k; int z = (int)(a * k * k * 256), p = o[px], R = p >> 16 & 255, G = p >> 8 & 255, B = p & 255; R += (cr - R) * z >> 8; G += (cg - G) * z >> 8; B += (cb - B) * z >> 8; o[px] = 0xff000000u | (uint32_t)R << 16 | (uint32_t)G << 8 | (uint32_t)B; }
    }
}
static void tratto(float x0, float y0, float x1, float y1, float w0, float w1, uint32_t c, float a)
{
    float m = fmaxf(w0, w1) / 2 + 1, dx = x1 - x0, dy = y1 - y0, l = dx * dx + dy * dy + 1e-6f;
    float mez = fabsf(dy) > .01f ? m * sqrtf(l) / fabsf(dy) : 1e9f; int ya = dentro(floorf(fminf(y0, y1) - m), alt), yb = dentro(ceilf(fmaxf(y0, y1) + m), alt - 1);
    for (int py = ya; py <= yb; py++) {      /* riga per riga, solo la striscia attorno alla retta */
        float xc = fabsf(dy) > .01f ? x0 + (py - y0) * dx / dy : 0; int xa = dentro(floorf(fmaxf(fminf(x0, x1) - m, xc - mez)), larg), xb = dentro(ceilf(fminf(fmaxf(x0, x1) + m, xc + mez)), larg - 1);
        for (int px = xa; px <= xb; px++) {
        float h = stringi(((px - x0) * dx + (py - y0) * dy) / l), ex = px - x0 - dx * h, ey = py - y0 - dy * h, k = (w0 + (w1 - w0) * h) / 2 + .5f - sqrtf(ex * ex + ey * ey);
        if (k > 0) tinta(px, py, c, a * (k < 1 ? k : 1));
    } }
}
static void ellisse(float x, float y, float rx, float ry, float ang, uint32_t c, float a)
{
    float m = fmaxf(rx, ry) + 1, co = cosf(ang), se = sinf(ang), r = fminf(rx, ry); if (r <= .05f) return;
    float A = co * co / (rx * rx) + se * se / (ry * ry), B0 = co * se * (1 / (rx * rx) - 1 / (ry * ry)), C0 = se * se / (rx * rx) + co * co / (ry * ry), fu = 1 + .5f / r, de = 1 - .5f / r;
    for (int py = (int)fmaxf(ceilf(y - m), 0); py <= y + m && py < alt; py++) {
        float dy = py - y, B = B0 * dy, C = C0 * dy * dy, D = B * B - A * (C - fu * fu); if (D <= 0) continue;
        float e = sqrtf(D), cx = x - B / A; int x0 = (int)ceilf(cx - e / A), x1 = (int)floorf(cx + e / A) + 1, i0 = x1, i1 = x1; D = de > 0 ? B * B - A * (C - de * de) : -1;
        if (D > 0) { e = sqrtf(D); i0 = (int)ceilf(cx - e / A); i1 = (int)floorf(cx + e / A) + 1; if (i1 < i0) i1 = i0; striscia(i0, i1, py, c, a); }
        for (int px = x0; px < x1; px++) { if (px == i0) { px = i1; if (px >= x1) break; } float dx = px - x, q = A * dx * dx + 2 * B * dx + C; tinta(px, py, c, a * stringi((1 - sqrtf(q > 0 ? q : 0)) * r + .5f)); }
    }
}
static void fascia(float a, float b, const uint32_t *c, const float *p, int n)      /* sfumatura verticale fra due altezze */
{
    for (int y = (int)(a * alt); y < (int)(b * alt + .5f) && y < alt; y++) {
        float v = (float)y / alt; int i = 0; while (i < n - 2 && v > p[i + 1]) i++;
        float k = stringi((v - p[i]) / (p[i + 1] - p[i])); float col[3]; for (int q = 0; q < 3; q++) { float u = canale(c[i], q), w = canale(c[i + 1], q); col[q] = u + (w - u) * k; }
        for (int x = 0; x < larg; x++) memcpy(tf + ((size_t)y * larg + x) * 3, col, sizeof col);
    }
}
static void sotto(const float *prof, uint32_t c0, uint32_t c1, float h, float a)      /* riempie sotto un profilo */
{
    for (int x = 0; x < larg; x++) for (int y = (int)fmaxf(prof[x], 0); y < alt; y++) tinta(x, y, mescola(c0, c1, (y - prof[x]) / h), a * stringi(y + 1 - prof[x]));
}
static float *profilo(void) { static float *p; static int n; if (n != larg) { free(p); p = malloc(sizeof(float) * larg); n = larg; } return p; }
static void carta(uint32_t c, float grana)
{
    for (int y = 0; y < alt; y++) for (int x = 0; x < larg; x++) {
        float u = (float)x / larg - .5f, v = (float)y / alt - .5f, k = 1 - grana * (fbm2(x / (2.2f * S), y / (2.2f * S), 5, 2) - .3f) - .05f * fbm2(x / (160 * S), y / (120 * S), 9, 3) - .16f * (u * u + v * v);
        for (int q = 0; q < 3; q++) tf[((size_t)y * larg + x) * 3 + q] = canale(c, q) * k;
    }
}
static void stelline(double t, float q, int n, float fondo, uint32_t c)
{
    for (int i = 0; i < n; i++) { float b = cas(i, 71); disco(cas(i, 72) * larg, powf(cas(i, 73), 1.3f) * fondo * alt, (.7f + 1.1f * b) * S, c, q * (.25f + .6f * b) * (.55f + .45f * sinf(t * (.8 + 2 * cas(i, 74)) + i))); }
}

/* ---------- natura: bosco ---------- */
static void pino(float x, float y, float h, uint32_t c)
{
    for (int py = (int)(y - h); py <= y; py++) {
        float k = (py - (y - h)) / h, w = h * .2f * k * (.55f + .6f * parte(k * 7)) + .5f;
        for (int px = (int)(x - w - 1); px <= x + w + 1; px++) tinta(px, py, c, stringi(w - fabsf(px - x) + .5f));
    }
}
static void d_bosco(void)
{
    fascia(0, 1, (uint32_t[]){ 0x101d2c, 0x1f3b4a, 0x5b827f, 0xd3b089, 0xe6c59b }, (float[]){ 0, .22f, .46f, .62f, 1 }, 5);
    alone(.68f * larg, .47f * alt, 560 * S, 0xffe0ae, .75f); disco(.68f * larg, .435f * alt, 44 * S, 0xfff1d2, .95f);
    float *p = profilo();
    for (int l = 0; l < 5; l++) {
        float k = l / 4.f; uint32_t c = mescola(0x86a39a, 0x0a1514, powf(k, .7f));
        for (int x = 0; x < larg; x++) p[x] = alt * (.52f + .10f * l + (.17f - .02f * l) * (.5f - fbm1(x / ((520 - 60 * l) * S), 10 + l * 7, 4)));
        for (float x = 0; l && x < larg; x += (9 + 8 * l) * S * (.5f + cas((int)x, l))) pino(x, p[(int)x] + 8 * S, (30 + 42 * l) * S * (.55f + .8f * cas((int)x, 40 + l)), c);
        sotto(p, c, mescola(c, 0xc6cdb8, .42f * (1 - k)), 190 * S, 1);
    }
}
static void v_foschia(double t, int j0, int j1, float centro, float largo, float forza, float vel)
{
    for (int j = j0; j < j1; j++) {
        float v = (float)j * PASSO / alt, e = (v - centro) / largo; e = expf(-e * e) * forza;
        for (int i = 0; i < gw; i++) griglia[j * gw + i] = e < .01f ? 0 : fminf(1, e * liscio((fbm2((float)i * PASSO / alt * 2.2f - (float)t * vel, v * 6 + (float)t * vel * .3f, 3, 3) - .34f) * 2.6f));
    }
}
static uint32_t v_bosco(double t, int a, int b) { v_foschia(t, a, b, .72f, .15f, .62f, .045f); return 0xc9d0bc; }
static void a_bosco(double t, double dt, float q)
{
    (void)dt;
    for (int i = 0; i < 36; i++) {
        float x = larg * (cas(i, 1) + .035f * sinf(t * (.2 + .3 * cas(i, 2)) + i) + .012f * sinf(t * .9 + i * 2)), y = alt * (.62f + .34f * cas(i, 3) + .03f * sinf(t * (.25 + .3 * cas(i, 4)) + i * 3));
        float o = q * liscio(sinf(t * (.7 + .8 * cas(i, 5)) + i * 1.9f) * .9f + .25f);
        if (o > .02f) { alone(x, y, 17 * S, 0xffdf8a, .55f * o); disco(x, y, 1.9f * S, 0xfff6cf, .95f * o); }
    }
}

/* ---------- natura: mare ---------- */
#define ORIZ .60f
static void d_mare(void)
{
    fascia(0, ORIZ, (uint32_t[]){ 0x0d1433, 0x293463, 0x7b6190, 0xe59a80, 0xf9cb95 }, (float[]){ 0, .2f, .4f, .53f, ORIZ }, 5);
    fascia(ORIZ, 1, (uint32_t[]){ 0xcf8f86, 0x6a5384, 0x273060, 0x0c1231 }, (float[]){ ORIZ, .66f, .80f, 1 }, 4);
    alone(.62f * larg, .565f * alt, 620 * S, 0xffd2a0, .6f);
    for (int y = 0; y < ORIZ * alt; y++) for (int x = (int)(.62f * larg - 75 * S); x < .62f * larg + 75 * S; x++) { float d = 66 * S + .5f - sqrtf((x - .62f * larg) * (x - .62f * larg) + (y - .575f * alt) * (y - .575f * alt)); tinta(x, y, 0xfff2d4, stringi(d)); }
    for (int l = 0; l < 2; l++) for (int x = 0; x < larg; x++) {
        float u = (float)x / larg, e = l ? liscio((u - .80f) / .2f) : liscio((.36f - u) / .36f), h = e * (.05f + .10f * fbm1(x / (210 * S), 30 + l, 4)) * alt;
        for (int y = (int)(ORIZ * alt - h); y < ORIZ * alt; y++) tinta(x, y, l ? 0x5c4a78 : 0x4a4272, stringi(y + 1 - (ORIZ * alt - h)));
        for (int y = 0; y < h * .5f; y++) tinta(x, (int)(ORIZ * alt) + y, 0x4a4272, .35f * (1 - y / (h * .5f)));
    }
    for (int i = 0; i < 2600; i++) { float z = powf(cas(i, 11), 1.7f), y = alt * (ORIZ + .004f + (1 - ORIZ) * z), x = cas(i, 12) * larg, l = (6 + 90 * z) * S; tratto(x, y, x + l, y, (.7f + 3 * z) * S, .5f * S, cas(i, 13) < .5f ? 0x0d1433 : 0xd9a3a5, .10f + .08f * cas(i, 14)); }
}
static uint32_t v_mare(double t, int a, int b) { v_foschia(t, a, b, .33f, .15f, .42f, .03f); return 0xf0ab98; }
static void a_mare(double t, double dt, float q)
{
    (void)dt; stelline(t, q, 60, .3f, 0xffffff);
    for (int i = 0; i < 460; i++) {
        int riflesso = i < 330; float z = powf(cas(i, 21), 1.5f), y = alt * (ORIZ + .004f + (1 - ORIZ) * z) + 3 * S * z * sinf(t * 1.1 + i), o = sinf(t * (1 + 1.8 * cas(i, 22)) + i * 2.4f);
        if (o <= 0) continue;
        float c = cas(i, 23) + cas(i, 24) - 1, x = riflesso ? .62f * larg + c * (70 + 330 * z) * S : cas(i, 25) * larg, l = (7 + 50 * z) * S; x += 12 * S * z * sinf(t * .7 + i);
        tratto(x - l, y, x + l, y, (1 + 2.6f * z) * S, .6f * S, riflesso ? 0xffe0b0 : 0xb7a9d8, q * o * (riflesso ? .78f * (1 - .55f * z) : .22f));
    }
    float x = larg * (1.08f - 1.16f * parte(t * .0035 + .55)), y = alt * .632f + 1.5f * S * sinf(t * 1.3), w = 1.5f * S * sinf(t * 1.1);      /* una vela */
    tratto(x - 17 * S, y, x + 17 * S, y, 6 * S, 3 * S, 0x1c1a3a, q); for (int k = 0; k < 34; k++) tratto(x + w * k / 34, y - 5 * S - k * S, x + w * k / 34 + (17 - k * .5f) * S, y - 5 * S - k * S, 1.3f * S, 1.3f * S, 0x2a2448, q);
}

/* ---------- pittura: acquerello ---------- */
static const uint32_t PIGMENTI[] = { 0x3f6f92, 0x5f9a9c, 0x8f78ab, 0xcf8a72, 0xdcae62, 0x50639a };
static void acqua(int x, int y, uint32_t c, float a) { if (x < 0 || y < 0 || x >= larg || y >= alt || a <= 0) return; float *p = tf + ((size_t)y * larg + x) * 3; for (int q = 0; q < 3; q++) p[q] *= 1 - a * (1 - canale(c, q) / 255); }
static void d_acquerello(void)
{
    carta(0xf5efe3, .07f); float *p = profilo();
    for (int i = 0; i < 9; i++) {
        float cx = larg * (.08f + .105f * i + .05f * cas(i, 1)), cy = alt * (.08f + .34f * cas(i, 2)), r = (130 + 190 * cas(i, 3)) * S; uint32_t c = PIGMENTI[i % 3 == 2 ? 2 + i % 2 : i % 2 ? 0 : 5];
        RIQUADRO(cx - r * 1.5f, cy - r, cx + r * 1.5f, cy + r) {
            float dx = (px - cx) / 1.5f, dy = py - cy, d = sqrtf(dx * dx + dy * dy), rr = r * (.5f + .55f * fbm2(px / (110 * S), py / (110 * S), 50 + i, 3)), e = rr - d;
            if (e > 0) acqua(px, py, c, (.13f + .22f * liscio(e / (90 * S)) * fbm2(px / (60 * S), py / (60 * S), 80 + i, 2) + .16f * expf(-e / (3.5f * S))) * stringi(e));
        }
    }
    for (int l = 0; l < 5; l++) {
        static const uint32_t c[] = { 0x8fa5c4, 0x7d86b3, 0x5f9a9c, 0x4c7a86, 0x35566f };
        for (int x = 0; x < larg; x++) p[x] = alt * (.45f + .105f * l + (.24f - .03f * l) * (.5f - fbm1(x / ((430 - 40 * l) * S), 60 + l * 5, 5)));
        for (int x = 0; x < larg; x++) for (int y = (int)fmaxf(p[x], 0); y < alt; y++) {
            float e = y - p[x], n = fbm2(x / (75 * S), y / (120 * S), 90 + l, 3); if (e > 420 * S) break;
            acqua(x, y, c[l], ((.52f * expf(-e / ((90 + 60 * n) * S)) + .10f) * (.55f + .8f * n) + .22f * expf(-e / (2.8f * S))) * stringi(e) * liscio((420 * S - e) / (160 * S)));
        }
    }
    for (int i = 0; i < 90; i++) { float r = (1 + 5 * powf(cas(i, 5), 4)) * S, x = cas(i, 6) * larg, y = cas(i, 7) * alt; RIQUADRO(x - r, y - r, x + r, y + r) acqua(px, py, PIGMENTI[i % 6], .4f * stringi(r - hypotf(px - x, py - y))); }
}
static void a_acquerello(double t, double dt, float q)      /* gocce di colore che si allargano */
{
    (void)dt;
    for (int i = 0; i < 9; i++) {
        double u = t / (7 + 4 * cas(i, 1)) + cas(i, 2); int e = (int)floor(u) * 17 + i; float f = parte(u), x = cas(e, 3) * larg, y = (.06f + .85f * cas(e, 4)) * alt, r = (24 + 62 * cas(e, 5)) * S * sqrtf(f) + 2 * S, o = q * .30f * powf(1 - f, 1.3f) * liscio(f * 12);
        uint32_t c = PIGMENTI[(int)(cas(e, 6) * 6)];
        RIQUADRO(x - r, y - r, x + r, y + r) {
            float dx = px - x, dy = py - y, z = sqrtf(dx * dx + dy * dy) / r; if (z >= 1) continue;
            float a = 3 * dx / r, b = 3 * dy / r, on = 1 - .13f * (1 + sinf(a + e) * cosf(b * 1.3f + e)); z /= on; if (z < 1) tinta(px, py, c, o * (.45f + .55f * z * z * z) * stringi((1 - z) * r * .7f));
        }
    }
}

/* ---------- pittura: pennellate ---------- */
static const float VORT[3][4] = { { .52f, .33f, .20f, 1 }, { 1.03f, .25f, .25f, -1 }, { 1.47f, .43f, .15f, 1 } };      /* x, y, raggio in altezze */
static const float ASTRI[8][3] = { { .20f, .13f, .055f }, { .78f, .12f, .045f }, { 1.30f, .15f, .05f }, { 1.62f, .13f, .10f }, { .30f, .50f, .035f }, { .80f, .48f, .04f }, { 1.22f, .47f, .035f }, { 1.70f, .40f, .035f } };
/* I vortici seguono la larghezza dello schermo; oltre 2,7:1 il disegno si ripete */
static float vort[9][4], astri[24][3], largo; static int nv, na;
static void tela(void)
{
    largo = (float)larg / alt; int g = (int)(largo / 1.78f + .5f); if (g < 1) g = 1; if (g > 3) g = 3;
    float k = largo / (1.78f * g), r = k < 1 ? .35f + .65f * k : 1; if (k > 1.2f) r = 1.1f; nv = na = 0;
    for (int c = 0; c < g; c++) {
        for (int i = 0; i < 3; i++, nv++) { vort[nv][0] = (VORT[i][0] + 1.78f * c) * k; vort[nv][1] = VORT[i][1] + (c & 1 ? .05f - .06f * i : 0); vort[nv][2] = VORT[i][2] * r; vort[nv][3] = VORT[i][3]; }
        for (int i = 0; i < 8; i++, na++) { astri[na][0] = (ASTRI[i][0] + 1.78f * c) * k; astri[na][1] = ASTRI[i][1] + (c & 1 ? .03f * sinf(i * 2.f) : 0); astri[na][2] = ASTRI[i][2] * r; }
    }
}
static float colle(float u) { return .77f - .07f * sinf(u * 2.3f + .6f) - .03f * sinf(u * 6.1f); }
static float cipresso(float u, float v) { float k = (v - .36f) / .64f; return k < 0 ? -1 : .085f * powf(k, .6f) * (1 + .22f * sinf(v * 34)) - fabsf(u - .17f - .012f * sinf(v * 17)); }
static void campo(float u, float v, float *dx, float *dy)
{
    float x = 1, y = .32f * sinf(u * 4.2f + v * 3);
    if (cipresso(u, v) > 0) { *dx = .25f * sinf(v * 26 + u * 40); *dy = -1; return; }
    if (v > colle(u)) { *dx = 1; *dy = (colle(u + .02f) - colle(u)) * 50 + .15f * sinf(u * 9 + v * 20); return; }
    for (int i = 0; i < nv; i++) { float a = u - vort[i][0], b = v - vort[i][1], r = vort[i][2], e = 4.5f * expf(-(a * a + b * b) / (r * r)) / r; x += -b * e * vort[i][3]; y += a * e * vort[i][3]; }
    for (int i = 0; i < na; i++) { float a = u - astri[i][0], b = v - astri[i][1], r = astri[i][2] * 1.5f, e = 7 * expf(-(a * a + b * b) / (r * r)) / r; x += -b * e; y += a * e; }
    float n = sqrtf(x * x + y * y) + 1e-4f; *dx = x / n; *dy = y / n;
}
static uint32_t col_tela(float u, float v, float n)
{
    if (cipresso(u, v) > 0) return mescola(0x0f1d1c, 0x2f4a33, n * n);
    if (v > colle(u)) return mescola(mescola(0x142b45, 0x2a5a6c, n), 0x0f2030, (v - colle(u)) * 3);
    float s = .5f + .5f * sinf(v * 21 + 2.4f * sinf(u * 3.1f)); uint32_t c = mescola(mescola(0x15275c, 0x2f62a6, s), 0x7fb2cf, n > .8f ? .6f : .08f);
    for (int i = 0; i < nv; i++) { float a = u - vort[i][0], b = v - vort[i][1], d = sqrtf(a * a + b * b) / vort[i][2]; if (d < 1.2f) c = mescola(c, mescola(0x1d3a80, 0xc9dfe0, .5f + .5f * sinf(d * 15 + atan2f(b, a) * vort[i][3])), .75f * liscio(1.4f - d)); }
    for (int i = 0; i < na; i++) { float d = hypotf(u - astri[i][0], v - astri[i][1]) / astri[i][2]; if (d < 1.9f) c = mescola(c, d < .5f ? 0xfff2b8 : d < 1 ? 0xf5cc55 : 0xb9c98a, liscio(2.1f - d) * (d > 1 ? .7f : 1)); }
    return mescola(c, 0xe8c983, .45f * expf(-fabsf(v - colle(u)) * 16));
}
static void d_pennellate(void)
{
    tela(); int n = (int)(34000 * ((float)larg * alt / (2073600 * S * S)));
    fascia(0, 1, (uint32_t[]){ 0x1a2f66, 0x24508c, 0x14293c }, (float[]){ 0, .7f, 1 }, 3);
    for (int i = 0; i < n; i++) {
        float x = cas(i, 1) * larg, y = cas(i, 2) * alt, dx, dy, k = i < 9000 ? 1.7f : 1, l = (13 + 9 * cas(i, 3)) * S * k; campo(x / alt, y / alt, &dx, &dy); if (cas(i, 6) < .5f) { dx = -dx; dy = -dy; }
        uint32_t c = col_tela(x / alt, y / alt, cas(i, 4)); c = mescola(c, cas(i, 5) < .5f ? 0x0b1430 : 0xf2f0dc, .13f * cas(i, 7));
        tratto(x - dx * l, y - dy * l, x + dx * l, y + dy * l, 7.5f * S * k, 3.5f * S * k, c, .93f); tratto(x - dx * l - dy * 1.8f * S, y - dy * l + dx * 1.8f * S, x + dx * l * .6f, y + dy * l * .6f, 1.4f * S, .6f * S, mescola(c, 0xffffff, .22f), .5f);
    }
    for (int i = 0; i < na; i++) for (int k = 0; k < 26; k++) { float r = astri[i][2] * alt * .42f * sqrtf(cas(k, 60 + i)), g = k * 2.4f, x = astri[i][0] * alt + r * cosf(g), y = astri[i][1] * alt + r * sinf(g), l = 9 * S; tratto(x + sinf(g) * l, y - cosf(g) * l, x - sinf(g) * l, y + cosf(g) * l, 6 * S, 3 * S, mescola(0xfff6cc, 0xf8da74, cas(k, 80 + i)), .9f); }
}
static void a_pennellate(double t, double dt, float q)      /* pennellate che scorrono lungo i vortici */
{
    enum { N = 1100 }; int n = (int)(292 * largo); if (n < 300) n = 300; if (n > N) n = N; static struct { float x, y, e, d; } p[N]; static int giro; (void)t;
    for (int i = 0; i < n; i++) {
        if (p[i].e >= p[i].d) { int k = ++giro; p[i].x = cas(k, 91) * (largo + .07f); p[i].y = cas(k, 92) * .85f; p[i].d = 2.5f + 3.5f * cas(k, 93); p[i].e = giro <= n ? p[i].d * cas(k, 94) : 0; }
        float dx, dy; campo(p[i].x, p[i].y, &dx, &dy); p[i].x += dx * .045f * dt; p[i].y += dy * .045f * dt; p[i].e += dt;
        if (p[i].y > colle(p[i].x) - .02f || cipresso(p[i].x, p[i].y) > -.012f) { p[i].e = p[i].d; continue; }
        float x = p[i].x * alt, y = p[i].y * alt, l = 13 * S, o = sinf(PI * fminf(p[i].e / p[i].d, 1)); uint32_t c = mescola(col_tela(p[i].x, p[i].y, .5f + .5f * cas(i, 95)), 0xeef4ea, .30f);
        tratto(x - dx * l, y - dy * l, x + dx * l, y + dy * l, 3 * S, 6 * S, c, .8f * o * q);
    }
}

/* ---------- oriente: inchiostro ---------- */
static void d_inchiostro(void)
{
    const uint32_t C = 0xeee6d5, N = 0x22252b; carta(C, .06f); float *p = profilo();
    disco(.72f * larg, .25f * alt, 60 * S, 0xb8402f, .82f);
    for (int l = 0; l < 4; l++) {
        for (int x = 0; x < larg; x++) { float n = fbm1(x / ((400 - 55 * l) * S) + 3.3f, 20 + l * 9, 5), c = 1 - fabsf(2 * n - 1); p[x] = alt * (.50f + .125f * l - (.34f - .07f * l) * c * c * (l == 1 ? liscio(.2f + fabsf((float)x / larg - .45f) * 2.2f) : 1)); }
        for (int x = 0; x < larg; x++) for (int y = (int)fmaxf(p[x], 0); y < alt; y++) {
            float e = y - p[x], aa = stringi(e), n = fbm2(x / (38 * S), y / (95 * S), 30 + l, 3);
            tinta(x, y, C, aa * .92f * liscio(1.4f - e / (700 * S)));
            tinta(x, y, N, aa * ((.20f + .15f * l) * expf(-e / ((85 + 30 * l) * S)) * (.35f + 1.3f * n) + (.12f + .12f * l) * expf(-e / (4 * S))));
        }
    }
    for (int g = 0; g < 5; g++) {      /* bambu */
        float x = (.035f + .028f * g + .01f * cas(g, 3)) * larg, y = alt + 10, w = (15 - 2 * g) * S, a = .86f - .13f * g, inc = (cas(g, 4) - .35f) * .16f;
        for (int n = 0; n < 11 - g; n++) {
            float l = (92 + 26 * cas(g * 11 + n, 5)) * S, x1 = x + l * inc, y1 = y - l; tratto(x, y - 3 * S, x1, y1 + 3 * S, w, w * .93f, N, a * .8f); tratto(x - w * .22f, y - 6 * S, x1 - w * .22f, y1 + 6 * S, w * .22f, w * .2f, 0x7b7a76, a * .6f); tratto(x1 - w * .6f, y1, x1 + w * .6f, y1, 3 * S, 3 * S, N, a);
            for (int f = 0; n > 2 && f < 5; f++) { int k = g * 97 + n * 13 + f; if (cas(k, 6) < .35f) continue; float an = (cas(k, 7) < .6f ? .25f : 2.5f) + cas(k, 8) * .65f, L = (55 + 60 * cas(k, 9)) * S, ax = x1 + cosf(an) * 12 * S, ay = y1 + sinf(an) * 6 * S, mx = ax + cosf(an) * L * .45f, my = ay + sinf(an) * L * .45f; tratto(ax, ay, mx, my, 2 * S, 10 * S, N, a); tratto(mx, my, ax + cosf(an + .1f) * L, ay + sinf(an + .1f) * L, 10 * S, .5f, N, a); }
            x = x1; y = y1; w *= .965f;
        }
    }
    float x = .94f * larg, y = .84f * alt, u = 23 * S; RIQUADRO(x - u, y - u, x + u, y + u) tinta(px, py, 0xb8402f, .88f * (rum2(px / (2 * S), py / (2 * S), 4) > .12f));
    static const float sg[][4] = { { 0, -.6f, 0, .5f }, { -.55f, -.1f, -.55f, .5f }, { .55f, -.1f, .55f, .5f }, { -.55f, .5f, .55f, .5f } };      /* "montagna" */
    for (int i = 0; i < 4; i++) tratto(x + sg[i][0] * u, y + sg[i][1] * u, x + sg[i][2] * u, y + sg[i][3] * u, 4 * S, 4 * S, C, .95f);
}
static uint32_t v_inchiostro(double t, int a, int b) { v_foschia(t, a, b, .60f, .17f, .78f, .035f); return 0xeee6d5; }
static void a_inchiostro(double t, double dt, float q)
{
    (void)dt; float f = parte(t * .014 + .2);
    for (int i = 0; i < 9; i++) {
        int lato = i % 2 ? 1 : -1, r = (i + 1) / 2; float k = (10 - r * .8f) * S, x = larg * (-.1f + 1.2f * f) - r * 34 * S + 9 * S * sinf(t * .6 + i), y = alt * (.30f - .10f * f + .02f * sinf(t * .3)) + lato * r * 15 * S + 5 * S * sinf(t * .8 + i * 2), b = sinf(t * (5.5 + cas(i, 1)) + i) * .75f;
        for (int s = -1; s <= 1; s += 2) { float mx = x + s * k * .55f, my = y - k * (.35f + .45f * b); tratto(x, y, mx, my, 2.6f * S, 2.2f * S, 0x22252b, .85f * q); tratto(mx, my, x + s * k * 1.25f, y - k * b * .5f, 2.2f * S, .6f * S, 0x22252b, .85f * q); }
    }
}

/* ---------- oriente: ciliegi ---------- */
static float fuji(float u, float c, float base, float h, float l) { return base - h * expf(-powf(fabsf(u - c) / l, 1.12f)); }
static void monte(float c, float base, float h, float l, uint32_t alto, uint32_t bassoc, uint32_t neve)
{
    for (int x = 0; x < larg; x++) { float u = (float)x / larg, p = fuji(u, c, base, h, l), cima = base - h; p = fmaxf(p, cima + .012f + .004f * sinf(u * 300)) * alt;
        for (int y = (int)p; y < base * alt; y++) { float v = (float)y / alt, z = cima + h * (.30f + .20f * fabsf(parte(u * 58) - .5f) + .10f * rum1(u * 130, 3)); tinta(x, y, v < z ? neve : mescola(alto, bassoc, (v - cima) / h), stringi(y + 1 - p)); } }
}
static void fiore(float x, float y, float r, int k) { float g = cas(k, 1) * 6; uint32_t c = mescola(0xf5b4c8, 0xffeef2, cas(k, 2)); for (int i = 0; i < 5; i++) { float a = g + i * PI * .4f; ellisse(x + cosf(a) * r * .62f, y + sinf(a) * r * .62f, r * .60f, r * .42f, a, c, .95f); } disco(x, y, r * .2f, 0xc2527a, .9f); }
static void ramo(float x, float y, float a, float l, float w, int g, int *k)
{
    float mx = x, my = y; int n = 5;
    for (int i = 0; i < n; i++) { a += (cas(++*k, 5) - .5f) * .5f; float nx = mx + cosf(a) * l / n, ny = my + sinf(a) * l / n; tratto(mx, my, nx, ny, w * (1 - .1f * i), w * (.9f - .1f * i), 0x2d1d2a, 1); mx = nx; my = ny;
        if (g < 4 && i > 0) { int id = ++*k; float s = cas(id, 6) < .5f ? -1 : 1; ramo(mx, my, a + s * (.45f + .5f * cas(id, 7)), l * (.42f + .22f * cas(id, 8)), w * .5f, g + 1, k); } }
    if (g > 1) for (int i = 0; i < 4 + g; i++) { int id = ++*k; fiore(mx + (cas(id, 9) - .5f) * 62 * S, my + (cas(id, 10) - .5f) * 52 * S, (7 + 6 * cas(id, 11)) * S, id); }
}
static void d_ciliegi(void)
{
    fascia(0, 1, (uint32_t[]){ 0x2d2f55, 0x62588c, 0xbd86a5, 0xf2bcb2, 0xfae0cd }, (float[]){ 0, .24f, .48f, .70f, 1 }, 5);
    alone(.30f * larg, .37f * alt, 460 * S, 0xffe9dc, .6f); disco(.30f * larg, .37f * alt, 105 * S, 0xfff4e8, .95f);
    monte(.42f, .84f, .33f, .17f, 0x5d5a8c, 0xdba6b2, 0xfdf0ee); float *p = profilo();
    for (int l = 0; l < 3; l++) { for (int x = 0; x < larg; x++) p[x] = alt * (.80f + .065f * l + .09f * (.5f - fbm1(x / ((330 - 60 * l) * S), 44 + l * 6, 4))); sotto(p, (uint32_t[]){ 0x8d6f94, 0x5c4a73, 0x33294a }[l], (uint32_t[]){ 0xd9a4b2, 0x8d6f94, 0x251d38 }[l], 120 * S, 1); }
    int k = 7; ramo(1.02f * larg, .10f * alt, PI - .20f, .52f * larg, 30 * S, 0, &k); ramo(1.02f * larg, .30f * alt, PI + .1f, .26f * larg, 17 * S, 1, &k);
}
static void a_petali(double t, double dt, float q)
{
    (void)dt;
    for (int i = 0; i < 64; i++) {
        float v = .028f + .035f * cas(i, 1), f = parte(t * v + cas(i, 2)), y = f * (alt + 60 * S) - 30 * S, x = parte(cas(i, 3) - t * (.010 + .014 * cas(i, 4))) * (larg + 80 * S) - 40 * S + 34 * S * sinf(t * (.7 + .6 * cas(i, 5)) + i), g = t * (.8 + 1.4 * cas(i, 6)) + i, r = (5 + 5.5f * cas(i, 7)) * S;
        ellisse(x, y, r, r * (.22f + .42f * fabsf(cosf(g * 1.3f))), g * .6f, mescola(0xf7b3c8, 0xfff0f3, cas(i, 8)), .92f * q);
    }
}

/* ---------- oriente: grande onda ---------- */
#define N_ONDE 6
static void d_onda(void)
{
    fascia(0, 1, (uint32_t[]){ 0x2c567c, 0x8fb0b5, 0xefe3c9, 0xf1dfba }, (float[]){ 0, .13f, .30f, 1 }, 4);
    disco(.73f * larg, .27f * alt, 88 * S, 0xc8452f, .96f); monte(.36f, .66f, .27f, .13f, 0x33597d, 0x9dbcc2, 0xfaf4e4);
    static const float n[][4] = { { .10f, .20f, .17f, 15 }, { .15f, .222f, .22f, 11 }, { .55f, .15f, .15f, 13 }, { .52f, .17f, .19f, 9 }, { .80f, .36f, .15f, 14 }, { .84f, .385f, .10f, 10 }, { .02f, .40f, .13f, 12 } };
    for (int i = 0; i < 7; i++) { tratto(n[i][0] * larg, n[i][1] * alt, (n[i][0] + n[i][2]) * larg, n[i][1] * alt, (n[i][3] + 3) * S, (n[i][3] + 3) * S, 0x7f97a0, .55f); tratto(n[i][0] * larg, n[i][1] * alt, (n[i][0] + n[i][2]) * larg, n[i][1] * alt, n[i][3] * S, n[i][3] * S, 0xf9f2df, 1); }
    for (int y = 0; y < alt; y++) for (int x = 0; x < larg; x++) { float k = 1 - .05f * rum2(x / (2 * S), y / (26 * S), 8); for (int q = 0; q < 3; q++) tf[((size_t)y * larg + x) * 3 + q] *= k; }
}
static float orlo_onda(int l, float x, double t, float *cresta)
{
    float lam = (250 + 85 * l) * S, f = x / lam + (float)fmod(t * (.055 + .007 * l), 1e4) + l * .37f, g = 1 - fabsf(sinf(PI * f)); g *= sqrtf(g); *cresta = g;
    return alt * (.605f + .078f * l) - (24 + 15 * l) * S * g * (.75f + .25f * sinf(x / (700 * S) + t * .5 + l)) + 7 * S * sinf(x / (330 * S) - t * .6 + l * 2);
}
VELOCE static void b_onda(double t, int giro, int tutto)
{
    static const uint32_t col[N_ONDE] = { 0xa6c6ca, 0x74a5b7, 0x437d9b, 0x2c5d82, 0x1d4266, 0x142d4c }; static float *o, *c; static int n;
    if (n != larg) { free(o); free(c); o = malloc(sizeof(float) * larg * N_ONDE); c = malloc(sizeof(float) * larg * N_ONDE); n = larg; }
    for (int l = 0; l < N_ONDE; l++) for (int x = 0; x < larg; x++) o[l * larg + x] = orlo_onda(l, x, t, &c[l * larg + x]);
    float riga = 17 * S, lin = 2.4f * S, cima = alt * .605f - 40 * S;      /* piu su le onde non arrivano */
    for (int y = 0; y < alt; y++) {
        uint32_t *d0 = base + (size_t)y * larg; int j = y / TL, mare = (j + 1) * TL > cima;
        if (!tutto && (!mare || (j + giro) & 1)) continue;
        memset(mossi + j * tw, 1, tw); memcpy(d0, quadro + (size_t)y * larg, larg * 4u);
        if (y < cima) continue;
        for (int x = 0; x < larg; x++) {
            float resta = 1, r = 0, g = 0, b = 0;
            for (int l = N_ONDE - 1; l >= 0 && resta > .01f; l--) {
                float e = y + .5f - o[l * larg + x]; if (e <= 0) continue;
                float a = (e < 1 ? e : 1) * resta, sch = (9 + 2 * l) * S * (.35f + c[l * larg + x]) + lin, R, G, B;
                R = canale(col[l], 0); G = canale(col[l], 1); B = canale(col[l], 2);
                if (e < sch + 1) { float k = stringi(e - lin), z = stringi(sch + 1 - e); k *= z; float s = 1 - stringi(e - lin); R += (246 - R) * k; G += (238 - G) * k; B += (219 - B) * k; R += (18 - R) * s; G += (38 - G) * s; B += (63 - B) * s; }
                else if (e < 125 * S) { float m = (e - sch) / riga; m -= (int)m; float k = m < .13f ? .5f * (1 - e / (125 * S)) : 0; R += (244 - R) * k; G += (236 - G) * k; B += (218 - B) * k; }
                r += R * a; g += G * a; b += B * a; resta -= a;
            }
            if (resta < .99f) { uint32_t q = d0[x]; r += (q >> 16 & 255) * resta; g += (q >> 8 & 255) * resta; b += (q & 255) * resta; d0[x] = 0xff000000u | (uint32_t)r << 16 | (uint32_t)g << 8 | (uint32_t)b; }
        }
    }
}
static void a_onda(double t, double dt, float q)      /* schizzi sulle creste */
{
    (void)dt;
    for (int i = 0; i < 90; i++) {
        int l = 1 + i % (N_ONDE - 1); double u = t / (1.6 + 1.2 * cas(i, 1)) + cas(i, 2); int e = (int)floor(u) * 31 + i; float f = parte(u), lam = (250 + 85 * l) * S, k = floorf(cas(e, 3) * larg / lam + 1), cr, x = (k - (float)parte(t * (.055 + .007 * l) + l * .37)) * lam, y;
        x += (cas(e, 4) - .5f) * 40 * S; y = orlo_onda(l, x, t, &cr); x += (cas(e, 5) - .7f) * 70 * S * f; y -= (52 * f - 60 * f * f) * S * (.5f + cas(e, 6)) * (1 + .15f * l) + 3 * S;
        disco(x, y, (1.4f + 2.6f * cas(e, 7)) * S, 0xfaf3e0, q * (1 - f * f));
    }
}

/* ---------- futuro: neon ---------- */
static void d_neon(void)
{
    const float H = .62f; fascia(0, H, (uint32_t[]){ 0x0a0620, 0x250c4c, 0x7a1d78, 0xf2558f, 0xffae6e }, (float[]){ 0, .26f, .44f, .57f, H }, 5); fascia(H, 1, (uint32_t[]){ 0x5a1573, 0x1d0a3e, 0x0a0420 }, (float[]){ H, .72f, 1 }, 3);
    float cx = .5f * larg, cy = .475f * alt, R = 178 * S; alone(cx, cy, 560 * S, 0xff5fa0, .55f);
    for (int y = (int)(cy - R); y < H * alt; y++) { float k = (y - cy + R) / (2 * R), m = parte((k - .42f) * 9.5f), v = k > .42f ? (k - .42f) * .85f : 0, w2 = R * R - (y - cy) * (y - cy); if (w2 <= 0 || (k > .42f && m < v)) continue; float w = sqrtf(w2); for (int x = (int)(cx - w - 1); x <= cx + w + 1; x++) tinta(x, y, mescola(0xffe68c, 0xff3d92, k * 1.15f), stringi(w - fabsf(x - cx) + .5f)); }
    float x = 0; for (int i = 0; x < larg; i++) {
        float w = (20 + 46 * cas(i, 1)) * S, d = fabsf((x + w / 2) / larg - .5f) * 2, h = (14 + 150 * cas(i, 2) * cas(i, 3) * (.25f + d)) * S; int y0 = (int)(H * alt - h);
        for (int y = y0; y < H * alt; y++) for (int px = (int)x; px < x + w - S && px < larg; px++) { int a = (int)((px - x) / (6 * S)), b = (int)((y - y0) / (8 * S)); float fx = parte((px - x) / (6 * S)), fy = parte((y - y0) / (8 * S)); int acc = b > 0 && fx > .3f && fx < .75f && fy > .3f && fy < .7f && cas(i * 997 + a * 31 + b, 4) > .80f; tinta(px, y, acc ? (cas(i + a + b, 5) < .5f ? 0x5fe8ff : 0xffd27a) : 0x12072c, acc ? .85f : 1); }
        x += w;
    }
    for (int i = -34; i <= 34; i++) { float bx = cx + i * 150 * S; for (int s = 0; s < 2; s++) tratto(cx + i * 9 * S, H * alt, bx + (bx - cx) * .02f, alt, (s ? .7f : 3) * S, (s ? 2 : 11) * S, 0xff4fd8, s ? .62f : .10f); }
    for (int px = 0; px < larg; px++) for (int k = -3; k <= 3; k++) tinta(px, (int)(H * alt) + k, 0xff9fe0, .9f / (1 + k * k));
}
static void a_neon(double t, double dt, float q)
{
    (void)dt; stelline(t, q, 80, .36f, 0xffe6ff); float f = parte(t * .55);
    for (int i = 0; i < 17; i++) {
        float z = powf((i + f) / 17, 2.5f), y = alt * (.62f + .38f * z), o = q * stringi(z * 7) * .85f, w = (.8f + 1.9f * z) * S, h = w * 3.2f;
        for (int py = (int)(y - h); py <= y + h; py++) { float d = fabsf(py - y), a = d < w ? 1 - d / w * .5f : .26f * (1 - (d - w) / (h - w + .01f)); if (a > .01f) for (int px = 0; px < larg; px++) tinta(px, py, 0x4fe3ff, a * o * (.35f + .65f * (1 - fabsf(px / (.5f * larg) - 1)))); }
    }
}

/* ---------- futuro: circuiti ---------- */
#define PISTE 84
static struct { int n; float x[9], y[9], l[9]; } piste[PISTE];
static void d_circuiti(void)
{
    fascia(0, 1, (uint32_t[]){ 0x050a12, 0x08131f, 0x050a12 }, (float[]){ 0, .5f, 1 }, 3); alone(.74f * larg, .42f * alt, 760 * S, 0x0f5a70, .55f); alone(.16f * larg, .85f * alt, 620 * S, 0x3a2a78, .45f);
    float r = 46 * S, h = r * 1.7320508f; for (int j = -1; j * h < alt + h; j++) for (int i = -1; i * 1.5f * r < larg + r; i++) { float x = i * 1.5f * r, y = j * h + (i & 1 ? h / 2 : 0); for (int k = 0; k < 3; k++) { float a = k * PI / 3, b = a + PI / 3; tratto(x + r * cosf(a), y + r * sinf(a), x + r * cosf(b), y + r * sinf(b), 1.1f * S, 1.1f * S, 0x4fd2e6, .06f); } if (cas(i * 131 + j, 9) > .93f) RIQUADRO(x - r, y - h / 2, x + r, y + h / 2) { float u = fabsf(px - x), v = fabsf(py - y); if (v < h / 2 - 3 * S && u * 1.7320508f + v < h - 6 * S) tinta(px, py, 0x2fb7d0, .07f); } }
    float g = 40 * S;
    for (int p = 0; p < PISTE; p++) {
        int dir = (int)(cas(p, 1) * 4) * 2, viola = p % 5 == 0; float x = floorf(cas(p, 2) * larg / g) * g, y = floorf(cas(p, 3) * alt / g) * g; piste[p].n = 4 + (int)(cas(p, 4) * 5); piste[p].x[0] = x; piste[p].y[0] = y; piste[p].l[0] = 0;
        for (int i = 1; i < piste[p].n; i++) { float a = dir * PI / 4, l = g * (1 + (int)(cas(p * 9 + i, 5) * 4)) * (dir & 1 ? 1.41421356f : 1), nx = x + cosf(a) * l, ny = y + sinf(a) * l; tratto(x, y, nx, ny, 2 * S, 2 * S, viola ? 0x8f7bf0 : 0x35c3d8, .34f); x = nx; y = ny; piste[p].x[i] = x; piste[p].y[i] = y; piste[p].l[i] = piste[p].l[i - 1] + l; dir = (dir + (cas(p * 9 + i, 6) < .5f ? 1 : 7)) & 7; }
        for (int e = 0; e < 2; e++) { float ex = piste[p].x[e ? piste[p].n - 1 : 0], ey = piste[p].y[e ? piste[p].n - 1 : 0]; disco(ex, ey, 5.5f * S, viola ? 0x8f7bf0 : 0x35c3d8, .75f); disco(ex, ey, 3 * S, 0x07111b, 1); }
    }
}
static void a_circuiti(double t, double dt, float q)
{
    (void)dt;
    for (int p = 0; p < PISTE; p++) {
        int n = piste[p].n; if (n < 2) continue;
        float L = piste[p].l[n - 1], pos = parte(t * (150 + 130 * cas(p, 11)) * S / (L + 500 * S) + cas(p, 12)) * (L + 500 * S); uint32_t c = p % 5 ? 0x8ff4ff : 0xd2c4ff;
        for (int k = 0; k < 16; k++) { float s = pos - k * 5 * S; if (s < 0 || s > L) continue; int i = 1; while (i < n - 1 && s > piste[p].l[i]) i++; float f = (s - piste[p].l[i - 1]) / (piste[p].l[i] - piste[p].l[i - 1]), x = piste[p].x[i - 1] + (piste[p].x[i] - piste[p].x[i - 1]) * f, y = piste[p].y[i - 1] + (piste[p].y[i] - piste[p].y[i - 1]) * f; if (!k) alone(x, y, 18 * S, c, .6f * q); disco(x, y, (2.5f - k * .1f) * S, c, q * (1 - k / 16.f)); }
    }
    float x = .74f * larg, y = .42f * alt; static const float an[][5] = { { 120, 1.6f, .35f, 2.2f, .8f }, { 150, 3, -.22f, 1.1f, .5f }, { 150, 3, -.22f, .5f, .9f }, { 184, 1.4f, .14f, 4.2f, .5f }, { 205, 5, .10f, .35f, .55f }, { 205, 5, .10f, .22f, .9f } };
    for (int i = 0; i < 6; i++) { float r = an[i][0] * S, a0 = t * an[i][2] + i * 1.7f; int m = (int)(r * an[i][3] / 1.2f); for (int k = 0; k < m; k++) { float a = a0 + an[i][3] * k / m; disco(x + cosf(a) * r, y + sinf(a) * r, an[i][1] * S * .6f, 0x6fe9fb, .34f * an[i][4] * q); } }
}

/* ---------- Mac: seta ---------- */
#define VELI 6
static void d_seta(void) { memset(tf, 0, sizeof(float) * 3 * larg * alt); }
VELOCE static void b_seta(double t, int giro, int tutto)
{
    static const uint32_t ca[VELI] = { 0x3346c4, 0x6b40d6, 0xb243cb, 0xee4f92, 0xfb7d62, 0x43309c }, cb[VELI] = { 0x5f45dd, 0xa845d2, 0xf04f97, 0xff865e, 0xffc583, 0x9a46cf };
    static float *o; static int n; float i1 = 1 / (190 * S), i2 = 1 / (13 * S), i3 = 1 / (46 * S), il = 1.f / larg;
    if (n != larg) { free(o); o = malloc(sizeof(float) * (larg + TL) * VELI); n = larg; }
#define ORLO(l) (o + (l) * (larg + TL))
    for (int l = 0; l < VELI; l++) { float fa = 6.2831853f * parte(t * .16 * (1 + .12 * l) / 6.283185307179586), fb = 6.2831853f * parte(t * .13 / 6.283185307179586); for (int x = 0; x < larg + TL; x++) { float u = (float)x / larg; ORLO(l)[x] = alt * (.16f + .155f * l + .15f * sinf(2 * PI * (u * .55f + .13f * l) + fa + l * 1.1f) + .05f * sinf(2 * PI * u * 1.25f - fb + l * 2) + .10f * (.5f - u)); } }
    for (int i = 0; i < tw; i++) {
        float su[VELI], giu[VELI]; int x0 = i * TL, nx = larg - x0 < TL ? larg - x0 : TL;
        for (int l = 0; l < VELI; l++) { su[l] = 1e9f; giu[l] = -1e9f; for (int k = 0; k < TL; k++) { float h = ORLO(l)[x0 + k]; su[l] = fminf(su[l], h); giu[l] = fmaxf(giu[l], h); } }
        for (int j = 0; j < th; j++) {
            int ya = j * TL, yb = ya + TL < alt ? ya + TL : alt, primo = -1, vicino = 0;
            for (int l = 0; l < VELI; l++) { if (giu[l] + 1 < ya) primo = l; }           /* copre tutta la piastrella */
            for (int l = primo < 0 ? 0 : primo; l < VELI; l++) vicino |= yb > su[l] - 60 * S && ya < giu[l] + 45 * S;
            if (!tutto && !vicino && (i * 3 + j * 5 + giro) & 7) continue;               /* lontano dagli orli cambia piano */
            mossi[j * tw + i] = 1;
            for (int y = ya; y < yb; y++) {
                float C[3][TL], v = (float)y / alt; static const float c0[3] = { 14, 22, 66 }, c1[3] = { 46, 56, 160 };
                for (int q = 0; q < 3; q++) for (int x = 0; x < TL; x++) C[q][x] = c0[q] + (c1[q] - c0[q]) * v;
                for (int l = primo < 0 ? 0 : primo; l < VELI; l++) {
                    if (yb < su[l] - 260 * S) continue;
                    const float *h = ORLO(l) + x0; float a[3], b[3], *R = C[0], *G = C[1], *B = C[2]; for (int q = 0; q < 3; q++) { a[q] = canale(ca[l], q); b[q] = canale(cb[l], q) - a[q]; }
                    for (int x = 0; x < TL; x++) {
                        float e = y - h[x], k = e < 0 ? 0 : e > 1 ? 1 : e, p = e > 0 ? e : 0, z = p * i1, w = p * i2, s = e < 0 ? -e * i3 : 0, u = (x0 + x) * il;
                        float lu = .60f + .42f / (1 + z + z * z), br = 62 / ((1 + w) * (1 + w)), om = (1 - .34f / ((1 + s) * (1 + s) * (1 + s))) * (1 - k);
                        R[x] = R[x] * om + ((a[0] + b[0] * u) * lu + br) * k; G[x] = G[x] * om + ((a[1] + b[1] * u) * lu + br) * k; B[x] = B[x] * om + ((a[2] + b[2] * u) * lu + br) * k;
                    }
                }
                uint32_t *d0 = base + (size_t)y * larg + x0;
                for (int x = 0; x < nx; x++) { float so = (bayer[y & 7][x & 7] + .5f) / 64, r = C[0][x] + so, g = C[1][x] + so, b = C[2][x] + so; r = r > 255 ? 255 : r; g = g > 255 ? 255 : g; b = b > 255 ? 255 : b; d0[x] = 0xff000000u | (uint32_t)(int)r << 16 | (uint32_t)(int)g << 8 | (uint32_t)(int)b; }
            }
        }
    }
}

/* ---------- Mac: dune ---------- */
static float *creste; static int n_creste;
static void d_dune(void)
{
    if (n_creste != larg) { free(creste); creste = malloc(sizeof(float) * larg * 4); n_creste = larg; }
    fascia(0, 1, (uint32_t[]){ 0x0c1434, 0x22306a, 0x655a94, 0xd3938c, 0xf4c69b }, (float[]){ 0, .18f, .36f, .50f, .62f }, 5);
    alone(.24f * larg, .22f * alt, 190 * S, 0xe9ecff, .35f); RIQUADRO(.24f * larg - 40 * S, .22f * alt - 40 * S, .24f * larg + 40 * S, .22f * alt + 40 * S) { float a = 34 * S - hypotf(px - .24f * larg, py - .22f * alt), b = hypotf(px - .24f * larg - 13 * S, py - .22f * alt + 9 * S) - 30 * S; tinta(px, py, 0xfdf8ea, stringi(fminf(a, b))); }
    for (int l = 0; l < 4; l++) {
        float *p = creste + l * larg, lam = (820 + 330 * l) * S, amp = (.075f + .042f * l) * alt;
        for (int x = 0; x < larg; x++) { float f = parte(x / lam + .31f * l + .13f + .12f * sinf(x / (900 * S) + l)), h = f < .64f ? liscio(f / .64f) : liscio((1 - f) / .36f); h = powf(h, .85f); p[x] = alt * (.56f + .115f * l) - amp * h * (.6f + .7f * rum1(floorf(x / lam + .31f * l + .13f + .12f * sinf(x / (900 * S) + l)), 60 + l)) + 7 * S * sinf(x / (240 * S) + l * 2); }
        uint32_t lu = mescola(0xefb48c, 0xd98a5c, l / 3.f), om = mescola(0x9a6c84, 0x3f2a4c, l / 3.f);
        for (int x = 0; x < larg; x++) for (int y = (int)fmaxf(p[x], 0); y < alt; y++) {
            float e = y - p[x]; int q = (int)(x - e * (.75f + .25f * sinf(y / (70 * S) + l)) - 10 * S * sinf(y / (33 * S))); q = q < 6 ? 6 : q > larg - 7 ? larg - 7 : q;
            float pe = (p[q + 6] - p[q - 6]) / 12, k = liscio(.5f - pe * 3.2f), gr = .5f + .5f * sinf((y + 9 * S * sinf(x / (60 * S) + l) + 5 * S * rum1(x / (24 * S), 7)) / (2.4f * S)), a = stringi(e);
            uint32_t c = mescola(om, lu, k * (1 - .35f * stringi(e / (420 * S)))); c = mescola(c, 0xffe2c0, .30f * k * expf(-e / (7 * S)) + .05f * gr * k); tinta(x, y, c, a);
        }
    }
}
static void a_dune(double t, double dt, float q)
{
    (void)dt; stelline(t, q, 90, .34f, 0xffffff);
    for (int i = 0; i < 240; i++) {      /* sabbia portata dal vento lungo le creste */
        int l = i % 4; double u = t / (2.2 + 2 * cas(i, 1)) + cas(i, 2); int e = (int)floor(u) * 53 + i; float f = parte(u), x = cas(e, 3) * larg + f * (150 + 60 * l) * S; int xi = (int)x; if (xi < 0 || xi >= larg - 1) continue;
        float y = creste[l * larg + xi] - (2 + 20 * f * cas(e, 4)) * S + 3 * S * sinf(t * 3 + i), L = (9 + 12 * cas(e, 5)) * S; tratto(x - L, y, x, y - S, .5f, 1.7f * S, 0xffe3c4, q * .55f * sinf(PI * f));
    }
}
