/* SPDX-License-Identifier: GPL-3.0-only */
/* vetro-cattura: prende una parte dello schermo, la copia subito e ci lascia
 * disegnare sopra. Con "colore" legge il colore di un punto.
 *   vetro-cattura            trascina un'area, o clic su una finestra; Invio: tutto
 *   vetro-cattura schermo    tutto lo schermo; "finestra": quella in uso
 *   vetro-cattura colore     contagocce
 * Lo schermo si ferma all'avvio: menu e video restano com'erano in quel momento. */
#include "vetro-lingua.h"
#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <gdk/gdkkeysyms.h>
#include <gdk/gdkx.h>
#include <gtk/gtk.h>
#ifdef __GLIBC__
#include <malloc.h>
#endif
#include <math.h>
#include <string.h>

typedef struct { double x, y; } Punto;
typedef struct { int tipo, col; GArray *p; char *testo; } Segno;
enum { NESSUNO, PENNA, FRECCIA, RETTANGOLO, EVIDENZIA, SFOCA, TESTO, N_STRUM, B_ANNULLA = N_STRUM, B_SALVA, B_COPIA, B_CHIUDI, B_COL };
static const char *const DICE[] = { "", D("Penna (1)", "Pen (1)"), D("Freccia (2)", "Arrow (2)"), D("Rettangolo (3)", "Rectangle (3)"), D("Evidenziatore (4)", "Highlighter (4)"), D("Sfoca (5)", "Blur (5)"), D("Testo (6)", "Text (6)"), D("Annulla l'ultimo segno (Ctrl+Z)", "Undo the last mark (Ctrl+Z)"), D("Salva in Immagini/Schermate (Ctrl+S)", "Save to Pictures/Screenshots (Ctrl+S)"), D("Copia e chiudi (Invio)", "Copy and close (Enter)"), D("Chiudi (Esc)", "Close (Esc)"), D("Colore del segno (C)", "Mark color (C)") };
static const double COL[][3] = { { 1, .27, .23 }, { 1, .8, .1 }, { .25, .85, .45 }, { .25, .6, 1 }, { 1, 1, 1 }, { .08, .08, .1 } };
#define N_COL 6
typedef struct { GdkRectangle r; int id; } Tasto;

static GtkWidget *fin;
static cairo_surface_t *sul_server; static cairo_surface_t *schermo;             /* la fotografia, in pixel veri */
static GdkPixbuf *foto;
static int L, A, sc = 1, colore, strum, col, sopra = -1, n_tasti;
static GdkRectangle *win; static int n_win;
static GdkRectangle sel, barra; static gboolean scelta, tira; static Punto da, ora;
static GList *segni; static Segno *corrente;
static Tasto tasti[32];
static GBytes *png; static char *testo_app; static gboolean mia;

/* ---------- finestre sotto il cursore ---------- */
static long *leggi(Display *d, Window w, const char *n, unsigned long *k)
{
    Atom t; int f; unsigned long r; unsigned char *p = NULL; *k = 0; if (XGetWindowProperty(d, w, XInternAtom(d, n, False), 0, 4096, False, AnyPropertyType, &t, &f, k, &r, &p) != Success) return NULL;
    if (f != 32 || !*k) { if (p) XFree(p); *k = 0; return NULL; } return (long *)p;
}
static gboolean riquadro(Display *d, Window w, GdkRectangle *r)      /* la parte visibile: con la cornice, senza l'ombra */
{
    XWindowAttributes a; Window c; int x, y; unsigned long n; long *p; if (!XGetWindowAttributes(d, w, &a) || a.map_state != IsViewable) return FALSE;
    XTranslateCoordinates(d, w, DefaultRootWindow(d), 0, 0, &x, &y, &c); int l = a.width, h = a.height;
    if ((p = leggi(d, w, "_NET_FRAME_EXTENTS", &n))) { if (n >= 4) { x -= p[0]; y -= p[2]; l += p[0] + p[1]; h += p[2] + p[3]; } XFree(p); }
    if ((p = leggi(d, w, "_GTK_FRAME_EXTENTS", &n))) { if (n >= 4) { x += p[0]; y += p[2]; l -= p[0] + p[1]; h -= p[2] + p[3]; } XFree(p); }
    GdkRectangle t = { 0, 0, L, A }, q = { x / sc, y / sc, l / sc, h / sc }; return gdk_rectangle_intersect(&q, &t, r);
}
static void trova_finestre(void)
{
    Display *d = GDK_DISPLAY_XDISPLAY(gdk_display_get_default()); unsigned long n; long *p = leggi(d, DefaultRootWindow(d), "_NET_CLIENT_LIST_STACKING", &n); if (!p) p = leggi(d, DefaultRootWindow(d), "_NET_CLIENT_LIST", &n); win = g_new0(GdkRectangle, n + 1);
    gdk_x11_display_error_trap_push(gdk_display_get_default()); for (unsigned long i = n; i-- > 0;) if (riquadro(d, p[i], &win[n_win]) && win[n_win].width > 8) n_win++;      /* la piu alta per prima */
    gdk_x11_display_error_trap_pop_ignored(gdk_display_get_default()); if (p) XFree(p);
}
static GdkRectangle in_uso(void)
{
    Display *d = GDK_DISPLAY_XDISPLAY(gdk_display_get_default()); unsigned long n; long *p = leggi(d, DefaultRootWindow(d), "_NET_ACTIVE_WINDOW", &n); GdkRectangle r = { 0, 0, L, A };
    gdk_x11_display_error_trap_push(gdk_display_get_default()); if (p && p[0] && (!riquadro(d, p[0], &r) || r.width < 1)) r = (GdkRectangle){ 0, 0, L, A }; gdk_x11_display_error_trap_pop_ignored(gdk_display_get_default()); if (p) XFree(p); return r;
}
static GdkRectangle sotto(Punto p) { for (int i = 0; i < n_win; i++) if (p.x >= win[i].x && p.y >= win[i].y && p.x < win[i].x + win[i].width && p.y < win[i].y + win[i].height) return win[i]; return (GdkRectangle){ 0, 0, L, A }; }
static GdkRectangle monitor_di(double x, double y) { GdkRectangle r; gdk_monitor_get_geometry(gdk_display_get_monitor_at_point(gdk_display_get_default(), (int)x, (int)y), &r); return r; }

/* ---------- segni ---------- */
static void segno_via(gpointer p) { Segno *s = p; g_array_free(s->p, TRUE); g_free(s->testo); g_free(s); }
static void scrivi(cairo_t *c, const char *t, double x, double y, int corpo, gboolean grasso, int *l, int *h)
{
    PangoLayout *p = pango_cairo_create_layout(c); char *f = g_strdup_printf("Sans %s%dpx", grasso ? "Bold " : "", corpo); PangoFontDescription *d = pango_font_description_from_string(f); pango_layout_set_font_description(p, d); pango_layout_set_text(p, t, -1);
    pango_layout_get_pixel_size(p, l, h); cairo_move_to(c, x, y); pango_cairo_show_layout(c, p); pango_font_description_free(d); g_free(f); g_object_unref(p);
}
static void disegna_segno(cairo_t *c, Segno *s)
{
    Punto *p = (Punto *)s->p->data; int n = s->p->len; const double *k = COL[s->col]; if (!n) return; Punto a = p[0], z = p[n - 1]; double x = MIN(a.x, z.x), y = MIN(a.y, z.y), l = fabs(z.x - a.x), h = fabs(z.y - a.y);
    cairo_save(c); cairo_set_source_rgb(c, k[0], k[1], k[2]); cairo_set_line_cap(c, CAIRO_LINE_CAP_ROUND); cairo_set_line_join(c, CAIRO_LINE_JOIN_ROUND); cairo_set_line_width(c, 3.5);
    if (s->tipo == PENNA || s->tipo == EVIDENZIA) {
        if (s->tipo == EVIDENZIA) { cairo_set_line_width(c, 18); cairo_set_source_rgba(c, k[0], k[1], k[2], .38); cairo_set_line_cap(c, CAIRO_LINE_CAP_BUTT); }
        cairo_move_to(c, p[0].x, p[0].y); if (n == 1) cairo_line_to(c, p[0].x + .1, p[0].y); for (int i = 1; i < n - 1; i++) { Punto m = { (p[i].x + p[i+1].x) / 2, (p[i].y + p[i+1].y) / 2 }; double ux, uy; cairo_get_current_point(c, &ux, &uy); cairo_curve_to(c, ux + 2 * (p[i].x - ux) / 3, uy + 2 * (p[i].y - uy) / 3, m.x + 2 * (p[i].x - m.x) / 3, m.y + 2 * (p[i].y - m.y) / 3, m.x, m.y); }
        cairo_line_to(c, z.x, z.y); cairo_stroke(c);
    } else if (s->tipo == RETTANGOLO) { cairo_rectangle(c, x, y, l, h); cairo_stroke(c); }
    else if (s->tipo == FRECCIA) {
        double g = atan2(z.y - a.y, z.x - a.x), d = hypot(z.x - a.x, z.y - a.y), t = MIN(17, d * .6); if (d > 3) { cairo_set_line_width(c, 4); cairo_move_to(c, a.x, a.y); cairo_line_to(c, z.x - t * .7 * cos(g), z.y - t * .7 * sin(g)); cairo_stroke(c); cairo_move_to(c, z.x, z.y); cairo_line_to(c, z.x - t * cos(g - .5), z.y - t * sin(g - .5)); cairo_line_to(c, z.x - t * cos(g + .5), z.y - t * sin(g + .5)); cairo_close_path(c); cairo_fill(c); }
    } else if (s->tipo == SFOCA) {      /* quadrettoni grandi, dalla media dei pixel: non si torna indietro */
        cairo_surface_flush(schermo); const guchar *d = cairo_image_surface_get_data(schermo); int st = cairo_image_surface_get_stride(schermo), W = L * sc, H = A * sc, q = 14 * sc, x0 = MAX(0, (int)(x * sc)), y0 = MAX(0, (int)(y * sc)), x1 = MIN(W, (int)((x + l) * sc)), y1 = MIN(H, (int)((y + h) * sc)); cairo_set_antialias(c, CAIRO_ANTIALIAS_NONE);
        for (int by = y0; by < y1; by += q) for (int bx = x0; bx < x1; bx += q) {
            guint64 R = 0, G = 0, B = 0, m = 0; int ex = MIN(bx + q, x1), ey = MIN(by + q, y1); for (int v = by; v < ey; v++) { const guint32 *r = (const guint32 *)(d + v * st); for (int u = bx; u < ex; u++) { R += r[u] >> 16 & 255; G += r[u] >> 8 & 255; B += r[u] & 255; m++; } }
            if (m) { cairo_set_source_rgb(c, R / 255. / m, G / 255. / m, B / 255. / m); cairo_rectangle(c, (double)bx / sc, (double)by / sc, (double)(ex - bx) / sc, (double)(ey - by) / sc); cairo_fill(c); } }
    } else if (s->tipo == TESTO) { int w, r; char *t = s == corrente ? g_strconcat(s->testo, "▏", NULL) : g_strdup(s->testo); scrivi(c, t, a.x, a.y - 12, 20, TRUE, &w, &r); g_free(t); }
    cairo_restore(c);
}
static GdkPixbuf *risultato(void)
{
    cairo_surface_t *s = cairo_image_surface_create(CAIRO_FORMAT_RGB24, sel.width * sc, sel.height * sc); cairo_t *c = cairo_create(s); cairo_set_source_surface(c, schermo, -sel.x * sc, -sel.y * sc); cairo_paint(c);
    cairo_scale(c, sc, sc); cairo_translate(c, -sel.x, -sel.y); for (GList *i = segni; i; i = i->next) disegna_segno(c, i->data); cairo_destroy(c); GdkPixbuf *p = gdk_pixbuf_get_from_surface(s, 0, 0, sel.width * sc, sel.height * sc); cairo_surface_destroy(s); return p;
}

/* ---------- appunti ---------- */
/* La copia vive in chi l'ha fatta. Se nel pannello c'e il plugin degli appunti ci pensa lui e si esce
 * appena l'ha letta; altrimenti si resta, senza finestre, finche qualcun altro non copia. */
static gboolean custodita(void)
{
    if (png && g_bytes_get_size(png) > (16 << 20)) return FALSE;      /* oltre, il plugin non la tiene */
    char *f = g_build_filename(g_get_user_config_dir(), "vetro", "pannello.ini", NULL), *t = NULL; gboolean r = FALSE; if (g_file_get_contents(f, &t, NULL, NULL)) r = g_regex_match_simple("^(inizio|centro|fine) *=.*\\bappunti\\b", t, G_REGEX_MULTILINE, 0) && !g_regex_match_simple("^immagini *= *no", t, G_REGEX_MULTILINE, 0); g_free(f); g_free(t);
    if (r) { GDBusConnection *b = g_bus_get_sync(G_BUS_TYPE_SESSION, NULL, NULL); GVariant *v = b ? g_dbus_connection_call_sync(b, "org.freedesktop.DBus", "/", "org.freedesktop.DBus", "NameHasOwner", g_variant_new("(s)", "org.vetro.Pannello"), G_VARIANT_TYPE("(b)"), 0, 1000, NULL, NULL) : NULL; if (v) { g_variant_get(v, "(b)", &r); g_variant_unref(v); } else r = FALSE; }
    return r;
}
static gboolean esci(gpointer x) { (void)x; gtk_main_quit(); return G_SOURCE_REMOVE; }
static void dai(GtkClipboard *c, GtkSelectionData *s, guint info, gpointer x)
{
    (void)c; (void)x; if (testo_app) { gtk_selection_data_set_text(s, testo_app, -1); return; } if (!png) return;
    gsize n; const guchar *d = g_bytes_get_data(png, &n); if (info == 0) gtk_selection_data_set(s, gtk_selection_data_get_target(s), 8, d, n);
    else { GInputStream *i = g_memory_input_stream_new_from_bytes(png); GdkPixbuf *p = gdk_pixbuf_new_from_stream(i, NULL, NULL); if (p) { gtk_selection_data_set_pixbuf(s, p); g_object_unref(p); } g_object_unref(i); }
}
static void persa(GtkClipboard *c, gpointer x) { (void)c; (void)x; mia = FALSE; if (!fin) gtk_main_quit(); }
static void copia(void)
{
    GtkTargetList *l = gtk_target_list_new(NULL, 0); int n; if (png) { g_bytes_unref(png); png = NULL; }
    if (testo_app) gtk_target_list_add_text_targets(l, 0);
    else { GdkPixbuf *p = risultato(); char *d; gsize k; if (gdk_pixbuf_save_to_buffer(p, &d, &k, "png", NULL, "compression", "3", NULL)) png = g_bytes_new_take(d, k); g_object_unref(p); gtk_target_list_add(l, gdk_atom_intern("image/png", FALSE), 0, 0); gtk_target_list_add(l, gdk_atom_intern("image/bmp", FALSE), 0, 1); gtk_target_list_add(l, gdk_atom_intern("image/jpeg", FALSE), 0, 1); }
    GtkTargetEntry *t = gtk_target_table_new_from_list(l, &n); mia = gtk_clipboard_set_with_data(gtk_clipboard_get(GDK_SELECTION_CLIPBOARD), t, n, dai, persa, NULL); gtk_target_table_free(t, n); gtk_target_list_unref(l);
}
static void chiudi(void)
{
    gdk_seat_ungrab(gdk_display_get_default_seat(gdk_display_get_default())); GtkWidget *f = fin; fin = NULL; if (f) gtk_widget_destroy(f); if (schermo) cairo_surface_destroy(schermo); schermo = NULL; if (sul_server) cairo_surface_destroy(sul_server); sul_server = NULL; g_clear_object(&foto); gdk_display_flush(gdk_display_get_default());
#ifdef __GLIBC__
    malloc_trim(0);
#endif
    if (!mia) g_idle_add(esci, NULL); else if (custodita()) g_timeout_add(1500, esci, NULL);
}
static void salva(void)
{
    const char *im = g_get_user_special_dir(G_USER_DIRECTORY_PICTURES); char *d = g_build_filename(im ? im : g_get_home_dir(), T("Schermate", "Screenshots"), NULL); GDateTime *t = g_date_time_new_now_local(); char *n = g_date_time_format(t, T("Schermata %Y-%m-%d %H-%M-%S.png", "Screenshot %Y-%m-%d %H-%M-%S.png")), *f = g_build_filename(d, n, NULL); GError *e = NULL; if (segni || !png) copia(); g_mkdir_with_parents(d, 0755);
    gsize k = 0; const char *b = png ? g_bytes_get_data(png, &k) : ""; gboolean ok = png && g_file_set_contents(f, b, k, &e); GDBusConnection *c = g_bus_get_sync(G_BUS_TYPE_SESSION, NULL, NULL);
    if (c) { GVariantBuilder a, h; g_variant_builder_init(&a, G_VARIANT_TYPE("as")); g_variant_builder_init(&h, G_VARIANT_TYPE("a{sv}")); if (ok) g_variant_builder_add(&h, "{sv}", "image-path", g_variant_new_string(f)); char *u = g_filename_to_uri(d, NULL, NULL), *m = ok ? g_markup_printf_escaped("%s", n) : g_markup_escape_text(e ? e->message : "", -1); g_free(u);
        g_dbus_connection_call_sync(c, "org.freedesktop.Notifications", "/org/freedesktop/Notifications", "org.freedesktop.Notifications", "Notify", g_variant_new("(susssasa{sv}i)", T("Cattura", "Capture"), 0, "camera-photo-symbolic", ok ? T("Salvata in Immagini › Schermate", "Saved to Pictures › Screenshots") : T("Non salvata", "Not saved"), m, &a, &h, -1), NULL, 0, 2000, NULL, NULL); g_free(m); }
    g_clear_error(&e); g_free(d); g_free(n); g_free(f); g_date_time_unref(t); if (ok) chiudi();
}

/* ---------- barra degli attrezzi ---------- */
static void tondo(cairo_t *c, double x, double y, double l, double a, double r) { cairo_new_sub_path(c); cairo_arc(c, x + l - r, y + r, r, -G_PI / 2, 0); cairo_arc(c, x + l - r, y + a - r, r, 0, G_PI / 2); cairo_arc(c, x + r, y + a - r, r, G_PI / 2, G_PI); cairo_arc(c, x + r, y + r, r, G_PI, 1.5 * G_PI); cairo_close_path(c); }
static void disponi(void)
{
    static const int ord[] = { PENNA, FRECCIA, RETTANGOLO, EVIDENZIA, SFOCA, TESTO, -1, B_COL, B_COL + 1, B_COL + 2, B_COL + 3, B_COL + 4, B_COL + 5, -1, B_ANNULLA, B_SALVA, B_COPIA, B_CHIUDI }; int l = 12; for (guint i = 0; i < G_N_ELEMENTS(ord); i++) l += ord[i] < 0 ? 12 : ord[i] >= B_COL ? 24 : 34;
    GdkRectangle m = monitor_di(sel.x + sel.width / 2., sel.y + sel.height / 2.); int h = 44, x = CLAMP(sel.x + (sel.width - l) / 2, m.x + 8, MAX(m.x + 8, m.x + m.width - l - 8)), y = sel.y + sel.height + 10; if (y + h > m.y + m.height - 8) y = sel.y - h - 10; if (y < m.y + 8) y = m.y + m.height - h - 18;      /* sotto, sopra, o dentro se non c'e posto */
    barra = (GdkRectangle){ x, y, l, h }; n_tasti = 0; x += 6; for (guint i = 0; i < G_N_ELEMENTS(ord); i++) { if (ord[i] < 0) { x += 12; continue; } int w = ord[i] >= B_COL ? 24 : 34; tasti[n_tasti++] = (Tasto){ { x, y + 5, w, 34 }, ord[i] }; x += w; }
}
static void icona(cairo_t *c, int id, double x, double y)      /* disegni a tratto, 18x18 attorno a (x, y) */
{
    cairo_save(c); cairo_translate(c, x, y); cairo_set_line_width(c, 1.7); cairo_set_line_cap(c, CAIRO_LINE_CAP_ROUND); cairo_set_line_join(c, CAIRO_LINE_JOIN_ROUND);
#define M(a, b) cairo_move_to(c, a, b)
#define V(a, b) cairo_line_to(c, a, b)
    if (id == PENNA) { M(-7, 7); V(-6, 3); V(4, -7); V(7, -4); V(-3, 6); cairo_close_path(c); M(1.5, -4.5); V(4.5, -1.5); }
    else if (id == FRECCIA) { M(-7, 7); V(6.5, -6.5); M(-1, -7); V(7, -7); V(7, 1); }
    else if (id == RETTANGOLO) cairo_rectangle(c, -7, -5.5, 14, 11);
    else if (id == EVIDENZIA) { cairo_stroke(c); cairo_set_line_width(c, 6); cairo_set_line_cap(c, CAIRO_LINE_CAP_BUTT); M(-8, 0); V(8, 0); }
    else if (id == SFOCA) { for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) if ((i + j) % 2) cairo_rectangle(c, -7 + i * 3.6, -7 + j * 3.6, 3.4, 3.4); cairo_fill(c); }
    else if (id == TESTO) { M(-6, -4); V(-6, -7); V(6, -7); V(6, -4); M(0, -7); V(0, 7); M(-2.5, 7); V(2.5, 7); }
    else if (id == B_ANNULLA) { M(-7, -2); V(-3, -6); M(-7, -2); V(-3, 2); M(-7, -2); V(2, -2); cairo_arc(c, 2, 2.3, 4.3, -G_PI / 2, G_PI / 2); V(-2, 6.6); }
    else if (id == B_SALVA) { M(0, -7); V(0, 3); M(-4, -1); V(0, 3); V(4, -1); M(-7, 3); V(-7, 7); V(7, 7); V(7, 3); }
    else if (id == B_COPIA) { M(-7, 0); V(-2, 5.5); V(7, -5.5); }
    else if (id == B_CHIUDI) { M(-5.5, -5.5); V(5.5, 5.5); M(5.5, -5.5); V(-5.5, 5.5); }
    cairo_stroke(c); cairo_restore(c);
}
static void etichetta(cairo_t *c, const char *t, double x, double y)      /* x, y: centro in alto */
{
    int l, h; cairo_save(c); cairo_push_group(c); cairo_set_source_rgb(c, .96, .96, .95); scrivi(c, t, 0, 0, 13, FALSE, &l, &h); cairo_pattern_t *p = cairo_pop_group(c); cairo_pattern_destroy(p); GdkRectangle m = monitor_di(x, y); x = CLAMP(x - l / 2., m.x + 14, m.x + m.width - l - 14); y = CLAMP(y, m.y + 6, m.y + m.height - h - 12);
    tondo(c, x - 9, y - 4, l + 18, h + 8, 8); cairo_set_source_rgba(c, .1, .1, .125, .93); cairo_fill(c); cairo_set_source_rgb(c, .96, .96, .95); scrivi(c, t, x, y, 13, FALSE, &l, &h); cairo_restore(c);
}
static guint32 pixel(double x, double y) { int px = CLAMP((int)(x * sc), 0, L * sc - 1), py = CLAMP((int)(y * sc), 0, A * sc - 1); return ((guint32 *)(cairo_image_surface_get_data(schermo) + py * cairo_image_surface_get_stride(schermo)))[px] & 0xffffff; }
static void lente(cairo_t *c, gboolean grande)
{
    double z = grande ? 11 : 6, r = grande ? 66 : 48; GdkRectangle m = monitor_di(ora.x, ora.y); double x = ora.x + r + 22, y = ora.y + r + 22; if (x + r > m.x + m.width) x = ora.x - r - 22; if (y + r + 40 > m.y + m.height) y = ora.y - r - 40;
    int px = (int)(ora.x * sc), py = (int)(ora.y * sc); cairo_save(c); cairo_arc(c, x, y, r, 0, 2 * G_PI); cairo_clip(c); cairo_set_source_rgb(c, .1, .1, .12); cairo_paint(c); cairo_translate(c, x, y); cairo_scale(c, z, z); cairo_translate(c, -px - .5, -py - .5); cairo_set_source_surface(c, schermo, 0, 0);
    cairo_surface_set_device_scale(schermo, 1, 1); cairo_pattern_set_filter(cairo_get_source(c), CAIRO_FILTER_NEAREST); cairo_paint(c); cairo_restore(c);
    cairo_set_line_width(c, 1.5); cairo_rectangle(c, x - z / 2, y - z / 2, z, z); cairo_set_source_rgb(c, 0, 0, 0); cairo_stroke_preserve(c); cairo_set_source_rgb(c, 1, 1, 1); cairo_set_line_width(c, .8); cairo_stroke(c); cairo_arc(c, x, y, r, 0, 2 * G_PI); cairo_set_line_width(c, grande ? 5 : 2);
    guint32 k = pixel(ora.x, ora.y); if (grande) cairo_set_source_rgb(c, (k >> 16) / 255., (k >> 8 & 255) / 255., (k & 255) / 255.); else cairo_set_source_rgba(c, 1, 1, 1, .8); cairo_stroke(c); if (grande) { cairo_arc(c, x, y, r + 3, 0, 2 * G_PI); cairo_set_line_width(c, 1); cairo_set_source_rgba(c, 1, 1, 1, .7); cairo_stroke(c); }
    char *t = grande ? g_strdup_printf("#%06x", k) : tira ? g_strdup_printf("%d × %d", sel.width * sc, sel.height * sc) : g_strdup(T("Trascina, o clic su una finestra", "Drag, or click a window")); etichetta(c, t, x, y + r + 12); g_free(t);
}

/* ---------- finestra ---------- */
static gboolean disegna(GtkWidget *w, cairo_t *c, gpointer x)
{
    (void)x; if (!schermo) return FALSE;
    if (!sul_server) {      /* una copia nel server: muovendo la lente non si rimanda ogni volta tutta la fotografia */
        sul_server = gdk_window_create_similar_surface(gtk_widget_get_window(w), CAIRO_CONTENT_COLOR, L, A); cairo_t *q = cairo_create(sul_server); cairo_scale(q, 1. / sc, 1. / sc); cairo_set_source_surface(q, schermo, 0, 0); cairo_paint(q); cairo_destroy(q);
    }
    cairo_set_source_surface(c, sul_server, 0, 0); cairo_paint(c);
    if (colore) { lente(c, TRUE); return TRUE; }
    GdkRectangle r = scelta || tira ? sel : sotto(ora); cairo_set_fill_rule(c, CAIRO_FILL_RULE_EVEN_ODD); cairo_rectangle(c, 0, 0, L, A); cairo_rectangle(c, r.x, r.y, r.width, r.height); cairo_set_source_rgba(c, .04, .04, .06, .55); cairo_fill(c); cairo_set_fill_rule(c, CAIRO_FILL_RULE_WINDING);
    cairo_save(c); cairo_rectangle(c, sel.x, sel.y, sel.width, sel.height); if (scelta) { cairo_clip(c); for (GList *i = segni; i; i = i->next) disegna_segno(c, i->data); if (corrente) disegna_segno(c, corrente); } cairo_new_path(c); cairo_restore(c);
    cairo_rectangle(c, r.x - .5, r.y - .5, r.width + 1, r.height + 1); cairo_set_line_width(c, 1); cairo_set_source_rgba(c, 1, 1, 1, .85); cairo_stroke(c);
    if (!scelta) { lente(c, FALSE); return TRUE; }
    tondo(c, barra.x, barra.y, barra.width, barra.height, 13); cairo_set_source_rgba(c, .118, .122, .145, .97); cairo_fill_preserve(c); cairo_set_source_rgba(c, 1, 1, 1, .14); cairo_stroke(c);
    for (int i = 0; i < n_tasti; i++) {
        Tasto *t = &tasti[i]; double cx = t->r.x + t->r.width / 2., cy = t->r.y + 17; gboolean at = t->id == strum && strum;
        if (t->id >= B_COL) { const double *k = COL[t->id - B_COL]; cairo_arc(c, cx, cy, t->id - B_COL == col ? 8 : sopra == t->id ? 7 : 6, 0, 2 * G_PI); cairo_set_source_rgb(c, k[0], k[1], k[2]); cairo_fill_preserve(c); cairo_set_source_rgba(c, 1, 1, 1, t->id - B_COL == col ? 1 : .35); cairo_set_line_width(c, t->id - B_COL == col ? 2 : 1); cairo_stroke(c); continue; }
        if (at || sopra == t->id) { tondo(c, t->r.x + 1, t->r.y + 1, t->r.width - 2, 32, 9); cairo_set_source_rgba(c, .96, .96, .95, at ? .92 : .14); cairo_fill(c); }
        double g = at ? .11 : .96; cairo_set_source_rgba(c, g, g, g, t->id == B_ANNULLA && !segni ? .35 : 1); icona(c, t->id, cx, cy);
    }
    GdkRectangle m = monitor_di(barra.x + barra.width / 2., barra.y); gboolean su = barra.y < sel.y || barra.y + barra.height + 40 > m.y + m.height; etichetta(c, sopra > 0 ? TD(DICE[MIN(sopra, B_COL)]) : segni || corrente ? T("Invio copia · Ctrl+S salva · Esc chiude", "Enter copies · Ctrl+S saves · Esc closes") : T("Già copiata: incolla dove vuoi, oppure disegnaci sopra", "Already copied: paste it anywhere, or draw on it"), barra.x + barra.width / 2., su ? barra.y - 32 : barra.y + barra.height + 9); return TRUE;
}
static void ridisegna(void) { if (fin) gtk_widget_queue_draw(fin); }
static void fine_testo(void) { if (!corrente || corrente->tipo != TESTO) return; Segno *s = corrente; corrente = NULL; if (*s->testo) segni = g_list_append(segni, s); else segno_via(s); }
static void scegli(GdkRectangle r) { sel = r; scelta = TRUE; tira = FALSE; g_list_free_full(segni, segno_via); segni = NULL; disponi(); copia(); ridisegna(); }
static void annulla(void) { if (corrente) { segno_via(corrente); corrente = NULL; } else if (segni) { GList *u = g_list_last(segni); segno_via(u->data); segni = g_list_delete_link(segni, u); } }
static void prendi_colore(gboolean rgb) { guint32 k = pixel(ora.x, ora.y); testo_app = rgb ? g_strdup_printf("rgb(%u, %u, %u)", k >> 16, k >> 8 & 255, k & 255) : g_strdup_printf("#%06x", k); copia(); chiudi(); }
static void premi(int id)
{
    fine_testo(); if (id >= B_COL) col = id - B_COL; else if (id < N_STRUM) strum = strum == id ? NESSUNO : id;
    else if (id == B_ANNULLA) annulla(); else if (id == B_SALVA) { salva(); return; } else if (id == B_COPIA) { if (segni) copia(); chiudi(); return; } else { chiudi(); return; } ridisegna();
}
static void forma_cursore(void) { GdkWindow *g = fin ? gtk_widget_get_window(fin) : NULL; if (!g) return; static GdkCursor *cr, *fr; GdkDisplay *d = gdk_display_get_default(); if (!cr) { cr = gdk_cursor_new_from_name(d, "crosshair"); fr = gdk_cursor_new_from_name(d, "default"); } gdk_window_set_cursor(g, scelta && (sopra >= 0 || !strum) ? fr : cr); }
static gboolean giu(GtkWidget *w, GdkEventButton *e, gpointer x)
{
    (void)w; (void)x; ora = (Punto){ e->x, e->y }; if (e->type != GDK_BUTTON_PRESS) return TRUE; if (e->button == 3) { if (scelta) { fine_testo(); scelta = FALSE; strum = 0; g_list_free_full(segni, segno_via); segni = NULL; ridisegna(); } else chiudi(); return TRUE; } if (e->button != 1) return TRUE;
    if (colore) { prendi_colore((e->state & GDK_SHIFT_MASK) != 0); return TRUE; }
    if (scelta) {
        for (int i = 0; i < n_tasti; i++) { GdkRectangle r = tasti[i].r; if (e->x >= r.x && e->y >= r.y && e->x < r.x + r.width && e->y < r.y + r.height) { premi(tasti[i].id); return TRUE; } }
        if (e->x >= barra.x && e->y >= barra.y && e->x < barra.x + barra.width && e->y < barra.y + barra.height) return TRUE;
        if (strum) { fine_testo(); corrente = g_new0(Segno, 1); corrente->tipo = strum; corrente->col = col; corrente->p = g_array_new(FALSE, FALSE, sizeof(Punto)); corrente->testo = g_strdup(""); g_array_append_val(corrente->p, ora); ridisegna(); return TRUE; }
        scelta = FALSE; }      /* senza strumento si sceglie un'altra area */
    da = ora; tira = TRUE; sel = (GdkRectangle){ ora.x, ora.y, 0, 0 }; ridisegna(); return TRUE;
}
static gboolean muovi(GtkWidget *w, GdkEventMotion *e, gpointer x)
{
    (void)w; (void)x; Punto prima = ora; ora = (Punto){ e->x, e->y };
    if (!tira && !scelta && !corrente) {      /* si muove solo la lente: basta il suo riquadro, se la finestra sotto e la stessa */
        GdkRectangle a = sotto(prima), b = sotto(ora); if (!colore && !gdk_rectangle_equal(&a, &b)) { ridisegna(); return TRUE; }
        gtk_widget_queue_draw_area(fin, (int)prima.x - 300, (int)prima.y - 300, 600, 600); gtk_widget_queue_draw_area(fin, (int)ora.x - 300, (int)ora.y - 300, 600, 600); return TRUE;
    }
    if (tira) { double a = MIN(da.x, ora.x), b = MIN(da.y, ora.y); sel = (GdkRectangle){ (int)a, (int)b, (int)MIN(fabs(ora.x - da.x) + 1, L - a), (int)MIN(fabs(ora.y - da.y) + 1, A - b) }; }
    else if (corrente && corrente->tipo != TESTO && e->state & GDK_BUTTON1_MASK) {
        Punto p = ora, i = g_array_index(corrente->p, Punto, 0); if (e->state & GDK_SHIFT_MASK && corrente->tipo != PENNA) { if (fabs(p.x - i.x) > fabs(p.y - i.y)) p.y = corrente->tipo == RETTANGOLO || corrente->tipo == SFOCA ? i.y + copysign(fabs(p.x - i.x), p.y - i.y) : i.y; else p.x = corrente->tipo == RETTANGOLO || corrente->tipo == SFOCA ? i.x + copysign(fabs(p.y - i.y), p.x - i.x) : i.x; }      /* Maiusc: dritto, o quadrato */
        if (corrente->tipo != PENNA && !(corrente->tipo == EVIDENZIA && !(e->state & GDK_SHIFT_MASK)) && corrente->p->len > 1) g_array_set_size(corrente->p, 1); g_array_append_val(corrente->p, p);
    } else if (scelta) { int s = -1; for (int i = 0; i < n_tasti; i++) { GdkRectangle r = tasti[i].r; if (e->x >= r.x && e->y >= r.y && e->x < r.x + r.width && e->y < r.y + r.height) s = tasti[i].id; } gboolean cambia = s != sopra; sopra = s; forma_cursore(); if (!cambia) return TRUE; }
    ridisegna(); return TRUE;
}
static gboolean su(GtkWidget *w, GdkEventButton *e, gpointer x)
{
    (void)w; (void)x; if (e->button != 1) return TRUE;
    if (tira) { scegli(sel.width < 5 && sel.height < 5 ? sotto(ora) : sel); forma_cursore(); }
    else if (corrente && corrente->tipo != TESTO) { segni = g_list_append(segni, corrente); corrente = NULL; ridisegna(); }
    return TRUE;
}
static gboolean tasto(GtkWidget *w, GdkEventKey *e, gpointer x)
{
    (void)w; (void)x; guint k = gdk_keyval_to_lower(e->keyval); gboolean ct = (e->state & GDK_CONTROL_MASK) != 0, inv = k == GDK_KEY_Return || k == GDK_KEY_KP_Enter;
    if (corrente && corrente->tipo == TESTO && !ct) {
        if (inv || k == GDK_KEY_Escape) fine_testo(); else if (k == GDK_KEY_BackSpace) { gsize n = strlen(corrente->testo); if (n) *g_utf8_find_prev_char(corrente->testo, corrente->testo + n) = 0; } else { gunichar u = gdk_keyval_to_unicode(e->keyval); if (u >= 32) { char b[8] = { 0 }, *t; g_unichar_to_utf8(u, b); t = g_strconcat(corrente->testo, b, NULL); g_free(corrente->testo); corrente->testo = t; } }
        ridisegna(); return TRUE; }
    if (k == GDK_KEY_Escape) { chiudi(); return TRUE; }
    if (colore) {
        if (inv || k == GDK_KEY_space) { prendi_colore((e->state & GDK_SHIFT_MASK) != 0); return TRUE; }
        int dx = (k == GDK_KEY_Right) - (k == GDK_KEY_Left), dy = (k == GDK_KEY_Down) - (k == GDK_KEY_Up); if (dx || dy) { GdkDevice *p = gdk_seat_get_pointer(gdk_display_get_default_seat(gdk_display_get_default())); gdk_device_warp(p, gdk_screen_get_default(), (int)ora.x + dx, (int)ora.y + dy); } return TRUE; }
    if (!scelta) { if (inv || k == GDK_KEY_space) { tira = FALSE; scegli((GdkRectangle){ 0, 0, L, A }); } return TRUE; }
    if (ct && k == GDK_KEY_z) premi(B_ANNULLA); else if (ct && k == GDK_KEY_s) premi(B_SALVA); else if (inv || (ct && k == GDK_KEY_c)) premi(B_COPIA); else if (!ct && k >= GDK_KEY_1 && k <= GDK_KEY_6) premi(PENNA + k - GDK_KEY_1); else if (!ct && k == GDK_KEY_c) { col = (col + 1) % N_COL; ridisegna(); }
    return TRUE;
}
static gboolean afferra(gpointer x)      /* con un menu aperto il cursore e occupato: si riprova per un po' */
{
    static int giri; (void)x; if (!fin) return G_SOURCE_REMOVE; GdkSeat *s = gdk_display_get_default_seat(gdk_display_get_default());
    if (gdk_seat_grab(s, gtk_widget_get_window(fin), GDK_SEAT_CAPABILITY_ALL, TRUE, NULL, NULL, NULL, NULL) == GDK_GRAB_SUCCESS) { int px, py; gdk_device_get_position(gdk_seat_get_pointer(s), NULL, &px, &py); if (!scelta) ora = (Punto){ px, py }; forma_cursore(); ridisegna(); return G_SOURCE_REMOVE; }
    if (++giri < 40) return G_SOURCE_CONTINUE; g_printerr(T("vetro-cattura: un altro programma tiene il cursore\n", "vetro-cattura: another program is holding the pointer\n")); chiudi(); return G_SOURCE_REMOVE;
}
int main(int argc, char **argv)
{
    gdk_set_allowed_backends("x11"); gtk_init(&argc, &argv); const char *m = argc > 1 ? argv[1] : "";
    if (*m && strcmp(m, "colore") && strcmp(m, "schermo") && strcmp(m, "finestra")) { g_print(T("Uso: vetro-cattura [schermo | finestra | colore]\n", "Usage: vetro-cattura [schermo | finestra | colore]   (screen, window, color; nothing: pick an area)\n")); return !!strcmp(m, "--help"); }
    colore = !strcmp(m, "colore"); Display *d = GDK_DISPLAY_XDISPLAY(gdk_display_get_default()); Atom solo = XInternAtom(d, "_VETRO_CATTURA", False); if (XGetSelectionOwner(d, solo) != None) return 0;      /* e gia aperta */
    GdkWindow *r = gdk_get_default_root_window(); sc = gdk_window_get_scale_factor(r); L = gdk_window_get_width(r); A = gdk_window_get_height(r); foto = gdk_pixbuf_get_from_window(r, 0, 0, L, A); if (!foto) { g_printerr(T("Schermo non leggibile\n", "Cannot read the screen\n")); return 1; }
    schermo = cairo_image_surface_create(CAIRO_FORMAT_RGB24, L * sc, A * sc); cairo_t *c = cairo_create(schermo); gdk_cairo_set_source_pixbuf(c, foto, 0, 0); cairo_paint(c); cairo_destroy(c); g_clear_object(&foto); trova_finestre();
    fin = gtk_window_new(GTK_WINDOW_POPUP); gtk_window_set_title(GTK_WINDOW(fin), "vetro-cattura"); gtk_widget_set_app_paintable(fin, TRUE); gtk_window_set_default_size(GTK_WINDOW(fin), L, A); gtk_window_move(GTK_WINDOW(fin), 0, 0);
    gtk_widget_add_events(fin, GDK_BUTTON_PRESS_MASK | GDK_BUTTON_RELEASE_MASK | GDK_POINTER_MOTION_MASK | GDK_KEY_PRESS_MASK);
    g_signal_connect(fin, "draw", G_CALLBACK(disegna), NULL); g_signal_connect(fin, "button-press-event", G_CALLBACK(giu), NULL); g_signal_connect(fin, "button-release-event", G_CALLBACK(su), NULL); g_signal_connect(fin, "motion-notify-event", G_CALLBACK(muovi), NULL); g_signal_connect(fin, "key-press-event", G_CALLBACK(tasto), NULL);
    if (*m == 's') scegli((GdkRectangle){ 0, 0, L, A }); else if (*m == 'f') scegli(in_uso());
    gtk_widget_show(fin); XSetSelectionOwner(d, solo, GDK_WINDOW_XID(gtk_widget_get_window(fin)), CurrentTime); if (afferra(NULL) == G_SOURCE_CONTINUE) g_timeout_add(50, afferra, NULL); gtk_main(); return 0;
}
