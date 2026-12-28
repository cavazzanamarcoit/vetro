/* SPDX-License-Identifier: GPL-3.0-only */
/* Le finestre "vive": aggancio ai bordi con anteprima, vicine che si adattano,
 * regole per applicazione, angoli attivi e gesti del touchpad.
 * Sta nello stesso processo degli angoli arrotondati: da fermo non fa nulla, e
 * segue il cursore solo mentre si trascina o si ridimensiona. */
#pragma once
#include <X11/extensions/XInput2.h>
#include <strings.h>
#include <time.h>

typedef struct { Window w, corn; Rett r, c; long bordo[4], ombra[4]; int messa, massima, minl, mina; } Nota;      /* r: parte visibile; c: cornice */
static Nota *note; static int n_note, note_vecchie = 1; static double note_da;

static void quattro(Window w, const char *n, long v[4]) { unsigned long k; long *p = leggi(w, n, &k); if (p) { if (k >= 4) memcpy(v, p, 4 * sizeof *v); XFree(p); } }
static int numero_di(Window w, const char *n, int manca) { unsigned long k; long *p = leggi(w, n, &k); int v = p ? (int)p[0] : manca; if (p) XFree(p); return v; }
static Window cornice_di(Window w) { Window r, su, *f; unsigned n, giri = 0; while (giri++ < 8 && XQueryTree(d, w, &r, &su, &f, &n)) { if (f) XFree(f); if (!su || su == r) break; w = su; } return w; }
static void annota(void)
{
    unsigned long n; long *cl = leggi(radice, "_NET_CLIENT_LIST", &n); free(note); note = calloc(n + 1, sizeof *note); n_note = 0; note_vecchie = 0;
    for (unsigned long i = 0; i < n; i++) {
        XWindowAttributes a; XSizeHints h; long dato, *p; unsigned long k; if (!spostabile(cl[i]) || ha_atomo(cl[i], "_NET_WM_STATE", "_NET_WM_STATE_FULLSCREEN")) continue;
        Nota *q = &note[n_note]; *q = (Nota){ .w = cl[i], .corn = cornice_di(cl[i]), .minl = 120, .mina = 80 }; if (!XGetWindowAttributes(d, q->corn, &a)) continue;
        q->c = (Rett){ a.x, a.y, a.width, a.height }; quattro(q->w, "_NET_FRAME_EXTENTS", q->bordo); quattro(q->w, "_GTK_FRAME_EXTENTS", q->ombra); q->r = geometria(q->w);
        q->r.x += q->ombra[0] - q->bordo[0]; q->r.y += q->ombra[2] - q->bordo[2]; q->r.w += q->bordo[0] + q->bordo[1] - q->ombra[0] - q->ombra[1]; q->r.h += q->bordo[2] + q->bordo[3] - q->ombra[2] - q->ombra[3];
        q->massima = ha_atomo(q->w, "_NET_WM_STATE", "_NET_WM_STATE_MAXIMIZED_VERT") || ha_atomo(q->w, "_NET_WM_STATE", "_NET_WM_STATE_MAXIMIZED_HORZ"); if ((p = leggi(q->w, "_VETRO_PRIMA", &k))) { q->messa = !q->massima; XFree(p); }
        if (XGetWMNormalHints(d, q->w, &h, &dato) && h.flags & PMinSize) { int l = h.min_width + q->bordo[0] + q->bordo[1] - q->ombra[0] - q->ombra[1], m = h.min_height + q->bordo[2] + q->bordo[3] - q->ombra[2] - q->ombra[3]; if (l > q->minl) q->minl = l; if (m > q->mina) q->mina = m; }
        n_note++;
    }
    if (cl) XFree(cl);
}
static void metti(const Nota *n, Rett r)      /* come sposta(), ma senza chiedere nulla: si usa a ogni movimento */
{
    messaggio(n->w, "_NET_MOVERESIZE_WINDOW", NorthWestGravity | 0xf << 8 | 2 << 12, r.x - n->ombra[0], r.y - n->ombra[2], r.w + n->ombra[0] + n->ombra[1] - n->bordo[0] - n->bordo[1], r.h + n->ombra[2] + n->ombra[3] - n->bordo[2] - n->bordo[3]);
}

/* ---------- anteprima ---------- */
static Window velo; static int velo_su, velo_argb; static Rett velo_r; static Colormap velo_col;
static int striscie(XRectangle *q, int x, int y, int l, int a, int r)      /* un rettangolo dagli angoli tondi */
{
    int n = 0; if (r > 60) r = 60; if (2 * r > l || 2 * r > a) r = 0;
    for (int i = 0; i < r; i++) { double k = r - i - .5; int s = (int)(r - sqrt(r * r - k * k) + .5); q[n++] = (XRectangle){ x + s, y + i, l - 2 * s, 1 }; q[n++] = (XRectangle){ x + s, y + a - 1 - i, l - 2 * s, 1 }; }
    q[n++] = (XRectangle){ x, y + r, l, a - 2 * r }; return n;
}
static void velo_via(void) { if (velo_su) { XUnmapWindow(d, velo); velo_su = 0; } velo_r = (Rett){ 0 }; }
static void velo_mostra(Rett r)
{
    if (velo_su && !memcmp(&r, &velo_r, sizeof r)) return; char s[24]; snprintf(s, sizeof s, "_NET_WM_CM_S%d", DefaultScreen(d)); int argb = XGetSelectionOwner(d, A(s)) != None; XVisualInfo v;
    if (velo && argb != velo_argb) { XDestroyWindow(d, velo); velo = 0; velo_su = 0; }
    if (!velo) {
        XSetWindowAttributes at = { .override_redirect = True, .border_pixel = 0, .background_pixel = 0 }; int prof = CopyFromParent; Visual *vi = CopyFromParent; if (argb && !XMatchVisualInfo(d, DefaultScreen(d), 32, TrueColor, &v)) argb = 0; velo_argb = argb;
        if (argb) { prof = 32; vi = v.visual; if (!velo_col) velo_col = XCreateColormap(d, radice, vi, AllocNone); at.colormap = velo_col; }
        velo = XCreateWindow(d, radice, 0, 0, 10, 10, 0, prof, InputOutput, vi, CWOverrideRedirect | CWBorderPixel | CWBackPixel | (argb ? CWColormap : 0), &at); XStoreName(d, velo, "vetro-aggancio"); XShapeCombineRectangles(d, velo, ShapeInput, 0, 0, NULL, 0, ShapeSet, Unsorted);
    }
    velo_r = r; int n; XRectangle q[121], z[121]; n = striscie(q, 0, 0, r.w, r.h, raggio); int m = striscie(z, 2, 2, r.w - 4, r.h - 4, raggio > 2 ? raggio - 2 : 0); XMoveResizeWindow(d, velo, r.x, r.y, r.w, r.h);
    XShapeCombineRectangles(d, velo, ShapeBounding, 0, 0, q, n, ShapeSet, Unsorted); if (!velo_argb) XShapeCombineRectangles(d, velo, ShapeBounding, 0, 0, z, m, ShapeSubtract, Unsorted);      /* senza compositore: solo il contorno */
    XMapRaised(d, velo); velo_su = 1; unsigned long k = (unsigned)numero_di(radice, "_VETRO_ACCENTO", 0xf5f4f2) & 0xffffff; GC g = XCreateGC(d, velo, 0, NULL);
#define TINTO(al) ((unsigned long)((al) * 255) << 24 | (unsigned long)((k >> 16 & 255) * (al)) << 16 | (unsigned long)((k >> 8 & 255) * (al)) << 8 | (unsigned long)((k & 255) * (al)))
    XSetForeground(d, g, velo_argb ? TINTO(.75) : k); XFillRectangle(d, velo, g, 0, 0, r.w, r.h); if (velo_argb) { XSetForeground(d, g, TINTO(.24)); XFillRectangles(d, velo, g, z, m); } XFreeGC(d, g);
}

/* ---------- trascinare e ridimensionare ---------- */
enum { FERMO, SPOSTA, ALLARGA, IGNORA };
static struct { int tipo; Nota n; Rett mon[16]; int n_mon, qm; Rett area; const Zona *z; double ultimo; struct { Nota n; int verso; } vic[4][24]; int n_vic[4], d[4]; } tr;
static int dentro(Rett r, int x, int y) { return x >= r.x && y >= r.y && x < r.x + r.w && y < r.y + r.h; }
static unsigned cursore(int *x, int *y) { Window a, b; int q; unsigned m = 0; XQueryPointer(d, radice, &a, &b, x, y, &q, &q, &m); return m; }
static int esc(void) { static KeyCode k; char t[32]; if (!k) k = XKeysymToKeycode(d, 0xff1b); XQueryKeymap(d, t); return t[k / 8] >> (k % 8) & 1; }
static const Zona *zona_a(Rett m, int x, int y)
{
    enum { S = 10 }; int s = x < m.x + S, e = x >= m.x + m.w - S, u = y < m.y + S, g = y >= m.y + m.h - S; double fx = (double)(x - m.x) / m.w, fy = (double)(y - m.y) / m.h;
    if (s || e) return cerca(fy < .22 ? s ? "alto-sinistra" : "alto-destra" : fy > .78 ? s ? "basso-sinistra" : "basso-destra" : s ? "sinistra" : "destra");
    if (u) return cerca(fx < .12 ? "alto-sinistra" : fx > .88 ? "alto-destra" : "piena");
    if (g) return cerca(fx < .28 ? "terzo-sinistra" : fx < .38 ? "due-terzi-sinistra" : fx < .62 ? "terzo-centro" : fx < .72 ? "due-terzi-destra" : "terzo-destra");      /* sotto: i terzi, e fra uno e l'altro i due terzi */
    return NULL;
}
#define BORDO(r, l) ((l) == 0 ? (r).x : (l) == 1 ? (r).x + (r).w : (l) == 2 ? (r).y : (r).y + (r).h)
static int si_toccano(Rett a, Rett b, int l) { return l < 2 ? a.y + a.h > b.y + 10 && b.y + b.h > a.y + 10 : a.x + a.w > b.x + 10 && b.x + b.w > a.x + 10; }
static void trova_vicine(void)      /* chi sta sulla stessa linea di confine, anche di rimbalzo: meta, quarto, altro quarto */
{
    for (int l = 0; l < 4; l++) {
        int c = BORDO(tr.n.r, l), v = l & 1 ? 1 : -1, preso[256] = { 0 }; tr.n_vic[l] = tr.d[l] = 0;
        for (int nuovo = 1; nuovo; ) {
            nuovo = 0;
            for (int i = 0; i < n_note && i < 256 && tr.n_vic[l] < 24; i++) {
                Nota *q = &note[i]; if (preso[i] || !q->messa || q->w == tr.n.w) continue; int di_la = abs((BORDO(q->r, l ^ 1) - c) * v - gap) <= 5, di_qua = abs(BORDO(q->r, l) - c) <= 5; if (!di_la && !di_qua) continue;
                int tocca = di_la && si_toccano(q->r, tr.n.r, l); for (int j = 0; j < tr.n_vic[l] && !tocca; j++) tocca = tr.vic[l][j].verso != (di_la ? l ^ 1 : l) && si_toccano(q->r, tr.vic[l][j].n.r, l);
                if (!tocca) continue; tr.vic[l][tr.n_vic[l]].n = *q; tr.vic[l][tr.n_vic[l]++].verso = di_la ? l ^ 1 : l; preso[i] = nuovo = 1;
            }
        }
    }
}
static void muovi_bordo(Rett *r, int l, int k) { if (l == 0) { r->x += k; r->w -= k; } else if (l == 1) r->w += k; else if (l == 2) { r->y += k; r->h -= k; } else r->h += k; }
static int limita(const Nota *n, int l, int k)      /* lo spostamento del bordo che lascia almeno la misura minima */
{
    int resto = (l < 2 ? n->r.w - n->minl : n->r.h - n->mina); if (resto < 0) resto = 0; return l & 1 ? k < -resto ? -resto : k : k > resto ? resto : k;
}
static void segui_vicine(int fine)
{
    XWindowAttributes at; if (!XGetWindowAttributes(d, tr.n.w, &at)) { tr.tipo = tr.tipo ? IGNORA : FERMO; return; }      /* chiusa nel frattempo */
    Rett g = geometria(tr.n.w); const Nota *n = &tr.n; g.x += n->ombra[0] - n->bordo[0]; g.y += n->ombra[2] - n->bordo[2]; g.w += n->bordo[0] + n->bordo[1] - n->ombra[0] - n->ombra[1]; g.h += n->bordo[2] + n->bordo[3] - n->ombra[2] - n->ombra[3];
    int voluto[4], corto = 0;
    for (int l = 0; l < 4; l++) { int k = voluto[l] = BORDO(g, l) - BORDO(n->r, l); if (!tr.n_vic[l]) continue; for (int j = 0; j < tr.n_vic[l]; j++) k = limita(&tr.vic[l][j].n, tr.vic[l][j].verso, k); corto |= k != voluto[l]; voluto[l] = k; }
    for (int l = 0; l < 4; l++) {
        if (!tr.n_vic[l] || (voluto[l] == tr.d[l] && !fine)) continue; tr.d[l] = voluto[l];
        for (int j = 0; j < tr.n_vic[l]; j++) { Rett r = tr.vic[l][j].n.r; for (int o = 0; o < 4; o++) for (int i = 0; i < tr.n_vic[o]; i++) if (tr.vic[o][i].n.w == tr.vic[l][j].n.w) muovi_bordo(&r, tr.vic[o][i].verso, voluto[o]); metti(&tr.vic[l][j].n, r); }
    }
    if (fine && corto) { Rett r = n->r; for (int l = 0; l < 4; l++) muovi_bordo(&r, l, voluto[l]); metti(n, r); }      /* una vicina non poteva restringersi oltre: si torna fin li */
}
static void inizia(Nota *n, const XConfigureEvent *e)
{
    int x, y, k; unsigned m = cursore(&x, &y); if (!(m & (Button1Mask | Button2Mask | Button3Mask))) { note_vecchie = 1; note_da = adesso(); return; }
    if (!dentro((Rett){ e->x - 64, e->y - 64, e->width + 128, e->height + 128 }, x, y)) { note_vecchie = 1; note_da = adesso(); return; }      /* spostata da un programma mentre si teneva premuto altrove */
    int misura = e->width != n->c.w || e->height != n->c.h; tr.n = *n; tr.z = NULL; tr.qm = -1; tr.ultimo = 0; tr.tipo = misura && !n->massima ? vicine && n->messa ? ALLARGA : IGNORA : aggancio ? SPOSTA : IGNORA;
    if (tr.tipo == ALLARGA) trova_vicine();
    if (tr.tipo == SPOSTA) { XRRMonitorInfo *mi = XRRGetMonitors(d, radice, True, &k); tr.n_mon = 0; for (int i = 0; mi && i < k && i < 16; i++) tr.mon[tr.n_mon++] = (Rett){ mi[i].x, mi[i].y, mi[i].width, mi[i].height }; if (mi) XRRFreeMonitors(mi); }
}
static void lascia(int x, int y)
{
    int tipo = tr.tipo; tr.tipo = FERMO; note_vecchie = 1; note_da = adesso(); velo_via(); if (tipo == IGNORA) return; XSync(d, False); usleep(25000);      /* xfwm4 deve prima finire il suo spostamento */
    if (tipo == ALLARGA) { segui_vicine(1); return; }
    unsigned long n; long *p = leggi(tr.n.w, "_VETRO_PRIMA", &n);
    if (tr.z) {
        if (!p) { long v[4] = { tr.n.r.x, tr.n.r.y, tr.n.r.w, tr.n.r.h }; XWindowAttributes a; if (XGetWindowAttributes(d, tr.n.w, &a)) { v[0] -= tr.n.ombra[0]; v[1] -= tr.n.ombra[2]; v[2] = a.width + tr.n.bordo[0] + tr.n.bordo[1]; v[3] = a.height + tr.n.bordo[2] + tr.n.bordo[3]; } XChangeProperty(d, tr.n.w, A("_VETRO_PRIMA"), XA_CARDINAL, 32, PropModeReplace, (unsigned char *)v, 4); }      /* dov'era prima di essere trascinata */
        sposta(tr.n.w, zona_in(tr.area, tr.z));
    } else if (p && n >= 4 && tr.n.messa) {      /* staccata: riprende la sua misura, sotto il cursore */
        int l = p[2] - tr.n.ombra[0] - tr.n.ombra[1], a = p[3] - tr.n.ombra[2] - tr.n.ombra[3]; Rett g = geometria(tr.n.w); double fx = g.w > 0 ? (double)(x - g.x) / g.w : .5, fy = g.h > 0 ? (double)(y - g.y) / g.h : .1; if (fx < 0 || fx > 1) fx = .5; if (fy < 0 || fy > 1) fy = .1;
        sposta(tr.n.w, (Rett){ x - (int)(fx * l), y - (int)(fy * a), l, a }); XDeleteProperty(d, tr.n.w, A("_VETRO_PRIMA"));
    }
    if (p) XFree(p);
}
static void segui(void)
{
    int x, y; unsigned m = cursore(&x, &y); if (!(m & (Button1Mask | Button2Mask | Button3Mask))) { lascia(x, y); return; } if (tr.tipo == IGNORA) return;
    if (esc()) { tr.tipo = IGNORA; velo_via(); return; }
    if (tr.tipo == ALLARGA) { if (adesso() - tr.ultimo >= 33) { tr.ultimo = adesso(); segui_vicine(0); } return; }
    int k = -1; for (int i = 0; i < tr.n_mon; i++) if (dentro(tr.mon[i], x, y)) k = i; if (k < 0) return; const Zona *z = zona_a(tr.mon[k], x, y); if (z == tr.z && k == tr.qm) return;
    if (z && k != tr.qm) { tr.area = area_di(tr.mon[k].x + tr.mon[k].w / 2, tr.mon[k].y + tr.mon[k].h / 2); tr.qm = k; } tr.z = z; if (z) velo_mostra(zona_in(tr.area, z)); else velo_via();
}

/* ---------- regole per applicazione: ~/.config/vetro/regole.ini, "Classe=spazio|zona" ---------- */
static struct { char classe[96], zona[24]; int spazio; } regole[64]; static int n_regole;
static void leggi_regole(void)
{
    char p[512], r[256]; snprintf(p, sizeof p, "%s/regole.ini", cart); FILE *f = fopen(p, "r"); n_regole = 0;
    while (f && fgets(r, sizeof r, f) && n_regole < 64) { char *u = strrchr(r, '='); if (!u || *r == '#' || *r == '[') continue; *u++ = 0; char *c = r + strspn(r, " \t"); for (char *z = c + strlen(c); z > c && strchr(" \t", z[-1]); ) *--z = 0; if (!*c) continue;
        regole[n_regole].spazio = 0; regole[n_regole].zona[0] = 0; snprintf(regole[n_regole].classe, sizeof regole->classe, "%s", c); sscanf(u, " %d", &regole[n_regole].spazio); if ((u = strchr(u, '|'))) sscanf(u + 1, " %23[a-z-]", regole[n_regole].zona); n_regole++; }
    if (f) fclose(f);
}
static void applica_regola(Window w)
{
    XClassHint c = { 0 }; Window di = None; if (!n_regole || !XGetClassHint(d, w, &c)) return; int i = 0;
    for (; i < n_regole; i++) if ((c.res_class && !strcasecmp(c.res_class, regole[i].classe)) || (c.res_name && !strcasecmp(c.res_name, regole[i].classe))) break;
    if (c.res_name) XFree(c.res_name);
    if (c.res_class) XFree(c.res_class);
    if (i == n_regole || (XGetTransientForHint(d, w, &di) && di != None) || ha_atomo(w, "_NET_WM_WINDOW_TYPE", "_NET_WM_WINDOW_TYPE_DIALOG") || ha_atomo(w, "_NET_WM_WINDOW_TYPE", "_NET_WM_WINDOW_TYPE_UTILITY") || ha_atomo(w, "_NET_WM_STATE", "_NET_WM_STATE_SKIP_TASKBAR")) return;
    const Zona *z = cerca(regole[i].zona); if (z) affianca(w, z); else if (!strcmp(regole[i].zona, "ingrandita")) messaggio(w, "_NET_WM_STATE", 1, A("_NET_WM_STATE_MAXIMIZED_VERT"), A("_NET_WM_STATE_MAXIMIZED_HORZ"), 2, 0);
    if (regole[i].spazio > 0 && regole[i].spazio <= numero_di(radice, "_NET_NUMBER_OF_DESKTOPS", 1)) messaggio(w, "_NET_WM_DESKTOP", regole[i].spazio - 1, 2, 0, 0, 0);
}

/* ---------- azioni di angoli e gesti ---------- */
static void esegui_azione(const char *n)
{
    static char qui[480]; if (!*n || !strcmp(n, "nessuna")) return; if (!*qui) { ssize_t k = readlink("/proc/self/exe", qui, sizeof qui - 1); if (k < 0) k = 0; qui[k] = 0; char *u = strrchr(qui, '/'); if (u) u[1] = 0; }
    int ora = numero_di(radice, "_NET_CURRENT_DESKTOP", 0), tot = numero_di(radice, "_NET_NUMBER_OF_DESKTOPS", 1);
    if (!strcmp(n, "spazio-dopo")) { if (ora + 1 < tot) messaggio(radice, "_NET_CURRENT_DESKTOP", ora + 1, 0, 0, 0, 0); return; }
    if (!strcmp(n, "spazio-prima")) { if (ora > 0) messaggio(radice, "_NET_CURRENT_DESKTOP", ora - 1, 0, 0, 0, 0); return; }
    if (!strcmp(n, "scrivania")) { messaggio(radice, "_NET_SHOWING_DESKTOP", !numero_di(radice, "_NET_SHOWING_DESKTOP", 0), 0, 0, 0, 0); return; }
    XFlush(d); if (fork()) return; close(ConnectionNumber(d)); setsid(); signal(SIGCHLD, SIG_DFL);
    if (!strcmp(n, "blocca")) execlp("xflock4", "xflock4", (char *)NULL); else { char p[520], a[40]; snprintf(p, sizeof p, "%svetro-pannello", qui); snprintf(a, sizeof a, "--%s", n); execl(p, "vetro-pannello", a, (char *)NULL); } _exit(127);
}
static int sospesi(void) { unsigned long n; long *p = leggi(radice, "_VETRO_PROFILO", &n); int s = p && n > 1 && p[1]; if (p) XFree(p); return s; }      /* gioco, presentazione o ambiente senza angoli */

/* ---------- angoli attivi: finestrelle invisibili, non si controlla mai il cursore ---------- */
static const char *const NOMI_ANGOLI[4] = { "alto_sinistra", "alto_destra", "basso_sinistra", "basso_destra" };
static struct { Window w; int quale; Rett r; } ang[64]; static int n_ang, ang_dentro = -1, ang_fatto; static double ang_da, ang_visto;
static void prepara_angoli(void)
{
    for (int i = 0; i < n_ang; i++) XDestroyWindow(d, ang[i].w); n_ang = 0; ang_dentro = -1; int n; XRRMonitorInfo *m = XRRGetMonitors(d, radice, True, &n);
    for (int i = 0; m && i < n; i++) for (int q = 0; q < 4; q++) {
        if (!*azione_angolo[q] || !strcmp(azione_angolo[q], "nessuna") || n_ang == 64) continue; int de = q & 1, gi = q >> 1, x = de ? m[i].x + m[i].width - 2 : m[i].x, y = gi ? m[i].y + m[i].height - 2 : m[i].y, libero = 1;
        for (int j = 0; j < n; j++) { Rett a = { m[j].x, m[j].y, m[j].width, m[j].height }; if (j != i && (dentro(a, de ? x + 2 : x - 1, y) || dentro(a, x, gi ? y + 2 : y - 1))) libero = 0; } if (!libero) continue;      /* fra due monitor non e un angolo */
        XSetWindowAttributes at = { .override_redirect = True, .event_mask = EnterWindowMask | LeaveWindowMask }; ang[n_ang].r = (Rett){ x, y, 2, 2 }; ang[n_ang].quale = q; ang[n_ang].w = XCreateWindow(d, radice, x, y, 2, 2, 0, 0, InputOnly, CopyFromParent, CWOverrideRedirect | CWEventMask, &at); XMapRaised(d, ang[n_ang++].w);
    }
    if (m) XRRFreeMonitors(m);
}
static void angolo_toccato(Window w, unsigned stato)
{
    if (ang_dentro >= 0) return; for (int i = 0; i < n_ang; i++) if (ang[i].w == w) {
        ang_dentro = i; ang_da = adesso(); ang_fatto = 0; if (stato & (Button1Mask | Button2Mask | Button3Mask) || tr.tipo || sospesi()) { ang_fatto = 1; return; }
        unsigned long n; long *p = leggi(radice, "_NET_ACTIVE_WINDOW", &n); if (p) { if (p[0] && ha_atomo(p[0], "_NET_WM_STATE", "_NET_WM_STATE_FULLSCREEN") && !ha_atomo(p[0], "_NET_WM_STATE", "_NET_WM_STATE_SKIP_TASKBAR")) ang_fatto = 1; XFree(p); }
        if (!ang_fatto && attesa_angoli <= 0) { ang_fatto = 1; esegui_azione(azione_angolo[ang[i].quale]); } return; }
}
static void angolo_giro(void)
{
    int x, y; if (ang_dentro < 0 || adesso() - ang_visto < 40) return; ang_visto = adesso(); cursore(&x, &y);
    if (!dentro(ang[ang_dentro].r, x, y)) { ang_dentro = -1; for (int i = 0; i < n_ang; i++) XRaiseWindow(d, ang[i].w); return; }
    if (!ang_fatto && adesso() - ang_da >= attesa_angoli) { ang_fatto = 1; esegui_azione(azione_angolo[ang[ang_dentro].quale]); }
}

/* ---------- gesti: servono X.Org 21.1 e il driver libinput; altrove non succede nulla ---------- */
static const char *gesto(double x, double y) { double a = fabs(x), b = fabs(y); return a < 60 && b < 60 ? NULL : a > b ? x < 0 ? "spazio-dopo" : "spazio-prima" : y < 0 ? azione_gesto[0] : azione_gesto[1]; }
static int xi_op __attribute__((unused)) = -1;
static void prepara_gesti(void)
{
#ifdef XI_GestureSwipeBegin
    int ev, er, op, M = 2, m = 4; if (!gesti || xi_op >= 0 || !XQueryExtension(d, "XInputExtension", &op, &ev, &er) || XIQueryVersion(d, &M, &m) != Success || M * 10 + m < 24) return;
    unsigned char b[XIMaskLen(XI_LASTEVENT)] = { 0 }; XISetMask(b, XI_GestureSwipeBegin); XISetMask(b, XI_GestureSwipeUpdate); XISetMask(b, XI_GestureSwipeEnd); XIEventMask k = { XIAllMasterDevices, sizeof b, b }; XIGrabModifiers mo = { XIAnyModifier, 0 };
    XIGrabSwipeGestureBegin(d, XIAllMasterDevices, radice, XIGrabModeAsync, XIGrabModeAsync, False, &k, 1, &mo); xi_op = op;
#endif
}
static void evento_gesto(XEvent *e)
{
#ifdef XI_GestureSwipeBegin
    static double x, y; static int fatto; if (xi_op < 0 || e->xcookie.extension != xi_op || !XGetEventData(d, &e->xcookie)) return; XIGestureSwipeEvent *g = e->xcookie.data; int t = e->xcookie.evtype;
    if (t == XI_GestureSwipeBegin) { x = y = 0; fatto = g->detail != dita || !gesti || sospesi(); } else if (t == XI_GestureSwipeUpdate && !fatto) { x += g->delta_x; y += g->delta_y; const char *a = gesto(x, y); if (a) { fatto = 1; esegui_azione(a); } }
    XFreeEventData(d, &e->xcookie);
#else
    (void)e;
#endif
}

/* ---------- innesto nel ciclo ---------- */
static void vive_configura(void) { leggi_regole(); prepara_angoli(); prepara_gesti(); note_vecchie = 1; }
static void vive_evento(XEvent *e)
{
    if (e->type == GenericEvent) { evento_gesto(e); return; }
    if (e->type == EnterNotify) { angolo_toccato(e->xcrossing.window, e->xcrossing.state); return; }
    if (e->type == ConfigureNotify && e->xconfigure.event == radice && !e->xconfigure.override_redirect) {
        if (e->xconfigure.window == radice) { prepara_angoli(); return; }
        if (tr.tipo) return; if (aggancio || vicine) for (int i = 0; i < n_note; i++) if (note[i].corn == e->xconfigure.window) { Rett c = { e->xconfigure.x, e->xconfigure.y, e->xconfigure.width, e->xconfigure.height }; if (memcmp(&c, &note[i].c, sizeof c)) inizia(&note[i], &e->xconfigure); return; }
        note_vecchie = 1; note_da = adesso();
    } else if ((e->type == MapNotify && !e->xmap.override_redirect) || e->type == ReparentNotify) { note_vecchie = 1; note_da = adesso(); }
}
static int vive_giro(void)      /* quanto si puo dormire, in millisecondi; -1: finche non succede qualcosa */
{
    int a = -1; if (tr.tipo) { segui(); a = tr.tipo == IGNORA ? 80 : tr.tipo ? 12 : 60; } if (ang_dentro >= 0) { angolo_giro(); int q = ang_fatto ? 250 : 45; if (a < 0 || a > q) a = q; }
    if (note_vecchie && !tr.tipo && (aggancio || vicine)) { double q = note_da + 60 - adesso(); if (q <= 0) annota(); else if (a < 0 || q < a) a = (int)q + 1; }
    return a;
}
