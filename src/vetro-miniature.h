/* SPDX-License-Identifier: GPL-3.0-only */
/* Miniature delle finestre: il compositore tiene gia ogni finestra in una pixmap,
 * qui la si rimpicciolisce sul posto e se ne copia solo il risultato. Le finestre
 * ridotte o in altri spazi non hanno pixmap: vale l'ultima immagine presa. */
#pragma once
#include <X11/Xlib.h>
#include <X11/extensions/Xcomposite.h>
#include <cairo-xlib.h>
#include <gdk/gdkx.h>
#include <libwnck/libwnck.h>

static long *mini_prop(Display *d, Window w, const char *n)
{
    Atom t; int f; unsigned long k, r; unsigned char *p = NULL; if (XGetWindowProperty(d, w, XInternAtom(d, n, False), 0, 4, False, AnyPropertyType, &t, &f, &k, &r, &p) != Success) return NULL;
    if (f != 32 || k < 4) { if (p) XFree(p); return NULL; } return (long *)p;
}
/* Immagine grande al massimo l x a pixel, o NULL */
static cairo_surface_t *miniatura(WnckWindow *w, int l, int a)
{
    static int c_e = -1; GdkDisplay *g = gdk_display_get_default(); Display *d = GDK_DISPLAY_XDISPLAY(g); Window id = wnck_window_get_xid(w), fr = id, rad, su = None, *fi, q; unsigned n; XWindowAttributes f, c; Pixmap p = None; int x = 0, y = 0, L, A;
    if (c_e < 0) { int e, r, M = 0, m = 2; c_e = XCompositeQueryExtension(d, &e, &r) && XCompositeQueryVersion(d, &M, &m) && (M > 0 || m >= 2); } if (!c_e) return NULL;
    gdk_x11_display_error_trap_push(g);
    while (XQueryTree(d, fr, &rad, &su, &fi, &n)) { if (fi) XFree(fi); if (!su || su == rad) break; fr = su; }
    if (XGetWindowAttributes(d, fr, &f) && f.map_state == IsViewable && XGetWindowAttributes(d, id, &c) && c.map_state == IsViewable && XTranslateCoordinates(d, id, fr, 0, 0, &x, &y, &q)) p = XCompositeNameWindowPixmap(d, fr);
    long *o = p ? mini_prop(d, id, "_GTK_FRAME_EXTENTS") : NULL; if (gdk_x11_display_error_trap_pop(g)) { if (o) XFree(o); if (p) { gdk_x11_display_error_trap_push(g); XFreePixmap(d, p); gdk_x11_display_error_trap_pop_ignored(g); } return NULL; } if (!p) return NULL;
    x += f.border_width; y += f.border_width; L = c.width; A = c.height; if (o) { x += o[0]; y += o[2]; L -= o[0] + o[1]; A -= o[2] + o[3]; XFree(o); }
    double k = MIN(1, MIN((double)l / MAX(L, 1), (double)a / MAX(A, 1))); int fl = MAX(1, (int)(L * k + .5)), fa = MAX(1, (int)(A * k + .5)); cairo_surface_t *r = NULL;
    if (L > 0 && A > 0) {
        gdk_x11_display_error_trap_push(g); cairo_surface_t *s = cairo_xlib_surface_create(d, p, f.visual, f.width + 2 * f.border_width, f.height + 2 * f.border_width); double ox = x, oy = y;
        for (; L > fl * 2 && A > fa * 2; L /= 2, A /= 2, ox = oy = 0) {      /* a meta per volta: ogni pixel conta, niente seghettature */
            cairo_surface_t *m = cairo_surface_create_similar(s, CAIRO_CONTENT_COLOR, L / 2, A / 2); cairo_t *e = cairo_create(m); cairo_scale(e, .5, .5); cairo_set_source_surface(e, s, -ox, -oy); cairo_pattern_set_filter(cairo_get_source(e), CAIRO_FILTER_BILINEAR); cairo_paint(e); cairo_destroy(e); cairo_surface_destroy(s); s = m; }
        r = cairo_image_surface_create(CAIRO_FORMAT_RGB24, fl, fa); cairo_surface_t *m = cairo_surface_create_similar(s, CAIRO_CONTENT_COLOR, fl, fa); cairo_t *e = cairo_create(m); cairo_scale(e, (double)fl / L, (double)fa / A); cairo_set_source_surface(e, s, -ox, -oy); cairo_pattern_set_filter(cairo_get_source(e), CAIRO_FILTER_BILINEAR); cairo_pattern_set_extend(cairo_get_source(e), CAIRO_EXTEND_PAD); cairo_paint(e); cairo_destroy(e);
        e = cairo_create(r); cairo_set_source_surface(e, m, 0, 0); cairo_paint(e); cairo_destroy(e); cairo_surface_destroy(m); cairo_surface_destroy(s); gboolean male = cairo_surface_status(r) != CAIRO_STATUS_SUCCESS; if (gdk_x11_display_error_trap_pop(g) || male) { cairo_surface_destroy(r); r = NULL; }
    }
    gdk_x11_display_error_trap_push(g); XFreePixmap(d, p); gdk_x11_display_error_trap_pop_ignored(g); return r;
}
#define MINI_L 320
#define MINI_A 200
static cairo_surface_t *mini_ultima(WnckWindow *w) { return g_object_get_data(G_OBJECT(w), "vetro-mini"); }
static cairo_surface_t *mini_ricorda(WnckWindow *w)      /* la rifa se si puo; resta attaccata alla finestra */
{
    cairo_surface_t *s = miniatura(w, MINI_L, MINI_A); if (s) g_object_set_data_full(G_OBJECT(w), "vetro-mini", s, (GDestroyNotify)cairo_surface_destroy); return mini_ultima(w);
}
