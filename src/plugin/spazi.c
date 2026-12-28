/* SPDX-License-Identifier: GPL-3.0-only */
/* Spazi di lavoro. Uno spazio vuoto e un puntino, uno con finestre si gonfia
 * e mostra il numero, quello attivo e pieno e chiaro. Si anima con una molla
 * solo quando qualcosa cambia: a riposo non disegna nulla.
 * Clic per cambiare, rotella per scorrere. */
#include "vetro-lingua.h"
#include "vetro-plugin.h"
#include <libwnck/libwnck.h>
#include <math.h>
G_MODULE_EXPORT const char vetro_nome[] = D("Spazi di lavoro", "Workspaces");
G_MODULE_EXPORT const char vetro_opzioni[] =
    D("stile|numeri/pallini|numeri|Aspetto\n"
    "animazione|si-no|si|Effetto gonfia\n"
    "passo|numero|27|Spazio per ogni voce", "stile|numeri/pallini|numeri|Appearance\nanimazione|si-no|si|Swell effect\npasso|numero|27|Space for each item");

#define MAX_SPAZI 32
typedef struct { double r, v, luce, pieno; int finestre; } Voce;   /* raggio, velocita, luminosita, riempimento */
typedef struct {
    GtkWidget *a; WnckScreen *s; Voce voci[MAX_SPAZI];
    int n, attivo, sopra, passo; guint tick, idle; gint64 prima;
    gboolean vert, numeri, anima, avviato; double rmax;
} Spazi;

static double meta_raggio(Spazi *p, int i)
{
    double r = i == p->attivo ? p->rmax : p->voci[i].finestre ? p->rmax * .80 : p->rmax * .27;
    return i == p->sopra && i != p->attivo ? r + p->rmax * .14 : r;
}
static double meta_luce(Spazi *p, int i) { return i == p->attivo ? .96 : p->voci[i].finestre ? .24 : .38; }

static gboolean passo(GtkWidget *w, GdkFrameClock *c, gpointer q)
{
    Spazi *p = q; gint64 ora = gdk_frame_clock_get_frame_time(c); gboolean fermo = TRUE;
    double dt = p->prima ? MIN((ora - p->prima) / 1e6, .05) : .016;
    p->prima = ora;
    for (int i = 0; i < p->n; i++) {
        Voce *v = &p->voci[i]; double m = meta_raggio(p, i), l = meta_luce(p, i), f = p->numeri && (v->finestre || i == p->attivo) ? 1 : 0;
        for (int k = 0; k < 4; k++) {             /* molla: supera di poco la misura e torna */
            v->v += ((m - v->r) * 420 - v->v * 19) * dt / 4;
            v->r += v->v * dt / 4;
        }
        double e = 1 - exp(-dt * 14);
        v->luce += (l - v->luce) * e; v->pieno += (f - v->pieno) * e;
        if (fabs(m - v->r) > .04 || fabs(v->v) > .6 || fabs(l - v->luce) > .01 || fabs(f - v->pieno) > .02) fermo = FALSE;
        else { v->r = m; v->v = 0; v->luce = l; v->pieno = f; }
    }
    gtk_widget_queue_draw(w);
    if (!fermo) return G_SOURCE_CONTINUE;
    p->tick = 0; p->prima = 0;
    return G_SOURCE_REMOVE;
}

static void muovi(Spazi *p)
{
    if (p->anima && p->avviato) { if (!p->tick) p->tick = gtk_widget_add_tick_callback(p->a, passo, p, NULL); return; }
    for (int i = 0; i < p->n; i++) {
        Voce *v = &p->voci[i];
        v->r = meta_raggio(p, i); v->v = 0; v->luce = meta_luce(p, i); v->pieno = p->numeri && (v->finestre || i == p->attivo);
    }
    gtk_widget_queue_draw(p->a);
}

static gboolean disegna(GtkWidget *w, cairo_t *c, Spazi *p)
{
    int L = gtk_widget_get_allocated_width(w), H = gtk_widget_get_allocated_height(w); GdkRGBA t;
    gtk_style_context_get_color(gtk_widget_get_style_context(w), gtk_widget_get_state_flags(w), &t); GdkRGBA ac = t, su = { .07, .075, .09, 1 }; gtk_style_context_lookup_color(gtk_widget_get_style_context(w), "vetro_accento", &ac); gtk_style_context_lookup_color(gtk_widget_get_style_context(w), "vetro_su_accento", &su);
    PangoLayout *pl = gtk_widget_create_pango_layout(w, NULL); PangoAttrList *al = pango_attr_list_new();
    pango_attr_list_insert(al, pango_attr_weight_new(PANGO_WEIGHT_SEMIBOLD)); pango_layout_set_attributes(pl, al); pango_attr_list_unref(al);
    for (int i = 0; i < p->n; i++) {
        Voce *v = &p->voci[i]; double x = p->vert ? L / 2. : (i + .5) * p->passo, y = p->vert ? (i + .5) * p->passo : H / 2.;
        cairo_arc(c, x, y, MAX(v->r, .5), 0, 2 * G_PI);
        double pi = CLAMP((v->luce - .4) / .4, 0, 1); cairo_set_source_rgba(c, t.red + (ac.red - t.red) * pi, t.green + (ac.green - t.green) * pi, t.blue + (ac.blue - t.blue) * pi, v->luce); cairo_fill(c);      /* quello attivo prende l'accento */
        if (v->pieno < .03) continue;
        char s[8]; g_snprintf(s, sizeof s, "%d", i + 1); pango_layout_set_text(pl, s, -1);
        PangoRectangle q; pango_layout_get_pixel_extents(pl, NULL, &q);
        double k = CLAMP(v->r / p->rmax, .1, 1.3), scuro = pi;   /* sull'accento il numero cambia colore per leggersi */
        cairo_save(c); cairo_translate(c, x, y); cairo_scale(c, k, k); cairo_move_to(c, -q.width / 2. - q.x, -q.height / 2. - q.y);
        cairo_set_source_rgba(c, t.red + (su.red - t.red) * scuro, t.green + (su.green - t.green) * scuro, t.blue + (su.blue - t.blue) * scuro, v->pieno);
        pango_cairo_show_layout(c, pl); cairo_restore(c);
    }
    g_object_unref(pl);
    return FALSE;
}

static gboolean conta(gpointer q)
{
    Spazi *p = q; int prima[MAX_SPAZI], np = p->n; p->idle = 0;
    WnckWorkspace *a = wnck_screen_get_active_workspace(p->s);
    p->n = CLAMP(wnck_screen_get_workspace_count(p->s), 1, MAX_SPAZI); p->attivo = a ? wnck_workspace_get_number(a) : -1;
    for (int i = 0; i < MAX_SPAZI; i++) { prima[i] = p->voci[i].finestre; p->voci[i].finestre = 0; }
    for (GList *l = wnck_screen_get_windows(p->s); l; l = l->next) {
        WnckWorkspace *w = wnck_window_get_workspace(l->data); int i = w ? wnck_workspace_get_number(w) : -1;   /* NULL: su tutti gli spazi */
        if (i >= 0 && i < p->n && !wnck_window_is_skip_tasklist(l->data)) p->voci[i].finestre++;
    }
    for (int i = 0; i < p->n; i++) if (p->avviato && p->voci[i].finestre > prima[i]) p->voci[i].v += p->rmax * 9;   /* colpetto a ogni finestra nuova */
    if (np != p->n || !p->avviato) gtk_widget_set_size_request(p->a, p->vert ? -1 : p->n * p->passo, p->vert ? p->n * p->passo : -1);
    muovi(p); p->avviato = TRUE;
    return G_SOURCE_REMOVE;
}
static void presto(Spazi *p) { if (!p->idle) p->idle = g_idle_add(conta, p); }
static void aperta(WnckScreen *s, WnckWindow *w, Spazi *p)
{
    (void)s;
    g_signal_connect_swapped(w, "workspace-changed", G_CALLBACK(presto), p);
    g_signal_connect_swapped(w, "state-changed", G_CALLBACK(presto), p);
    presto(p);
}
static int quale(Spazi *p, double x, double y) { int i = (int)((p->vert ? y : x) / p->passo); return i >= 0 && i < p->n ? i : -1; }
static void vai(Spazi *p, int n) { WnckWorkspace *w = n >= 0 && n < p->n ? wnck_screen_get_workspace(p->s, n) : NULL; if (w) wnck_workspace_activate(w, gtk_get_current_event_time()); }
static gboolean premi(GtkWidget *w, GdkEventButton *e, Spazi *p) { (void)w; if (e->button != 1 || e->type != GDK_BUTTON_PRESS) return FALSE; vai(p, quale(p, e->x, e->y)); return TRUE; }
static gboolean rotella(GtkWidget *w, GdkEventScroll *e, Spazi *p)
{
    (void)w; if (e->direction == GDK_SCROLL_UP) vai(p, p->attivo - 1); else if (e->direction == GDK_SCROLL_DOWN) vai(p, p->attivo + 1); else return FALSE;
    return TRUE;
}
static gboolean mouse(GtkWidget *w, GdkEvent *e, Spazi *p)
{
    (void)w; double x = 0, y = 0; int i = -1;
    if (e->type == GDK_MOTION_NOTIFY && gdk_event_get_coords(e, &x, &y)) i = quale(p, x, y);
    if (i != p->sopra) { p->sopra = i; muovi(p); }
    return FALSE;
}
static gboolean suggerisci(GtkWidget *w, int x, int y, gboolean kb, GtkTooltip *t, Spazi *p)
{
    (void)w; (void)kb; int i = quale(p, x, y); if (i < 0) return FALSE;
    WnckWorkspace *s = wnck_screen_get_workspace(p->s, i); int n = p->voci[i].finestre;
    char *m = n == 1 ? g_strdup_printf(T("%s: 1 finestra", "%s: 1 window"), s ? wnck_workspace_get_name(s) : "") : n ? g_strdup_printf(T("%s: %d finestre", "%s: %d windows"), s ? wnck_workspace_get_name(s) : "", n) : g_strdup_printf(T("%s: vuoto", "%s: empty"), s ? wnck_workspace_get_name(s) : "");
    gtk_tooltip_set_text(t, m); g_free(m);
    return TRUE;
}
static void via(GtkWidget *w, Spazi *p)
{
    (void)w; if (p->idle) g_source_remove(p->idle);
    for (GList *l = wnck_screen_get_windows(p->s); l; l = l->next) g_signal_handlers_disconnect_by_data(l->data, p);
    g_signal_handlers_disconnect_by_data(p->s, p);
    if (p->tick) gtk_widget_remove_tick_callback(p->a, p->tick);
    g_free(p);
}
GtkWidget *vetro_crea(VetroContesto *c)
{
    Spazi *p = g_new0(Spazi, 1); char *st = vetro_testo(c, "stile", "numeri");
    p->s = wnck_screen_get_default(); wnck_screen_force_update(p->s);
    p->vert = c->verticale; p->numeri = g_strcmp0(st, "pallini") != 0; p->anima = vetro_si(c, "animazione", TRUE); g_free(st);
    p->passo = vetro_px(CLAMP(vetro_numero(c, "passo", 27), 12, 80)); p->sopra = -1;
    p->rmax = MIN(c->spessore * (p->numeri ? .31 : .19), p->passo * .47);
    p->a = gtk_drawing_area_new(); gtk_widget_set_has_tooltip(p->a, TRUE);
    gtk_widget_add_events(p->a, GDK_SCROLL_MASK | GDK_BUTTON_PRESS_MASK | GDK_POINTER_MOTION_MASK | GDK_LEAVE_NOTIFY_MASK);
    g_signal_connect(p->a, "draw", G_CALLBACK(disegna), p); g_signal_connect(p->a, "button-press-event", G_CALLBACK(premi), p);
    g_signal_connect(p->a, "scroll-event", G_CALLBACK(rotella), p); g_signal_connect(p->a, "motion-notify-event", G_CALLBACK(mouse), p);
    g_signal_connect(p->a, "leave-notify-event", G_CALLBACK(mouse), p); g_signal_connect(p->a, "query-tooltip", G_CALLBACK(suggerisci), p);
    g_signal_connect(p->a, "destroy", G_CALLBACK(via), p);
    for (GList *l = wnck_screen_get_windows(p->s); l; l = l->next) aperta(p->s, l->data, p);
    g_signal_connect(p->s, "window-opened", G_CALLBACK(aperta), p);
    static const char *seg[] = { "window-closed", "active-workspace-changed", "workspace-created", "workspace-destroyed" };
    for (guint i = 0; i < G_N_ELEMENTS(seg); i++) g_signal_connect_swapped(p->s, seg[i], G_CALLBACK(presto), p);
    if (p->idle) { g_source_remove(p->idle); p->idle = 0; }
    conta(p);
    return p->a;
}
