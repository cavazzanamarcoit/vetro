/* SPDX-License-Identifier: GPL-3.0-only */
/* Il contorno della finestra attiva: un filo del colore di accento con un breve
 * alone quando si cambia. Quattro strisce sottili appena fuori dalla finestra,
 * che non ricevono clic; ferme, non costano nulla. Durante Alt+Tab il pannello
 * indica in _VETRO_SCELTA {finestra, barretta} quale si sta per scegliere. */
#pragma once
enum { ALONE = 6, SVANISCE = 280, LAMPO = 550 };
static int evidenzia, spessore;      /* 0 mai, 1 sempre, 2 solo al cambio */
static struct { Window f[4], w, corn, ultima, sopra; Rett r, m; int c_e, argb, su, massima, trascina, T, C, rag; unsigned long k; double quando, da; Colormap col; } con;

static void con_via(void) { if (con.su) for (int i = 0; i < 4; i++) XUnmapWindow(d, con.f[i]); con.su = 0; con.da = 0; }
static double con_alfa(double dist, double pieno, double alone)      /* dist: pixel dal bordo della finestra, verso fuori */
{
    double q = spessore + .5 - dist, g = dist > spessore ? 1 - (dist - spessore) / ALONE : 1; q = q < 0 ? 0 : q > 1 ? 1 : q; if (g < 0) g = 0; g *= g * .6 * alone; double a = pieno * q; return a > g ? a : g;
}
static double con_ombra(double dist) { double q = dist - spessore + .5, g = (spessore + 2.6 - dist) / 1.6; return .5 * (q < 0 ? 0 : q > 1 ? 1 : q) * (g < 0 ? 0 : g > 1 ? 1 : g); }      /* un filo scuro all'esterno: stacca dagli sfondi chiari, su quelli scuri non si nota */
static unsigned con_tinta(double a, double om) { return (unsigned)((a + om * (1 - a)) * 255 + .5) << 24 | (unsigned)((con.k >> 16 & 255) * a) << 16 | (unsigned)((con.k >> 8 & 255) * a) << 8 | (unsigned)((con.k & 255) * a); }
static void con_disegna(double pieno, double alone)
{
    static GC gc; static int gc_argb = -1; if (gc_argb != con.argb) { if (gc) XFreeGC(d, gc); gc = XCreateGC(d, con.f[0], 0, NULL); gc_argb = con.argb; }
    int T = con.T, C = con.C, L = con.r.w + 2 * T, H = con.r.h + 2 * T; if (!con.argb) {      /* senza compositore: gli stessi due fili, senza sfumature */
        XRectangle q[121]; int n = striscie(q, 0, 0, L - 2, H - 2, con.rag ? con.rag + T - 1 : 0), dx[4] = { 0, 0, 0, L - T }, dy[4] = { 0, H - C, C, C };
        for (int i = 0; i < 4; i++) { XSetForeground(d, gc, 0x202124); XFillRectangle(d, con.f[i], gc, 0, 0, L, H); XSetForeground(d, gc, con.k); XRectangle z[121]; for (int j = 0; j < n; j++) { z[j] = q[j]; z[j].x += 1 - dx[i]; z[j].y += 1 - dy[i]; } XFillRectangles(d, con.f[i], gc, z, n); } return;
    }
    for (int j = 0; j < T; j++) {
        XSetForeground(d, gc, con_tinta(con_alfa(T - j - .5, pieno, alone), con_ombra(T - j - .5) * pieno)); XFillRectangle(d, con.f[0], gc, C, j, L - 2 * C, 1); XFillRectangle(d, con.f[1], gc, C, C - 1 - j, L - 2 * C, 1); XFillRectangle(d, con.f[2], gc, j, 0, 1, H - 2 * C); XFillRectangle(d, con.f[3], gc, T - 1 - j, 0, 1, H - 2 * C);
    }
    XVisualInfo v; if (!XMatchVisualInfo(d, DefaultScreen(d), 32, TrueColor, &v)) return;
    for (int q = 0; q < 4; q++) {      /* i quattro angoli, sfumati */
        XImage *im = XCreateImage(d, v.visual, 32, ZPixmap, 0, malloc((size_t)C * C * 4), C, C, 32, 0); if (!im) return;
        for (int y = 0; y < C; y++) for (int x = 0; x < C; x++) { double dist = hypot(C - x - .5, C - y - .5) - con.rag, dentro_ = dist + 1.2; dentro_ = dentro_ < 0 ? 0 : dentro_ > 1 ? 1 : dentro_; XPutPixel(im, q & 1 ? C - 1 - x : x, q >> 1 ? C - 1 - y : y, con_tinta(con_alfa(dist, pieno, alone) * dentro_, con_ombra(dist) * pieno)); }
        XPutImage(d, con.f[q >> 1], gc, im, 0, 0, q & 1 ? L - C : 0, 0, C, C); XDestroyImage(im);
    }
}
static void con_crea(int argb)
{
    XVisualInfo v; if (con.c_e) for (int i = 0; i < 4; i++) XDestroyWindow(d, con.f[i]);
    XSetWindowAttributes at = { .override_redirect = True, .border_pixel = 0, .background_pixmap = None }; int prof = CopyFromParent; Visual *vi = CopyFromParent; con.argb = argb;
    if (argb && XMatchVisualInfo(d, DefaultScreen(d), 32, TrueColor, &v)) { prof = 32; vi = v.visual; if (!con.col) con.col = XCreateColormap(d, radice, vi, AllocNone); at.colormap = con.col; } else con.argb = 0;
    for (int i = 0; i < 4; i++) { con.f[i] = XCreateWindow(d, radice, 0, 0, 4, 4, 0, prof, InputOutput, vi, CWOverrideRedirect | CWBorderPixel | CWBackPixel | (con.argb ? CWColormap : 0), &at); XStoreName(d, con.f[i], "vetro-contorno"); XShapeCombineRectangles(d, con.f[i], ShapeInput, 0, 0, NULL, 0, ShapeSet, Unsorted); }
    con.c_e = 1; con.su = 0;
}
static void con_metti(void)      /* posizione, forma e ordine */
{
    int T = con.T = spessore + (con.argb ? ALONE : 1), rag = con.rag = con.massima ? 0 : raggio, C = con.C = T + rag, x = con.r.x - T, y = con.r.y - T, L = con.r.w + 2 * T, H = con.r.h + 2 * T;
    Rett s[4] = { { x, y, L, C }, { x, y + H - C, L, C }, { x, y + C, T, H - 2 * C }, { x + L - T, y + C, T, H - 2 * C } }; XWindowChanges o = { .sibling = con.sopra ? con.sopra : con.corn, .stack_mode = con.sopra ? Below : Above };
    for (int i = 0; i < 4; i++) {
        XMoveResizeWindow(d, con.f[i], s[i].x, s[i].y, s[i].w > 0 ? s[i].w : 1, s[i].h > 0 ? s[i].h : 1);
        if (!con.argb) { XRectangle a[121], b[121]; int n = striscie(a, 0, 0, L, H, rag ? rag + T : 0), m = striscie(b, T, T, con.r.w, con.r.h, rag); XShapeCombineRectangles(d, con.f[i], ShapeBounding, x - s[i].x, y - s[i].y, a, n, ShapeSet, Unsorted); XShapeCombineRectangles(d, con.f[i], ShapeBounding, x - s[i].x, y - s[i].y, b, m, ShapeSubtract, Unsorted); }
        XConfigureWindow(d, con.f[i], CWSibling | CWStackMode, &o);
    }
}
static void con_aggiorna(void)
{
    con.quando = 0; if (!evidenzia) { con_via(); return; }
    unsigned long n; Window w = 0; con.sopra = 0; XWindowAttributes a; long *p = leggi(radice, "_VETRO_SCELTA", &n);
    if (p && n >= 2 && XGetWindowAttributes(d, p[1], &a) && a.map_state == IsViewable) { w = p[0]; con.sopra = p[1]; } if (p) XFree(p);
    if (!con.sopra && (p = leggi(radice, "_NET_ACTIVE_WINDOW", &n))) { w = n ? p[0] : 0; XFree(p); }
    if (!w || sospesi() || !XGetWindowAttributes(d, w, &a) || a.map_state != IsViewable || ha_atomo(w, "_NET_WM_WINDOW_TYPE", "_NET_WM_WINDOW_TYPE_DESKTOP") || ha_atomo(w, "_NET_WM_WINDOW_TYPE", "_NET_WM_WINDOW_TYPE_DOCK") || ha_atomo(w, "_NET_WM_STATE", "_NET_WM_STATE_FULLSCREEN")) { con_via(); con.w = 0; return; }
    long bo[4] = { 0 }, om[4] = { 0 }; Rett r = geometria(w); quattro(w, "_NET_FRAME_EXTENTS", bo); quattro(w, "_GTK_FRAME_EXTENTS", om); r.x += om[0] - bo[0]; r.y += om[2] - bo[2]; r.w += bo[0] + bo[1] - om[0] - om[1]; r.h += bo[2] + bo[3] - om[2] - om[3];
    int x, y, premuto = (cursore(&x, &y) & (Button1Mask | Button2Mask | Button3Mask)) != 0, stessa = w == con.w;
    if (premuto && stessa && (con.trascina || memcmp(&r, &con.m, sizeof r))) { con.trascina = 1; con.m = r; con_via(); con.quando = adesso() + 80; return; }      /* mentre si trascina sparisce, e torna al rilascio */
    con.trascina = 0; con.m = r; con.corn = cornice_di(w); con.massima = ha_atomo(w, "_NET_WM_STATE", "_NET_WM_STATE_MAXIMIZED_VERT") && ha_atomo(w, "_NET_WM_STATE", "_NET_WM_STATE_MAXIMIZED_HORZ");
    int nuova = w != con.ultima, breve = !con.sopra && (evidenzia == 2 || con.massima); con.w = con.ultima = w; if (breve && !nuova && !con.da) { con_via(); return; }      /* a tutto schermo un filo fisso darebbe solo fastidio */
    int k; XRRMonitorInfo *mi = XRRGetMonitors(d, radice, True, &k); for (int i = 0; mi && i < k; i++) {      /* contro il bordo dello schermo il filo passa dentro */
        Rett s = { mi[i].x, mi[i].y, mi[i].width, mi[i].height }; if (!dentro(s, r.x + r.w / 2, r.y + r.h / 2)) continue; int e;
        if ((e = s.x + spessore - r.x) > 0 && e <= spessore) { r.x += e; r.w -= e; } if ((e = s.y + spessore - r.y) > 0 && e <= spessore) { r.y += e; r.h -= e; } if ((e = r.x + r.w + spessore - s.x - s.w) > 0 && e <= spessore) r.w -= e; if ((e = r.y + r.h + spessore - s.y - s.h) > 0 && e <= spessore) r.h -= e; break; } if (mi) XRRFreeMonitors(mi);
    char sel[24]; snprintf(sel, sizeof sel, "_NET_WM_CM_S%d", DefaultScreen(d)); int argb = XGetSelectionOwner(d, A(sel)) != None; if (!con.c_e || argb != con.argb) con_crea(argb);
    con.k = (unsigned)numero_di(radice, "_VETRO_ACCENTO", 0xf5f4f2) & 0xffffff; if ((con.k >> 16 & 255) * .3 + (con.k >> 8 & 255) * .59 + (con.k & 255) * .11 < 60) con.k = 0xf5f4f2;
    con.r = r; con_metti(); if (nuova) con.da = adesso(); con_disegna(1, nuova ? 1 : con.da ? .5 : 0); if (!con.su) for (int i = 0; i < 4; i++) XMapWindow(d, con.f[i]); con.su = 1; con_disegna(1, nuova ? 1 : con.da ? .5 : 0);
}
static void con_presto(double fra) { double t = adesso() + fra; if (!con.quando || con.quando > t) con.quando = t; }
static void con_evento(const XEvent *e)
{
    static Atom q[6]; if (!*q) { q[0] = A("_NET_ACTIVE_WINDOW"); q[1] = A("_VETRO_SCELTA"); q[2] = A("_NET_SHOWING_DESKTOP"); q[3] = A("_VETRO_ACCENTO"); q[4] = A("_VETRO_PROFILO"); q[5] = A("_NET_CURRENT_DESKTOP"); } if (!evidenzia) return;
    if (e->type == PropertyNotify && e->xproperty.window == radice) { for (int i = 0; i < 6; i++) if (e->xproperty.atom == q[i]) con_presto(12); }      /* si aspetta un attimo: cambi vicini contano per uno */
    else if (e->type == ConfigureNotify && e->xconfigure.event == radice && con.w && e->xconfigure.window == con.corn && !(con.trascina && con.quando)) con_presto(4);
    else if ((e->type == MapNotify && e->xmap.window == con.corn) || (e->type == UnmapNotify && e->xunmap.window == con.corn)) con_presto(4);
}
static int con_giro(void)
{
    double ora = adesso(); if (con.quando && ora >= con.quando) con_aggiorna(); int a = con.quando ? (int)(con.quando - ora) + 1 : -1, f = -1; if (!con.su || !con.da) return a;
    double t = ora - con.da; int breve = !con.sopra && (evidenzia == 2 || con.massima); double alone = t < SVANISCE ? 1 - t / SVANISCE : 0;
    if (alone > 0) { con_disegna(1, con.argb ? alone : 0); f = 16; } else if (!breve) { con_disegna(1, 0); if (!con.sopra || evidenzia == 1) con.da = 0; } else if (t < LAMPO) { con_disegna(1, 0); f = (int)(LAMPO - t) + 1; } else if (t < LAMPO + 220 && con.argb) { con_disegna(1 - (t - LAMPO) / 220, 0); f = 16; } else con_via();
    return a < 0 || (f >= 0 && f < a) ? f : a;
}
