/* SPDX-License-Identifier: GPL-3.0-only */
/* Musica: titolo, copertina e comandi di cio che sta suonando (Spotify, browser,
 * lettori video: chiunque parli MPRIS). Non si vede quando non suona nulla. */
#include "vetro-lingua.h"
#include "vetro-utili.h"
#include <math.h>
G_MODULE_EXPORT const char vetro_nome[] = D("Musica", "Music");
G_MODULE_EXPORT const char vetro_opzioni[] =
    D("titolo|si-no|si|Titolo nel pannello\n"
    "larghezza|scala 60 400 10|180|Larghezza massima del titolo\n"
    "copertine_rete|si-no|si|Scarica le copertine indicate dal programma (Spotify)", "titolo|si-no|si|Title in the panel\nlarghezza|scala 60 400 10|180|Maximum title width\ncopertine_rete|si-no|si|Download the covers the player points to (Spotify)");
#define PRE "org.mpris.MediaPlayer2"
#define PLAYER PRE ".Player"
#define VIA "/org/mpris/MediaPlayer2"
#define PROP "org.freedesktop.DBus.Properties"
typedef struct { char *nome, *id, *titolo, *chi, *album, *arte, *brano; int stato; gint64 lungo, visto; gboolean avanti, indietro, cerca; guint seg; struct Mus *m; } Lett;      /* stato: 0 fermo, 1 pausa, 2 suona */
typedef struct Mus {
    GtkWidget *b, *img, *lab, *pop, *cop, *tit, *chi, *alb, *prec, *play, *succ, *pos, *t1, *t2, *altro, *riga_pos; GDBusConnection *bus; GCancellable *ferma; GList *lett; Lett *ora, *voluto; guint seg, giro; gboolean interno, rete, vert; char *arte; GdkPixbuf *foto; int icona; gint64 us;
} Mus;

static void mostra(Mus *m);
static void lett_via(gpointer p) { Lett *l = p; if (l->seg) g_dbus_connection_signal_unsubscribe(l->m->bus, l->seg); g_free(l->nome); g_free(l->id); g_free(l->titolo); g_free(l->chi); g_free(l->album); g_free(l->arte); g_free(l->brano); g_free(l); }
static Lett *cerca(Mus *m, const char *n) { for (GList *i = m->lett; i; i = i->next) if (!strcmp(((Lett *)i->data)->nome, n)) return i->data; return NULL; }
static void comando(Mus *m, const char *c) { if (m->ora) chiama(m->bus, m->ora->nome, VIA, PLAYER, c, NULL); }

/* ---------- copertina ---------- */
static cairo_surface_t *tonda(GdkPixbuf *p, int lato, int sc, double r)      /* ritagliata quadrata, angoli morbidi */
{
    int L = lato * sc, w = gdk_pixbuf_get_width(p), h = gdk_pixbuf_get_height(p); double k = (double)L / MIN(w, h); cairo_surface_t *s = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, L, L); cairo_t *c = cairo_create(s); r *= sc;
    cairo_arc(c, L - r, r, r, -G_PI / 2, 0); cairo_arc(c, L - r, L - r, r, 0, G_PI / 2); cairo_arc(c, r, L - r, r, G_PI / 2, G_PI); cairo_arc(c, r, r, r, G_PI, 1.5 * G_PI); cairo_close_path(c); cairo_clip(c);
    cairo_translate(c, (L - w * k) / 2, (L - h * k) / 2); cairo_scale(c, k, k); gdk_cairo_set_source_pixbuf(c, p, 0, 0); cairo_pattern_set_filter(cairo_get_source(c), CAIRO_FILTER_GOOD); cairo_paint(c); cairo_destroy(c); cairo_surface_set_device_scale(s, sc, sc); return s;
}
static void mostra_foto(Mus *m)
{
    int sc = gtk_widget_get_scale_factor(m->b); GtkWidget *w[] = { m->img, m->cop }; int l[] = { m->icona + 4, 104 };
    for (int i = 0; i < 2; i++) { if (!w[i]) continue; if (m->foto) { cairo_surface_t *s = tonda(m->foto, l[i], sc, i ? 10 : 4); gtk_image_set_from_surface(GTK_IMAGE(w[i]), s); cairo_surface_destroy(s); } else { gtk_image_set_from_icon_name(GTK_IMAGE(w[i]), "audio-x-generic-symbolic", GTK_ICON_SIZE_MENU); gtk_image_set_pixel_size(GTK_IMAGE(w[i]), i ? vetro_px(72) : m->icona); } }
}
static void foto_letta(Mus *m, GdkPixbuf *p) { g_clear_object(&m->foto); m->foto = p; mostra_foto(m); }
typedef struct { Mus *m; char *url; } Scarica;
static void da_file(GObject *o, GAsyncResult *r, gpointer x)
{
    (void)o; Scarica *s = x; GError *e = NULL; GdkPixbuf *p = gdk_pixbuf_new_from_stream_finish(r, &e); if (!g_error_matches(e, G_IO_ERROR, G_IO_ERROR_CANCELLED) && !g_strcmp0(s->url, s->m->arte)) foto_letta(s->m, p); else g_clear_object(&p);      /* nel frattempo puo essere cambiato il brano */
    g_clear_error(&e); g_free(s->url); g_free(s);
}
static void da_rete(GObject *o, GAsyncResult *r, gpointer x)
{
    Scarica *s = x; GBytes *b = NULL; GError *e = NULL; g_subprocess_communicate_finish(G_SUBPROCESS(o), r, &b, NULL, &e);
    if (!g_error_matches(e, G_IO_ERROR, G_IO_ERROR_CANCELLED) && !g_strcmp0(s->url, s->m->arte)) { GInputStream *i = b ? g_memory_input_stream_new_from_bytes(b) : NULL; GdkPixbuf *p = i ? gdk_pixbuf_new_from_stream_at_scale(i, 256, 256, TRUE, NULL, NULL) : NULL; if (i) g_object_unref(i); foto_letta(s->m, p); }
    g_clear_error(&e); if (b) g_bytes_unref(b); g_free(s->url); g_free(s);
}
static void prendi_foto(Mus *m, const char *url)
{
    if (!g_strcmp0(url, m->arte)) return;
    g_free(m->arte); m->arte = g_strdup(url); g_clear_object(&m->foto); mostra_foto(m); if (!url) return;
    if (g_str_has_prefix(url, "file://")) { GFile *f = g_file_new_for_uri(url); GFileInputStream *i = g_file_read(f, NULL, NULL); if (i) { Scarica *s = g_new(Scarica, 1); s->m = m; s->url = g_strdup(url); gdk_pixbuf_new_from_stream_at_scale_async(G_INPUT_STREAM(i), 256, 256, TRUE, m->ferma, da_file, s); g_object_unref(i); } g_object_unref(f); }
    else if (m->rete && (g_str_has_prefix(url, "https://") || g_str_has_prefix(url, "http://"))) {
        GSubprocess *p = g_subprocess_new(G_SUBPROCESS_FLAGS_STDOUT_PIPE | G_SUBPROCESS_FLAGS_STDERR_SILENCE, NULL, "curl", "-sfL", "--proto", "=http,https", "--proto-redir", "=http,https", "--max-time", "10", "--max-filesize", "5000000", "--", url, NULL);
        if (p) { Scarica *s = g_new(Scarica, 1); s->m = m; s->url = g_strdup(url); g_subprocess_communicate_async(p, NULL, m->ferma, da_rete, s); g_object_unref(p); }
    }
}

/* ---------- lettori ---------- */
static void scegli(Mus *m)      /* chi suona; a parita, l'ultimo che si e mosso */
{
    Lett *r = NULL; for (GList *i = m->lett; i; i = i->next) { Lett *l = i->data; if (l->stato && (!r || l->stato > r->stato || (l->stato == r->stato && l->visto > r->visto))) r = l; }
    if (m->voluto && m->voluto->stato) r = m->voluto; else m->voluto = NULL;      /* scelto a mano: resta finche non si ferma o ne parte un altro */
    m->ora = r; mostra(m);
}
static char *unisci(GVariant *v) { if (g_variant_is_of_type(v, G_VARIANT_TYPE("as"))) { const char **s = g_variant_get_strv(v, NULL); char *r = g_strjoinv(", ", (char **)s); g_free(s); return r; } return g_variant_is_of_type(v, G_VARIANT_TYPE("s")) ? g_variant_dup_string(v, NULL) : NULL; }
static gint64 intero(GVariant *v) { return g_variant_is_of_type(v, G_VARIANT_TYPE("x")) ? g_variant_get_int64(v) : g_variant_is_of_type(v, G_VARIANT_TYPE("t")) ? (gint64)g_variant_get_uint64(v) : g_variant_is_of_type(v, G_VARIANT_TYPE("i")) ? g_variant_get_int32(v) : g_variant_is_of_type(v, G_VARIANT_TYPE("d")) ? (gint64)g_variant_get_double(v) : 0; }
static void aggiorna(Lett *l, GVariant *d)      /* d: a{sv} */
{
    const char *s; GVariant *v; int era = l->stato;
    if (g_variant_lookup(d, "PlaybackStatus", "&s", &s)) l->stato = !strcmp(s, "Playing") ? 2 : !strcmp(s, "Paused") ? 1 : 0;
    g_variant_lookup(d, "CanGoNext", "b", &l->avanti); g_variant_lookup(d, "CanGoPrevious", "b", &l->indietro); g_variant_lookup(d, "CanSeek", "b", &l->cerca);
    if ((v = g_variant_lookup_value(d, "Metadata", G_VARIANT_TYPE("a{sv}")))) {
        GVariantIter i; const char *k; GVariant *x; char **c[] = { &l->titolo, &l->chi, &l->album, &l->arte, &l->brano }; for (int q = 0; q < 5; q++) { g_free(*c[q]); *c[q] = NULL; } l->lungo = 0; g_variant_iter_init(&i, v);
        while (g_variant_iter_loop(&i, "{&sv}", &k, &x)) {
            if (!strcmp(k, "xesam:title")) { g_free(l->titolo); l->titolo = unisci(x); } else if (!strcmp(k, "xesam:artist")) { g_free(l->chi); l->chi = unisci(x); } else if (!strcmp(k, "xesam:album")) { g_free(l->album); l->album = unisci(x); }
            else if (!strcmp(k, "mpris:artUrl")) { g_free(l->arte); l->arte = unisci(x); } else if (!strcmp(k, "mpris:length")) { l->lungo = intero(x); if (l->lungo < 0 || l->lungo > 360000 * G_GINT64_CONSTANT(1000000)) l->lungo = 0; } else if (!strcmp(k, "mpris:trackid")) { g_free(l->brano); l->brano = g_variant_is_of_type(x, G_VARIANT_TYPE("o")) || g_variant_is_of_type(x, G_VARIANT_TYPE("s")) ? g_variant_dup_string(x, NULL) : NULL; }
        }
        g_variant_unref(v); l->visto = g_get_monotonic_time();
    }
    if (l->stato != era) { l->visto = g_get_monotonic_time(); if (l->stato == 2 && l->m->voluto != l) l->m->voluto = NULL; }
    scegli(l->m);
}
static void cambiate(GDBusConnection *c, const char *s, const char *o, const char *i, const char *n, GVariant *p, gpointer x) { (void)c; (void)s; (void)o; (void)i; (void)n; const char *f; GVariant *d; if (!g_variant_is_of_type(p, G_VARIANT_TYPE("(sa{sv}as)"))) return; g_variant_get(p, "(&s@a{sv}as)", &f, &d, NULL); if (!strcmp(f, PLAYER)) aggiorna(x, d); g_variant_unref(d); }
typedef struct { Mus *m; char *n; } Chi;
static void lette(GObject *o, GAsyncResult *r, gpointer x)
{
    Chi *q = x; GError *e = NULL; GVariant *v = g_dbus_connection_call_finish(G_DBUS_CONNECTION(o), r, &e);
    if (v) { Lett *l = cerca(q->m, q->n); GVariant *d = g_variant_get_child_value(v, 0); if (l) aggiorna(l, d); g_variant_unref(d); g_variant_unref(v); }
    g_clear_error(&e); g_free(q->n); g_free(q);
}
static void nuovo(Mus *m, const char *n)
{
    if (!g_str_has_prefix(n, PRE ".") || strstr(n, ".playerctld") || cerca(m, n)) return;
    Lett *l = g_new0(Lett, 1); l->nome = g_strdup(n); l->m = m; l->avanti = l->indietro = TRUE; const char *p = n + strlen(PRE) + 1; l->id = g_strndup(p, strcspn(p, ".")); *l->id = g_ascii_toupper(*l->id); m->lett = g_list_append(m->lett, l);
    l->seg = g_dbus_connection_signal_subscribe(m->bus, n, PROP, "PropertiesChanged", VIA, PLAYER, 0, cambiate, l, NULL); Chi *q = g_new(Chi, 1); q->m = m; q->n = g_strdup(n);
    g_dbus_connection_call(m->bus, n, VIA, PROP, "GetAll", g_variant_new("(s)", PLAYER), G_VARIANT_TYPE("(a{sv})"), G_DBUS_CALL_FLAGS_NO_AUTO_START, 5000, m->ferma, lette, q);
}
static void via_lettore(Mus *m, const char *n) { Lett *l = cerca(m, n); if (!l) return; m->lett = g_list_remove(m->lett, l); if (m->ora == l) m->ora = NULL; if (m->voluto == l) m->voluto = NULL; lett_via(l); scegli(m); }
static void padrone(GDBusConnection *c, const char *s, const char *o, const char *i, const char *g, GVariant *p, gpointer x)
{
    (void)c; (void)s; (void)o; (void)i; (void)g; const char *n, *v, *w; g_variant_get(p, "(&s&s&s)", &n, &v, &w); if (!*w) via_lettore(x, n); else nuovo(x, n);
}
static void nomi(GObject *o, GAsyncResult *r, gpointer x)
{
    GError *e = NULL; GVariant *v = g_dbus_connection_call_finish(G_DBUS_CONNECTION(o), r, &e); if (!v) { g_error_free(e); return; }
    GVariantIter *i; const char *n; g_variant_get(v, "(as)", &i); while (g_variant_iter_next(i, "&s", &n)) nuovo(x, n); g_variant_iter_free(i); g_variant_unref(v);
}

/* ---------- foglio ---------- */
static char *tempo(gint64 us) { int s = (int)(us / 1000000); return s >= 3600 ? g_strdup_printf("%d:%02d:%02d", s / 3600, s / 60 % 60, s % 60) : g_strdup_printf("%d:%02d", s / 60, s % 60); }
static void posizione(Mus *m, gint64 us)
{
    m->us = us; if (!m->pop || !m->ora || m->ora->lungo <= 0) return; char *a = tempo(us), *b = tempo(m->ora->lungo); gtk_label_set_text(GTK_LABEL(m->t1), a); gtk_label_set_text(GTK_LABEL(m->t2), b); g_free(a); g_free(b);
    if (!(gtk_widget_get_state_flags(m->pos) & GTK_STATE_FLAG_ACTIVE)) { m->interno = TRUE; gtk_range_set_value(GTK_RANGE(m->pos), CLAMP((double)us / m->ora->lungo, 0, 1)); m->interno = FALSE; }
}
static void letta_pos(GObject *o, GAsyncResult *r, gpointer x) { GError *e = NULL; GVariant *v = g_dbus_connection_call_finish(G_DBUS_CONNECTION(o), r, &e), *q; if (!v) { g_error_free(e); return; } g_variant_get(v, "(v)", &q); posizione(x, intero(q)); g_variant_unref(q); g_variant_unref(v); }
static gboolean chiedi_pos(gpointer x) { Mus *m = x; if (m->ora) g_dbus_connection_call(m->bus, m->ora->nome, VIA, PROP, "Get", g_variant_new("(ss)", PLAYER, "Position"), G_VARIANT_TYPE("(v)"), G_DBUS_CALL_FLAGS_NO_AUTO_START, 1500, m->ferma, letta_pos, m); return G_SOURCE_CONTINUE; }
static void spostato(GtkRange *r, Mus *m)
{
    if (m->interno || !m->ora || m->ora->lungo <= 0) return; gint64 us = (gint64)(gtk_range_get_value(r) * m->ora->lungo);
    if (m->ora->brano && g_variant_is_object_path(m->ora->brano)) chiama(m->bus, m->ora->nome, VIA, PLAYER, "SetPosition", g_variant_new("(ox)", m->ora->brano, us)); else chiama(m->bus, m->ora->nome, VIA, PLAYER, "Seek", g_variant_new("(x)", us - m->us)); m->us = us;
}
static void mostra(Mus *m)
{
    Lett *l = m->ora; gtk_widget_set_visible(m->b, l != NULL); if (!l) { if (m->pop) vetro_popup_chiudi(m->pop); return; }
    const char *t = l->titolo && *l->titolo ? l->titolo : l->id; gtk_label_set_text(GTK_LABEL(m->lab), t); char *s = l->chi && *l->chi ? g_strdup_printf("%s\n%s", t, l->chi) : g_strdup(t); gtk_widget_set_tooltip_text(m->b, s); g_free(s); classe_se(m->b, "tenue", l->stato < 2); prendi_foto(m, l->arte);
    if (!m->pop) return;
    gtk_label_set_text(GTK_LABEL(m->tit), t); gtk_label_set_text(GTK_LABEL(m->chi), l->chi ? l->chi : ""); gtk_label_set_text(GTK_LABEL(m->alb), l->album && *l->album ? l->album : l->id); gtk_widget_set_visible(m->chi, l->chi && *l->chi);
    gtk_button_set_image(GTK_BUTTON(m->play), figura(l->stato == 2 ? "media-playback-pause-symbolic" : "media-playback-start-symbolic", vetro_px(24))); gtk_widget_set_sensitive(m->prec, l->indietro); gtk_widget_set_sensitive(m->succ, l->avanti); gtk_widget_set_visible(m->riga_pos, l->lungo > 0); gtk_widget_set_sensitive(m->pos, l->cerca);
    int n = 0; for (GList *i = m->lett; i; i = i->next) n += ((Lett *)i->data)->stato > 0; gtk_widget_set_visible(m->altro, n > 1);
}
static void su_play(GtkWidget *b, Mus *m) { (void)b; comando(m, "PlayPause"); }
static void su_prec(GtkWidget *b, Mus *m) { (void)b; comando(m, "Previous"); }
static void su_succ(GtkWidget *b, Mus *m) { (void)b; comando(m, "Next"); }
static void su_altro(GtkWidget *b, Mus *m)      /* passa al lettore dopo, fra quelli aperti */
{
    (void)b; GList *i = g_list_find(m->lett, m->ora), *j = i; if (!i) return;
    do { j = j->next ? j->next : m->lett; } while (j != i && !((Lett *)j->data)->stato); m->ora = m->voluto = j->data; mostra(m); chiedi_pos(m);
}
static void chiuso(Mus *m) { if (m->giro) g_source_remove(m->giro); m->giro = 0; }
static GtkWidget *grande(const char *ic, GCallback f, Mus *m) { GtkWidget *b = gtk_button_new(); classe(b, "tasto-piano"); gtk_widget_set_can_focus(b, FALSE); gtk_button_set_always_show_image(GTK_BUTTON(b), TRUE); gtk_button_set_image(GTK_BUTTON(b), figura(ic, vetro_px(20))); g_signal_connect(b, "clicked", f, m); return b; }
static void apri(GtkWidget *b)
{
    Mus *m = g_object_get_data(G_OBJECT(b), "mus"); if (!m->ora) return;
    if (!m->pop) {
        m->pop = vetro_popup(contesto_di(b), b); GtkWidget *v = cassa(TRUE, 10), *x = cassa(FALSE, 14), *t = cassa(TRUE, 3), *c = cassa(FALSE, 6), *cima = cassa(FALSE, 4);
        m->cop = gtk_image_new(); gtk_widget_set_size_request(m->cop, vetro_px(104), vetro_px(104)); m->tit = scritta("", "titolo"); m->chi = scritta("", NULL); m->alb = scritta("", "nota"); gtk_widget_set_no_show_all(m->chi, TRUE); gtk_label_set_line_wrap(GTK_LABEL(m->tit), TRUE); gtk_label_set_lines(GTK_LABEL(m->tit), 2); gtk_label_set_max_width_chars(GTK_LABEL(m->tit), 10);
        m->altro = tasto_piano("view-more-symbolic", NULL, T("Altro lettore", "Other player")); gtk_widget_set_no_show_all(m->altro, TRUE); gtk_container_foreach(GTK_CONTAINER(m->altro), (GtkCallback)(void (*)(void))gtk_widget_show_all, NULL); gtk_widget_set_valign(m->altro, GTK_ALIGN_START); g_signal_connect(m->altro, "clicked", G_CALLBACK(su_altro), m); metti_in(cima, m->tit, TRUE); metti_in(cima, m->altro, FALSE);
        m->prec = grande("media-skip-backward-symbolic", G_CALLBACK(su_prec), m); m->play = grande("media-playback-start-symbolic", G_CALLBACK(su_play), m); m->succ = grande("media-skip-forward-symbolic", G_CALLBACK(su_succ), m); metti_in(c, m->prec, FALSE); metti_in(c, m->play, FALSE); metti_in(c, m->succ, FALSE); gtk_widget_set_margin_start(c, 0);
        metti_in(t, cima, FALSE); metti_in(t, m->chi, FALSE); metti_in(t, m->alb, FALSE); gtk_box_pack_end(GTK_BOX(t), c, FALSE, FALSE, 0); metti_in(x, m->cop, FALSE); metti_in(x, t, TRUE); metti_in(v, x, FALSE);
        m->riga_pos = cassa(FALSE, 8); m->pos = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0, 1, .01); gtk_scale_set_draw_value(GTK_SCALE(m->pos), FALSE); gtk_widget_set_can_focus(m->pos, FALSE); g_signal_connect(m->pos, "value-changed", G_CALLBACK(spostato), m); m->t1 = scritta("0:00", "nota"); m->t2 = scritta("0:00", "nota"); metti_in(m->riga_pos, m->t1, FALSE); metti_in(m->riga_pos, m->pos, TRUE); metti_in(m->riga_pos, m->t2, FALSE); gtk_widget_show_all(m->riga_pos); gtk_widget_set_no_show_all(m->riga_pos, TRUE); metti_in(v, m->riga_pos, FALSE);
        gtk_widget_set_size_request(v, vetro_px(370), -1); gtk_container_add(GTK_CONTAINER(m->pop), v); g_signal_connect_swapped(m->pop, "hide", G_CALLBACK(chiuso), m); mostra_foto(m); mostra(m);
    }
    if (!gtk_widget_get_visible(m->pop)) { chiedi_pos(m); if (!m->giro) m->giro = g_timeout_add(1000, chiedi_pos, m); }
    vetro_popup_alterna(m->pop);
}
static gboolean centrale(GtkWidget *b, GdkEventButton *e, Mus *m) { (void)b; if (e->button != 2 || e->type != GDK_BUTTON_PRESS) return FALSE; comando(m, "PlayPause"); return TRUE; }
static gboolean rotella(GtkWidget *b, GdkEventScroll *e, Mus *m)
{
    (void)b; static guint32 prima; if (e->time - prima < 250) return TRUE;      /* uno scatto, un brano */
    if (e->direction == GDK_SCROLL_UP) comando(m, "Previous"); else if (e->direction == GDK_SCROLL_DOWN) comando(m, "Next"); else return TRUE; prima = e->time; return TRUE;
}
static Mus *mus(GtkWidget *b) { return g_object_get_data(G_OBJECT(b), "mus"); }
static void a_pausa(GtkWidget *b) { comando(mus(b), "PlayPause"); }
static void a_avanti(GtkWidget *b) { comando(mus(b), "Next"); }
static void a_indietro(GtkWidget *b) { comando(mus(b), "Previous"); }
static void via(GtkWidget *w, Mus *m) { (void)w; g_cancellable_cancel(m->ferma); if (m->seg) g_dbus_connection_signal_unsubscribe(m->bus, m->seg); m->seg = 0; if (m->giro) g_source_remove(m->giro); m->giro = 0; if (m->pop) g_signal_handlers_disconnect_by_data(m->pop, m); m->pop = m->cop = NULL; g_list_free_full(m->lett, lett_via); m->lett = NULL; m->ora = m->voluto = NULL; }
static gboolean libera_ora(gpointer p) { Mus *m = p; g_object_unref(m->ferma); g_clear_object(&m->bus); g_clear_object(&m->foto); g_free(m->arte); g_free(m); return G_SOURCE_REMOVE; }
static void libera(gpointer p) { g_timeout_add(200, libera_ora, p); }      /* le risposte annullate arrivano ancora una volta */
GtkWidget *vetro_crea(VetroContesto *c)
{
    Mus *m = g_new0(Mus, 1); m->bus = g_bus_get_sync(G_BUS_TYPE_SESSION, NULL, NULL); m->ferma = g_cancellable_new(); m->rete = vetro_si(c, "copertine_rete", TRUE); m->icona = c->icona; m->b = vetro_pulsante(NULL, 0, NULL); m->img = gtk_image_new(); m->lab = scritta("", NULL);
    int larg = CLAMP(vetro_numero(c, "larghezza", 180), 40, 800); GtkWidget *x = cassa(FALSE, 8); gtk_label_set_max_width_chars(GTK_LABEL(m->lab), larg / 8); metti_in(x, m->img, c->verticale); if (!c->verticale && vetro_si(c, "titolo", TRUE)) metti_in(x, m->lab, TRUE); else g_object_set_data_full(G_OBJECT(m->b), "titolo", g_object_ref_sink(m->lab), g_object_unref); gtk_container_add(GTK_CONTAINER(m->b), x); gtk_widget_show_all(x); gtk_widget_set_no_show_all(m->b, TRUE); gtk_widget_add_events(m->b, GDK_SCROLL_MASK);
    g_object_set_data_full(G_OBJECT(m->b), "mus", m, libera); g_signal_connect(m->b, "clicked", G_CALLBACK(apri), NULL); g_signal_connect(m->b, "button-press-event", G_CALLBACK(centrale), m); g_signal_connect(m->b, "scroll-event", G_CALLBACK(rotella), m); g_signal_connect(m->b, "destroy", G_CALLBACK(via), m);
    vetro_azione("musica", m->b, apri); vetro_azione("musica-pausa", m->b, a_pausa); vetro_azione("musica-avanti", m->b, a_avanti); vetro_azione("musica-indietro", m->b, a_indietro); mostra_foto(m); if (!m->bus) return m->b;
    m->seg = g_dbus_connection_signal_subscribe(m->bus, "org.freedesktop.DBus", "org.freedesktop.DBus", "NameOwnerChanged", "/org/freedesktop/DBus", PRE, G_DBUS_SIGNAL_FLAGS_MATCH_ARG0_NAMESPACE, padrone, m, NULL);
    g_dbus_connection_call(m->bus, "org.freedesktop.DBus", "/org/freedesktop/DBus", "org.freedesktop.DBus", "ListNames", NULL, G_VARIANT_TYPE("(as)"), 0, 3000, m->ferma, nomi, m); return m->b;
}
