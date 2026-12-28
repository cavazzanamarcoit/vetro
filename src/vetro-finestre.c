/* SPDX-License-Identifier: GPL-3.0-only */
/* vetro-finestre: affianca la finestra attiva a meta, quarti o terzi, con gap.
 * Solo Xlib: parte, sposta, esce. L'unico processo residente e "angoli", che
 * arrotonda le finestre, le aggancia ai bordi e applica le regole (vetro-vive.h):
 * si sveglia solo quando una di loro cambia. */
#include "vetro-lingua.h"
#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/extensions/Xrandr.h>
#include <X11/extensions/shape.h>
#include <math.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/inotify.h>
#include <time.h>
#include <unistd.h>

typedef struct { int x, y, w, h; } Rett;
static double adesso(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000. + t.tv_nsec / 1e6; }
typedef struct { const char *nome; double x0, x1, y0, y1; const char *cosa; } Zona;

#define T1 (1.0 / 3)
#define T2 (2.0 / 3)
static const Zona zone[] = {
    { "sinistra",          0, .5, 0, 1, D("metà sinistra", "left half") },
    { "destra",            .5, 1, 0, 1, D("metà destra", "right half") },
    { "sopra",             0, 1, 0, .5, D("metà superiore", "top half") },
    { "sotto",             0, 1, .5, 1, D("metà inferiore", "bottom half") },
    { "alto-sinistra",     0, .5, 0, .5, D("angolo", "quarter") },
    { "alto-destra",       .5, 1, 0, .5, D("angolo", "quarter") },
    { "basso-sinistra",    0, .5, .5, 1, D("angolo", "quarter") },
    { "basso-destra",      .5, 1, .5, 1, D("angolo", "quarter") },
    { "terzo-sinistra",    0, T1, 0, 1, D("terzo sinistro", "left third") },
    { "terzo-centro",      T1, T2, 0, 1, D("terzo centrale", "center third") },
    { "terzo-destra",      T2, 1, 0, 1, D("terzo destro", "right third") },
    { "due-terzi-sinistra", 0, T2, 0, 1, D("due terzi a sinistra", "left two thirds") },
    { "due-terzi-destra",  T1, 1, 0, 1, D("due terzi a destra", "right two thirds") },
    { "piena",             0, 1, 0, 1, D("tutto lo spazio, con i gap", "full area, with gaps") },
    { "centro",            .2, .8, .1, .9, D("al centro, sospesa", "centered, floating") },
};
#define N_ZONE (sizeof zone / sizeof *zone)

static Display *d;
static Window radice;
static int gap = 8, margine = -1, raggio = 12, in_percento;
static int aggancio = 1, vicine = 1, attesa_angoli, gesti = 1, dita = 3, tasti_misura, mai_chiudere;
static char azione_angolo[4][24], azione_gesto[2][24];      /* gesti: verso l'alto, verso il basso */
static double bordo_pc[4];      /* margini di XFCE in percentuale: sopra, sotto, sinistra, destra */

static Atom A(const char *n) { return XInternAtom(d, n, False); }
static int zitto(Display *x, XErrorEvent *e) { (void)x; (void)e; return 0; }

static long *leggi(Window w, const char *nome, unsigned long *n)
{
    Atom t; int f; unsigned long r; unsigned char *p = NULL;
    *n = 0;
    if (XGetWindowProperty(d, w, A(nome), 0, 4096, False, AnyPropertyType, &t, &f, n, &r, &p) != Success)
        return NULL;
    if (f != 32 || !*n) { if (p) XFree(p); *n = 0; return NULL; }
    return (long *)p;
}

static int ha_atomo(Window w, const char *prop, const char *valore)
{
    unsigned long n; long *p = leggi(w, prop, &n); int si = 0; Atom v = A(valore);
    for (unsigned long i = 0; i < n; i++) si |= (Atom)p[i] == v;
    if (p) XFree(p);
    return si;
}

static void messaggio(Window w, const char *tipo, long a, long b, long c, long e, long f)
{
    XEvent ev = { 0 };
    ev.xclient.type = ClientMessage; ev.xclient.window = w; ev.xclient.message_type = A(tipo);
    ev.xclient.format = 32;
    ev.xclient.data.l[0] = a; ev.xclient.data.l[1] = b; ev.xclient.data.l[2] = c;
    ev.xclient.data.l[3] = e; ev.xclient.data.l[4] = f;
    XSendEvent(d, radice, False, SubstructureNotifyMask | SubstructureRedirectMask, &ev);
}

static Rett geometria(Window w)   /* area visibile, in coordinate assolute */
{
    XWindowAttributes a; Window c; Rett r = { 0, 0, 1, 1 };
    if (!XGetWindowAttributes(d, w, &a)) return r;
    XTranslateCoordinates(d, w, radice, 0, 0, &r.x, &r.y, &c);
    r.w = a.width; r.h = a.height;
    return r;
}

/* I margini scelti in XFCE, dai bordi dell'intero schermo: sopra, sotto, sinistra, destra.
 * _NET_WORKAREA non li comprende e il file si aggiorna in ritardo: si chiedono a xfconf. */
static void margini_xfce(int m[4])
{
    static const char *const n[4] = { "margin_top %d", "margin_bottom %d", "margin_left %d", "margin_right %d" };
    static int ora[4]; static double letti;      /* chi resta attivo non lo richiede a ogni passo */
    if (letti && adesso() - letti < 1500) { memcpy(m, ora, sizeof ora); return; }
    char r[300]; FILE *f = popen("xfconf-query -c xfwm4 -lv 2>/dev/null", "r");
    while (f && fgets(r, sizeof r, f)) { char *v = strstr(r, "/general/margin_"); for (int i = 0; v && i < 4; i++) sscanf(v + 9, n[i], &m[i]); }
    if (f) pclose(f);
    memcpy(ora, m, sizeof ora); letti = adesso();
}

/* Monitor che contiene quel punto (di solito il centro della finestra), meno pannelli e dock */
static Rett area_di(int cx, int cy)
{
    Rett m = { 0, 0, DisplayWidth(d, DefaultScreen(d)), DisplayHeight(d, DefaultScreen(d)) };
    int LS = m.w, HS = m.h, n;
    XRRMonitorInfo *mi = XRRGetMonitors(d, radice, True, &n);
    for (int i = 0; mi && i < n; i++)
        if ((i == 0) || (cx >= mi[i].x && cx < mi[i].x + mi[i].width && cy >= mi[i].y && cy < mi[i].y + mi[i].height))
            m = (Rett){ mi[i].x, mi[i].y, mi[i].width, mi[i].height };
    if (mi) XRRFreeMonitors(mi);
    int b[4] = { 0 }; margini_xfce(b);
    for (int i = 0; i < 4; i++) if (b[i] < 0 || b[i] > (i < 2 ? HS : LS) * .45) b[i] = 0;

    int x0 = m.x, y0 = m.y, x1 = m.x + m.w, y1 = m.y + m.h;
    if (b[0] > y0 && b[0] < y1) y0 = b[0];      /* come fa XFCE: fra margine e pannello vale il piu grande */
    if (HS - b[1] < y1 && HS - b[1] > y0) y1 = HS - b[1];
    if (b[2] > x0 && b[2] < x1) x0 = b[2];
    if (LS - b[3] < x1 && LS - b[3] > x0) x1 = LS - b[3];
    unsigned long nc, ns; long *cl = leggi(radice, "_NET_CLIENT_LIST", &nc);
    for (unsigned long i = 0; i < nc; i++) {
        long *s = leggi(cl[i], "_NET_WM_STRUT_PARTIAL", &ns);
        if (s && ns >= 12) {
#define SI(a, b, p, q) ((a) < (q) && (b) >= (p))
            if (s[0] && SI(s[4], s[5], m.y, m.y + m.h) && s[0] > x0 && s[0] < x1) x0 = s[0];
            if (s[1] && SI(s[6], s[7], m.y, m.y + m.h) && LS - s[1] < x1 && LS - s[1] > x0) x1 = LS - s[1];
            if (s[2] && SI(s[8], s[9], m.x, m.x + m.w) && s[2] > y0 && s[2] < y1) y0 = s[2];
            if (s[3] && SI(s[10], s[11], m.x, m.x + m.w) && HS - s[3] < y1 && HS - s[3] > y0) y1 = HS - s[3];
        }
        if (s) XFree(s);
    }
    if (cl) XFree(cl);
    return (Rett){ x0, y0, x1 - x0, y1 - y0 };
}
static Rett area_utile(Window w) { Rett f = geometria(w); return area_di(f.x + f.w / 2, f.y + f.h / 2); }
static Rett zona_in(Rett a, const Zona *z)
{
    int e = margine - gap;   /* margine esterno indipendente dal gap interno */
    a.x += e; a.y += e; a.w -= 2 * e; a.h -= 2 * e;
    double W = a.w - gap, H = a.h - gap;
    int x0 = (int)(z->x0 * W + .5), x1 = (int)(z->x1 * W + .5), y0 = (int)(z->y0 * H + .5), y1 = (int)(z->y1 * H + .5);
    return (Rett){ a.x + gap + x0, a.y + gap + y0, x1 - x0 - gap, y1 - y0 - gap };
}

static void sposta(Window w, Rett r)
{
    unsigned long n;
    long bordo[4] = { 0 }, ombra[4] = { 0 }, *p;
    if (ha_atomo(w, "_NET_WM_STATE", "_NET_WM_STATE_FULLSCREEN"))
        messaggio(w, "_NET_WM_STATE", 0, A("_NET_WM_STATE_FULLSCREEN"), 0, 2, 0);
    messaggio(w, "_NET_WM_STATE", 0, A("_NET_WM_STATE_MAXIMIZED_VERT"), A("_NET_WM_STATE_MAXIMIZED_HORZ"), 2, 0);
    XSync(d, False);
    if ((p = leggi(w, "_NET_FRAME_EXTENTS", &n))) { if (n >= 4) memcpy(bordo, p, sizeof bordo); XFree(p); }
    if ((p = leggi(w, "_GTK_FRAME_EXTENTS", &n))) { if (n >= 4) memcpy(ombra, p, sizeof ombra); XFree(p); }

    /* I terminali crescono a scatti di un carattere e lascerebbero gap irregolari */
    XSizeHints h; long dato; int scatti = 0;
    if (XGetWMNormalHints(d, w, &h, &dato) && (h.flags & PResizeInc)) {
        scatti = 1;
        h.flags &= ~(PResizeInc | PBaseSize);
        XSetWMNormalHints(d, w, &h);
        XSync(d, False);
    }
    r.x -= ombra[0]; r.y -= ombra[2];
    r.w += ombra[0] + ombra[1] - bordo[0] - bordo[1];
    r.h += ombra[2] + ombra[3] - bordo[2] - bordo[3];
    if (r.w < 50) r.w = 50;
    if (r.h < 50) r.h = 50;
    messaggio(w, "_NET_MOVERESIZE_WINDOW", NorthWestGravity | 0xf << 8 | 2 << 12, r.x, r.y, r.w, r.h);
    XSync(d, False);
    /* alcuni terminali rimettono subito i loro scatti: si riprova */
    for (int giro = 0; scatti && giro < 4; giro++) {
        usleep(50000);
        XWindowAttributes a;
        if (!XGetWindowAttributes(d, w, &a) || (a.width == r.w && a.height == r.h)) break;
        if (XGetWMNormalHints(d, w, &h, &dato)) {
            h.flags &= ~(PResizeInc | PBaseSize);
            XSetWMNormalHints(d, w, &h);
            XSync(d, False);
            usleep(20000);
            messaggio(w, "_NET_MOVERESIZE_WINDOW", NorthWestGravity | 0xf << 8 | 2 << 12, r.x, r.y, r.w, r.h);
            XSync(d, False);
        }
    }
}

static void affianca(Window w, const Zona *z)
{
    unsigned long n; long *p = leggi(w, "_VETRO_PRIMA", &n);
    if (p) XFree(p);
    else {   /* ricorda dov'era, per "libera" */
        if (ha_atomo(w, "_NET_WM_STATE", "_NET_WM_STATE_MAXIMIZED_VERT") || ha_atomo(w, "_NET_WM_STATE", "_NET_WM_STATE_MAXIMIZED_HORZ")) {      /* la misura vera e quella di prima */
            messaggio(w, "_NET_WM_STATE", 0, A("_NET_WM_STATE_MAXIMIZED_VERT"), A("_NET_WM_STATE_MAXIMIZED_HORZ"), 2, 0); XSync(d, False); usleep(40000);
        }
        Rett g = geometria(w); long b[4] = { 0 }, *q; unsigned long m; if ((q = leggi(w, "_NET_FRAME_EXTENTS", &m))) { if (m >= 4) memcpy(b, q, sizeof b); XFree(q); }
        long v[4] = { g.x - b[0], g.y - b[2], g.w + b[0] + b[1], g.h + b[2] + b[3] };      /* cornice compresa, come vuole "sposta" */
        XChangeProperty(d, w, A("_VETRO_PRIMA"), XA_CARDINAL, 32, PropModeReplace, (unsigned char *)v, 4);
    }
    sposta(w, zona_in(area_utile(w), z));
}

static void libera(Window w)
{
    unsigned long n; long *p = leggi(w, "_VETRO_PRIMA", &n);
    if (p && n >= 4) {
        long ombra[4] = { 0 }, *q; unsigned long m;
        if ((q = leggi(w, "_GTK_FRAME_EXTENTS", &m))) { if (m >= 4) memcpy(ombra, q, sizeof ombra); XFree(q); }
        sposta(w, (Rett){ p[0] + ombra[0], p[1] + ombra[2], p[2] - ombra[0] - ombra[1], p[3] - ombra[2] - ombra[3] });
        XDeleteProperty(d, w, A("_VETRO_PRIMA"));
    }
    if (p) XFree(p);
}

static int spostabile(Window w)
{
    XWindowAttributes a;
    return XGetWindowAttributes(d, w, &a) && a.map_state == IsViewable
        && !ha_atomo(w, "_NET_WM_WINDOW_TYPE", "_NET_WM_WINDOW_TYPE_DESKTOP")
        && !ha_atomo(w, "_NET_WM_WINDOW_TYPE", "_NET_WM_WINDOW_TYPE_DOCK")
        && !ha_atomo(w, "_NET_WM_STATE", "_NET_WM_STATE_SKIP_TASKBAR");
}

static const Zona *cerca(const char *n)
{
    for (size_t i = 0; i < N_ZONE; i++) if (!strcmp(zone[i].nome, n)) return &zone[i];
    return NULL;
}

/* Ordina le tre finestre piu recenti in sinistra, centro, destra */
static void in_tre(void)
{
    static const char *nomi[] = { "terzo-sinistra", "terzo-centro", "terzo-destra" };
    unsigned long n; long *cl = leggi(radice, "_NET_CLIENT_LIST_STACKING", &n);
    Window s[3]; int k = 0;
    for (long i = (long)n - 1; i >= 0 && k < 3; i--) if (spostabile(cl[i])) s[k++] = cl[i];
    for (int i = 0; i < k; i++)       /* mantiene l'ordine da sinistra a destra */
        for (int j = i + 1; j < k; j++)
            if (geometria(s[j]).x < geometria(s[i]).x) { Window t = s[i]; s[i] = s[j]; s[j] = t; }
    if (k == 2) { affianca(s[0], cerca("sinistra")); affianca(s[1], cerca("destra")); }
    else for (int i = 0; i < k; i++) affianca(s[i], cerca(k == 1 ? "piena" : nomi[i]));
    if (cl) XFree(cl);
}

static char cart[480];
static int evidenzia, spessore;
static void configurazione(void)
{
    evidenzia = 1; spessore = 2;
    static const char *const lati[4] = { " bordo_sopra = %lf", " bordo_sotto = %lf", " bordo_sinistra = %lf", " bordo_destra = %lf" };
    static const char *const NA[6] = { " angolo_alto_sinistra = %23[a-z0-9-]", " angolo_alto_destra = %23[a-z0-9-]", " angolo_basso_sinistra = %23[a-z0-9-]", " angolo_basso_destra = %23[a-z0-9-]", " gesto_su = %23[a-z0-9-]", " gesto_giu = %23[a-z0-9-]" };
    aggancio = vicine = gesti = 1; attesa_angoli = tasti_misura = mai_chiudere = 0; dita = 3; memset(azione_angolo, 0, sizeof azione_angolo); strcpy(azione_gesto[0], "panoramica"); strcpy(azione_gesto[1], "scrivania");
    gap = 8; margine = -1; raggio = 12; in_percento = 0; memset(bordo_pc, 0, sizeof bordo_pc);
    char p[512], r[128]; const char *c = getenv("XDG_CONFIG_HOME"), *h = getenv("HOME");
    if (c && *c) snprintf(cart, sizeof cart, "%s/vetro", c);
    else snprintf(cart, sizeof cart, "%s/.config/vetro", h ? h : "");
    snprintf(p, sizeof p, "%s/finestre.ini", cart);
    FILE *f = fopen(p, "r");
    while (f && fgets(r, sizeof r, f)) { sscanf(r, " gap = %d", &gap); sscanf(r, " margine = %d", &margine); sscanf(r, " raggio = %d", &raggio); if (strstr(r, "bordo_unita") && strstr(r, "percento")) in_percento = 1; for (int i = 0; i < 4; i++) sscanf(r, lati[i], &bordo_pc[i]);
        char no[4]; if (sscanf(r, " aggancio = %3s", no) == 1) aggancio = strcmp(no, "no") != 0;
        if (sscanf(r, " vicine = %3s", no) == 1) vicine = strcmp(no, "no") != 0;
        char ev[8]; if (sscanf(r, " evidenzia = %7s", ev) == 1) evidenzia = !strcmp(ev, "mai") ? 0 : !strcmp(ev, "lampo") ? 2 : 1;
        sscanf(r, " evidenzia_spessore = %d", &spessore);
        if (sscanf(r, " mai_chiudere = %3s", no) == 1) mai_chiudere = strcmp(no, "no") != 0;
        if (sscanf(r, " tasti_misura = %3s", no) == 1) tasti_misura = strcmp(no, "no") != 0;
        if (sscanf(r, " gesti = %3s", no) == 1) gesti = strcmp(no, "no") != 0;
        sscanf(r, " angoli_attesa = %d", &attesa_angoli); sscanf(r, " dita = %d", &dita); for (int i = 0; i < 6; i++) sscanf(r, NA[i], i < 4 ? azione_angolo[i] : azione_gesto[i - 4]); }
    if (f) fclose(f);
    if (gap < 0 || gap > 200) gap = 8;
    if (raggio < 0 || raggio > 60) raggio = 12;
    if (spessore < 1 || spessore > 8) spessore = 2;
    if (margine < 0 || margine > 400) margine = gap;
}

#include "vetro-vive.h"
#include "vetro-contorno.h"

/* ---------- lo stesso tasto premuto di nuovo: meta, un terzo, due terzi ---------- */
static const char *const GIRI[][5] = { { "gira-sinistra", "sinistra", "terzo-sinistra", "due-terzi-sinistra" }, { "gira-destra", "destra", "terzo-destra", "due-terzi-destra" }, { "gira-centro", "centro", "terzo-centro" } };
static const Zona *prossima(Window w, const char *cmd)
{
    const char *const *g = NULL; for (size_t i = 0; i < sizeof GIRI / sizeof *GIRI; i++) if (!strcmp(cmd, GIRI[i][0])) g = GIRI[i] + 1;
    if (!g) return NULL;
    annota(); Nota *q = NULL; for (int i = 0; i < n_note; i++) if (note[i].w == w) q = &note[i];
    if (!q || q->massima) return cerca(g[0]);
    Rett a = area_utile(w); int ora = -1, meglio = 1 << 30;
    for (int i = 0; g[i]; i++) {      /* dov'e adesso: la zona a cui somiglia di piu. Chi non puo stringersi tanto resta piu largo */
        Rett z = zona_in(a, cerca(g[i])); int l = z.w < q->minl ? q->minl : z.w, h = z.h < q->mina ? q->mina : z.h, s = abs(q->r.x - z.x) + abs(q->r.y - z.y) + abs(q->r.w - l) + abs(q->r.h - h);
        if (abs(q->r.x - z.x) <= 12 && abs(q->r.y - z.y) <= 12 && abs(q->r.w - l) <= 24 && abs(q->r.h - h) <= 40 && s <= meglio) { meglio = s; ora = i; }
    }
    return cerca(ora >= 0 && g[ora + 1] ? g[ora + 1] : g[0]);
}
/* Un passo piu larga o piu stretta. Affiancata si muove il lato interno (e le vicine con lui), libera crescono tutti */
static void misura(Window w, int verso)
{
    annota(); Nota *q = NULL; for (int i = 0; i < n_note; i++) if (note[i].w == w) q = &note[i];
    if (!q || (q->massima && verso > 0)) return;
    if (q->massima) { affianca(w, cerca("piena")); XSync(d, False); usleep(60000); annota(); q = NULL; for (int i = 0; i < n_note; i++) if (note[i].w == w) q = &note[i]; if (!q || q->massima) return; }      /* massimizzata: diventa affiancata, e poi si stringe */
    Rett a = area_utile(w), t = zona_in(a, cerca("piena")); int k[4] = { 0 }, px = a.w / 24, py = a.h / 24; tr.n = *q; trova_vicine();
#define SUL(l) (abs(BORDO(q->r, l) - BORDO(t, l)) <= 12)
    int sx = SUL(0), dx = SUL(1), su = SUL(2), giu = SUL(3);
    if (!sx && !dx) { k[0] = -px / 2 * verso; k[1] = px / 2 * verso; } else if (sx && !dx) k[1] = px * verso; else if (dx && !sx) k[0] = -px * verso;
    if (sx && dx) { if (su && giu) { if (verso < 0) { k[0] = px / 2; k[1] = -px / 2; } } else if (su) k[3] = py * verso; else if (giu) k[2] = -py * verso; else { k[2] = -py / 2 * verso; k[3] = py / 2 * verso; } }
    else if (!sx && !dx && !(su && giu)) { if (!su) k[2] = -py / 2 * verso; if (!giu) k[3] = py / 2 * verso; }
    Rett r = q->r;
    for (int l = 0; l < 4; l++) {
        if (!k[l]) continue; k[l] = limita(q, l, k[l]); for (int j = 0; j < tr.n_vic[l]; j++) k[l] = limita(&tr.vic[l][j].n, tr.vic[l][j].verso, k[l]);
        int fine = BORDO(t, l) - BORDO(q->r, l); if (l & 1 ? k[l] > fine && fine >= 0 : k[l] < fine && fine <= 0) k[l] = fine;      /* non oltre lo schermo */
        muovi_bordo(&r, l, k[l]);
    }
    for (int l = 0; l < 4; l++) for (int j = 0; k[l] && j < tr.n_vic[l]; j++) { Rett v = tr.vic[l][j].n.r; muovi_bordo(&v, tr.vic[l][j].verso, k[l]); metti(&tr.vic[l][j].n, v); }
    metti(q, r); XSync(d, False);
    for (int i = 0; i < 12; i++) { Rett g = geometria(w); if (labs(g.w - (r.w + q->ombra[0] + q->ombra[1] - q->bordo[0] - q->bordo[1])) <= 2 && labs(g.h - (r.h + q->ombra[2] + q->ombra[3] - q->bordo[2] - q->bordo[3])) <= 2) break; usleep(5000); }      /* prima del passo dopo le misure devono essere quelle vere */
    XSync(d, False); note_vecchie = 1; note_da = adesso();
}
/* Ctrl+Alt e + o - del tastierino. Di fabbrica X se li tiene (cambiavano risoluzione) e non li da a nessuno:
 * qui perdono quell'azione, e la riprendono se l'opzione si spegne */
static void azione_interna(KeyCode k, KeySym base, KeySym vecchia, int via)
{
    int n; KeySym *s = k ? XGetKeyboardMapping(d, k, 1, &n) : NULL; if (!s) return; int c = 0; for (int i = 0; i < n; i++) c |= s[i] == vecchia;
    if (!via == !c) { KeySym v[7] = { base, base, base, base, base, base, via ? base : vecchia }; XChangeKeyboardMapping(d, k, 7, v, 1); }
    XFree(s);
}
static KeyCode misura_piu, misura_meno;
static void prendi_misura(void)
{
    static int spenta; if (mai_chiudere || spenta) { azione_interna(XKeysymToKeycode(d, 0xff08), 0xff08, 0xfed5, mai_chiudere); spenta = mai_chiudere; }      /* Ctrl+Alt+Backspace chiude la sessione: dopo l'accesso XFCE rilegge la tastiera, percio si spegne qui ogni volta */
    static const unsigned BL[] = { 0, LockMask, Mod2Mask, LockMask | Mod2Mask }; if (misura_piu) for (int i = 0; i < 4; i++) { XUngrabKey(d, misura_piu, ControlMask | Mod1Mask | BL[i], radice); XUngrabKey(d, misura_meno, ControlMask | Mod1Mask | BL[i], radice); }
    static int tolte; KeyCode p = XKeysymToKeycode(d, 0xffab), m = XKeysymToKeycode(d, 0xffad); misura_piu = misura_meno = 0; if (tasti_misura || tolte) { azione_interna(p, 0xffab, 0x1008fe22, tasti_misura); azione_interna(m, 0xffad, 0x1008fe23, tasti_misura); tolte = tasti_misura; }
    if (!tasti_misura) return; misura_piu = p; misura_meno = m; if (!misura_piu || !misura_meno) { misura_piu = 0; return; }
    for (int i = 0; i < 4; i++) { XGrabKey(d, misura_piu, ControlMask | Mod1Mask | BL[i], radice, False, GrabModeAsync, GrabModeAsync); XGrabKey(d, misura_meno, ControlMask | Mod1Mask | BL[i], radice, False, GrabModeAsync, GrabModeAsync); }
}
static void tasto_misura(const XKeyEvent *e)
{
    XEvent q; while (XCheckTypedEvent(d, KeyPress, &q)) ;      /* tenuto premuto: niente coda, si va al passo di chi sposta */
    unsigned long n; long *p = leggi(radice, "_NET_ACTIVE_WINDOW", &n); Window w = p ? (Window)p[0] : 0; if (p) XFree(p);
    if (w && !tr.tipo && spostabile(w)) misura(w, e->keycode == misura_piu ? 1 : -1);
}
static int giro_o_misura(const char *c) { for (size_t i = 0; i < sizeof GIRI / sizeof *GIRI; i++) if (!strcmp(c, GIRI[i][0])) return 1; return !strcmp(c, "allarga") || !strcmp(c, "stringi"); }

/* ---------- angoli arrotondati ---------- */
typedef struct { Window w; int larg, alt, r; } Tonda;   /* r: raggio applicato, -1 da applicare */
static Tonda *tonde;
static int n_tonde;
static volatile sig_atomic_t basta;
static void ferma(int s) { (void)s; basta = 1; }

static int da_arrotondare(Window w)
{
    unsigned long n; long *p = leggi(w, "_GTK_FRAME_EXTENTS", &n);
    if (p) { XFree(p); return 0; }         /* si disegna gia da sola i propri angoli */
    if (ha_atomo(w, "_NET_WM_STATE", "_NET_WM_STATE_FULLSCREEN")) return 0;
    if (ha_atomo(w, "_NET_WM_STATE", "_NET_WM_STATE_MAXIMIZED_VERT") && ha_atomo(w, "_NET_WM_STATE", "_NET_WM_STATE_MAXIMIZED_HORZ")) return 0;
    return 1;
}

static void ritaglia(Tonda *t)
{
    int r = da_arrotondare(t->w) ? raggio : 0;
    if (2 * r > t->larg || 2 * r > t->alt) r = 0;
    if (!r) {
        if (t->r != 0) { XShapeCombineMask(d, t->w, ShapeBounding, 0, 0, None, ShapeSet); XDeleteProperty(d, t->w, A("_VETRO_ANGOLI")); }
        t->r = 0;
        return;
    }
    XRectangle q[121]; int n = 0;
    for (int i = 0; i < r; i++) {
        double y = r - i - .5; int s = (int)(r - sqrt(r * r - y * y) + .5);
        q[n++] = (XRectangle){ s, i, t->larg - 2 * s, 1 };
    }
    q[n++] = (XRectangle){ 0, r, t->larg, t->alt - 2 * r };
    for (int i = r - 1; i >= 0; i--) q[n++] = (XRectangle){ q[i].x, t->alt - 1 - i, q[i].width, 1 };
    long uno = 1;
    XChangeProperty(d, t->w, A("_VETRO_ANGOLI"), XA_CARDINAL, 32, PropModeReplace, (unsigned char *)&uno, 1);
    XShapeCombineRectangles(d, t->w, ShapeBounding, 0, 0, q, n, ShapeSet, YXBanded);
    t->r = r;
}

static Tonda *trova(Window w) { for (int i = 0; i < n_tonde; i++) if (tonde[i].w == w) return &tonde[i]; return NULL; }

static Window *viste; static int n_viste = -1;      /* -1: primo giro, le finestre c'erano gia */
static void elenco(void)
{
    unsigned long n, m; long *cl = leggi(radice, "_NET_CLIENT_LIST", &n);
    Tonda *nuove = calloc(n + 1, sizeof *nuove); int k = 0;
    for (unsigned long i = 0; i < n; i++) {
        int vista = 0; for (int j = 0; j < n_viste && !vista; j++) vista = viste[j] == (Window)cl[i];
        if (!vista) {      /* le regole valgono solo per le finestre nate da qui in poi; il segno resta anche se xfwm4 riparte */
            long *gia = leggi(cl[i], "_VETRO_VISTA", &m), uno = 1; if (gia) XFree(gia); else { XChangeProperty(d, cl[i], A("_VETRO_VISTA"), XA_CARDINAL, 32, PropModeReplace, (unsigned char *)&uno, 1); if (n_viste >= 0) applica_regola(cl[i]); }
        }
        Tonda *v = trova(cl[i]);
        if (v) { nuove[k++] = *v; continue; }
        if (ha_atomo(cl[i], "_NET_WM_WINDOW_TYPE", "_NET_WM_WINDOW_TYPE_DESKTOP") || ha_atomo(cl[i], "_NET_WM_WINDOW_TYPE", "_NET_WM_WINDOW_TYPE_DOCK")) continue;
        long *mia = leggi(cl[i], "_VETRO_ANGOLI", &m);
        int bs = 0, cs, x; unsigned u; XWindowAttributes a; XClassHint ch = { 0 };
        XShapeQueryExtents(d, cl[i], &bs, &x, &x, &u, &u, &cs, &x, &x, &u, &u);
        int propria = bs && !mia;          /* sagoma decisa dall'applicazione */
        if (mia) XFree(mia);
        if (XGetClassHint(d, cl[i], &ch)) {   /* le finestrelle del pannello sono gia tonde */
            if (ch.res_name && !strcmp(ch.res_name, "vetro-pannello") && ha_atomo(cl[i], "_NET_WM_WINDOW_TYPE", "_NET_WM_WINDOW_TYPE_UTILITY")) propria = 1;
            if (ch.res_name) XFree(ch.res_name);
            if (ch.res_class) XFree(ch.res_class);
        }
        if (propria || !XGetWindowAttributes(d, cl[i], &a)) continue;
        XSelectInput(d, cl[i], StructureNotifyMask | PropertyChangeMask);
        nuove[k] = (Tonda){ cl[i], a.width, a.height, -1 };
        ritaglia(&nuove[k++]);
    }
    free(viste); viste = malloc((n + 1) * sizeof *viste); n_viste = (int)n; for (unsigned long i = 0; i < n; i++) viste[i] = cl[i];
    if (cl) XFree(cl);
    free(tonde); tonde = nuove; n_tonde = k; note_vecchie = 1;
}

/* XFCE conosce solo i pixel: le percentuali si ricalcolano qui, anche quando cambia la risoluzione */
static void applica_percentuali(void)
{
    static int ultimi[4] = { -1, -1, -1, -1 }; Window r; int x, y, v[4], uguali = 1; unsigned l, a, bo, pr; char c[700];
    if (!in_percento) { ultimi[0] = -1; return; }
    if (!XGetGeometry(d, radice, &r, &x, &y, &l, &a, &bo, &pr)) return;
    for (int i = 0; i < 4; i++) { double p = bordo_pc[i] < 0 ? 0 : bordo_pc[i] > 45 ? 45 : bordo_pc[i]; v[i] = (int)(p * (i < 2 ? a : l) / 100 + .5); uguali &= v[i] == ultimi[i]; ultimi[i] = v[i]; }
    if (uguali) return;
#define UNO "xfconf-query -c xfwm4 -p /general/margin_%s -n -t int -s %d; "
    snprintf(c, sizeof c, UNO UNO UNO UNO, "top", v[0], "bottom", v[1], "left", v[2], "right", v[3]);
    if (fork() == 0) { close(ConnectionNumber(d)); execl("/bin/sh", "sh", "-c", c, (char *)NULL); _exit(127); }
}

static int angoli(void)
{
    int ev, er;
    if (!XShapeQueryExtension(d, &ev, &er)) { fputs(T("Estensione SHAPE assente\n", "SHAPE extension missing\n"), stderr); return 1; }
    if (XGetSelectionOwner(d, A("_VETRO_ANGOLI_S"))) { fputs(T("Gli angoli sono già attivi\n", "Corners are already active\n"), stderr); return 0; }
    XSetSelectionOwner(d, A("_VETRO_ANGOLI_S"), XCreateSimpleWindow(d, radice, -1, -1, 1, 1, 0, 0, 0), CurrentTime);
    struct sigaction sa = { .sa_handler = ferma }; sigaction(SIGTERM, &sa, NULL); sigaction(SIGINT, &sa, NULL);
    int ino = inotify_init1(IN_NONBLOCK | IN_CLOEXEC); inotify_add_watch(ino, cart, IN_CLOSE_WRITE | IN_MOVED_TO);
    Atom lista = A("_NET_CLIENT_LIST"), stato = A("_NET_WM_STATE"), gtk = A("_GTK_FRAME_EXTENTS"), misura = A("_NET_DESKTOP_GEOMETRY");
    signal(SIGCHLD, SIG_IGN); applica_percentuali();
    XSelectInput(d, radice, PropertyChangeMask | SubstructureNotifyMask | StructureNotifyMask);
    int rr = 0, rr_er; if (XRRQueryExtension(d, &rr, &rr_er)) XRRSelectInput(d, radice, RRScreenChangeNotifyMask); else rr = -1000;
    vive_configura(); prendi_misura(); elenco(); con_presto(0);
    struct pollfd pf[2] = { { ConnectionNumber(d), POLLIN, 0 }, { ino, POLLIN, 0 } };
    while (!basta) {
        int rifai = 0;
        while (XPending(d)) {
            XEvent e; Tonda *t; XNextEvent(d, &e); if (e.type == MappingNotify) { XRefreshKeyboardMapping(&e.xmapping); if ((tasti_misura || mai_chiudere) && e.xmapping.request == MappingKeyboard) prendi_misura(); continue; } if (e.type == KeyPress) { XKeyEvent k = e.xkey; tasto_misura(&k); continue; } if (e.type == rr + RRScreenChangeNotify) { XRRUpdateConfiguration(&e); prepara_angoli(); note_vecchie = 1; note_da = adesso(); con_presto(12); continue; } con_evento(&e); vive_evento(&e);
            if (e.type == ConfigureNotify && e.xconfigure.event != radice && (t = trova(e.xconfigure.window))) {
                while (XCheckTypedWindowEvent(d, t->w, ConfigureNotify, &e)) ;   /* conta solo l'ultima misura */
                if (e.xconfigure.width != t->larg || e.xconfigure.height != t->alt) { t->larg = e.xconfigure.width; t->alt = e.xconfigure.height; ritaglia(t); }
            } else if (e.type == PropertyNotify) {
                if (e.xproperty.window == radice) { rifai |= e.xproperty.atom == lista; if (e.xproperty.atom == misura) applica_percentuali(); }
                else if ((e.xproperty.atom == stato || e.xproperty.atom == gtk) && (t = trova(e.xproperty.window))
                         && (da_arrotondare(t->w) ? raggio : 0) != t->r) ritaglia(t);
            }
        }
        if (rifai) elenco();
        char b[4096] __attribute__((aligned(8))); ssize_t n; int conf = 0;
        while ((n = read(ino, b, sizeof b)) > 0)
            for (char *p = b; p < b + n; p += sizeof(struct inotify_event) + ((struct inotify_event *)p)->len)
                conf |= ((struct inotify_event *)p)->len && (!strcmp(((struct inotify_event *)p)->name, "finestre.ini") || !strcmp(((struct inotify_event *)p)->name, "regole.ini"));
        if (conf) { configurazione(); vive_configura(); prendi_misura(); applica_percentuali(); con_presto(0); for (int i = 0; i < n_tonde; i++) ritaglia(&tonde[i]); }
        int attesa = vive_giro(), c = con_giro(); if (c >= 0 && (attesa < 0 || c < attesa)) attesa = c;
        XFlush(d);
        if (!XPending(d)) poll(pf, 2, attesa);
    }
    raggio = 0;
    for (int i = 0; i < n_tonde; i++) ritaglia(&tonde[i]);
    tasti_misura = mai_chiudere = 0; prendi_misura();      /* la tastiera torna com'era */
    XCloseDisplay(d);
    return 0;
}

int main(int argc, char **argv)
{
    const char *cmd = argc > 1 ? argv[1] : NULL;
    const Zona *z = cmd ? cerca(cmd) : NULL;
    if (!z && !(cmd && (giro_o_misura(cmd) || !strcmp(cmd, "libera") || !strcmp(cmd, "in-tre") || !strcmp(cmd, "angoli") || !strcmp(cmd, "altra") || (!strcmp(cmd, "gesto") && argc == 4) || (!strcmp(cmd, "riquadro") && argc == 7)))) {
        puts(T("Uso: vetro-finestre ZONA [ID-FINESTRA]\n", "Usage: vetro-finestre ZONE [WINDOW-ID]\n"));
        for (size_t i = 0; i < N_ZONE; i++) printf("  %-20s %s\n", zone[i].nome, TD(zone[i].cosa));
        puts(T("  libera               torna a dimensione e posizione precedenti\n"
             "  gira-sinistra        metà sinistra; di nuovo, un terzo; di nuovo, due terzi\n"
             "  gira-destra          lo stesso a destra\n"
             "  gira-centro          al centro; di nuovo, il terzo centrale\n"
             "  allarga, stringi     un passo, insieme alle vicine\n"
             "  in-tre               dispone le ultime tre finestre in tre colonne\n"
             "  riquadro X Y L A ID  la mette esattamente lì (parte visibile, senza ombra)\n"
             "  altra                passa alla finestra usata prima di questa\n"
             "  angoli               resta attivo: arrotonda, aggancia ai bordi, applica le regole",
              "  libera               back to the previous size and position\n"
              "  gira-sinistra        left half; again, one third; again, two thirds\n"
              "  gira-destra          the same on the right\n"
              "  gira-centro          centered; again, the center third\n"
              "  allarga, stringi     one step wider or narrower, together with the neighbors\n"
              "  in-tre               arranges the last three windows in three columns\n"
              "  riquadro X Y W H ID  puts it exactly there (visible part, without shadow)\n"
              "  altra                switches to the window used before this one\n"
              "  angoli               stays running: rounds, snaps to the edges, applies the rules\n"));
        return cmd ? 1 : 0;
    }
    if (!(d = XOpenDisplay(NULL))) { fputs(T("Schermo X non disponibile\n", "X display not available\n"), stderr); return 1; }
    XSetErrorHandler(zitto);
    radice = DefaultRootWindow(d);
    configurazione();
    if (!strcmp(cmd, "angoli")) return angoli();
    if (!strcmp(cmd, "gesto")) { const char *g = gesto(atof(argv[2]), atof(argv[3])); puts(g ? g : "niente"); }      /* solo per le prove */
    else if (!strcmp(cmd, "altra")) { unsigned long n; long *cl = leggi(radice, "_NET_CLIENT_LIST_STACKING", &n); for (long i = (long)n - 1, k = 0; i >= 0; i--) if (spostabile(cl[i]) && k++ == 1) { messaggio(cl[i], "_NET_ACTIVE_WINDOW", 2, 0, 0, 0, 0); break; } if (cl) XFree(cl); }
    else if (!strcmp(cmd, "in-tre")) in_tre();
    else if (!strcmp(cmd, "riquadro")) sposta(strtoul(argv[6], NULL, 0), (Rett){ atoi(argv[2]), atoi(argv[3]), atoi(argv[4]), atoi(argv[5]) });
    else {
        Window w = argc > 2 ? strtoul(argv[2], NULL, 0) : 0;
        if (!w) {
            unsigned long n; long *p = leggi(radice, "_NET_ACTIVE_WINDOW", &n);
            if (p) { w = p[0]; XFree(p); }
        }
        if (w && spostabile(w)) { if (!z) z = prossima(w, cmd); if (!strcmp(cmd, "allarga") || !strcmp(cmd, "stringi")) misura(w, *cmd == 'a' ? 1 : -1); else if (z) affianca(w, z); else libera(w); }
    }
    XCloseDisplay(d);
    return 0;
}
