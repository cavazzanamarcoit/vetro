/* SPDX-License-Identifier: GPL-3.0-only */
/* Finestre aperte: clic attiva o riduce, tasto centrale chiude, destro menu.
 * Le voci entrano ed escono scorrendo; un'applicazione appena avviata pulsa
 * finche non arriva la sua finestra. Al passaggio del cursore ne mostra la
 * miniatura; "panoramica" le mostra tutte insieme, "finestra-dopo" e Alt+Tab. */
#include "vetro-lingua.h"
#include "vetro-utili.h"
#include "vetro-miniature.h"
#include <gio/gdesktopappinfo.h>
#include <libwnck/libwnck.h>
#include <math.h>
#include <X11/Xatom.h>
#include <string.h>
G_MODULE_EXPORT const char vetro_nome[] = D("Finestre aperte", "Open windows");
G_MODULE_EXPORT const char vetro_opzioni[] =
    D("titoli|attiva/tutti/nessuno|attiva|Titolo accanto all'icona\n"
    "animazioni|si-no|si|Animazioni e icona in avvio\n"
    "tutti_gli_spazi|si-no|no|Anche degli altri spazi di lavoro\n"
    "larghezza|numero|210|Larghezza massima di una voce\n"
    "anteprime|si-no|si|Miniatura al passaggio del cursore", "titoli|attiva/tutti/nessuno|attiva|Title next to the icon\n"
        "animazioni|si-no|si|Animations and startup icon\n"
        "tutti_gli_spazi|si-no|no|Include other workspaces\n"
        "larghezza|numero|210|Maximum width of an item\n"
        "anteprime|si-no|si|Thumbnail on hover");
enum { T_ATTIVA, T_TUTTI, T_NESSUNO };
typedef struct { GtkWidget *box; WnckScreen *s; gboolean tutti, anima, vert; int titoli, larg, icona; guint idle; GHashTable *voci; GList *attese; gboolean ante; const char *lato; GtkWidget *mini, *mdis, *mtit; struct Voce *mv; guint mostra, togli, giro, scatta; } Fin;
typedef struct Voce { WnckWindow *w; GtkWidget *rev, *b, *img, *lab, *rlab; Fin *f; } Voce;
typedef struct { GtkWidget *rev; GAppInfo *a; guint timer; Fin *f; } Attesa;

static gboolean stati(gpointer p);
static void presto(Fin *f) { if (!f->idle) f->idle = g_idle_add(stati, f); }
static void testo(Voce *v)
{
    const char *n = wnck_window_get_name(v->w);
    if (v->lab) gtk_label_set_text(GTK_LABEL(v->lab), n);
    gtk_widget_set_tooltip_text(v->b, v->f->ante ? NULL : n); if (v->f->mv == v) gtk_label_set_text(GTK_LABEL(v->f->mtit), n);
}
static void icona(Voce *v)
{
    GdkPixbuf *p = wnck_window_get_icon(v->w);
    if (!p) return;
    int s = v->f->icona; GdkPixbuf *q = gdk_pixbuf_scale_simple(p, s, s, GDK_INTERP_HYPER);
    gtk_image_set_from_pixbuf(GTK_IMAGE(v->img), q); g_object_unref(q);
}
static void attiva(Fin *f, WnckWindow *w, guint32 t)
{
    WnckWorkspace *s = wnck_window_get_workspace(w); if (s && s != wnck_screen_get_active_workspace(f->s)) wnck_workspace_activate(s, t);
    wnck_window_activate_transient(w, t);
}

/* ---------- miniatura al passaggio ---------- */
static void tondo(cairo_t *c, double x, double y, double l, double a, double r) { cairo_new_sub_path(c); cairo_arc(c, x + l - r, y + r, r, -G_PI / 2, 0); cairo_arc(c, x + l - r, y + a - r, r, 0, G_PI / 2); cairo_arc(c, x + r, y + a - r, r, G_PI / 2, G_PI); cairo_arc(c, x + r, y + r, r, G_PI, 1.5 * G_PI); cairo_close_path(c); }
/* Immagine (o icona, se non ce n'e) nel riquadro, senza deformarla */
static void dipingi(cairo_t *c, WnckWindow *w, cairo_surface_t *m, double x, double y, double l, double a, int sc)
{
    if (m) {
        double iw = cairo_image_surface_get_width(m) / (double)sc, ih = cairo_image_surface_get_height(m) / (double)sc, k = MIN(l / iw, a / ih); iw *= k; ih *= k; x += (l - iw) / 2; y += (a - ih) / 2;
        cairo_save(c); tondo(c, x, y, iw, ih, 8); cairo_clip(c); cairo_translate(c, x, y); cairo_scale(c, k / sc, k / sc); cairo_set_source_surface(c, m, 0, 0); cairo_paint(c); cairo_restore(c); tondo(c, x + .5, y + .5, iw - 1, ih - 1, 8); cairo_set_source_rgba(c, 1, 1, 1, .14); cairo_set_line_width(c, 1); cairo_stroke(c); return; }
    GdkPixbuf *p = wnck_window_get_icon(w); double iw = p ? gdk_pixbuf_get_width(p) : 0, k = iw ? 48 / iw : 1; tondo(c, x + .5, y + .5, l - 1, a - 1, 8); cairo_set_source_rgba(c, 1, 1, 1, .05); cairo_fill(c);
    if (p) { cairo_save(c); cairo_translate(c, x + l / 2 - 24, y + a / 2 - 24); cairo_scale(c, k, k); gdk_cairo_set_source_pixbuf(c, p, 0, 0); cairo_paint(c); cairo_restore(c); }
}
static gboolean disegna_mini(GtkWidget *w, cairo_t *c, Fin *f) { if (f->mv) dipingi(c, f->mv->w, mini_ultima(f->mv->w), 0, 0, gtk_widget_get_allocated_width(w), gtk_widget_get_allocated_height(w), gtk_widget_get_scale_factor(w)); return TRUE; }
static void spegni(guint *t) { if (*t) g_source_remove(*t); *t = 0; }
static void mini_via(Fin *f) { spegni(&f->mostra); spegni(&f->togli); spegni(&f->giro); f->mv = NULL; if (f->mini) gtk_widget_hide(f->mini); }
static gboolean mini_togli(gpointer p) { Fin *f = p; f->togli = 0; mini_via(f); return G_SOURCE_REMOVE; }
static gboolean mini_giro(gpointer p) { Fin *f = p; if (f->mv) { mini_ricorda(f->mv->w); gtk_widget_queue_draw(f->mdis); } return G_SOURCE_CONTINUE; }
static gboolean mini_passa(GtkWidget *w, GdkEventCrossing *e, Fin *f)
{
    (void)w; if (e->detail == GDK_NOTIFY_INFERIOR) return FALSE; spegni(&f->togli); if (e->type == GDK_LEAVE_NOTIFY) f->togli = g_timeout_add(180, mini_togli, f); return FALSE;
}
static gboolean mini_clic(GtkWidget *w, GdkEventButton *e, Fin *f) { (void)w; if (!f->mv || e->button > 2) return FALSE; WnckWindow *q = f->mv->w; mini_via(f); if (e->button == 1) attiva(f, q, e->time); else wnck_window_close(q, e->time); return TRUE; }
static void mini_chiudi(GtkWidget *b, Fin *f) { (void)b; if (!f->mv) return; WnckWindow *q = f->mv->w; mini_via(f); wnck_window_close(q, gdk_x11_get_server_time(gdk_get_default_root_window())); }
static void mini_mostra(Fin *f)
{
    Voce *v = f->mv; if (!f->mini) {
        f->mini = gtk_window_new(GTK_WINDOW_POPUP); GtkWidget *x = cassa(TRUE, 8), *t = cassa(FALSE, 6), *k = tasto_piano("window-close-symbolic", NULL, T("Chiudi la finestra", "Close the window")); GdkVisual *vi = gdk_screen_get_rgba_visual(gtk_widget_get_screen(f->mini)); if (vi) gtk_widget_set_visual(f->mini, vi);
        gtk_widget_set_app_paintable(f->mini, TRUE); classe(f->mini, "vetro-popup"); classe(x, "vetro-foglio"); gtk_window_set_title(GTK_WINDOW(f->mini), "vetro-miniatura"); gtk_window_set_type_hint(GTK_WINDOW(f->mini), GDK_WINDOW_TYPE_HINT_TOOLTIP); gtk_window_set_resizable(GTK_WINDOW(f->mini), FALSE); f->mdis = gtk_drawing_area_new(); f->mtit = scritta("", "forte"); gtk_label_set_max_width_chars(GTK_LABEL(f->mtit), 12);
        metti_in(t, f->mtit, TRUE); metti_in(t, k, FALSE); metti_in(x, t, FALSE); metti_in(x, f->mdis, FALSE); gtk_container_add(GTK_CONTAINER(f->mini), x); gtk_widget_add_events(f->mini, GDK_ENTER_NOTIFY_MASK | GDK_LEAVE_NOTIFY_MASK | GDK_BUTTON_PRESS_MASK);
        g_signal_connect(f->mdis, "draw", G_CALLBACK(disegna_mini), f); g_signal_connect(f->mini, "enter-notify-event", G_CALLBACK(mini_passa), f); g_signal_connect(f->mini, "leave-notify-event", G_CALLBACK(mini_passa), f); g_signal_connect(f->mini, "button-press-event", G_CALLBACK(mini_clic), f); g_signal_connect(k, "clicked", G_CALLBACK(mini_chiudi), f); gtk_widget_show_all(x); }
    int sc = gtk_widget_get_scale_factor(f->mini), l = vetro_px(240), a = vetro_px(150), x, y; cairo_surface_t *m = mini_ricorda(v->w); if (m) { double iw = cairo_image_surface_get_width(m), ih = cairo_image_surface_get_height(m), k = MIN(1. / sc, MIN(vetro_px(260) / iw, vetro_px(190) / ih)); l = MAX(150, (int)(iw * k)); a = MAX(60, (int)(ih * k)); }
    gtk_widget_set_size_request(f->mdis, l, a); gtk_label_set_text(GTK_LABEL(f->mtit), wnck_window_get_name(v->w)); gtk_widget_realize(f->mini); GtkRequisition r; gtk_widget_get_preferred_size(f->mini, NULL, &r);
    GtkAllocation q, tq; GtkWidget *top = gtk_widget_get_toplevel(v->b); int tx, ty, bx = 0, by = 0; gtk_widget_get_allocation(v->b, &q); gtk_widget_get_allocation(top, &tq); gdk_window_get_origin(gtk_widget_get_window(top), &tx, &ty); gtk_widget_translate_coordinates(v->b, top, 0, 0, &bx, &by);
    GdkRectangle mo; gdk_monitor_get_geometry(gdk_display_get_monitor_at_window(gtk_widget_get_display(v->b), gtk_widget_get_window(top)), &mo); x = tx + bx + (q.width - r.width) / 2; y = ty + by + (q.height - r.height) / 2;
    if (!strcmp(f->lato, "alto")) y = ty + tq.height + 6; else if (!strcmp(f->lato, "sinistra")) x = tx + tq.width + 6; else if (!strcmp(f->lato, "destra")) x = tx - r.width - 6; else y = ty - r.height - 6;
    gtk_window_move(GTK_WINDOW(f->mini), CLAMP(x, mo.x + 4, MAX(mo.x + 4, mo.x + mo.width - r.width - 4)), CLAMP(y, mo.y + 4, MAX(mo.y + 4, mo.y + mo.height - r.height - 4))); gtk_widget_queue_draw(f->mdis); gtk_widget_show(f->mini); if (!f->giro) f->giro = g_timeout_add(700, mini_giro, f);
}
static gboolean mini_ora(gpointer p) { Fin *f = p; f->mostra = 0; if (f->mv) mini_mostra(f); return G_SOURCE_REMOVE; }
static gboolean sulla_voce(GtkWidget *b, GdkEventCrossing *e, Voce *v)
{
    Fin *f = v->f; if (!f->ante || e->detail == GDK_NOTIFY_INFERIOR || e->mode != GDK_CROSSING_NORMAL) return FALSE;
    if (e->type == GDK_LEAVE_NOTIFY) { spegni(&f->mostra); spegni(&f->togli); f->togli = g_timeout_add(180, mini_togli, f); return FALSE; }
    int ms = 0; g_object_get(gtk_widget_get_settings(b), "gtk-menu-popup-delay", &ms, NULL); gboolean gia = f->mini && gtk_widget_get_visible(f->mini); spegni(&f->togli); spegni(&f->mostra); f->mv = v; if (gia || ms <= 0) mini_mostra(f); else f->mostra = g_timeout_add(ms, mini_ora, f); return FALSE;
}
/* Poco dopo un cambio di finestra se ne prende l'immagine: servira quando sara ridotta o altrove */
static gboolean scatta(gpointer p)
{
    Fin *f = p; f->scatta = 0; WnckWindow *a = wnck_screen_get_active_window(f->s); GHashTableIter it; gpointer k; g_hash_table_iter_init(&it, f->voci);
    while (g_hash_table_iter_next(&it, &k, NULL)) if (k == (gpointer)a || !mini_ultima(k)) mini_ricorda(k); return G_SOURCE_REMOVE;
}
static void scatta_fra_poco(Fin *f) { if (f->ante && !f->scatta) f->scatta = g_timeout_add_full(G_PRIORITY_LOW, 1500, scatta, f, NULL); }

static gboolean premi(GtkWidget *b, GdkEventButton *e, Voce *v)
{
    (void)b;
    if (e->type != GDK_BUTTON_PRESS) return FALSE;
    mini_via(v->f);
    if (e->button == 1) {
        if (wnck_window_is_active(v->w)) { if (v->f->ante) mini_ricorda(v->w); wnck_window_minimize(v->w); }
        else attiva(v->f, v->w, e->time);
    } else if (e->button == 2) wnck_window_close(v->w, e->time);
    else if (e->button == 3) {
        GtkWidget *m = wnck_action_menu_new(v->w);
        gtk_menu_attach_to_widget(GTK_MENU(m), v->b, NULL);
        g_signal_connect(m, "selection-done", G_CALLBACK(gtk_widget_destroy), NULL);
        gtk_menu_popup_at_widget(GTK_MENU(m), v->b, GDK_GRAVITY_NORTH_WEST, GDK_GRAVITY_SOUTH_WEST, (GdkEvent *)e);
    } else return FALSE;
    return TRUE;
}

/* ---------- comparsa e scomparsa ---------- */
static GtkWidget *scorri(Fin *f, GtkWidget *figlio, GtkRevealerTransitionType t)
{
    GtkWidget *r = gtk_revealer_new(); gtk_revealer_set_transition_type(GTK_REVEALER(r), t); gtk_revealer_set_transition_duration(GTK_REVEALER(r), f->anima ? 220 : 0);
    gtk_container_add(GTK_CONTAINER(r), figlio);
    return r;
}
static GtkWidget *nuova(Fin *f, GtkWidget *b)
{
    GtkWidget *r = scorri(f, b, f->vert ? GTK_REVEALER_TRANSITION_TYPE_SLIDE_DOWN : GTK_REVEALER_TRANSITION_TYPE_SLIDE_RIGHT);
    gtk_box_pack_start(GTK_BOX(f->box), r, FALSE, TRUE, 0); g_signal_connect_swapped(r, "notify::child-revealed", G_CALLBACK(presto), f); gtk_widget_show_all(r);
    return r;
}
static gboolean distruggi(gpointer r) { gtk_widget_destroy(r); g_object_unref(r); return G_SOURCE_REMOVE; }
static void uscita(GtkWidget *r) { if (!gtk_revealer_get_child_revealed(GTK_REVEALER(r))) g_idle_add(distruggi, g_object_ref(r)); }
static void congeda(GtkWidget *r)      /* scivola via, poi si distrugge */
{
    GtkRevealer *R = GTK_REVEALER(r); gboolean aperto = gtk_revealer_get_child_revealed(R) || gtk_revealer_get_reveal_child(R);
    if (!aperto || !gtk_widget_get_mapped(r)) { gtk_widget_destroy(r); return; }
    gtk_widget_set_sensitive(r, FALSE);
    if (!gtk_revealer_get_child_revealed(R)) { gtk_widget_destroy(r); return; }      /* stava ancora entrando */
    g_signal_connect(r, "notify::child-revealed", G_CALLBACK(uscita), NULL); gtk_revealer_set_reveal_child(R, FALSE);
}
static void voce_via(gpointer p) { Voce *v = p; if (v->f->mv == v) mini_via(v->f); g_signal_handlers_disconnect_by_data(v->w, v); g_signal_handlers_disconnect_by_data(v->b, v); g_object_unref(v->w); congeda(v->rev); g_free(v); }

/* ---------- applicazioni in avvio ---------- */
static void attesa_via(Attesa *a, gboolean subito)
{
    Fin *f = a->f; f->attese = g_list_remove(f->attese, a); if (a->timer) g_source_remove(a->timer);
    if (subito) gtk_widget_destroy(a->rev); else congeda(a->rev);
    g_object_unref(a->a); g_free(a);
}
static gboolean stanca(gpointer p) { Attesa *a = p; Fin *f = a->f; a->timer = 0; attesa_via(a, FALSE); presto(f); return G_SOURCE_REMOVE; }
static void avviata(GtkWidget *box, GAppInfo *app)
{
    Fin *f = g_object_get_data(G_OBJECT(box), "fin"); GIcon *ic = g_app_info_get_icon(app);
    if (!f->anima) return;
    Attesa *a = g_new0(Attesa, 1); a->f = f; a->a = g_object_ref(app); GtkWidget *b = vetro_pulsante("application-x-executable", f->icona, g_app_info_get_display_name(app)), *im = gtk_bin_get_child(GTK_BIN(b));
    if (ic) { gtk_image_set_from_gicon(GTK_IMAGE(im), ic, GTK_ICON_SIZE_MENU); gtk_image_set_pixel_size(GTK_IMAGE(im), f->icona); }
    gtk_style_context_add_class(gtk_widget_get_style_context(b), "avvio");
    a->rev = nuova(f, b); a->timer = g_timeout_add_seconds(12, stanca, a); f->attese = g_list_append(f->attese, a); presto(f);
}
static gboolean simili(const char *a, const char *b)
{
    if (!a || !b || strlen(a) < 3 || strlen(b) < 3) return FALSE;
    char *x = g_ascii_strdown(a, -1), *y = g_ascii_strdown(b, -1); gboolean r = strstr(x, y) || strstr(y, x); g_free(x); g_free(y);
    return r;
}
static gboolean sua(Attesa *a, WnckWindow *w)
{
    const char *c[] = { wnck_window_get_class_group_name(w), wnck_window_get_class_instance_name(w) }, *id = g_app_info_get_id(a->a), *ex = g_app_info_get_executable(a->a); gboolean r = FALSE;
    char *n = id ? g_strndup(id, strlen(id) - (g_str_has_suffix(id, ".desktop") ? 8 : 0)) : NULL, *b = ex ? g_path_get_basename(ex) : NULL;
    const char *wm = G_IS_DESKTOP_APP_INFO(a->a) ? g_desktop_app_info_get_startup_wm_class(G_DESKTOP_APP_INFO(a->a)) : NULL;
    for (int i = 0; i < 2; i++) r |= simili(c[i], wm) || simili(c[i], n) || simili(c[i], b);
    g_free(n); g_free(b);
    return r;
}

/* ---------- voci ---------- */
static gboolean da_mostrare(Fin *f, WnckWindow *w)
{
    WnckWorkspace *a = wnck_screen_get_active_workspace(f->s);
    return !wnck_window_is_skip_tasklist(w) && (f->tutti || !a || wnck_window_is_on_workspace(w, a));
}
static void aperta(WnckScreen *s, WnckWindow *w, Fin *f)
{
    WnckWindowType t = wnck_window_get_window_type(w); Attesa *at = NULL;
    if (t == WNCK_WINDOW_DESKTOP || t == WNCK_WINDOW_DOCK || t == WNCK_WINDOW_SPLASHSCREEN || g_hash_table_contains(f->voci, w)) return;
    if (s && da_mostrare(f, w)) {
        for (GList *l = f->attese; l && !at; l = l->next) if (sua(l->data, w)) at = l->data;
        if (!at && f->attese) at = f->attese->data;
    }
    Voce *v = g_new0(Voce, 1); v->w = g_object_ref(w); v->f = f; v->b = vetro_pulsante(NULL, 0, NULL); v->img = gtk_image_new();
    gtk_style_context_add_class(gtk_widget_get_style_context(v->b), "finestra");
    GtkWidget *x = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_box_pack_start(GTK_BOX(x), v->img, f->titoli == T_NESSUNO, FALSE, 0);
    if (f->titoli != T_NESSUNO) {
        v->lab = gtk_label_new(NULL); gtk_label_set_ellipsize(GTK_LABEL(v->lab), PANGO_ELLIPSIZE_END); gtk_widget_set_margin_start(v->lab, 7);
        gtk_label_set_max_width_chars(GTK_LABEL(v->lab), MAX(4, (f->larg - f->icona - 24) / 8)); gtk_label_set_xalign(GTK_LABEL(v->lab), 0);
        v->rlab = scorri(f, v->lab, GTK_REVEALER_TRANSITION_TYPE_SLIDE_RIGHT); gtk_box_pack_start(GTK_BOX(x), v->rlab, TRUE, TRUE, 0);
    }
    gtk_container_add(GTK_CONTAINER(v->b), x); v->rev = nuova(f, v->b);
    if (at) {                              /* prende il posto dell'icona che pulsava, senza sobbalzi */
        gtk_revealer_set_transition_duration(GTK_REVEALER(v->rev), 0); gtk_revealer_set_reveal_child(GTK_REVEALER(v->rev), TRUE); gtk_revealer_set_transition_duration(GTK_REVEALER(v->rev), 220);
        attesa_via(at, TRUE);
    }
    g_hash_table_insert(f->voci, w, v);
    g_signal_connect_swapped(w, "name-changed", G_CALLBACK(testo), v); g_signal_connect_swapped(w, "icon-changed", G_CALLBACK(icona), v);
    g_signal_connect_swapped(w, "state-changed", G_CALLBACK(presto), f); g_signal_connect_swapped(w, "workspace-changed", G_CALLBACK(presto), f);
    g_signal_connect(v->b, "button-press-event", G_CALLBACK(premi), v); g_signal_connect(v->b, "enter-notify-event", G_CALLBACK(sulla_voce), v); g_signal_connect(v->b, "leave-notify-event", G_CALLBACK(sulla_voce), v);
    testo(v); icona(v); presto(f);
}
static void chiusa(WnckScreen *s, WnckWindow *w, Fin *f) { (void)s; g_signal_handlers_disconnect_by_data(w, f); g_hash_table_remove(f->voci, w); presto(f); }
static gboolean stati(gpointer p)
{
    Fin *f = p; scatta_fra_poco(f); GHashTableIter it; gpointer q; gboolean una = f->attese != NULL; f->idle = 0;
    WnckWindow *att = wnck_screen_get_active_window(f->s);
    for (GList *l = f->attese, *n; l; l = n) { n = l->next; if (att && g_hash_table_contains(f->voci, att) && sua(l->data, att)) attesa_via(l->data, FALSE); }   /* era gia aperta */
    g_hash_table_iter_init(&it, f->voci);
    while (!una && g_hash_table_iter_next(&it, NULL, &q)) una = da_mostrare(f, ((Voce *)q)->w);
    GList *figli = gtk_container_get_children(GTK_CONTAINER(f->box));
    for (GList *l = figli; l; l = l->next) una |= gtk_revealer_get_child_revealed(l->data);
    g_list_free(figli);
    gtk_widget_set_visible(f->box, una);          /* prima del resto: le animazioni partono solo se visibile */
    for (GList *l = f->attese; l; l = l->next) gtk_revealer_set_reveal_child(GTK_REVEALER(((Attesa *)l->data)->rev), TRUE);
    g_hash_table_iter_init(&it, f->voci);
    while (g_hash_table_iter_next(&it, NULL, &q)) {
        Voce *v = q; GtkStyleContext *c = gtk_widget_get_style_context(v->b); gboolean attiva = wnck_window_is_active(v->w);
#define CL(si, n) do { if (si) gtk_style_context_add_class(c, n); else gtk_style_context_remove_class(c, n); } while (0)
        CL(attiva, "attiva"); CL(wnck_window_is_minimized(v->w), "tenue"); CL(wnck_window_needs_attention(v->w), "urgente");
        if (v->rlab) gtk_revealer_set_reveal_child(GTK_REVEALER(v->rlab), f->titoli == T_TUTTI || attiva);
        gtk_revealer_set_reveal_child(GTK_REVEALER(v->rev), da_mostrare(f, v->w));
    }
    return G_SOURCE_REMOVE;
}

static gboolean vetro_scuro_su(const GdkRGBA *k) { return .3 * k->red + .59 * k->green + .11 * k->blue < .45; }      /* accento della versione chiara: sul fondo scuro non si vedrebbe */
/* Panoramica e Alt+Tab sono disegnate a mano: le misure qui sotto valgono al 100 % e si ingrandiscono tutte insieme */
#define INGR (vetro_px(1000) / 1000.)
/* ---------- panoramica ---------- */
typedef struct { WnckWindow *w; cairo_surface_t *m; double x, y, l, a; gboolean si; } Tess;
static struct { GtkWidget *fin, *dis; Fin *f; Tess *t; int n, visti, scelta, sopra; GString *cerca; WnckScreen *s; } pan;
static void pan_via(void)
{
    if (!pan.fin) return; g_signal_handlers_disconnect_by_data(pan.s, &pan); GtkWidget *f = pan.fin; pan.fin = NULL; gtk_widget_destroy(f);
    for (int i = 0; i < pan.n; i++) { if (pan.t[i].m) cairo_surface_destroy(pan.t[i].m); g_object_unref(pan.t[i].w); } g_free(pan.t); pan.t = NULL; pan.n = 0; g_string_free(pan.cerca, TRUE);
}
static void pan_misure(double *L, double *A) { *L = gtk_widget_get_allocated_width(pan.dis) / INGR; *A = gtk_widget_get_allocated_height(pan.dis) / INGR; }
static void pan_disponi(void)
{
    double L, A, w, h, best = 0; int n = 0, col = 1; pan_misure(&L, &A); char *q = g_utf8_casefold(pan.cerca->str, -1);
    for (int i = 0; i < pan.n; i++) { Tess *t = &pan.t[i]; char *a = g_utf8_casefold(wnck_window_get_name(t->w), -1), *b = g_utf8_casefold(wnck_window_get_class_group_name(t->w) ? wnck_window_get_class_group_name(t->w) : "", -1); t->si = strstr(a, q) || strstr(b, q); n += t->si; g_free(a); g_free(b); } g_free(q);
    pan.visti = n; if (pan.scelta < 0 || pan.scelta >= pan.n || !pan.t[pan.scelta].si) { pan.scelta = -1; for (int i = 0; i < pan.n && pan.scelta < 0; i++) if (pan.t[i].si) pan.scelta = i; } if (!n) return;
    double mx = L * .05, my = 96, sp = 26, sotto = 40; for (int c = 1; c <= n; c++) { int r = (n + c - 1) / c; w = (L - 2 * mx - sp * (c - 1)) / c; h = (A - my - 40 - sp * (r - 1)) / r - sotto; double k = MIN(w, h * 1.6); if (k > best) { best = k; col = c; } }
    w = MIN(best, 560); h = w / 1.6; int r = (n + col - 1) / col, i = 0; double y0 = my + MAX(0, (A - my - 40 - r * (h + sotto) - (r - 1) * sp) / 2);
    for (int j = 0; j < pan.n; j++) { Tess *t = &pan.t[j]; if (!t->si) continue; int cr = i / col, inr = MIN(col, n - cr * col); double x0 = (L - inr * w - (inr - 1) * sp) / 2; t->x = x0 + (i % col) * (w + sp); t->y = y0 + cr * (h + sotto + sp); t->l = w; t->a = h; i++; }
}
static void pan_testo(cairo_t *c, const char *t, double x, double y, double l, int px, gboolean forte, double al, gboolean centro)
{
    PangoLayout *p = gtk_widget_create_pango_layout(pan.dis, t); PangoFontDescription *d = pango_font_description_copy(pango_context_get_font_description(gtk_widget_get_pango_context(pan.dis))); pango_font_description_set_absolute_size(d, px * PANGO_SCALE); if (forte) pango_font_description_set_weight(d, PANGO_WEIGHT_SEMIBOLD);
    pango_layout_set_font_description(p, d); pango_layout_set_width(p, (int)(l * PANGO_SCALE)); pango_layout_set_ellipsize(p, PANGO_ELLIPSIZE_END); if (centro) pango_layout_set_alignment(p, PANGO_ALIGN_CENTER); cairo_set_source_rgba(c, .96, .96, .95, al); cairo_move_to(c, x, y); pango_cairo_show_layout(c, p); pango_font_description_free(d); g_object_unref(p);
}
static gboolean pan_disegna(GtkWidget *w, cairo_t *c, gpointer x)
{
    (void)x; double L, A; pan_misure(&L, &A); cairo_scale(c, INGR, INGR); int sc = gtk_widget_get_scale_factor(w); WnckWorkspace *ora = wnck_screen_get_active_workspace(pan.s); pan_disponi();
    pan_testo(c, pan.cerca->len ? pan.cerca->str : T("Scrivi per cercare fra le finestre", "Type to search the windows"), L * .1, 40, L * .8, 22, pan.cerca->len > 0, pan.cerca->len ? 1 : .55, TRUE); if (!pan.visti) pan_testo(c, pan.n ? T("Nessuna finestra con questo nome", "No window with this name") : T("Nessuna finestra aperta", "No open windows"), L * .1, A / 2, L * .8, 17, FALSE, .7, TRUE);
    for (int i = 0; i < pan.n; i++) {
        Tess *t = &pan.t[i]; if (!t->si) continue; gboolean s = i == pan.scelta; if (s || i == pan.sopra) { tondo(c, t->x - 9, t->y - 9, t->l + 18, t->a + 50, 15); cairo_set_source_rgba(c, 1, 1, 1, s ? .17 : .08); cairo_fill(c); }
        dipingi(c, t->w, t->m, t->x, t->y, t->l, t->a, sc); GdkPixbuf *ic = wnck_window_get_mini_icon(t->w); double tx = t->x + 4; if (ic) { gdk_cairo_set_source_pixbuf(c, ic, tx, t->y + t->a + 11); cairo_paint(c); tx += gdk_pixbuf_get_width(ic) + 8; }
        WnckWorkspace *z = wnck_window_get_workspace(t->w); double dx = 0; if (wnck_window_is_minimized(t->w) || (z && z != ora)) { char *q = z && z != ora ? g_strdup_printf(T("Spazio %d", "Workspace %d"), wnck_workspace_get_number(z) + 1) : g_strdup(T("Ridotta", "Minimized")); dx = 74; pan_testo(c, q, t->x + t->l - dx + 6, t->y + t->a + 11, dx, 12, FALSE, .6, FALSE); g_free(q); }
        pan_testo(c, wnck_window_get_name(t->w), tx, t->y + t->a + 9, t->x + t->l - tx - dx - 4, 14, s, s ? 1 : .85, FALSE);
        if (i == pan.sopra) { double bx = t->x + t->l - 15, by = t->y + 15; cairo_arc(c, bx, by, 12, 0, 2 * G_PI); cairo_set_source_rgba(c, .1, .1, .125, .92); cairo_fill(c); cairo_set_source_rgb(c, .96, .96, .95); cairo_set_line_width(c, 1.7); cairo_move_to(c, bx - 4, by - 4); cairo_line_to(c, bx + 4, by + 4); cairo_move_to(c, bx + 4, by - 4); cairo_line_to(c, bx - 4, by + 4); cairo_stroke(c); }
    }
    return TRUE;
}
static int pan_a(double x, double y) { x /= INGR; y /= INGR; for (int i = 0; i < pan.n; i++) { Tess *t = &pan.t[i]; if (t->si && x >= t->x - 9 && y >= t->y - 9 && x < t->x + t->l + 9 && y < t->y + t->a + 41) return i; } return -1; }
static void pan_attiva(int i, guint32 t) { if (i < 0 || i >= pan.n) return; WnckWindow *w = g_object_ref(pan.t[i].w); attiva(pan.f, w, t); pan_via(); g_object_unref(w);      /* prima il fuoco, poi si chiude: al contrario xfwm4 ne sceglierebbe un'altra */ }
static gboolean pan_muovi(GtkWidget *w, GdkEventMotion *e, gpointer x) { (void)w; (void)x; int i = pan_a(e->x, e->y); if (i != pan.sopra) { pan.sopra = i; gtk_widget_queue_draw(pan.dis); } return TRUE; }
static gboolean pan_clic(GtkWidget *w, GdkEventButton *e, gpointer x)
{
    (void)w; (void)x; if (e->type != GDK_BUTTON_PRESS) return TRUE; int i = pan_a(e->x, e->y); if (i < 0) { pan_via(); return TRUE; } Tess *t = &pan.t[i];
    if (e->button == 2 || (e->button == 1 && hypot(e->x / INGR - (t->x + t->l - 15), e->y / INGR - (t->y + 15)) < 14)) wnck_window_close(t->w, e->time); else if (e->button == 1) pan_attiva(i, e->time); return TRUE;
}
static void pan_sposta(int dx, int dy)      /* la piu vicina in quella direzione; in fondo alla riga si va a capo */
{
    if (pan.scelta < 0) return; Tess *s = &pan.t[pan.scelta]; int m = -1; double md = 1e9;
    for (int i = 0; i < pan.n; i++) { Tess *t = &pan.t[i]; double x = t->x - s->x, y = t->y - s->y, a = dx ? x * dx : y * dy, o = dx ? fabs(y) : fabs(x); if (!t->si || i == pan.scelta || a < 1 || (dx && o > 1)) continue; if (a * 3 + o < md) { md = a * 3 + o; m = i; } }
    for (int i = pan.scelta + dx; m < 0 && dx && i >= 0 && i < pan.n; i += dx) if (pan.t[i].si) m = i;
    if (m >= 0) pan.scelta = m; gtk_widget_queue_draw(pan.dis);
}
static gboolean pan_tasto(GtkWidget *w, GdkEventKey *e, gpointer x)
{
    (void)w; (void)x; guint k = e->keyval;
    if (k == GDK_KEY_Escape) { if (pan.cerca->len) g_string_truncate(pan.cerca, 0); else { pan_via(); return TRUE; } }
    else if (k == GDK_KEY_Return || k == GDK_KEY_KP_Enter) { pan_attiva(pan.scelta, e->time); return TRUE; }
    else if (k == GDK_KEY_Left || k == GDK_KEY_Right || k == GDK_KEY_Up || k == GDK_KEY_Down) { pan_sposta((k == GDK_KEY_Right) - (k == GDK_KEY_Left), (k == GDK_KEY_Down) - (k == GDK_KEY_Up)); return TRUE; }
    else if (k == GDK_KEY_Tab || k == GDK_KEY_ISO_Left_Tab) { int d = k == GDK_KEY_Tab ? 1 : -1; for (int i = 1; i <= pan.n && pan.scelta >= 0; i++) { int j = ((pan.scelta + d * i) % pan.n + pan.n) % pan.n; if (pan.t[j].si) { pan.scelta = j; break; } } }
    else if (k == GDK_KEY_Delete) { if (pan.scelta >= 0) wnck_window_close(pan.t[pan.scelta].w, e->time); }
    else if (k == GDK_KEY_BackSpace) { if (pan.cerca->len) g_string_truncate(pan.cerca, g_utf8_find_prev_char(pan.cerca->str, pan.cerca->str + pan.cerca->len) - pan.cerca->str); }
    else { gunichar u = gdk_keyval_to_unicode(k); if (u < 32 || e->state & (GDK_CONTROL_MASK | GDK_MOD1_MASK | GDK_SUPER_MASK | GDK_MOD4_MASK)) return FALSE; g_string_append_unichar(pan.cerca, u); }
    gtk_widget_queue_draw(pan.dis); return TRUE;
}
static void pan_chiusa(WnckScreen *s, WnckWindow *w, gpointer x)
{
    (void)s; (void)x; for (int i = 0; i < pan.n; i++) if (pan.t[i].w == w) { if (pan.t[i].m) cairo_surface_destroy(pan.t[i].m); g_object_unref(w); memmove(&pan.t[i], &pan.t[i+1], (pan.n - i - 1) * sizeof(Tess)); pan.n--; if (pan.scelta > i) pan.scelta--; pan.sopra = -1; break; }
    gtk_widget_queue_draw(pan.dis);
}
static gboolean pan_fuoco(GtkWidget *w, GdkEvent *e, gpointer x) { (void)w; (void)e; (void)x; pan_via(); return FALSE; }
static void panoramica(GtkWidget *b)
{
    if (pan.fin) { pan_via(); return; }
    Fin *f = g_object_get_data(G_OBJECT(b), "fin"); GdkDisplay *d = gtk_widget_get_display(b); mini_via(f); pan.f = f; pan.s = f->s; pan.scelta = pan.sopra = -1; pan.cerca = g_string_new(NULL); int px, py; gdk_device_get_position(gdk_seat_get_pointer(gdk_display_get_default_seat(d)), NULL, &px, &py); GdkMonitor *mo = gdk_display_get_monitor_at_point(d, px, py); GdkRectangle g; gdk_monitor_get_geometry(mo, &g); int sc = gdk_monitor_get_scale_factor(mo);
    WnckWorkspace *ora = wnck_screen_get_active_workspace(f->s); GList *l = wnck_screen_get_windows_stacked(f->s), *v = NULL; for (GList *i = l; i; i = i->next) { WnckWindowType t = wnck_window_get_window_type(i->data); if (!wnck_window_is_skip_tasklist(i->data) && t != WNCK_WINDOW_DESKTOP && t != WNCK_WINDOW_DOCK) { v = g_list_prepend(v, i->data); pan.n++; } }      /* la piu recente per prima */
    pan.t = g_new0(Tess, pan.n + 1); int k = 0; for (int giro = 0; giro < 2; giro++) for (GList *i = v; i; i = i->next) { WnckWorkspace *z = wnck_window_get_workspace(i->data); if ((!z || z == ora) != !giro) continue; Tess *t = &pan.t[k++]; t->w = g_object_ref(i->data); if (!wnck_window_is_minimized(t->w)) t->m = miniatura(t->w, MIN(vetro_px(560), g.width) * sc, vetro_px(350) * sc); if (!t->m && (t->m = mini_ultima(t->w))) cairo_surface_reference(t->m); } g_list_free(v);
    if (pan.n > 1 && pan.t[0].w == wnck_screen_get_active_window(f->s)) pan.scelta = 1;      /* Invio subito: torna alla finestra di prima */
    pan.fin = gtk_window_new(GTK_WINDOW_TOPLEVEL); GtkWindow *w = GTK_WINDOW(pan.fin); GdkVisual *vi = gdk_screen_get_rgba_visual(gtk_widget_get_screen(b)); if (vi) gtk_widget_set_visual(pan.fin, vi); gtk_window_set_title(w, "vetro-panoramica"); gtk_window_set_decorated(w, FALSE); gtk_window_set_skip_taskbar_hint(w, TRUE); gtk_window_set_skip_pager_hint(w, TRUE); gtk_window_set_keep_above(w, TRUE); classe(pan.fin, "panoramica");
    gtk_window_set_default_size(w, g.width, g.height); gtk_window_move(w, g.x, g.y); gtk_window_stick(w); gtk_window_fullscreen(w); pan.dis = gtk_drawing_area_new(); gtk_container_add(GTK_CONTAINER(pan.fin), pan.dis); gtk_widget_add_events(pan.dis, GDK_POINTER_MOTION_MASK | GDK_BUTTON_PRESS_MASK);
    g_signal_connect(pan.dis, "draw", G_CALLBACK(pan_disegna), NULL); g_signal_connect(pan.dis, "motion-notify-event", G_CALLBACK(pan_muovi), NULL); g_signal_connect(pan.dis, "button-press-event", G_CALLBACK(pan_clic), NULL); g_signal_connect(pan.fin, "key-press-event", G_CALLBACK(pan_tasto), NULL); g_signal_connect(pan.fin, "focus-out-event", G_CALLBACK(pan_fuoco), NULL); g_signal_connect(f->s, "window-closed", G_CALLBACK(pan_chiusa), &pan);
    gtk_widget_show_all(pan.fin); gtk_window_present_with_time(w, gdk_x11_get_server_time(gtk_widget_get_window(pan.fin)));
}
/* ---------- Alt+Tab: una barretta di miniature finche il tasto resta premuto ---------- */
static struct { GtkWidget *fin, *dis; Fin *f; Tess *t; int n, scelta; guint prova; gboolean presa; double L, A; } alt;
static guint modificatori(void) { GdkDisplay *d = gdk_display_get_default(); Window a, b; int q; unsigned m = 0; XQueryPointer(GDK_DISPLAY_XDISPLAY(d), DefaultRootWindow(GDK_DISPLAY_XDISPLAY(d)), &a, &b, &q, &q, &q, &q, &m); return m & (Mod1Mask | Mod4Mask | ControlMask); }
static void alt_mostra(void)      /* ridisegna, e dice a vetro-finestre quale finestra contornare */
{
    if (!alt.dis) return; gtk_widget_queue_draw(alt.dis); if (!alt.fin || !gtk_widget_get_mapped(alt.fin) || alt.scelta < 0 || alt.scelta >= alt.n) return;
    long v[2] = { (long)wnck_window_get_xid(alt.t[alt.scelta].w), (long)GDK_WINDOW_XID(gtk_widget_get_window(alt.fin)) }; XChangeProperty(GDK_DISPLAY_XDISPLAY(gdk_display_get_default()), GDK_ROOT_WINDOW(), gdk_x11_get_xatom_by_name("_VETRO_SCELTA"), XA_CARDINAL, 32, PropModeReplace, (unsigned char *)v, 2);
}
static void alt_via(void)
{
    if (!alt.f) return; XDeleteProperty(GDK_DISPLAY_XDISPLAY(gdk_display_get_default()), GDK_ROOT_WINDOW(), gdk_x11_get_xatom_by_name("_VETRO_SCELTA")); spegni(&alt.prova); GtkWidget *f = alt.fin; if (alt.presa) gdk_seat_ungrab(gdk_display_get_default_seat(gdk_display_get_default())); g_signal_handlers_disconnect_by_data(alt.f->s, &alt); alt.f = NULL; alt.presa = FALSE; alt.fin = alt.dis = NULL; if (f) gtk_widget_destroy(f);
    for (int i = 0; i < alt.n; i++) { if (alt.t[i].m) cairo_surface_destroy(alt.t[i].m); g_object_unref(alt.t[i].w); } g_free(alt.t); alt.t = NULL; alt.n = 0;
}
static void alt_vai(void) { if (alt.scelta >= 0 && alt.scelta < alt.n) { WnckWindow *w = g_object_ref(alt.t[alt.scelta].w); Fin *f = alt.f; alt_via(); attiva(f, w, gdk_x11_get_server_time(gdk_get_default_root_window())); g_object_unref(w); } else alt_via(); }
static void alt_passo(int d) { if (alt.n) { alt.scelta = ((alt.scelta + d) % alt.n + alt.n) % alt.n; alt_mostra(); } }
static gboolean alt_disegna(GtkWidget *w, cairo_t *c, gpointer x)
{
    (void)x; double L = alt.L, A = alt.A; cairo_scale(c, INGR, INGR); int sc = gtk_widget_get_scale_factor(w); GdkRGBA ac = { .96, .96, .95, 1 }; gtk_style_context_lookup_color(gtk_widget_get_style_context(w), "vetro_accento", &ac); if (vetro_scuro_su(&ac)) ac = (GdkRGBA){ .96, .96, .95, 1 };
    tondo(c, .5, .5, L - 1, A - 1, 18); cairo_set_source_rgba(c, .06, .062, .08, .93); cairo_fill_preserve(c); cairo_set_source_rgba(c, 1, 1, 1, .13); cairo_set_line_width(c, 1); cairo_stroke(c); GtkWidget *prima = pan.dis; pan.dis = w;
    for (int i = 0; i < alt.n; i++) { Tess *t = &alt.t[i]; gboolean s = i == alt.scelta; if (s) { tondo(c, t->x - 8, t->y - 8, t->l + 16, t->a + 42, 13); cairo_set_source_rgba(c, ac.red, ac.green, ac.blue, .2); cairo_fill_preserve(c); cairo_set_source_rgba(c, ac.red, ac.green, ac.blue, .85); cairo_set_line_width(c, 2); cairo_stroke(c); }
        dipingi(c, t->w, t->m, t->x, t->y, t->l, t->a, sc); GdkPixbuf *ic = wnck_window_get_mini_icon(t->w); double tx = t->x + 2; if (ic) { gdk_cairo_set_source_pixbuf(c, ic, tx, t->y + t->a + 10); cairo_paint(c); tx += gdk_pixbuf_get_width(ic) + 6; } pan_testo(c, wnck_window_get_name(t->w), tx, t->y + t->a + 8, t->x + t->l - tx, 13, s, s ? 1 : wnck_window_is_minimized(t->w) ? .5 : .8, FALSE); }
    pan.dis = prima; return TRUE;
}
static gboolean alt_tasto(GtkWidget *w, GdkEventKey *e, gpointer x)
{
    (void)w; (void)x; guint k = e->keyval; if (e->type == GDK_KEY_RELEASE) { if (e->is_modifier && k != GDK_KEY_Shift_L && k != GDK_KEY_Shift_R) alt_vai(); return TRUE; }
    if (k == GDK_KEY_Escape) alt_via(); else if (k == GDK_KEY_Return) alt_vai(); else if (k == GDK_KEY_ISO_Left_Tab || (k == GDK_KEY_Tab && e->state & GDK_SHIFT_MASK) || k == GDK_KEY_Left || k == GDK_KEY_Up) alt_passo(-1); else if (k == GDK_KEY_Tab || k == GDK_KEY_Right || k == GDK_KEY_Down) alt_passo(1); else if (k == GDK_KEY_Delete || k == GDK_KEY_q) { if (alt.scelta >= 0 && alt.scelta < alt.n) wnck_window_close(alt.t[alt.scelta].w, e->time); } return TRUE;
}
static int alt_a(double x, double y) { x /= INGR; y /= INGR; for (int i = 0; i < alt.n; i++) { Tess *t = &alt.t[i]; if (x >= t->x - 8 && y >= t->y - 8 && x < t->x + t->l + 8 && y < t->y + t->a + 34) return i; } return -1; }
static gboolean alt_mouse(GtkWidget *w, GdkEvent *e, gpointer x)
{
    (void)w; (void)x; static double px, py; if (e->type == GDK_MOTION_NOTIFY) { gboolean mosso = px != e->motion.x_root || py != e->motion.y_root; px = e->motion.x_root; py = e->motion.y_root; int i = alt_a(e->motion.x, e->motion.y); if (mosso && i >= 0 && i != alt.scelta) { alt.scelta = i; alt_mostra(); } } else if (e->type == GDK_BUTTON_PRESS) { int i = alt_a(e->button.x, e->button.y); if (i >= 0) { alt.scelta = i; alt_vai(); } } return TRUE;
}
static void alt_disponi(void)
{
    GdkDisplay *d = gdk_display_get_default(); int px, py; GdkRectangle g; gdk_device_get_position(gdk_seat_get_pointer(gdk_display_get_default_seat(d)), NULL, &px, &py); gdk_monitor_get_geometry(gdk_display_get_monitor_at_point(d, px, py), &g); int n = MAX(1, alt.n), righe = 1, col = n; double l = 232, sp = 24;
    while (righe < 4 && (l = MIN(232, (g.width / INGR * .92 - 44 - sp * (col - 1)) / col)) < 150) { righe++; col = (n + righe - 1) / righe; } l = MAX(l, 60); double a = l / 1.6; alt.L = 44 + col * l + (col - 1) * sp; alt.A = 40 + righe * (a + 28) + (righe - 1) * 22;
    for (int i = 0; i < alt.n; i++) { Tess *t = &alt.t[i]; int cr = i / col, inr = MIN(col, alt.n - cr * col); t->x = (alt.L - inr * l - (inr - 1) * sp) / 2 + (i % col) * (l + sp); t->y = 22 + cr * (a + 50); t->l = l; t->a = a; }
    if (alt.fin) { int L = (int)ceil(alt.L * INGR), A = (int)ceil(alt.A * INGR); gtk_widget_set_size_request(alt.dis, L, A); gtk_window_resize(GTK_WINDOW(alt.fin), L, A); gtk_window_move(GTK_WINDOW(alt.fin), g.x + (g.width - L) / 2, g.y + (g.height - A) / 2); alt_mostra(); }
}
static void alt_chiusa(WnckScreen *s, WnckWindow *w, gpointer x)
{
    (void)s; (void)x; for (int i = 0; i < alt.n; i++) if (alt.t[i].w == w) { if (alt.t[i].m) cairo_surface_destroy(alt.t[i].m); g_object_unref(w); memmove(&alt.t[i], &alt.t[i+1], (alt.n - i - 1) * sizeof(Tess)); alt.n--; if (alt.scelta > i || alt.scelta >= alt.n) alt.scelta--; if (!alt.n) alt_via(); else alt_disponi(); return; }
}
static gboolean alt_afferra(gpointer p)      /* il tasto che ci ha chiamati tiene occupata la tastiera finche non si alza: si riprova */
{
    (void)p; if (!modificatori()) { alt.prova = 0; alt_vai(); return G_SOURCE_REMOVE; }
    if (!alt.presa) alt.presa = gdk_seat_grab(gdk_display_get_default_seat(gdk_display_get_default()), gtk_widget_get_window(alt.fin), GDK_SEAT_CAPABILITY_KEYBOARD, TRUE, NULL, NULL, NULL, NULL) == GDK_GRAB_SUCCESS;
    return G_SOURCE_CONTINUE;      /* anche dopo: se il rilascio di Alt si perde, ci si accorge lo stesso */
}
static void alt_apri(GtkWidget *b, int verso)
{
    if (alt.f) { alt_passo(verso); return; } Fin *f = g_object_get_data(G_OBJECT(b), "fin"); if (pan.fin) pan_via(); mini_via(f); wnck_screen_force_update(f->s); WnckWorkspace *ora = wnck_screen_get_active_workspace(f->s); GList *l = wnck_screen_get_windows_stacked(f->s), *v = NULL, *rid = NULL;
    for (GList *i = l; i; i = i->next) { WnckWindowType t = wnck_window_get_window_type(i->data); if (wnck_window_is_skip_tasklist(i->data) || t == WNCK_WINDOW_DESKTOP || t == WNCK_WINDOW_DOCK || (!f->tutti && ora && !wnck_window_is_on_workspace(i->data, ora))) continue; if (wnck_window_is_minimized(i->data)) rid = g_list_prepend(rid, i->data); else v = g_list_prepend(v, i->data); } v = g_list_concat(v, rid);      /* le ridotte in fondo */
    alt.n = g_list_length(v); if (!alt.n) return; alt.f = f; alt.t = g_new0(Tess, alt.n + 1); int k = 0; for (GList *i = v; i; i = i->next) alt.t[k++].w = g_object_ref(i->data); g_list_free(v); g_signal_connect(f->s, "window-closed", G_CALLBACK(alt_chiusa), &alt); alt.scelta = alt.t[0].w == wnck_screen_get_active_window(f->s) ? 0 : verso > 0 ? -1 : 0; alt_passo(verso);
    if (!modificatori()) { alt_vai(); return; }      /* tocco veloce: si cambia e basta, senza far lampeggiare nulla */
    alt_disponi(); int sc = gtk_widget_get_scale_factor(b); for (int i = 0; i < alt.n; i++) { Tess *t = &alt.t[i]; if (!wnck_window_is_minimized(t->w)) t->m = miniatura(t->w, vetro_px((int)t->l) * sc, vetro_px((int)t->a) * sc); if (!t->m && (t->m = mini_ultima(t->w))) cairo_surface_reference(t->m); }
    alt.fin = gtk_window_new(GTK_WINDOW_POPUP); GdkVisual *vi = gdk_screen_get_rgba_visual(gtk_widget_get_screen(b)); if (vi) gtk_widget_set_visual(alt.fin, vi); gtk_widget_set_app_paintable(alt.fin, TRUE); gtk_window_set_title(GTK_WINDOW(alt.fin), "vetro-alt-tab"); classe(alt.fin, "panoramica"); classe(alt.fin, "barretta"); alt.dis = gtk_drawing_area_new(); gtk_container_add(GTK_CONTAINER(alt.fin), alt.dis);
    gtk_widget_add_events(alt.dis, GDK_POINTER_MOTION_MASK | GDK_BUTTON_PRESS_MASK); gtk_widget_add_events(alt.fin, GDK_KEY_PRESS_MASK | GDK_KEY_RELEASE_MASK); g_signal_connect(alt.dis, "draw", G_CALLBACK(alt_disegna), NULL); g_signal_connect(alt.dis, "motion-notify-event", G_CALLBACK(alt_mouse), NULL); g_signal_connect(alt.dis, "button-press-event", G_CALLBACK(alt_mouse), NULL); g_signal_connect(alt.fin, "key-press-event", G_CALLBACK(alt_tasto), NULL); g_signal_connect(alt.fin, "key-release-event", G_CALLBACK(alt_tasto), NULL);
    alt_disponi(); gtk_widget_show_all(alt.fin); alt_mostra(); alt.prova = g_timeout_add(15, alt_afferra, NULL);
}
static void alt_dopo(GtkWidget *b) { alt_apri(b, 1); }
static void alt_prima(GtkWidget *b) { alt_apri(b, -1); }
static void via(GtkWidget *w, Fin *f)
{
    if (alt.f == f) alt_via();
    if (pan.f == f) pan_via();
    mini_via(f); spegni(&f->scatta); if (f->mini) gtk_widget_destroy(f->mini); f->mini = NULL; f->ante = FALSE;
    g_signal_handlers_disconnect_by_data(f->s, f);
    GList *figli = gtk_container_get_children(GTK_CONTAINER(w)); for (GList *l = figli; l; l = l->next) g_signal_handlers_disconnect_by_data(l->data, f); g_list_free(figli);
    GHashTableIter it; gpointer k; g_hash_table_iter_init(&it, f->voci); while (g_hash_table_iter_next(&it, &k, NULL)) g_signal_handlers_disconnect_by_data(k, f);
    while (f->attese) attesa_via(f->attese->data, TRUE);
    g_hash_table_destroy(f->voci);
    if (f->idle) g_source_remove(f->idle);
    g_free(f);
}
GtkWidget *vetro_crea(VetroContesto *c)
{
    Fin *f = g_new0(Fin, 1); f->s = wnck_screen_get_default(); wnck_screen_force_update(f->s); char *t = vetro_testo(c, "titoli", "attiva");
    f->titoli = c->verticale || !strcmp(t, "nessuno") || !strcmp(t, "no") ? T_NESSUNO : !strcmp(t, "tutti") || !strcmp(t, "si") ? T_TUTTI : T_ATTIVA; g_free(t);
    f->tutti = vetro_si(c, "tutti_gli_spazi", FALSE); f->anima = vetro_si(c, "animazioni", TRUE); f->vert = c->verticale;
    f->larg = CLAMP(vetro_numero(c, "larghezza", 210), 60, 600); f->icona = c->icona + 2; f->ante = vetro_si(c, "anteprime", TRUE); f->lato = c->lato;
    f->voci = g_hash_table_new_full(NULL, NULL, NULL, voce_via);
    f->box = gtk_box_new(c->verticale ? GTK_ORIENTATION_VERTICAL : GTK_ORIENTATION_HORIZONTAL, 0); g_object_set_data(G_OBJECT(f->box), "fin", f);
    for (GList *l = wnck_screen_get_windows(f->s); l; l = l->next) aperta(NULL, l->data, f);
    g_signal_connect(f->s, "window-opened", G_CALLBACK(aperta), f); g_signal_connect(f->s, "window-closed", G_CALLBACK(chiusa), f);
    g_signal_connect_swapped(f->s, "active-window-changed", G_CALLBACK(presto), f); g_signal_connect_swapped(f->s, "active-workspace-changed", G_CALLBACK(presto), f);
    gtk_widget_set_no_show_all(f->box, TRUE); if (f->idle) g_source_remove(f->idle); stati(f); vetro_su_avvio(f->box, avviata);
    g_signal_connect(f->box, "destroy", G_CALLBACK(via), f); vetro_azione("panoramica", f->box, panoramica); vetro_azione("finestra-dopo", f->box, alt_dopo); vetro_azione("finestra-prima", f->box, alt_prima);
    return f->box;
}
