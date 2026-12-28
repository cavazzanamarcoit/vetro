/* SPDX-License-Identifier: GPL-3.0-only */
/* Notifiche: gli avvisi, la campanella con quelli persi e "Non disturbare".
 * Il pannello fa da servizio org.freedesktop.Notifications al posto di
 * xfce4-notifyd, che torna da solo se il plugin viene tolto. Tutto in memoria. */
#include "vetro-lingua.h"
#include "vetro-utili.h"
#include <libwnck/libwnck.h>
#include <gio/gdesktopappinfo.h>
#include <signal.h>
#include <stdlib.h>
#include <unistd.h>
G_MODULE_EXPORT const char vetro_nome[] = D("Notifiche", "Notifications");
G_MODULE_EXPORT const char vetro_opzioni[] =
    D("posizione|alto-destra/alto-centro/alto-sinistra/basso-destra/basso-centro/basso-sinistra|alto-destra|Dove compaiono gli avvisi\n"
    "durata|scala 2 20 1|5|Quanto restano, in secondi\n"
    "larghezza|scala 260 520 10|350|Larghezza degli avvisi\n"
    "schermo_intero|si-no|si|Zitte quando un programma è a schermo intero", "posizione|alto-destra/alto-centro/alto-sinistra/basso-destra/basso-centro/basso-sinistra|alto-destra|Where notifications appear\n"
        "durata|scala 2 20 1|5|How long they stay, in seconds\n"
        "larghezza|scala 260 520 10|350|Notification width\n"
        "schermo_intero|si-no|si|Silent while a program is full screen");

#define IFACCIA "org.freedesktop.Notifications"
#define PERCORSO "/org/freedesktop/Notifications"
#define MAX_NOTE 100
#define MAX_AVVISI 4
typedef struct {
    guint id; char *app, *titolo, *testo, *icona, *voce, *serie; GdkPixbuf *img; gint64 quando;
    char **azioni; int urg, valore; gboolean letta, breve, resta;
} Nota;
typedef struct { GtkWidget *fin; guint id, timer; int ms; gint64 da; } Avviso;
typedef struct { GtkWidget *b, *img, *punto, *pop, *lista, *sw, *vuoto, *svuota, *inter; gboolean interno; } Camp;

/* Fuori dai widget: il pannello li rifa a ogni ricarica */
static GDBusConnection *bus;
static guint nome_id, ogg_id, prossimo = 1, spegni_id;
static GList *note, *avvisi;                 /* la piu recente in testa */
static Camp *camp;
static int durata = 5, larghezza = 350, copie;
static gboolean zitte_intero = TRUE, altrui;
static char *posizione;

static void mostra_camp(void);
static void riempi(void);
static guint riempi_id; static gint64 riempi_quando;
static gboolean riempi_ora(gpointer x) { (void)x; riempi_id = 0; if (camp && camp->pop && gtk_widget_get_visible(camp->pop)) riempi(); return FALSE; }
/* Con una raffica di notifiche a foglio aperto la lista si rifa al massimo sette volte al secondo */
static void riempi_presto(void) { gint64 m = 150 - (g_get_monotonic_time() - riempi_quando) / 1000; if (!riempi_id) { if (m <= 0) riempi_ora(NULL); else riempi_id = g_timeout_add((guint)m, riempi_ora, NULL); } }
static void disponi(void);

/* ---------- note ---------- */
static void nota_via(Nota *n)
{
    g_free(n->app); g_free(n->titolo); g_free(n->testo); g_free(n->icona); g_free(n->voce); g_free(n->serie); if (n->img) g_object_unref(n->img); g_strfreev(n->azioni); g_free(n);
}
static Nota *trova(guint id) { for (GList *i = note; i; i = i->next) if (((Nota *)i->data)->id == id) return i->data; return NULL; }
static void segnale(const char *n, GVariant *v) { if (bus) g_dbus_connection_emit_signal(bus, NULL, PERCORSO, IFACCIA, n, v, NULL); else g_variant_unref(g_variant_ref_sink(v)); }
static void avviso_via(guint id)
{
    for (GList *i = avvisi; i; i = i->next) { Avviso *a = i->data; if (a->id != id) continue;
        avvisi = g_list_delete_link(avvisi, i); if (a->timer) g_source_remove(a->timer); gtk_widget_destroy(a->fin); g_free(a); disponi(); return; }
}
static void chiudi(guint id, guint perche)      /* 1 scaduta, 2 chiusa dall'utente, 3 dal programma */
{
    avviso_via(id); Nota *n = trova(id); if (!n) return;
    note = g_list_remove(note, n); segnale("NotificationClosed", g_variant_new("(uu)", id, perche)); nota_via(n); mostra_camp();
    if (camp && camp->pop && gtk_widget_get_visible(camp->pop)) riempi_presto();
}
static void attiva_app(Nota *n)      /* senza azione propria, un clic porta alla finestra di chi ha avvisato */
{
    const char *c[] = { n->voce, n->app }; WnckScreen *s = wnck_screen_get_default();
    for (int k = 0; k < 2; k++) {
        if (!c[k] || strlen(c[k]) < 3) continue;
        const char *u = strrchr(c[k], '.'); char *q = g_ascii_strdown(u && strlen(u) > 3 ? u + 1 : c[k], -1); gboolean fatto = FALSE;
        for (GList *l = wnck_screen_get_windows_stacked(s); l && !fatto; l = l->next) {
            const char *g = wnck_window_get_class_group_name(l->data); char *x = g ? g_ascii_strdown(g, -1) : NULL;
            if (x && strlen(x) > 2 && !wnck_window_is_skip_tasklist(l->data) && (strstr(x, q) || strstr(q, x))) { WnckWorkspace *w = wnck_window_get_workspace(l->data); guint32 t = gtk_get_current_event_time(); if (w && w != wnck_screen_get_active_workspace(s)) wnck_workspace_activate(w, t); wnck_window_activate_transient(l->data, t); fatto = TRUE; }
            g_free(x);
        }
        g_free(q); if (fatto) return;
    }
}
static void agisci(guint id, const char *az)      /* az NULL: clic sul corpo */
{
    Nota *n = trova(id); if (!n) return;
    gboolean def = FALSE; for (int i = 0; n->azioni && n->azioni[i] && n->azioni[i+1]; i += 2) def |= !strcmp(n->azioni[i], "default");
    if (az || def) segnale("ActionInvoked", g_variant_new("(us)", id, az ? az : "default")); else attiva_app(n);
    if (camp && camp->pop) vetro_popup_chiudi(camp->pop);
    if (n->resta) avviso_via(id); else chiudi(id, 2);
}

/* ---------- testo: dal formato dei programmi a quello di Pango, senza fidarsi ---------- */
static gboolean regge(const char *t)
{
    static const GMarkupParser vuoto; char *x = g_strconcat("<x>", t, "</x>", NULL); GMarkupParseContext *c = g_markup_parse_context_new(&vuoto, 0, NULL, NULL);
    gboolean ok = g_markup_parse_context_parse(c, x, -1, NULL) && g_markup_parse_context_end_parse(c, NULL); g_markup_parse_context_free(c); g_free(x); return ok;
}
static char *taglia(const char *s, gsize max)      /* UTF-8 valido, e non piu lungo di cosi */
{
    gsize l = strnlen(s, max + 1); if (l > max) for (l = max; l && ((guchar)s[l] & 0xc0) == 0x80; l--); char *t = g_strndup(s, l), *r = g_utf8_make_valid(t, -1); g_free(t); return r;
}
static char *marcato(const char *s)
{
    GString *g = g_string_new(NULL), *n = g_string_new(NULL); char *sano = taglia(s, 4096);
    for (const char *p = sano; *p;) {
        if (*p == '<') {
            const char *f = strchr(p, '>'), *q = p + 1; gboolean ch = *q == '/'; if (ch) q++;
            if (f && (g_ascii_isalpha(*q))) {
                if (strchr("biu", *q) && q + 1 == f) g_string_append_len(g, p, f + 1 - p);
                else if (*q == 'a' && ch && q + 1 == f) g_string_append(g, "</a>");
                else if (g_str_has_prefix(p, "<a ")) {
                    char *t = g_strndup(p, f - p), *h = strstr(t, "href="); char v = h ? h[5] : 0, *fine = v == '"' || v == '\'' ? strchr(h + 6, v) : NULL;
                    if (fine) { *fine = 0; h += 6; } else h = NULL;
                    if (h && !g_str_has_prefix(h, "http://") && !g_str_has_prefix(h, "https://") && !g_str_has_prefix(h, "mailto:")) h = NULL;
                    char *e = g_markup_escape_text(h ? h : "", -1); g_string_append_printf(g, "<a href=\"%s\">", e); g_free(e); g_free(t);
                } else if (*q == 'b' && q[1] == 'r') { g_string_append_c(g, '\n'); g_string_append_c(n, '\n'); }
                p = f + 1; continue;
            }
        }
        if (*p == '&') { const char *f = p + 1; if (*f == '#') f++; while (g_ascii_isalnum(*f)) f++; if (*f == ';' && f - p < 9 && f > p + 1) { g_string_append_len(g, p, f + 1 - p); g_string_append_len(n, p, f + 1 - p); p = f + 1; continue; } }
        const char *z = g_utf8_next_char(p); char *e = g_markup_escape_text(p, z - p); g_string_append(g, e); g_string_append(n, e); g_free(e); p = z;
    }
    if (!regge(g->str)) { if (regge(n->str)) g_string_assign(g, n->str); else { char *e = g_markup_escape_text(sano, -1); g_string_assign(g, e); g_free(e); } }
    g_free(sano);
    g_string_free(n, TRUE); return g_strchomp(g_string_free(g, FALSE));
}

/* ---------- immagini ---------- */
static GdkPixbuf *riduci(GdkPixbuf *p, int lato)
{
    int l = gdk_pixbuf_get_width(p), a = gdk_pixbuf_get_height(p); double k = MIN(1., (double)lato / MAX(l, a)); GdkPixbuf *q = gdk_pixbuf_scale_simple(p, MAX(1, (int)(l * k)), MAX(1, (int)(a * k)), GDK_INTERP_BILINEAR); g_object_unref(p); return q;
}
static GdkPixbuf *immagine_grezza(GVariant *v)
{
    int l, a, riga, bit, can; gboolean alfa; GVariant *d; if (!g_variant_is_of_type(v, G_VARIANT_TYPE("(iiibiiay)"))) return NULL;
    g_variant_get(v, "(iiibii@ay)", &l, &a, &riga, &alfa, &bit, &can, &d); gsize n = g_variant_get_size(d); GdkPixbuf *p = NULL;
    if (l > 0 && a > 0 && l <= 8192 && a <= 8192 && bit == 8 && can == (alfa ? 4 : 3) && riga >= l * can && riga <= 65536 && n >= (gsize)riga * (a - 1) + (gsize)l * can) {
        GBytes *b = g_variant_get_data_as_bytes(d); GdkPixbuf *t = gdk_pixbuf_new_from_bytes(b, GDK_COLORSPACE_RGB, alfa, 8, l, a, riga); p = riduci(t, 96); g_bytes_unref(b);
    }
    g_variant_unref(d); return p;
}
static GtkWidget *ritratto(Nota *n, int lato)
{
    GtkWidget *i = gtk_image_new(); GdkPixbuf *p = n->img ? g_object_ref(n->img) : NULL; GtkIconTheme *t = gtk_icon_theme_get_default(); const char *c[] = { n->icona, n->voce, n->app }; gboolean ok = p != NULL;
    if (p) { int s = gtk_widget_get_scale_factor(camp ? camp->b : i); p = riduci(p, lato * s); cairo_surface_t *f = gdk_cairo_surface_create_from_pixbuf(p, s, NULL); gtk_image_set_from_surface(GTK_IMAGE(i), f); cairo_surface_destroy(f); g_object_unref(p); }
    for (int k = 0; k < 3 && !ok; k++) {
        if (!c[k] || !*c[k] || *c[k] == '/') continue;
        char *q = k ? g_ascii_strdown(c[k], -1) : g_strdup(c[k]);
        if (k == 1) { char *d = g_strconcat(c[k], ".desktop", NULL); GDesktopAppInfo *a = g_desktop_app_info_new(d); g_free(d); GIcon *ic = a ? g_app_info_get_icon(G_APP_INFO(a)) : NULL; if (ic) { gtk_image_set_from_gicon(GTK_IMAGE(i), ic, GTK_ICON_SIZE_DND); ok = TRUE; } if (a) g_object_unref(a); }
        if (!ok && gtk_icon_theme_has_icon(t, q)) { gtk_image_set_from_icon_name(GTK_IMAGE(i), q, GTK_ICON_SIZE_DND); ok = TRUE; }
        g_free(q);
    }
    if (!ok) gtk_image_set_from_icon_name(GTK_IMAGE(i), n->urg == 2 ? "dialog-warning-symbolic" : "dialog-information-symbolic", GTK_ICON_SIZE_DND);
    gtk_image_set_pixel_size(GTK_IMAGE(i), lato); gtk_widget_set_valign(i, GTK_ALIGN_START); return i;
}

/* ---------- una nota, nell'avviso e nel foglio ---------- */
static guint id_di(gpointer w) { return GPOINTER_TO_UINT(g_object_get_data(G_OBJECT(w), "id")); }
static void su_azione(GtkWidget *b, gpointer x) { (void)x; char *a = g_strdup(g_object_get_data(G_OBJECT(b), "az")); agisci(id_di(b), a); g_free(a); }
static void su_chiudi(GtkWidget *b, gpointer x) { (void)x; chiudi(id_di(b), 2); }
static gboolean su_corpo(GtkWidget *w, GdkEventButton *e, gpointer x)
{
    (void)x; if (e->type != GDK_BUTTON_RELEASE) return FALSE;
    if (e->button == 1) agisci(id_di(w), NULL); else chiudi(id_di(w), 2);
    return TRUE;
}
static char *quanto_fa(gint64 t)
{
    int m = (int)((g_get_real_time() - t) / 60000000); if (m < 1) return g_strdup(T("adesso", "now")); if (m < 60) return g_strdup_printf(T("%d min fa", "%d min ago"), m);
    GDateTime *d = g_date_time_new_from_unix_local(t / 1000000), *o = g_date_time_new_now_local(); gboolean oggi = g_date_time_get_day_of_year(d) == g_date_time_get_day_of_year(o) && g_date_time_get_year(d) == g_date_time_get_year(o);
    char *s = g_date_time_format(d, oggi ? "%H:%M" : "%-d %b, %H:%M"); g_date_time_unref(d); g_date_time_unref(o); return s;
}
static GtkWidget *disegna(Nota *n, gboolean avviso)
{
    GtkWidget *ev = gtk_event_box_new(), *v = cassa(TRUE, 7), *x = cassa(FALSE, 11), *t = cassa(TRUE, 1), *cima = cassa(FALSE, 6), *ch = tasto_piano("window-close-symbolic", NULL, T("Chiudi", "Close"));
    gtk_event_box_set_visible_window(GTK_EVENT_BOX(ev), FALSE); g_object_set_data(G_OBJECT(ev), "id", GUINT_TO_POINTER(n->id)); g_object_set_data(G_OBJECT(ch), "id", GUINT_TO_POINTER(n->id)); gtk_widget_set_valign(ch, GTK_ALIGN_START);
    metti_in(cima, scritta(*n->titolo ? n->titolo : n->app, "forte"), TRUE); metti_in(cima, ch, FALSE); metti_in(t, cima, FALSE);
    if (*n->testo) { GtkWidget *l = scritta(NULL, NULL); gtk_label_set_markup(GTK_LABEL(l), n->testo); gtk_label_set_line_wrap(GTK_LABEL(l), TRUE); gtk_label_set_line_wrap_mode(GTK_LABEL(l), PANGO_WRAP_WORD_CHAR); gtk_label_set_lines(GTK_LABEL(l), avviso ? 4 : 3); gtk_label_set_max_width_chars(GTK_LABEL(l), 10); gtk_widget_set_can_focus(l, FALSE); metti_in(t, l, FALSE); }
    if (n->valore >= 0) { GtkWidget *p = gtk_progress_bar_new(); gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(p), CLAMP(n->valore, 0, 100) / 100.); gtk_widget_set_margin_top(p, 6); metti_in(t, p, FALSE); }
    if (!avviso) { char *q = quanto_fa(n->quando), *s = *n->titolo && *n->app ? g_strdup_printf("%s  ·  %s", n->app, q) : g_strdup(q); metti_in(t, scritta(s, "nota"), FALSE); g_free(q); g_free(s); }
    metti_in(x, ritratto(n, avviso ? 40 : 30), FALSE); metti_in(x, t, TRUE); metti_in(v, x, FALSE);
    GtkWidget *az = cassa(FALSE, 6); int k = 0;
    for (int i = 0; n->azioni && n->azioni[i] && n->azioni[i+1] && k < 4; i += 2) if (strcmp(n->azioni[i], "default") && *n->azioni[i+1]) {
        GtkWidget *b = tasto_piano(NULL, n->azioni[i+1], NULL); classe(b, "pieno"); g_object_set_data(G_OBJECT(b), "id", GUINT_TO_POINTER(n->id)); g_object_set_data_full(G_OBJECT(b), "az", g_strdup(n->azioni[i]), g_free); g_signal_connect(b, "clicked", G_CALLBACK(su_azione), NULL); gtk_box_pack_start(GTK_BOX(az), b, TRUE, TRUE, 0); k++; }
    if (k) metti_in(v, az, FALSE); else butta(az);
    gtk_container_add(GTK_CONTAINER(ev), v); g_signal_connect(ch, "clicked", G_CALLBACK(su_chiudi), NULL); g_signal_connect(ev, "button-release-event", G_CALLBACK(su_corpo), NULL);
    return ev;
}

/* ---------- avvisi ---------- */
static gboolean scaduto(gpointer p)
{
    Avviso *a = p; a->timer = 0; Nota *n = trova(a->id);
    if (n && n->breve) chiudi(a->id, 1); else avviso_via(a->id);      /* resta nella campanella */
    return G_SOURCE_REMOVE;
}
static void conta(Avviso *a) { a->da = g_get_monotonic_time(); if (a->ms > 0 && !a->timer) a->timer = g_timeout_add(a->ms, scaduto, a); }
static gboolean sopra(GtkWidget *w, GdkEventCrossing *e, Avviso *a)      /* finche ci si passa sopra non scade */
{
    (void)w; if (e->detail == GDK_NOTIFY_INFERIOR) return FALSE;
    if (e->type == GDK_ENTER_NOTIFY) { if (a->timer) { g_source_remove(a->timer); a->timer = 0; a->ms = MAX(1500, a->ms - (int)((g_get_monotonic_time() - a->da) / 1000)); } } else conta(a);
    return FALSE;
}
static void disponi(void)
{
    GdkDisplay *d = gdk_display_get_default(); GdkMonitor *m = gdk_display_get_primary_monitor(d); if (!m) m = gdk_display_get_monitor(d, 0); if (!m) return;
    GdkRectangle r; gdk_monitor_get_workarea(m, &r); const char *p = posizione ? posizione : "alto-destra"; gboolean basso = g_str_has_prefix(p, "basso"); int mg = 14, y = basso ? r.y + r.height - mg : r.y + mg;
    for (GList *i = avvisi; i; i = i->next) {
        Avviso *a = i->data; GtkRequisition q; gtk_widget_get_preferred_size(a->fin, NULL, &q);
        int x = g_str_has_suffix(p, "sinistra") ? r.x + mg : g_str_has_suffix(p, "centro") ? r.x + (r.width - q.width) / 2 : r.x + r.width - q.width - mg;
        if (basso) y -= q.height;
        gtk_window_move(GTK_WINDOW(a->fin), x, y); y += basso ? -9 : q.height + 9;
    }
}
static void avviso(Nota *n, int scade)
{
    Avviso *a = NULL; for (GList *i = avvisi; i; i = i->next) if (((Avviso *)i->data)->id == n->id) a = i->data;
    if (!a) {
        a = g_new0(Avviso, 1); a->id = n->id; a->fin = gtk_window_new(GTK_WINDOW_POPUP); GdkVisual *v = gdk_screen_get_rgba_visual(gtk_widget_get_screen(a->fin)); if (v) gtk_widget_set_visual(a->fin, v);
        gtk_widget_set_app_paintable(a->fin, TRUE); gtk_window_set_type_hint(GTK_WINDOW(a->fin), GDK_WINDOW_TYPE_HINT_NOTIFICATION); gtk_window_set_resizable(GTK_WINDOW(a->fin), FALSE); gtk_window_set_title(GTK_WINDOW(a->fin), "vetro-avviso"); classe(a->fin, "vetro-popup");
        gtk_widget_add_events(a->fin, GDK_ENTER_NOTIFY_MASK | GDK_LEAVE_NOTIFY_MASK | GDK_BUTTON_RELEASE_MASK | GDK_BUTTON_PRESS_MASK); g_signal_connect(a->fin, "enter-notify-event", G_CALLBACK(sopra), a); g_signal_connect(a->fin, "leave-notify-event", G_CALLBACK(sopra), a);
        avvisi = g_list_prepend(avvisi, a);
    } else { gtk_widget_destroy(gtk_bin_get_child(GTK_BIN(a->fin))); if (a->timer) { g_source_remove(a->timer); a->timer = 0; } }
    GtkWidget *w = disegna(n, TRUE), *f = cassa(TRUE, 0); metti_in(f, w, TRUE); classe(f, "vetro-foglio"); classe(f, "avviso"); if (n->urg == 2) classe(f, "critico");
    gtk_widget_set_size_request(f, larghezza, -1); gtk_container_add(GTK_CONTAINER(a->fin), f); gtk_widget_show_all(f);
    a->ms = scade == 0 || (scade < 0 && n->urg == 2) ? 0 : scade < 0 ? durata * 1000 : CLAMP(scade, 1000, 60000); conta(a);
    disponi(); gtk_widget_show(a->fin); if (GTK_IS_WIDGET(a->fin) && gtk_widget_get_window(a->fin)) gdk_window_raise(gtk_widget_get_window(a->fin));
    while (g_list_length(avvisi) > MAX_AVVISI) avviso_via(((Avviso *)g_list_last(avvisi)->data)->id);
}

/* ---------- campanella ---------- */
static void mostra_camp(void)
{
    if (!camp) return;
    int nuove = 0; for (GList *i = note; i; i = i->next) nuove += !((Nota *)i->data)->letta;
    gboolean z = vetro_stato("silenzio", 0); char *t = altrui ? g_strdup(T("Le notifiche sono gestite da un altro programma", "Notifications are handled by another program")) : g_strdup_printf("%s%s", z ? T("Non disturbare", "Do not disturb") : nuove ? "" : T("Nessuna notifica nuova", "No new notifications"), "");
    if (nuove && !altrui) { g_free(t); t = g_strdup_printf(nuove == 1 ? T("%d notifica nuova%s", "%d new notification%s") : T("%d notifiche nuove%s", "%d new notifications%s"), nuove, z ? T(" · Non disturbare", " · Do not disturb") : ""); }
    gtk_image_set_from_icon_name(GTK_IMAGE(camp->img), z ? "notification-disabled-symbolic" : "notification-symbolic", GTK_ICON_SIZE_MENU); gtk_widget_set_visible(camp->punto, nuove > 0); classe_se(camp->b, "tenue", z);
    gtk_widget_set_tooltip_text(camp->b, t); g_free(t);
    if (camp->inter) { camp->interno = TRUE; gtk_switch_set_active(GTK_SWITCH(camp->inter), z); camp->interno = FALSE; }
}
static void riempi(void)
{
    riempi_quando = g_get_monotonic_time(); svuota_cassa(camp->lista);
    for (GList *i = note; i; i = i->next) { Nota *n = i->data; GtkWidget *w = disegna(n, FALSE), *f = cassa(TRUE, 0); metti_in(f, w, TRUE); classe(f, "notifica"); if (!n->letta) classe(f, "nuova"); metti_in(camp->lista, f, FALSE); }
    gtk_widget_show_all(camp->lista); gtk_widget_set_visible(camp->sw, note != NULL); gtk_widget_set_visible(camp->vuoto, !note); gtk_widget_set_sensitive(camp->svuota, note != NULL);
}
static void su_silenzio(GtkSwitch *s, GParamSpec *p, Camp *c) { (void)p; if (!c->interno) vetro_stato_scrivi("silenzio", gtk_switch_get_active(s)); }
static void su_svuota(GtkWidget *b, gpointer x) { (void)b; (void)x; while (note) { Nota *n = note->data; avviso_via(n->id); note = g_list_remove(note, n); segnale("NotificationClosed", g_variant_new("(uu)", n->id, 2)); nota_via(n); } mostra_camp(); riempi(); }
static void apri(GtkWidget *b)
{
    Camp *c = g_object_get_data(G_OBJECT(b), "camp");
    if (!c->pop) {
        c->pop = vetro_popup(contesto_di(b), b); GtkWidget *v = cassa(TRUE, 10), *x = cassa(FALSE, 8), *y = cassa(FALSE, 8); c->svuota = tasto_piano(NULL, T("Svuota", "Clear"), NULL); c->inter = gtk_switch_new(); gtk_widget_set_can_focus(c->inter, FALSE); gtk_widget_set_valign(c->inter, GTK_ALIGN_CENTER);
        metti_in(x, scritta(T("Notifiche", "Notifications"), "titolo"), TRUE); metti_in(x, c->svuota, FALSE); metti_in(y, figura("notification-disabled-symbolic", vetro_px(16)), FALSE); metti_in(y, scritta(T("Non disturbare", "Do not disturb"), NULL), TRUE); metti_in(y, c->inter, FALSE);
        c->lista = cassa(TRUE, 0); c->sw = gtk_scrolled_window_new(NULL, NULL); gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(c->sw), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC); gtk_scrolled_window_set_propagate_natural_height(GTK_SCROLLED_WINDOW(c->sw), TRUE); gtk_scrolled_window_set_max_content_height(GTK_SCROLLED_WINDOW(c->sw), vetro_px(460)); gtk_container_add(GTK_CONTAINER(c->sw), c->lista);
        c->vuoto = gtk_label_new(T("Nessuna notifica", "No notifications")); classe(c->vuoto, "tenue"); g_object_set(c->vuoto, "margin", 26, NULL); gtk_widget_set_no_show_all(c->vuoto, TRUE); gtk_widget_set_no_show_all(c->sw, TRUE); gtk_widget_show(c->lista); gtk_container_foreach(GTK_CONTAINER(c->sw), (GtkCallback)(void (*)(void))gtk_widget_show, NULL);
        metti_in(v, x, FALSE); metti_in(v, c->sw, TRUE); metti_in(v, c->vuoto, FALSE); metti_in(v, y, FALSE); gtk_widget_set_size_request(v, vetro_px(360), -1); gtk_container_add(GTK_CONTAINER(c->pop), v);
        g_signal_connect(c->inter, "notify::active", G_CALLBACK(su_silenzio), c); g_signal_connect(c->svuota, "clicked", G_CALLBACK(su_svuota), NULL);
    }
    if (!gtk_widget_get_visible(c->pop)) { while (avvisi) avviso_via(((Avviso *)avvisi->data)->id); riempi(); for (GList *i = note; i; i = i->next) ((Nota *)i->data)->letta = TRUE; mostra_camp(); }
    vetro_popup_alterna(c->pop);
}

/* ---------- servizio ---------- */
static gboolean a_schermo_intero(void) { WnckWindow *w = zitte_intero ? wnck_screen_get_active_window(wnck_screen_get_default()) : NULL; return w && wnck_window_is_fullscreen(w); }
static const char *stringa(GVariant *h, const char *k) { const char *s = NULL; g_variant_lookup(h, k, "&s", &s); return s; }
static guint accogli(GVariant *p)
{
    const char *app, *ic, *tit, *cor; guint sost; char **az; GVariant *h, *im = NULL; int scade; g_variant_get(p, "(&su&s&s&s^as@a{sv}i)", &app, &sost, &ic, &tit, &cor, &az, &h, &scade);
    const char *serie = stringa(h, "x-canonical-private-synchronous"), *via = stringa(h, "image-path"); if (!serie) serie = stringa(h, "x-dunst-stack-tag"); if (!via) via = stringa(h, "image_path");
    Nota *n = sost ? trova(sost) : NULL; for (GList *i = note; serie && !n && i; i = i->next) if (!g_strcmp0(((Nota *)i->data)->serie, serie)) n = i->data;
    guint id = n ? n->id : sost ? sost : prossimo++; if (sost >= prossimo) prossimo = sost + 1; if (!prossimo) prossimo = 1;
    if (n) { note = g_list_remove(note, n); nota_via(n); }
    n = g_new0(Nota, 1); n->id = id; n->app = taglia(app, 128); n->titolo = taglia(tit, 512); g_strdelimit(n->titolo, "\n\r", ' '); n->testo = marcato(cor); n->quando = g_get_real_time(); n->azioni = az; n->urg = 1; n->valore = -1;
    guchar u; if (g_variant_lookup(h, "urgency", "y", &u)) n->urg = MIN(u, 2);
    g_variant_lookup(h, "transient", "b", &n->breve); g_variant_lookup(h, "resident", "b", &n->resta); g_variant_lookup(h, "value", "i", &n->valore); n->voce = g_strdup(stringa(h, "desktop-entry")); n->serie = g_strdup(serie); if (serie) n->breve = TRUE;
    if (g_variant_lookup(h, "image-data", "@*", &im) || g_variant_lookup(h, "image_data", "@*", &im)) n->img = immagine_grezza(im);
    if (im) g_variant_unref(im); im = NULL;
    if (!via || !*via) via = ic; if (via && g_str_has_prefix(via, "file://")) n->icona = g_filename_from_uri(via, NULL, NULL); else n->icona = g_strdup(via);
    if (!n->img && !(n->icona && *n->icona) && g_variant_lookup(h, "icon_data", "@*", &im)) { n->img = immagine_grezza(im); g_variant_unref(im); }
    if (!n->img && n->icona && *n->icona == '/' && g_file_test(n->icona, G_FILE_TEST_IS_REGULAR)) n->img = gdk_pixbuf_new_from_file_at_size(n->icona, 96, 96, NULL);      /* subito: spesso il file viene tolto poco dopo */
    g_variant_unref(h); note = g_list_prepend(note, n);
    gboolean zitta = n->urg < 2 && (vetro_stato("silenzio", 0) || a_schermo_intero()), aperto = camp && camp->pop && gtk_widget_get_visible(camp->pop);
    if (zitta && n->breve) { chiudi(id, 1); return id; }
    if (aperto) { n->letta = TRUE; riempi_presto(); } else if (!zitta) avviso(n, scade);
    while (g_list_length(note) > MAX_NOTE) chiudi(((Nota *)g_list_last(note)->data)->id, 1);
    mostra_camp(); return id;
}
static void metodo(GDBusConnection *c, const char *s, const char *o, const char *i, const char *m, GVariant *p, GDBusMethodInvocation *inv, gpointer x)
{
    (void)c; (void)s; (void)o; (void)i; (void)x; GVariant *r = NULL;
    if (!strcmp(m, "Notify")) r = g_variant_new("(u)", accogli(p));
    else if (!strcmp(m, "CloseNotification")) { guint id; g_variant_get(p, "(u)", &id); chiudi(id, 3); }
    else if (!strcmp(m, "GetCapabilities")) { static const char *k[] = { "actions", "body", "body-hyperlinks", "body-markup", "icon-static", "persistence", NULL }; r = g_variant_new("(^as)", k); }
    else r = g_variant_new("(ssss)", "vetro-pannello", "Vetro", "1", "1.2");
    g_dbus_method_invocation_return_value(inv, r);
}
/* xfce4-notifyd non cede il nome: gli si chiede di uscire. A chiunque altro si lascia il posto. */
static void chi_lo_tiene(GObject *o, GAsyncResult *r, gpointer x)
{
    (void)x; GVariant *v = g_dbus_connection_call_finish(G_DBUS_CONNECTION(o), r, NULL); guint pid = 0; if (!v) return;
    g_variant_get(v, "(u)", &pid); g_variant_unref(v); char *f = g_strdup_printf("/proc/%u/comm", pid), *n = NULL; g_file_get_contents(f, &n, NULL, NULL); g_free(f);
    if (n && g_str_has_prefix(n, "xfce4-notifyd")) kill((pid_t)pid, SIGTERM);
    else if (pid != (guint)getpid()) { altrui = TRUE; g_warning(T("notifiche: il servizio e di %s", "notifications: the service belongs to %s"), n ? g_strstrip(n) : T("un altro programma", "another program")); mostra_camp(); }
    g_free(n);
}
static void perso(GDBusConnection *c, const char *n, gpointer x) { (void)x; if (c) g_dbus_connection_call(c, "org.freedesktop.DBus", "/org/freedesktop/DBus", "org.freedesktop.DBus", "GetConnectionUnixProcessID", g_variant_new("(s)", n), G_VARIANT_TYPE("(u)"), 0, 3000, NULL, chi_lo_tiene, NULL); }
static void avuto(GDBusConnection *c, const char *n, gpointer x) { (void)c; (void)n; (void)x; altrui = FALSE; mostra_camp(); }
static void collegato(GDBusConnection *c, const char *n, gpointer x)
{
    (void)n; (void)x; static const GDBusInterfaceVTable vt = { .method_call = metodo }; bus = c;
    static const char xml[] = "<node><interface name='" IFACCIA "'><method name='Notify'><arg type='s' direction='in'/><arg type='u' direction='in'/><arg type='s' direction='in'/><arg type='s' direction='in'/><arg type='s' direction='in'/><arg type='as' direction='in'/><arg type='a{sv}' direction='in'/><arg type='i' direction='in'/><arg type='u' direction='out'/></method>"
        "<method name='CloseNotification'><arg type='u' direction='in'/></method><method name='GetCapabilities'><arg type='as' direction='out'/></method><method name='GetServerInformation'><arg type='s' direction='out'/><arg type='s' direction='out'/><arg type='s' direction='out'/><arg type='s' direction='out'/></method>"
        "<signal name='NotificationClosed'><arg type='u'/><arg type='u'/></signal><signal name='ActionInvoked'><arg type='u'/><arg type='s'/></signal></interface></node>";
    GDBusNodeInfo *i = g_dbus_node_info_new_for_xml(xml, NULL); ogg_id = g_dbus_connection_register_object(c, PERCORSO, i->interfaces[0], &vt, NULL, NULL, NULL); g_dbus_node_info_unref(i);
}
static gboolean spegni(gpointer x)      /* il plugin e stato tolto: il posto torna a xfce4-notifyd, che parte da solo alla prossima notifica */
{
    (void)x; spegni_id = 0; if (copie) return G_SOURCE_REMOVE;
    while (note) chiudi(((Nota *)note->data)->id, 1);
    if (bus && ogg_id) g_dbus_connection_unregister_object(bus, ogg_id); if (nome_id) g_bus_unown_name(nome_id);
    ogg_id = nome_id = 0; bus = NULL; return G_SOURCE_REMOVE;
}
static void non_disturbare(GtkWidget *b) { (void)b; vetro_stato_scrivi("silenzio", !vetro_stato("silenzio", 0)); }
static void cambiato(GtkWidget *b) { (void)b; mostra_camp(); }
static void via(GtkWidget *w, Camp *c) { (void)w; if (camp == c) { camp = NULL; if (riempi_id) { g_source_remove(riempi_id); riempi_id = 0; } } if (!--copie) spegni_id = g_timeout_add_seconds(3, spegni, NULL); g_free(c); }
GtkWidget *vetro_crea(VetroContesto *c)
{
    Camp *k = g_new0(Camp, 1); k->b = vetro_pulsante(NULL, 0, T("Notifiche", "Notifications")); k->img = figura("notification-symbolic", c->icona); k->punto = gtk_event_box_new(); classe(k->punto, "pallino"); GtkWidget *o = gtk_overlay_new();
    durata = CLAMP(vetro_numero(c, "durata", 5), 1, 60); larghezza = vetro_px(CLAMP(vetro_numero(c, "larghezza", 350), 200, 800)); zitte_intero = vetro_si(c, "schermo_intero", TRUE); g_free(posizione); posizione = vetro_testo(c, "posizione", "alto-destra");
    gtk_container_add(GTK_CONTAINER(o), k->img); gtk_widget_set_halign(k->punto, GTK_ALIGN_END); gtk_widget_set_valign(k->punto, GTK_ALIGN_START); gtk_widget_set_no_show_all(k->punto, TRUE); gtk_overlay_add_overlay(GTK_OVERLAY(o), k->punto); gtk_overlay_set_overlay_pass_through(GTK_OVERLAY(o), k->punto, TRUE); gtk_widget_set_valign(o, GTK_ALIGN_CENTER); gtk_container_add(GTK_CONTAINER(k->b), o);
    g_object_set_data(G_OBJECT(k->b), "camp", k); camp = k; copie++; if (spegni_id) { g_source_remove(spegni_id); spegni_id = 0; }
    g_signal_connect(k->b, "clicked", G_CALLBACK(apri), NULL); g_signal_connect(k->b, "destroy", G_CALLBACK(via), k); vetro_azione("notifiche", k->b, apri); vetro_azione("non-disturbare", k->b, non_disturbare); vetro_su_stato(k->b, cambiato);
    if (!nome_id) nome_id = g_bus_own_name(G_BUS_TYPE_SESSION, IFACCIA, 0, collegato, avuto, perso, NULL, NULL);
    disponi(); mostra_camp(); return k->b;
}
