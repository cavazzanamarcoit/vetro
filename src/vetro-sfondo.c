/* SPDX-License-Identifier: GPL-3.0-only */
/* vetro-sfondo: sfondo animato, al posto di xfdesktop.
 *
 * Solo Xlib + MIT-SHM. Per essere fluido senza pesare, a ogni fotogramma si
 * aggiorna un quarto del fondo (che cambia piano) e si ridisegnano solo le
 * piastrelle dove qualcosa si muove. Il fondo e un gradiente su griglia 1/16,
 * con dithering, oppure un quadro dipinto all'avvio (vetro-scene.h). Quando le finestre coprono lo schermo, o lo schermo e
 * spento, il programma dorme e non consuma CPU.
 * Con piu monitor c'e un processo per ciascuno: il primo (capofila) avvia gli
 * altri, che finiscono con lui. Ognuno disegna alla misura del suo schermo.
 */
#include "vetro-lingua.h"
#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/extensions/XShm.h>
#include <X11/extensions/Xrandr.h>
#include <X11/extensions/dpms.h>
#include <errno.h>
#include <limits.h>
#ifdef __GLIBC__
#include <malloc.h>
#endif
#include <math.h>
#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/inotify.h>
#include <sys/ipc.h>
#include <sys/prctl.h>
#include <sys/shm.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

/* Il tempo cresce per giorni: in virgola mobile corta un seno di "t * k" andrebbe a scatti. I doppi si riducono prima a un giro */
static inline float sin_d(double x) { return sinf((float)(x - 6.283185307179586 * floor(x * .15915494309189535))); }
static inline float cos_d(double x) { return sin_d(x + 1.5707963267948966); }
#define sinf(x) _Generic((x), double: sin_d, default: sinf)(x)
#define cosf(x) _Generic((x), double: cos_d, default: cosf)(x)
static inline float parte(double x) { return (float)(x - floor(x)); }

/* Ogni stile e un dosaggio degli stessi strati: si passa dall'uno all'altro sfumando */
enum { S_CORTINE, S_ONDE, S_POLVERE, S_BOLLE, S_STELLE, S_METEORE, N_STRATI };
#define N_ALONI 6      /* 4 aloni di fondo + 2 colori delle cortine */
#define N_POLVERE 90
#define N_BOLLE 13
#define N_STELLE 46
#define PASSO 16
#define TL 32            /* lato delle piastrelle */
#define FASCE 4
#if defined(__x86_64__) && defined(__GNUC__) && !defined(__clang__) && defined(__GLIBC__)
#define VELOCE __attribute__((target_clones("avx2", "default")))      /* si sceglie da solo all'avvio */
#else
#define VELOCE
#endif

enum { UGUALI, DIVERSI, UNICO };      /* lo stesso ovunque, uno per monitor, un'immagine sola su tutti */
static struct {
    int stile, monitor, fps, copertura, alterna, ferma, tutti, caso;
    double velocita, intensita;
    uint32_t fondo, col[N_ALONI];
    char menu[256], rotazione[2048];
} cfg;

static Display *d;
static float dose[N_STRATI];     /* dosaggio in corso */
static uint32_t *vista, *base, *quadro, *vecchio;   /* a schermo; senza cio che si muove; dipinto; di prima */
static float *tf;                /* tela in virgola mobile, solo mentre si dipinge */
static uint8_t *segni, *prima_segni, *mossi; static int tw, th;
static float sfuma; static int precedente = -1;
static const uint8_t bayer[8][8] = {
    { 0, 32, 8, 40, 2, 34, 10, 42 }, { 48, 16, 56, 24, 50, 18, 58, 26 }, { 12, 44, 4, 36, 14, 46, 6, 38 }, { 60, 28, 52, 20, 62, 30, 54, 22 },
    { 3, 35, 11, 43, 1, 33, 9, 41 }, { 51, 19, 59, 27, 49, 17, 57, 25 }, { 15, 47, 7, 39, 13, 45, 5, 37 }, { 63, 31, 55, 23, 61, 29, 53, 21 } };
static int senza_vt;             /* in primo piano c'e un altro terminale: blocco schermo o altra sessione */
static Visual *vis; static int prof;
static int sch, larg, alt, ox, oy, mio, n_schermi = 1, usa_shm = 1, shm_errore;
static Window radice, fin;
static GC gc;
static XImage *img;
static XShmSegmentInfo shm;
static float *griglia;           /* gw * gh * 3 */
static int gw, gh; static float scala_s;
static char mio_nome[64];        /* il monitor di questo processo, per esempio HDMI-1 */
static char dir_conf[PATH_MAX], file_conf[PATH_MAX];
static volatile sig_atomic_t finito;

static Atom A(const char *n) { return XInternAtom(d, n, False); }
static int errore_x(Display *x, XErrorEvent *e) { (void)x; (void)e; shm_errore = 1; return 0; }
static void segnale(int s) { (void)s; finito = 1; }
static double ora(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }

/* ---------- immagine ---------- */
static void libera_img(void)
{
    if (!img) return;
    if (usa_shm) { XShmDetach(d, &shm); XSync(d, False); shmdt(shm.shmaddr); img->data = NULL; }
    XDestroyImage(img);
    img = NULL;
}

static int prepara(void)
{
    gw = larg / PASSO + 2; gh = alt / PASSO + 2; tw = (larg + TL - 1) / TL; th = (alt + TL - 1) / TL;
    free(griglia); free(base); free(quadro); free(vecchio); free(segni); free(prima_segni); free(mossi); quadro = vecchio = NULL; sfuma = 0;
    base = NULL; scala_s = (alt < larg * .75f ? alt : larg * .75f) / 1080.f;
    griglia = malloc(sizeof(float) * 3 * gw * gh); segni = calloc(tw, th); prima_segni = calloc(tw, th); mossi = calloc(tw, th);
    return griglia && segni && prima_segni && mossi;
}

/* I pixel si scrivono come 0xRRGGBB: se lo schermo di base e a 16 o 30 bit si chiede un visual a 24 */
static int va_bene(Visual *v, int p) { return p >= 24 && v->red_mask == 0xff0000 && v->green_mask == 0xff00 && v->blue_mask == 0xff; }
static void scegli_visual(void)
{
    XVisualInfo i; vis = DefaultVisual(d, sch); prof = DefaultDepth(d, sch); if (va_bene(vis, prof)) return;
    if (XMatchVisualInfo(d, sch, 24, TrueColor, &i) && va_bene(i.visual, i.depth)) { vis = i.visual; prof = i.depth; }
}
static int crea_img(void)
{
    if (!vis) scegli_visual();
    Visual *v = vis; int p = prof;
    libera_img();
    if (usa_shm && XShmQueryExtension(d)) {
        img = XShmCreateImage(d, v, p, ZPixmap, NULL, &shm, larg, alt);
        shm.shmid = img ? shmget(IPC_PRIVATE, (size_t)img->bytes_per_line * alt, IPC_CREAT | 0600) : -1;
        if (shm.shmid >= 0) {
            shm.shmaddr = shmat(shm.shmid, NULL, 0);
            shm.readOnly = True;
            shm_errore = shm.shmaddr == (char *)-1;
            if (!shm_errore) { img->data = shm.shmaddr; XShmAttach(d, &shm); XSync(d, False); }
            shmctl(shm.shmid, IPC_RMID, NULL);   /* si libera da se all'uscita */
            if (!shm_errore) goto fatto;
            if (img->data) shmdt(shm.shmaddr);
            img->data = NULL;
        }
        if (img) XDestroyImage(img);
    }
    usa_shm = 0;
    img = XCreateImage(d, v, p, ZPixmap, 0, NULL, larg, alt, 32, 0);
    if (!img || !(img->data = malloc((size_t)img->bytes_per_line * alt))) return 0;
fatto:
    vista = (uint32_t *)img->data;
    return va_bene(vis, prof) && img->bits_per_pixel == 32 && img->bytes_per_line == larg * 4 && prepara();
}

static inline float canale(uint32_t c, int i) { return (c >> (16 - 8 * i)) & 255; }

VELOCE static void gradienti(double t, int j0, int j1)
{
    static const struct { float x, y, rx, ry, ax, ay, vx, vy; } al[4] = {
        { .12f, -.10f, .90f, .70f, .16f, .14f, .050f, .037f },
        { 1.0f, 1.10f, .80f, 1.42f, .18f, .16f, .041f, .053f },
        { .78f, .10f, .55f, .75f, .20f, .18f, .033f, .046f },
        { .20f, .95f, .60f, .70f, .18f, .14f, .047f, .029f },
    };
    for (int j = j0; j < j1; j++)
        for (int i = 0; i < gw; i++)
            for (int c = 0; c < 3; c++) griglia[(j * gw + i) * 3 + c] = canale(cfg.fondo, c);
    for (int a = 0; a < 4; a++) {
        float cx = al[a].x + al[a].ax * sinf(t * al[a].vx * 6.2832 + a * 1.7);
        float cy = al[a].y + al[a].ay * cosf(t * al[a].vy * 6.2832 + a * 2.3);
        float forza = cfg.intensita * (a < 2 ? 1.f : .6f) * (.85f + .15f * sinf(t * .35 + a * 2));
        float dc[3];
        for (int c = 0; c < 3; c++) dc[c] = canale(cfg.col[a], c) - canale(cfg.fondo, c);
        for (int j = j0; j < j1; j++) {
            float dy = ((float)j * PASSO / alt - cy) / al[a].ry;
            for (int i = 0; i < gw; i++) {
                float dx = ((float)i * PASSO / larg - cx) / al[a].rx;
                float r = 1 - sqrtf(dx * dx + dy * dy) / .85f;
                if (r <= 0) continue;
                r = r * r * (3 - 2 * r) * forza;
                float *p = &griglia[(j * gw + i) * 3];
                p[0] += dc[0] * r; p[1] += dc[1] * r; p[2] += dc[2] * r;
            }
        }
    }
    /* cortine di luce, come un'aurora: coda lunga in alto, bordo netto in basso */
    for (int a = 0; a < 3 && dose[S_CORTINE] > .01f; a++) {
        float dc[3], P = 6.2832f; double T = t;
        for (int c = 0; c < 3; c++) dc[c] = canale(cfg.col[4 + a % 2], c) - canale(cfg.fondo, c);
        for (int i = 0; i < gw; i++) {
            float u = (float)i * PASSO / larg;
            float yc = .34f + .17f * a + .11f * sinf(P * (u * (.62f + .13f * a) + T * .021f) + a * 2.1f) + .045f * sinf(P * (u * 1.9f - T * .034f) + a);
            float l = .5f + .5f * sinf(P * (u * (.9f + .2f * a) - T * .037f) + a * 1.9f);
            float raggi = .78f + .14f * sinf(P * (u * 7.3f + T * .11f) + a) + .08f * sinf(P * (u * 12.7f - T * .17f));
            l = l * l * raggi * dose[S_CORTINE] * (float)cfg.intensita * (.62f - .12f * a);
            if (l < .004f) continue;
            for (int j = j0; j < j1; j++) {
                float dy = (float)j * PASSO / alt - yc, w = dy < 0 ? .24f : .065f, g = dy / w;
                if (g > 2.6f || g < -2.6f) continue;
                g = expf(-g * g) * l;
                float *p = &griglia[(j * gw + i) * 3];
                p[0] += dc[0] * g; p[1] += dc[1] * g; p[2] += dc[2] * g;
            }
        }
    }
    for (int i = j0 * gw * 3; i < j1 * gw * 3; i++) griglia[i] = griglia[i] < 0 ? 0 : griglia[i] > 254 ? 254 : griglia[i];
}

VELOCE static void ingrandisci(int y0, int y1)
{
    int32_t riga[3][gw + 1];
    for (int y = y0; y < y1; y++) {
        int gy = y / PASSO; float fy = (float)(y % PASSO) / PASSO;
        const float *a = &griglia[gy * gw * 3], *b = a + gw * 3;
        for (int i = 0; i < gw; i++)
            for (int c = 0; c < 3; c++)
                riga[c][i] = (int32_t)((a[i * 3 + c] * (1 - fy) + b[i * 3 + c] * fy) * 65536);
        uint32_t *px = base + (size_t)y * larg;
        int32_t soglia[PASSO];
        for (int k = 0; k < PASSO; k++) soglia[k] = bayer[y & 7][k & 7] * 1024 + 512;
        for (int i = 0, x = 0; x < larg; i++, x += PASSO) {
            int n = larg - x < PASSO ? larg - x : PASSO;
            int32_t r = riga[0][i], g = riga[1][i], bl = riga[2][i];
            int32_t dr = (riga[0][i + 1] - r) / PASSO, dg = (riga[1][i + 1] - g) / PASSO, db = (riga[2][i + 1] - bl) / PASSO;
            for (int k = 0; k < n; k++) {
                uint32_t R = (r + dr * k + soglia[k]) >> 16, G = (g + dg * k + soglia[k]) >> 16, B = (bl + db * k + soglia[k]) >> 16;
                px[x + k] = 0xff000000u | R << 16 | G << 8 | B;
            }
        }
    }
}

/* Un punto di colore c con opacita a, sulla tela o sullo schermo */
static inline void tinta(int x, int y, uint32_t c, float a)
{
    if ((unsigned)x >= (unsigned)larg || (unsigned)y >= (unsigned)alt || a <= 0) return;
    size_t i = (size_t)y * larg + x;
    if (tf) { float *p = tf + i * 3; for (int q = 0; q < 3; q++) p[q] += (canale(c, q) - p[q]) * a; return; }
    int k = (int)(a * 256), p = vista[i], r = p >> 16 & 255, g = p >> 8 & 255, b = p & 255; if (k > 256) k = 256;
    r += ((int)(c >> 16 & 255) - r) * k >> 8; g += ((int)(c >> 8 & 255) - g) * k >> 8; b += ((int)(c & 255) - b) * k >> 8;
    vista[i] = 0xff000000u | (uint32_t)r << 16 | (uint32_t)g << 8 | (uint32_t)b;
    segni[(y / TL) * tw + x / TL] = 1;
}
static inline void schiarisci(int x, int y, float a) { tinta(x, y, 0xf5f4f2, a); }

static void onde(double t, float q)
{
    for (int l = 0; l < 5; l++) {
        float f1 = 1.1f + l * .23f, f2 = 2.3f - l * .17f, amp = alt * (.05f + .012f * l);
        float base = alt * (.56f + .055f * l), op = (.24f - .030f * l) * cfg.intensita * q;
        for (int x = 0; x < larg; x++) {
            float u = (float)x / larg;
            float y = base + amp * (sinf(6.283185307 * (u * f1 + t * .034 * (1 + l * .2f)) + l)
                                    + .5f * sinf(6.283185307 * (u * f2 - t * .026) + l * 2.1f));
            float o = op * sinf(3.1416f * u);       /* svanisce ai lati */
            float bag = sinf(3.1416f * (u * 1.5f - t * .055f) + l * 1.3f);   /* un bagliore corre lungo la linea */
            bag *= bag; bag *= bag; o *= 1 + 1.6f * bag * bag;
            int yi = (int)floorf(y); float fr = y - yi;
            schiarisci(x, yi, o * (1 - fr)); schiarisci(x, yi + 1, o * fr);
            for (int k = 2; k < 26; k++) schiarisci(x, yi + k, o * .16f * (1 - k / 26.f));
        }
    }
}

static void polvere(double t, float q)
{
    for (int i = 0; i < N_POLVERE; i++) {
        float s1 = fmodf(i * .61803399f, 1), s2 = fmodf(i * .75487767f, 1), s3 = fmodf(i * .56984029f, 1);
        float x = parte(s1 + t * (.0022 + .0045 * s3)) * (larg + 40) - 20;
        float y = (1 - parte(s2 + t * (.0030 + .0060 * s1))) * (alt + 40) - 20;
        float r = 1.2f + 2.6f * s3, o = (.10f + .26f * s2) * (.55f + .45f * sinf(t * (.6 + 1.6 * s1) + i)) * cfg.intensita * q;
        for (int py = (int)(y - r - 1); py <= y + r + 1; py++)
            for (int px = (int)(x - r - 1); px <= x + r + 1; px++) {
                float z = 1 - ((px - x) * (px - x) + (py - y) * (py - y)) / ((r + .6f) * (r + .6f));
                if (z > 0) schiarisci(px, py, o * z);
            }
    }
}

static void bolle(double t, float q)       /* luci sfocate, fuori fuoco */
{
    for (int i = 0; i < N_BOLLE; i++) {
        float s1 = fmodf(i * .61803399f + .2f, 1), s2 = fmodf(i * .75487767f + .4f, 1), s3 = fmodf(i * .56984029f + .1f, 1);
        float r = (.022f + .040f * s3) * larg * (1 + .07f * sinf(t * (.4 + s1 * .5) + i));
        float x = s1 * larg + .06f * larg * sinf(t * (.05 + .06 * s2) + i * 1.7f);
        float y = (1 - parte(s2 + t * (.0035 + .005 * s3))) * (alt + 2 * r) - r;
        float o = (.030f + .040f * s2) * (.7f + .3f * sinf(t * (.3 + .4 * s3) + i * 2)) * cfg.intensita * q, r2 = r * r;
        int y0 = y - r < 0 ? 0 : (int)(y - r), y1 = y + r > alt - 1 ? alt - 1 : (int)(y + r);
        for (int py = y0; py <= y1; py++) {
            float dy = py - y, h = sqrtf(r2 > dy * dy ? r2 - dy * dy : 0);
            int x0 = x - h < 0 ? 0 : (int)(x - h), x1 = x + h > larg - 1 ? larg - 1 : (int)(x + h);
            for (int px = x0; px <= x1; px++) {
                float z = ((px - x) * (px - x) + dy * dy) / r2, b = (1 - z) * 14;    /* z: 0 centro, 1 bordo */
                schiarisci(px, py, o * (.55f + .65f * z * z) * (b < 1 ? b < 0 ? 0 : b : 1));
            }
        }
    }
}

static void segmento(float x0, float y0, float x1, float y1, float o0, float o1)
{
    float dx = x1 - x0, dy = y1 - y0; int n = (int)(fabsf(dx) > fabsf(dy) ? fabsf(dx) : fabsf(dy)) + 1, piatto = fabsf(dx) > fabsf(dy);
    for (int i = 0; i <= n; i++) {
        float k = (float)i / n, x = x0 + dx * k, y = y0 + dy * k, o = o0 + (o1 - o0) * k;
        if (piatto) { int yi = (int)floorf(y); schiarisci((int)x, yi, o * (1 - (y - yi))); schiarisci((int)x, yi + 1, o * (y - yi)); }
        else { int xi = (int)floorf(x); schiarisci(xi, (int)y, o * (1 - (x - xi))); schiarisci(xi + 1, (int)y, o * (x - xi)); }
    }
}
static void punto(float x, float y, float r, float o)
{
    for (int py = (int)(y - r - 1); py <= y + r + 1; py++) for (int px = (int)(x - r - 1); px <= x + r + 1; px++) {
        float z = 1 - ((px - x) * (px - x) + (py - y) * (py - y)) / ((r + .6f) * (r + .6f));
        if (z > 0) schiarisci(px, py, o * z);
    }
}

static void stelle(double t, float q)      /* punti che si collegano quando si avvicinano */
{
    float x[N_STELLE], y[N_STELLE], lim = .105f * larg; int n = N_STELLE;
    for (int i = 0; i < n; i++) {
        float s1 = fmodf(i * .61803399f, 1), s2 = fmodf(i * .75487767f, 1), s3 = fmodf(i * .56984029f, 1);
        x[i] = larg * (s1 + .07f * sinf(t * (.07 + .09 * s2) + i) + .03f * sinf(t * .19 + i * 3));
        y[i] = alt * (s2 + .09f * cosf(t * (.06 + .08 * s3) + i * 2) + .03f * sinf(t * .17 + i));
    }
    for (int i = 0; i < n; i++) {
        for (int j = i + 1; j < n; j++) {
            float d2 = (x[i] - x[j]) * (x[i] - x[j]) + (y[i] - y[j]) * (y[i] - y[j]);
            if (d2 < lim * lim) { float o = (1 - sqrtf(d2) / lim) * .30f * cfg.intensita * q; segmento(x[i], y[i], x[j], y[j], o, o); }
        }
        punto(x[i], y[i], 1.6f + .8f * sinf(t * .9 + i), .5f * cfg.intensita * q);
    }
}

static void meteora(double t, float q)     /* ogni tanto, una scia */
{
    double ogni = 13; int k = (int)(t / ogni); float f = (float)((t - k * ogni) / 1.3);
    if (f >= 1) return;
    float s1 = fmodf(k * .61803399f, 1), s2 = fmodf(k * .75487767f, 1), x0 = (.1f + .65f * s1) * larg, y0 = (.04f + .3f * s2) * alt;
    float lx = .26f * larg, ly = .13f * alt * (.6f + s2), o = sinf(3.1416f * f) * .75f * cfg.intensita * q, coda = f > .35f ? f - .35f : 0;
    segmento(x0 + lx * coda, y0 + ly * coda, x0 + lx * f, y0 + ly * f, 0, o);
    punto(x0 + lx * f, y0 + ly * f, 1.6f, o);
}

static void *sicura(size_t n) { void *p = malloc(n); if (!p) { fputs(T("Memoria insufficiente\n", "Out of memory\n"), stderr); exit(1); } return p; }
#define malloc sicura
#include "vetro-scene.h"
#include "vetro-scene2.h"
#undef malloc

typedef struct {
    const char *nome, *titolo, *gruppo; float dosi[N_STRATI];
    void (*dipingi)(void); uint32_t (*velo)(double, int, int); void (*banda)(double, int, int); void (*anima)(double, double, float);
} Scena;
static const Scena SCENE[] = {
    { "vivo", D("Vivo", "Alive"), "Vetro", { 1, .75f, .8f, .45f, 0, 1 }, NULL, NULL, NULL, NULL },
    { "aurora", "Aurora", "Vetro", { 1, 0, 0, 0, 0, 0 }, NULL, NULL, NULL, NULL },
    { "onde", D("Onde", "Waves"), "Vetro", { .45f, 1, 0, 0, 0, 0 }, NULL, NULL, NULL, NULL },
    { "polvere", D("Polvere", "Dust"), "Vetro", { .5f, 0, 1, 0, 0, 1 }, NULL, NULL, NULL, NULL },
    { "bolle", D("Bolle", "Bubbles"), "Vetro", { .5f, 0, .35f, 1, 0, 0 }, NULL, NULL, NULL, NULL },
    { "costellazione", D("Costellazione", "Constellation"), "Vetro", { .5f, 0, 0, 0, 1, 1 }, NULL, NULL, NULL, NULL },
    { "bosco", D("Bosco all'alba", "Forest at dawn"), D("Natura", "Nature"), { 0 }, d_bosco, v_bosco, NULL, a_bosco },
    { "mare", D("Mare al tramonto", "Sea at sunset"), D("Natura", "Nature"), { 0 }, d_mare, v_mare, NULL, a_mare },
    { "acquerello", D("Acquerello", "Watercolor"), D("Pittura", "Painting"), { 0 }, d_acquerello, NULL, NULL, a_acquerello },
    { "pennellate", D("Notte a olio", "Night in oils"), D("Pittura", "Painting"), { 0 }, d_pennellate, NULL, NULL, a_pennellate },
    { "inchiostro", D("Inchiostro cinese", "Chinese ink"), D("Oriente", "East Asia"), { 0 }, d_inchiostro, v_inchiostro, NULL, a_inchiostro },
    { "ciliegi", D("Ciliegi in fiore", "Cherry blossoms"), D("Oriente", "East Asia"), { 0 }, d_ciliegi, NULL, NULL, a_petali },
    { "onda", D("Grande onda", "Great wave"), D("Oriente", "East Asia"), { 0 }, d_onda, NULL, b_onda, a_onda },
    { "neon", "Neon", D("Futuro", "Future"), { 0 }, d_neon, NULL, NULL, a_neon },
    { "circuiti", D("Circuiti", "Circuits"), D("Futuro", "Future"), { 0 }, d_circuiti, NULL, NULL, a_circuiti },
    { "seta", D("Seta", "Silk"), D("Stile Mac", "Mac style"), { 0 }, d_seta, NULL, b_seta, NULL },
    { "dune", "Dune", D("Stile Mac", "Mac style"), { 0 }, d_dune, NULL, NULL, a_dune },
    { "villaggio", D("Villaggio", "Village"), "Pixel art", { 0 }, d_villaggio, NULL, NULL, a_villaggio },
    { "incontro", D("Incontro nell'erba", "Encounter in the grass"), "Pixel art", { 0 }, d_incontro, NULL, NULL, a_incontro },
    { "falo", D("Falò nel bosco", "Campfire in the woods"), "Pixel art", { 0 }, d_falo, NULL, NULL, a_falo },
    { "metropoli", D("Metropoli di notte", "Metropolis at night"), "Pixel art", { 0 }, d_metropoli, NULL, NULL, a_metropoli },
    { "fondale", D("Fondale marino", "Sea floor"), "Pixel art", { 0 }, d_fondale, NULL, NULL, a_fondale },
    { "estate", D("Cielo d'estate", "Summer sky"), "Anime", { 0 }, d_estate, NULL, NULL, a_estate },
    { "treno", D("Il treno sull'acqua", "The train on the water"), "Anime", { 0 }, d_treno, NULL, NULL, a_treno },
    { "fuochi", D("Notte di festa", "Festival night"), "Anime", { 0 }, d_fuochi, NULL, NULL, a_fuochi },
    { "stanza", D("Pioggia alla finestra", "Rain at the window"), "Anime", { 0 }, d_stanza, NULL, NULL, a_stanza },
    { "drago", D("Drago d'Oriente", "Eastern dragon"), D("Mitologia", "Mythology"), { 0 }, d_drago, NULL, NULL, a_drago },
    { "olimpo", D("Olimpo", "Olympus"), D("Mitologia", "Mythology"), { 0 }, d_olimpo, v_olimpo, NULL, a_olimpo },
    { "yggdrasil", "Yggdrasil", D("Mitologia", "Mythology"), { 0 }, d_yggdrasil, v_yggdrasil, NULL, a_yggdrasil },
    { "kitsune", D("Volpe a nove code", "Nine-tailed fox"), D("Mitologia", "Mythology"), { 0 }, d_kitsune, NULL, NULL, a_kitsune },
    { "nuvolette", D("Nuvolette", "Little clouds"), "Kawaii", { 0 }, d_nuvolette, NULL, NULL, a_nuvolette },
    { "dolcetti", D("Dolcetti", "Sweets"), "Kawaii", { 0 }, d_dolcetti, NULL, NULL, a_dolcetti },
    { "koi", D("Carpe koi", "Koi carp"), D("Animazioni 2D", "2D animations"), { 0 }, d_koi, NULL, NULL, a_koi },
    { "balena", D("Balena fra le stelle", "Whale among the stars"), D("Animazioni 2D", "2D animations"), { 0 }, d_balena, NULL, NULL, a_balena },
    { "mongolfiere", D("Mongolfiere", "Hot-air balloons"), D("Animazioni 2D", "2D animations"), { 0 }, d_mongolfiere, v_mongolfiere, NULL, a_mongolfiere },
};
#define N_SCENE ((int)(sizeof SCENE / sizeof *SCENE))
static int cerca_scena(const char *n) { for (int i = 0; i < N_SCENE; i++) if (!strcmp(n, SCENE[i].nome)) return i; return -1; }

/* ---------- configurazione ---------- */
static FILE *conf_aperta;      /* se c'e si legge questa, non file_conf (vetro-accesso) */
static double numero(const char *v, double manca) { if (!*v || strlen(v) > 8 || strspn(v, "0123456789.") != strlen(v)) return manca; double n = 0, q = 0; for (; *v; v++) if (*v == '.') { if (q) return manca; q = 1; } else { n = n * 10 + *v - '0'; q *= 10; } if (q > 1) n /= q; return n > 5 ? 5 : n; }      /* non strtod: con la lingua italiana vorrebbe la virgola */
static int intero(const char *v, int manca, int min, int max) { char *f; long n = strtol(v, &f, 10); return f == v ? manca : n < min ? min : n > max ? max : (int)n; }
static int riparti;      /* tolta una scena imposta: si torna a quella scelta */
static void leggi_conf(void)
{
    static int letto = -1; if (riparti) letto = -1; riparti = 0; int scelto = 0, suo = -1; cfg.monitor = UGUALI; cfg.tutti = cfg.caso = 0; cfg.fps = 60; cfg.copertura = 88; cfg.alterna = 0; cfg.ferma = 0; cfg.rotazione[0] = 0;
    cfg.velocita = 1; cfg.intensita = 1;
    cfg.fondo = 0x0f1013;
    /* i primi due sono quelli di .backgroundContainer in vetro.css */
    cfg.col[0] = 0x2b2a35; cfg.col[1] = 0x1f2730; cfg.col[2] = 0x26232f; cfg.col[3] = 0x1b2429;
    cfg.col[4] = 0x514b72; cfg.col[5] = 0x33596a;   /* le stesse tinte, piu accese */
    strcpy(cfg.menu, "$HOME/.local/bin/vetro-pannello --menu");
    FILE *f = conf_aperta ? conf_aperta : fopen(file_conf, "r"); conf_aperta = NULL;
    char r[2200], k[64], v[2048];
    while (f && fgets(r, sizeof r, f)) {
        if (r[0] == '#' || sscanf(r, " %63[a-zA-Z0-9_@.-] = %2047[^\n]", k, v) != 2) continue;
        uint32_t c = strtoul(v[0] == '#' ? v + 1 : v, NULL, 16);
        for (char *z = v + strlen(v); z > v && strchr(" \t\r", z[-1]); ) *--z = 0;
        if (!strcmp(k, "stile")) { int i = cerca_scena(v); if (i >= 0) scelto = i; else if (!strcmp(v, T("fermo", "stopped"))) cfg.ferma = 1; }
        else if (!strncmp(k, "stile@", 6)) { if (!strcmp(k + 6, mio_nome)) suo = cerca_scena(v); }
        else if (!strcmp(k, "monitor")) cfg.monitor = !strcmp(v, "diversi") ? DIVERSI : !strcmp(v, "unico") ? UNICO : UGUALI;
        else if (!strcmp(k, "ferma")) cfg.ferma = !strcmp(v, "si");
        else if (!strcmp(k, "rotazione")) snprintf(cfg.rotazione, sizeof cfg.rotazione, "%s", v);
        else if (!strcmp(k, "fra")) cfg.tutti = !strcmp(v, "tutti");
        else if (!strcmp(k, "ordine")) cfg.caso = !strcmp(v, "caso");
        else if (!strcmp(k, "alterna")) cfg.alterna = intero(v, 0, 0, 1440);
        else if (!strcmp(k, "fps")) cfg.fps = intero(v, 60, 1, 60);
        else if (!strcmp(k, "velocita")) cfg.velocita = numero(v, 1);
        else if (!strcmp(k, "intensita")) cfg.intensita = numero(v, 1);
        else if (!strcmp(k, "copertura")) cfg.copertura = intero(v, 88, 1, 101);
        else if (!strcmp(k, "fondo")) cfg.fondo = c;
        else if (!strcmp(k, "menu")) snprintf(cfg.menu, sizeof cfg.menu, "%s", v);
        else if (!strncmp(k, "colore", 6) && k[6] >= '1' && k[6] <= '0' + N_ALONI) cfg.col[k[6] - '1'] = c;
    }
    if (f) fclose(f);
    if (cfg.monitor == DIVERSI && suo >= 0) scelto = suo;
    if (scelto != letto || cfg.alterna <= 0) cfg.stile = scelto;      /* cambiare un'altra opzione non interrompe il giro */
    letto = scelto;
}

/* Il quadro della scena in corso, dipinto una volta sola */
static void dipingi(void)
{
    const Scena *s = &SCENE[cfg.stile]; size_t n = (size_t)larg * alt;
    if (!s->dipingi) { free(quadro); quadro = NULL; return; }
    if (!quadro) quadro = malloc(n * 4);
    tf = malloc(n * 12); if (!quadro || !tf) { fputs(T("Memoria insufficiente\n", "Out of memory\n"), stderr); exit(1); }
    s->dipingi();
    for (int y = 0; y < alt; y++) for (int x = 0; x < larg; x++) {
        const float *p = tf + ((size_t)y * larg + x) * 3; float so = (bayer[y & 7][x & 7] + .5f) / 64; uint32_t c = 0xff;
        for (int q = 0; q < 3; q++) { int v = (int)(p[q] + so); c = c << 8 | (uint32_t)(v < 0 ? 0 : v > 255 ? 255 : v); }
        quadro[(size_t)y * larg + x] = c;
    }
    free(tf); tf = NULL;
}
VELOCE static void stendi_velo(uint32_t c, int y0, int y1)
{
    int cr = c >> 16 & 255, cg = c >> 8 & 255, cb = c & 255;
    for (int y = y0; y < y1; y++) {
        const float *a = &griglia[y / PASSO * gw], *b = a + gw; float fy = (float)(y % PASSO) / PASSO; const uint32_t *q = quadro + (size_t)y * larg; uint32_t *o = base + (size_t)y * larg;
        for (int i = 0, x0 = 0; x0 < larg; i++, x0 += PASSO) {
            float v0 = a[i] * (1 - fy) + b[i] * fy, v1 = a[i + 1] * (1 - fy) + b[i + 1] * fy; int n = larg - x0 < PASSO ? larg - x0 : PASSO;
            if (v0 <= 0 && v1 <= 0) { memcpy(o + x0, q + x0, n * 4u); continue; }
            int A = (int)(v0 * 32768), dA = (int)((v1 - v0) * 32768 / PASSO);
            for (int k = 0; k < n; k++) { int z = A + dA * k, so = bayer[y & 7][k & 7] * 512 + 256, r = q[x0 + k] >> 16 & 255, g = q[x0 + k] >> 8 & 255, bl = q[x0 + k] & 255; r += ((cr - r) * z + so) >> 15; g += ((cg - g) * z + so) >> 15; bl += ((cb - bl) * z + so) >> 15; o[x0 + k] = 0xff000000u | (uint32_t)r << 16 | (uint32_t)g << 8 | (uint32_t)bl; }
        }
    }
}

static void (*consegna)(int, int, int, int);      /* la schermata di accesso disegna con GTK: riceve qui le parti cambiate */
static void manda(int x, int y, int w, int h)
{
    if (consegna) { consegna(x, y, w, h); return; }
    if (usa_shm) XShmPutImage(d, fin, gc, img, x, y, x, y, w, h, False);
    else XPutImage(d, fin, gc, img, x, y, x, y, w, h);
}
/* Cio che sta sotto alle parti in movimento: dove il fondo e un quadro fermo basta il quadro, senza tenerne una copia */
static int si_muove(const Scena *s) { return !s->dipingi || s->velo || s->banda; }

VELOCE static void disegna(double t, double dt, int tutto)
{
    static void (*const strati[N_STRATI])(double, float) = { NULL, onde, polvere, bolle, stelle, meteora };
    static int giro; const Scena *s = &SCENE[cfg.stile]; int muove = si_muove(s);
    if (muove && !base) { if (!(base = malloc((size_t)larg * alt * 4))) { fputs(T("Memoria insufficiente\n", "Out of memory\n"), stderr); exit(1); } tutto = 1; } else if (!muove && base) { free(base); base = NULL; }
    const uint32_t *sfo = muove ? base : quadro; int per = (th + FASCE - 1) / FASCE, j0 = giro % FASCE * per, j1 = j0 + per;
    giro = (giro + 1) % (FASCE * 2);
    if (tutto || sfuma > 0) { j0 = 0; j1 = th; }
    if (j1 > th) j1 = th;
    int y0 = j0 * TL, y1 = j1 * TL < alt ? j1 * TL : alt, g0 = y0 / PASSO, g1 = (y1 - 1) / PASSO + 2;
    /* 1. il fondo */
    memset(mossi, 0, tw * th);
    if (s->banda) { int pieno = j1 - j0 == th; s->banda(t, giro, pieno); if (!pieno) y0 = y1 = j0 = j1 = 0; }
    else if (s->velo) { uint32_t c = s->velo(t, g0, g1); stendi_velo(c, y0, y1); }
    else if (!s->dipingi) { gradienti(t, g0, g1); ingrandisci(y0, y1); }
    else if (!tutto && sfuma <= 0) y0 = y1 = j0 = j1 = 0;
    if (sfuma > 0 && vecchio) {
        int k = (int)(liscio(sfuma) * 256);
        for (size_t i = 0, n = (size_t)larg * alt; i < n; i++) { uint32_t a = sfo[i], b = vecchio[i]; uint32_t rb = ((a & 0xff00ff) * (256 - k) + (b & 0xff00ff) * k) >> 8 & 0xff00ff, g = ((a >> 8 & 255) * (256 - k) + (b >> 8 & 255) * k) >> 8; vista[i] = 0xff000000u | rb | g << 8; }
    } else if (y1 > y0) memcpy(vista + (size_t)y0 * larg, sfo + (size_t)y0 * larg, (size_t)(y1 - y0) * larg * 4);
    /* 2. si cancella cio che si muoveva */
    uint8_t *z = segni; segni = prima_segni; prima_segni = z; memset(segni, 0, tw * th);
    for (int j = 0; j < th; j++) for (int i = 0; (j < j0 || j >= j1) && i < tw; i++) if (prima_segni[j * tw + i] || mossi[j * tw + i])
        for (int y = j * TL, x = i * TL, n = larg - x < TL ? larg - x : TL; y < (j + 1) * TL && y < alt; y++) memcpy(vista + (size_t)y * larg + x, sfo + (size_t)y * larg + x, n * 4u);
    /* 3. si ridisegna */
    for (int i = 1; i < N_STRATI; i++) if (dose[i] > .01f) strati[i](t, dose[i]);
    if (sfuma > 0 && vecchio && precedente >= 0 && SCENE[precedente].anima) { uint32_t *q = quadro; quadro = vecchio; SCENE[precedente].anima(t, dt, sfuma); quadro = q; }      /* chi esce legge il proprio fondo, non quello di chi entra */
    if (s->anima) s->anima(t, dt, 1 - sfuma);
    if (!fin && !consegna) return;
    /* 4. a schermo solo le parti cambiate */
    if (y1 > y0) manda(0, y0, larg, y1 - y0);
    for (int j = 0; j < th; j++) for (int i = 0; (j < j0 || j >= j1) && i < tw; i++) {
#define CAMBIATA(q) ((q) < tw && (segni[j * tw + (q)] || prima_segni[j * tw + (q)] || mossi[j * tw + (q)]))
        if (!CAMBIATA(i)) continue;
        int f = i; while (CAMBIATA(f + 1) || CAMBIATA(f + 2)) f++;
        int x = i * TL, y = j * TL, w = (f + 1) * TL - x; if (x + w > larg) w = larg - x;
        manda(x, y, w, alt - y < TL ? alt - y : TL); i = f;
    }
    if (!consegna) XSync(d, False);
}

/* Passa a un'altra scena sfumando */
static void cambia_scena(int da)
{
    if (da == cfg.stile) return;
    const Scena *a = &SCENE[da], *b = &SCENE[cfg.stile]; size_t n = (size_t)larg * alt * 4;
    if (!a->dipingi && !b->dipingi) return;          /* fra gli stili Vetro bastano i dosaggi */
    if (sfuma > 0 && vecchio) memcpy(vecchio, vista, n);      /* a dissolvenza in corso si riparte da cio che si vede */
    else {
        free(vecchio); vecchio = NULL;
        if (!si_muove(a)) { vecchio = quadro; quadro = NULL; } else if (!si_muove(b)) { vecchio = base; base = NULL; } else if (base && (vecchio = malloc(n))) memcpy(vecchio, base, n);
    }
    sfuma = vecchio ? 1 : 0;
    precedente = da; dipingi();
}
/* La tinta che domina la scena, per il colore d'accento di pannello e finestre (_VETRO_TINTA).
 * Si guarda il quadro una volta sola, quando cambia: un punto ogni 12. */
static long tinta_scena(void)
{
    enum { G = 24 }; float h[G] = { 0 }, c[G][3] = { { 0 } }, tot = 0; int n = quadro ? (larg / 12) * (alt / 12) : N_ALONI, m = 0;
    for (int i = 0; i < n; i++) {
        uint32_t k = quadro ? quadro[(size_t)(i / (larg / 12) * 12) * larg + i % (larg / 12) * 12] : cfg.col[i]; float r = (k >> 16 & 255) / 255.f, g = (k >> 8 & 255) / 255.f, b = (k & 255) / 255.f, M = fmaxf(r, fmaxf(g, b)), q = M - fminf(r, fminf(g, b)); if (!quadro && i >= 4) q *= 2;
        tot += 1; if (q < .04f || M <= 0) continue; float t = M == r ? fmodf((g - b) / q + 6, 6) : M == g ? (b - r) / q + 2 : (r - g) / q + 4; int z = (int)(t * G / 6) % G; float p = q * q / M; h[z] += p; c[z][0] += r * p; c[z][1] += g * p; c[z][2] += b * p;
    }
    float v[G]; for (int i = 0; i < G; i++) { v[i] = h[i] + .6f * (h[(i + 1) % G] + h[(i + G - 1) % G]); if (v[i] > v[m]) m = i; }
    if (h[m] <= 0 || v[m] < tot * .004f) return 0x808080; return (long)(c[m][0] / h[m] * 255) << 16 | (long)(c[m][1] / h[m] * 255) << 8 | (long)(c[m][2] / h[m] * 255);
}
static void annuncia_tinta(void) { static long detta = -1; if (mio) return; long v = tinta_scena(); if (v == detta) return; detta = v; XChangeProperty(d, radice, A("_VETRO_TINTA"), XA_CARDINAL, 32, PropModeReplace, (unsigned char *)&v, 1); }

/* Dal pannello: con un profilo attivo (gioco, batteria, presentazione) ci si ferma, e un ambiente puo imporre la sua scena */
static int fermati, imposta_scena = -1;
static void leggi_profilo(void)
{
    Atom t; int f; unsigned long n, r; unsigned char *p = NULL; fermati = 0; imposta_scena = -1;
    if (XGetWindowProperty(d, radice, A("_VETRO_PROFILO"), 0, 4, False, XA_CARDINAL, &t, &f, &n, &r, &p) == Success && p) { fermati = n > 0 && f == 32 && ((long *)p)[0] > 0; XFree(p); }
    p = NULL; if (XGetWindowProperty(d, radice, A("_VETRO_SCENA_VOLUTA"), 0, 16, False, XA_STRING, &t, &f, &n, &r, &p) == Success && p) { if (n) imposta_scena = cerca_scena((char *)p); XFree(p); }
}
static void imponi(void) { if (imposta_scena >= 0) { cfg.stile = imposta_scena; cfg.alterna = 0; } if (fermati) cfg.ferma = 1; }

static int nel_giro(int i)
{
    const char *n = SCENE[i].nome; size_t l = strlen(n); char *p = cfg.tutti || !cfg.rotazione[0] ? NULL : strstr(cfg.rotazione, n);
    if (cfg.tutti || !cfg.rotazione[0]) return 1;
    while (p && ((p > cfg.rotazione && p[-1] != ',') || (p[l] && p[l] != ','))) p = strstr(p + 1, n);
    return p != NULL;
}
static void prossima_scena(void)
{
    int da = cfg.stile, v[N_SCENE], n = 0;
    for (int k = 1; k < N_SCENE; k++) if (nel_giro((da + k) % N_SCENE)) v[n++] = (da + k) % N_SCENE;
    static int primo = 1; int salto = primo && cfg.monitor == DIVERSI ? mio : 0; primo = 0;      /* monitor diversi non vanno di pari passo */
    if (n) cfg.stile = v[cfg.caso ? rand() % n : salto % n];
    cambia_scena(da);
}

/* ---------- quando fermarsi ---------- */
static int coperto(void)
{
    enum { CX = 64, CY = 36 };
    static uint8_t m[CY][CX];
    Atom tipo; int f; unsigned long n, r; unsigned char *p = NULL;
    if (cfg.copertura > 100) return 0;
    memset(m, 0, sizeof m);
    if (XGetWindowProperty(d, radice, A("_NET_CLIENT_LIST"), 0, 4096, False, XA_WINDOW, &tipo, &f, &n, &r, &p) || !p) return 0;
    for (unsigned long i = 0; i < n; i++) {
        Window w = ((long *)p)[i], c; XWindowAttributes a; int x, y;
        if (w == fin || !XGetWindowAttributes(d, w, &a) || a.map_state != IsViewable) continue;
        if (!XTranslateCoordinates(d, w, radice, 0, 0, &x, &y, &c)) continue;
        x -= ox; y -= oy;
        int x0 = (x * CX + larg / 2) / larg, x1 = ((x + a.width) * CX + larg / 2) / larg;
        int y0 = (y * CY + alt / 2) / alt, y1 = ((y + a.height) * CY + alt / 2) / alt;
        if (x0 < 0) x0 = 0;
        if (y0 < 0) y0 = 0;
        if (x1 > CX) x1 = CX;
        if (y1 > CY) y1 = CY;
        for (int j = y0; j < y1; j++) if (x1 > x0) memset(&m[j][x0], 1, x1 - x0);
    }
    XFree(p);
    int s = 0;
    for (int j = 0; j < CY; j++) for (int i = 0; i < CX; i++) s += m[j][i];
    return s * 100 >= cfg.copertura * CX * CY;
}

static int schermo_spento(void)
{
    CARD16 l; BOOL on; int a, b;
    return DPMSQueryExtension(d, &a, &b) && DPMSInfo(d, &l, &on) && on && l != DPMSModeOn;
}

static void crea_finestra(void)
{
    XSetWindowAttributes at = { .background_pixel = cfg.fondo, .event_mask = ExposureMask | ButtonPressMask, .colormap = vis == DefaultVisual(d, sch) ? DefaultColormap(d, sch) : XCreateColormap(d, radice, vis, AllocNone) };
    fin = XCreateWindow(d, radice, ox, oy, larg, alt, 0, prof, InputOutput, vis, CWBackPixel | CWBorderPixel | CWColormap | CWEventMask, &at);
    Atom tipo = A("_NET_WM_WINDOW_TYPE_DESKTOP");
    Atom st[] = { A("_NET_WM_STATE_BELOW"), A("_NET_WM_STATE_STICKY"), A("_NET_WM_STATE_SKIP_TASKBAR"), A("_NET_WM_STATE_SKIP_PAGER") };
    XChangeProperty(d, fin, A("_NET_WM_WINDOW_TYPE"), XA_ATOM, 32, PropModeReplace, (unsigned char *)&tipo, 1);
    XChangeProperty(d, fin, A("_NET_WM_STATE"), XA_ATOM, 32, PropModeReplace, (unsigned char *)st, 4);
    long pid = getpid(), tutti = 0xffffffff;
    XChangeProperty(d, fin, A("_NET_WM_PID"), XA_CARDINAL, 32, PropModeReplace, (unsigned char *)&pid, 1);
    XChangeProperty(d, fin, A("_NET_WM_DESKTOP"), XA_CARDINAL, 32, PropModeReplace, (unsigned char *)&tutti, 1);
    XClassHint ch = { "vetro-sfondo", "Vetro-sfondo" };
    XSizeHints sh = { .flags = USPosition | USSize | PMinSize | PMaxSize, .x = ox, .y = oy, .width = larg, .height = alt,
                      .min_width = larg, .min_height = alt, .max_width = 32767, .max_height = 32767 };
    XWMHints wh = { .flags = InputHint, .input = True };
    XSetWMProperties(d, fin, NULL, NULL, NULL, 0, &sh, &wh, &ch);
    XStoreName(d, fin, T("Sfondo", "Wallpaper"));
    XDefineCursor(d, fin, XCreateFontCursor(d, 68 /* XC_left_ptr */));
    gc = XCreateGC(d, fin, 0, NULL);
    XMapWindow(d, fin);
    XLowerWindow(d, fin);
}

static void lancia(const char *cmd)
{
    if (!*cmd || !strcmp(cmd, "nessuno")) return;
    if (fork() == 0) { close(ConnectionNumber(d)); setsid(); signal(SIGCHLD, SIG_DFL); execl("/bin/sh", "sh", "-c", cmd, (char *)NULL); _exit(127); }
}

/* ---------- piu monitor ---------- */
typedef struct { char nome[64]; int x, y, l, a; } Schermo;
#define MAX_SCHERMI 16
static int schermi(Schermo *s, int unico)      /* il principale per primo; quelli che mostrano la stessa cosa contano una volta */
{
    Window r; int x, y, n = 0, k = 0; unsigned l = 1, a = 1, b, p; XGetGeometry(d, radice, &r, &x, &y, &l, &a, &b, &p);
    XRRMonitorInfo *m = unico ? NULL : XRRGetMonitors(d, radice, True, &n);
    for (int giro = 1; giro >= 0; giro--) for (int i = 0; m && i < n && k < MAX_SCHERMI; i++) {
        int doppio = m[i].width < 1 || m[i].height < 1;
        if (!!m[i].primary != giro) continue;
        for (int j = 0; j < k; j++) doppio |= m[i].x >= s[j].x && m[i].y >= s[j].y && m[i].x + m[i].width <= s[j].x + s[j].l && m[i].y + m[i].height <= s[j].y + s[j].a;
        if (doppio) continue;
        char *q = XGetAtomName(d, m[i].name); snprintf(s[k].nome, sizeof s[k].nome, "%s", q ? q : ""); if (q) XFree(q);
        s[k].x = m[i].x; s[k].y = m[i].y; s[k].l = m[i].width; s[k++].a = m[i].height;
    }
    if (m) XRRFreeMonitors(m);
    if (!k) { s[0] = (Schermo){ "", 0, 0, (int)l, (int)a }; k = 1; }
    return k;
}
/* Trova il proprio monitor: -1 se non c'e piu, 1 se e cambiato, 0 se e come prima */
static void ascolta(void);
static int trova_schermo(void)
{
    Schermo s[MAX_SCHERMI]; n_schermi = schermi(s, cfg.monitor == UNICO); if (mio >= n_schermi) return -1;
    if (strcmp(mio_nome, s[mio].nome)) { snprintf(mio_nome, sizeof mio_nome, "%s", s[mio].nome); leggi_conf(); ascolta(); imponi(); }
    const Schermo *q = &s[mio]; if (q->x == ox && q->y == oy && q->l == larg && q->a == alt) return 0;
    ox = q->x; oy = q->y; larg = q->l; alt = q->a;
    return 1;
}
static void avvia_altri(void)
{
    static pid_t pid[MAX_SCHERMI]; char k[8];
    for (int i = 1; !mio && i < n_schermi; i++) {
        if (pid[i] > 0 && kill(pid[i], 0) == 0) continue;
        snprintf(k, sizeof k, "%d", i); pid_t io = getpid();
        if ((pid[i] = fork()) == 0) { close(ConnectionNumber(d)); prctl(PR_SET_PDEATHSIG, SIGTERM); if (getppid() != io) _exit(0); execl("/proc/self/exe", "vetro-sfondo", "--monitor", k, (char *)NULL); _exit(127); }
    }
}
/* Con lo stesso sfondo ovunque il cambio automatico lo decide il capofila */
/* La schermata di accesso mostra lo stesso sfondo: glielo si lascia nella cartella che LightDM
 * da a ogni utente, leggibile solo da lui e dalla schermata. Niente sudo. */
static void condividi(void)
{
    static char prima[512]; char t[512], a[PATH_MAX], b[PATH_MAX + 8]; const char *g = getenv("XDG_GREETER_DATA_DIR"); if (mio || !g || !*g) return;
    int n = snprintf(t, sizeof t, "[sfondo]\nstile=%s\nferma=%s\nvelocita=%.2f\nintensita=%.2f\nfondo=#%06x\n", SCENE[cfg.stile].nome, cfg.ferma ? "si" : "no", cfg.velocita, cfg.intensita, cfg.fondo & 0xffffff);
    for (int i = 0; i < N_ALONI && n < (int)sizeof t; i++) n += snprintf(t + n, sizeof t - n, "colore%d=#%06x\n", i + 1, cfg.col[i] & 0xffffff);
    if (n >= (int)sizeof t || !strcmp(t, prima)) return;
    snprintf(a, sizeof a, "%s/vetro-sfondo.ini", g); snprintf(b, sizeof b, "%s.nuovo", a); FILE *f = fopen(b, "w"); if (!f) return;
    fputs(t, f); fchmod(fileno(f), 0644); if (fclose(f) || rename(b, a)) unlink(b); else strcpy(prima, t);
}
static void annuncia(void) { static long detto = -1; long v = cfg.stile; if (mio || v == detto) return; detto = v; condividi(); XChangeProperty(d, radice, A("_VETRO_SCENA"), XA_CARDINAL, 32, PropModeReplace, (unsigned char *)&v, 1); }
static void guarda_vt(void) { Atom t; int f; unsigned long n, r; unsigned char *p = NULL; senza_vt = 0; if (XGetWindowProperty(d, radice, A("XFree86_has_VT"), 0, 1, False, AnyPropertyType, &t, &f, &n, &r, &p) == Success && p) { if (n && f == 32) senza_vt = !*(long *)p; XFree(p); } }
static void ascolta(void)
{
    Atom t; int f; unsigned long n, r; unsigned char *p = NULL; if (!mio || cfg.monitor != UGUALI || cfg.alterna <= 0) return;
    if (XGetWindowProperty(d, radice, A("_VETRO_SCENA"), 0, 1, False, XA_CARDINAL, &t, &f, &n, &r, &p) || !p) return;
    long v = n ? *(long *)p : -1; XFree(p); if (v >= 0 && v < N_SCENE) cfg.stile = (int)v;
}

/* Senza schermo: vetro-sfondo --misura [scena], --anteprima SCENA FILE.ppm */
static void a_vuoto(int l, int a) { larg = l; alt = a; vista = malloc((size_t)l * a * 4); if (!vista || !prepara()) exit(1); }
static void misura(const char *quale)
{
    a_vuoto(1920, 1080);
    for (int i = 0; i < N_SCENE; i++) {
        if (quale && strcmp(quale, SCENE[i].nome)) continue;
        cfg.stile = i; memcpy(dose, SCENE[i].dosi, sizeof dose); clock_t c = clock(); dipingi(); disegna(40, .016, 1); double av = (clock() - c) * 1000. / CLOCKS_PER_SEC; int k = 120; long px = 0; c = clock();
        for (int j = 0; j < k; j++) { disegna(40 + j / 60., 1 / 60., 0); for (int q = 0; q < tw * th; q++) px += segni[q] || prima_segni[q] || mossi[q]; }
        printf(T("%-14s avvio %4.0f ms   fotogramma %.2f ms   si muove il %2ld%% dello schermo\n", "%-14s startup %4.0f ms   frame %.2f ms   %2ld%% of the screen moves\n"), SCENE[i].nome, av, (clock() - c) * 1000. / CLOCKS_PER_SEC / k, px * 100 / k / (tw * th));
    }
}
static int anteprima(const char *nome, const char *file, int l, int a, int k)
{
    int i = cerca_scena(nome); FILE *f; if (i < 0) return 1;
    a_vuoto(l * k, a * k); cfg.stile = i; memcpy(dose, SCENE[i].dosi, sizeof dose); dipingi(); disegna(40, .03, 1);
    for (int j = 1; j < 40; j++) disegna(40 + j * .03, .03, 0);
    disegna(41.2, .03, 1);
    if (!(f = fopen(file, "wb"))) return 1;
    fprintf(f, "P6\n%d %d\n255\n", l, a);
    for (int y = 0; y < a; y++) for (int x = 0; x < l; x++) for (int s = 16; s >= 0; s -= 8) { int v = 0; for (int q = 0; q < k * k; q++) v += vista[(size_t)(y * k + q / k) * larg + x * k + q % k] >> s & 255; fputc(v / (k * k), f); }
    return fclose(f) != 0;
}

int main(int argc, char **argv)
{
    const char *x = getenv("XDG_CONFIG_HOME"), *h = getenv("HOME");
    if (x && *x) snprintf(dir_conf, sizeof dir_conf, "%s/vetro", x);
    else snprintf(dir_conf, sizeof dir_conf, "%s/.config/vetro", h ? h : "");
    snprintf(file_conf, sizeof file_conf, "%.*s/sfondo.ini", PATH_MAX - 16, dir_conf);

#ifdef __GLIBC__
    mallopt(M_MMAP_THRESHOLD, 1 << 20);      /* le tele tornano subito al sistema */
#endif
    leggi_conf();
    if (argc > 1 && (!strcmp(argv[1], "--help") || !strcmp(argv[1], "-h"))) {
        puts(T("Uso: vetro-sfondo [--elenco | --misura [SCENA] | --schermi | --anteprima SCENA FILE.ppm [L A]]\nSenza argomenti disegna lo sfondo scelto in ~/.config/vetro/sfondo.ini",
               "Usage: vetro-sfondo [--elenco (list) | --misura [SCENE] (measure) | --schermi (monitors) | --anteprima SCENE FILE.ppm [W H] (picture)]\nWithout arguments it draws the wallpaper chosen in ~/.config/vetro/sfondo.ini")); return 0;
    }
    if (argc > 1 && !strcmp(argv[1], "--misura")) { misura(argc > 2 ? argv[2] : NULL); return 0; }
    if (argc > 1 && !strcmp(argv[1], "--elenco")) { for (int i = 0; i < N_SCENE; i++) printf("%s|%s|%s\n", SCENE[i].nome, TD(SCENE[i].titolo), TD(SCENE[i].gruppo)); return 0; }
    if (argc > 3 && !strcmp(argv[1], "--anteprima")) return anteprima(argv[2], argv[3], argc > 4 ? atoi(argv[4]) : 320, argc > 5 ? atoi(argv[5]) : 180, argc > 6 ? atoi(argv[6]) : 3);

    if (argc > 2 && !strcmp(argv[1], "--monitor")) { mio = atoi(argv[2]); prctl(PR_SET_NAME, "vetro-sfondo"); if (mio < 1 || mio >= MAX_SCHERMI) return 1; }
    if (!(d = XOpenDisplay(NULL))) { fputs(T("Schermo X non disponibile\n", "X display not available\n"), stderr); return 1; }
    XSetErrorHandler(errore_x); srand((unsigned)time(NULL) ^ (unsigned)getpid() << 8);
    signal(SIGCHLD, SIG_IGN); signal(SIGTERM, segnale); signal(SIGINT, segnale);
    sch = DefaultScreen(d); radice = RootWindow(d, sch);
    if (argc > 1 && !strcmp(argv[1], "--schermi")) { Schermo s[MAX_SCHERMI]; int n = schermi(s, 0); for (int i = 0; i < n; i++) printf("%s|%d|%d\n", s[i].nome, s[i].l, s[i].a); return 0; }
    leggi_profilo(); imponi();
    if (trova_schermo() < 0) return 0;
    if (!crea_img()) { fputs(T("Serve uno schermo a 24/32 bit\n", "A 24/32 bit display is required\n"), stderr); return 1; }

    char nome[48]; snprintf(nome, sizeof nome, mio ? "_VETRO_SFONDO_S%d_%d" : "_VETRO_SFONDO_S%d", sch, mio);
    for (int i = 0; mio && i < 20 && XGetSelectionOwner(d, A(nome)) != None; i++) usleep(100000);      /* il capofila e ripartito: quello di prima sta uscendo */
    if (XGetSelectionOwner(d, A(nome)) != None) { fputs(T("vetro-sfondo è già attivo\n", "vetro-sfondo is already running\n"), stderr); return 0; }
    crea_finestra();
    XSetSelectionOwner(d, A(nome), fin, CurrentTime);
    XSelectInput(d, radice, SubstructureNotifyMask | StructureNotifyMask | PropertyChangeMask);

    int rr, rr_err, ha_rr = XRRQueryExtension(d, &rr, &rr_err), rivedi = 0;
    if (ha_rr) XRRSelectInput(d, radice, RRScreenChangeNotifyMask | RRCrtcChangeNotifyMask | RROutputChangeNotifyMask);
    guarda_vt(); ascolta(); annuncia(); avvia_altri();

    int ino = inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
    inotify_add_watch(ino, dir_conf, IN_CLOSE_WRITE | IN_MOVED_TO);
    struct pollfd pf[2] = { { .fd = ConnectionNumber(d), .events = POLLIN }, { .fd = ino, .events = POLLIN } };

    memcpy(dose, SCENE[cfg.stile].dosi, sizeof dose); dipingi(); annuncia_tinta();
    double costo = 0, t = 40, cambio = ora(), prima = ora(), prossimo = prima, controllo = 0, visto_dpms = 0;
    int conta = getenv("VETRO_FPS") != NULL, fermo = 0, spento = 0, ricontrolla = 1, ridisegna = 1;
    while (!finito) {
        int sporco = 0;
        while (XPending(d)) {
            XEvent e; XNextEvent(d, &e);
            if (e.type == Expose) { if (!ridisegna) { manda(e.xexpose.x, e.xexpose.y, e.xexpose.width, e.xexpose.height); sporco = 1; } }      /* X ha svuotato la finestra (blocco schermo, cambio di terminale): disegna() manda solo cio che si muove, il resto resterebbe vuoto */
            else if (e.type == ButtonPress && e.xbutton.button == 3) lancia(cfg.menu);
            else if (e.type == ConfigureNotify && e.xconfigure.window == radice) {
                rivedi = ricontrolla = 1;
            } else if (ha_rr && (e.type == rr + RRScreenChangeNotify || e.type == rr + RRNotify)) { XRRUpdateConfiguration(&e); rivedi = 1; }
            else if (e.type == PropertyNotify && e.xproperty.window == radice) {
                if (e.xproperty.atom == A("XFree86_has_VT")) { int era = senza_vt; guarda_vt(); if (era && !senza_vt) ridisegna = 1; }
                if (mio && e.xproperty.atom == A("_VETRO_SCENA")) { int da = cfg.stile; ascolta(); if (da != cfg.stile) { cambia_scena(da); ridisegna = 1; } }
                else if (e.xproperty.atom == A("_VETRO_PROFILO") || e.xproperty.atom == A("_VETRO_SCENA_VOLUTA")) { int da = cfg.stile; int era = imposta_scena; leggi_profilo(); if (era >= 0 && imposta_scena < 0) riparti = 1; leggi_conf(); ascolta(); imponi(); if (da != cfg.stile) cambio = ora(); cambia_scena(da); annuncia_tinta(); ridisegna = ricontrolla = 1; }
            } else if (e.type == MapNotify || e.type == UnmapNotify || e.type == ConfigureNotify || e.type == DestroyNotify)
                ricontrolla = 1;
        }
        if (sporco) XSync(d, False);
        char buf[4096] __attribute__((aligned(8))); ssize_t n;
        while ((n = read(ino, buf, sizeof buf)) > 0)
            for (char *p = buf; p < buf + n; p += sizeof(struct inotify_event) + ((struct inotify_event *)p)->len)
                if (((struct inotify_event *)p)->len && !strcmp(((struct inotify_event *)p)->name, "sfondo.ini")) { int da = cfg.stile; leggi_conf(); ascolta(); imponi(); if (da != cfg.stile) cambio = ora(); cambia_scena(da); annuncia_tinta(); condividi(); ridisegna = ricontrolla = rivedi = 1; }
        if (rivedi) {
            int da = cfg.stile, c = trova_schermo(); rivedi = 0; if (c < 0) break;
            if (c) {
                XSizeHints sh = { .flags = PMinSize | PMaxSize, .min_width = larg, .min_height = alt, .max_width = 32767, .max_height = 32767 };
                XSetWMNormalHints(d, fin, &sh); XMoveResizeWindow(d, fin, ox, oy, larg, alt);
                if (!crea_img()) return 1;
                dipingi();
            } else if (da != cfg.stile) cambia_scena(da);
            ridisegna = ricontrolla = 1; avvia_altri();
        }

        double adesso = ora();
        if (ricontrolla && adesso - controllo >= .25) { fermo = coperto(); controllo = adesso; ricontrolla = 0; }
        if (adesso - visto_dpms >= 3) { spento = schermo_spento(); visto_dpms = adesso; avvia_altri(); }

        int guida = mio ? 0 : n_schermi > 1 && cfg.monitor == UGUALI, segue = mio && cfg.monitor == UGUALI;      /* il capofila cambia sfondo anche se il suo schermo e coperto */
        if (cfg.alterna > 0 && !cfg.ferma && !spento && !segue && (guida || !fermo) && adesso - cambio > cfg.alterna * 60) { prossima_scena(); annuncia_tinta(); cambio = adesso; ridisegna = 1; }
        annuncia();
        int anima = !fermo && !spento && !cfg.ferma && !senza_vt;
        if (ridisegna || (anima && adesso >= prossimo)) {
            double dt = adesso - prima;
            if (dt > .5) dt = .5;              /* dopo una pausa riprende senza salti */
            t += dt * cfg.velocita; prima = adesso;
            for (int i = 0; i < N_STRATI; i++) dose[i] = !anima ? SCENE[cfg.stile].dosi[i] : dose[i] + (SCENE[cfg.stile].dosi[i] - dose[i]) * (float)(1 - exp(-dt * 1.6));
            if (sfuma > 0) { sfuma = !anima ? 0 : sfuma - (float)dt / 1.1f; if (sfuma <= 0) { sfuma = 0; free(vecchio); vecchio = NULL; ridisegna = 1; } }
            disegna(t, dt * cfg.velocita, ridisegna);
            if (sfuma <= 0) costo += (ora() - adesso - costo) * .05;      /* la dissolvenza pesa, ma dura un secondo */
            if (conta) { static int nf; static double da; nf++; if (adesso - da >= 2) { if (da) fprintf(stderr, "%.1f fps, %.1f ms\n", nf / (adesso - da), costo * 1000); nf = 0; da = adesso; } }
            ridisegna = 0;
            double passo = 1. / cfg.fps; if (passo < costo / .6) passo = costo / .6;      /* se il computer non ce la fa, rallenta da solo */
            prossimo += passo;
            if (prossimo < adesso) prossimo = adesso + passo;
        }
        int attesa = -1;
        if (anima) { attesa = (int)((prossimo - ora()) * 1000) + 1; if (attesa < 0) attesa = 0; }      /* mai negativa: -1 e "per sempre" */
        else if (spento && !fermo && !cfg.ferma && !senza_vt) attesa = 3000;
        else if (guida && cfg.alterna > 0 && !cfg.ferma) attesa = 5000;
        if (ricontrolla && (attesa < 0 || attesa > 250)) attesa = 250;
        XFlush(d);
        if (!XPending(d)) poll(pf, 2, attesa);
    }
    libera_img();
    XCloseDisplay(d);
    return 0;
}
