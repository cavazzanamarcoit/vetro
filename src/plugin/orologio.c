/* SPDX-License-Identifier: GPL-3.0-only */
/* Orologio: si sveglia solo quando il testo cambia. Nel foglio il calendario con
 * gli eventi (letti all'apertura) e un timer, che resta anche se il pannello riparte. */
#include "vetro-lingua.h"
#include "vetro-utili.h"
#include <errno.h>
#include <glib-unix.h>
#include <math.h>
#include <stdlib.h>
#include <sys/timerfd.h>
#include <unistd.h>
G_MODULE_EXPORT const char vetro_nome[] = D("Orologio", "Clock");
G_MODULE_EXPORT const char vetro_opzioni[] =
    D("formato|testo|%H:%M|Formato dell'ora\n"
    "grandezza|scala 80 200 5|120|Grandezza dell'ora, rispetto al resto (%)\n"
    "suggerimento|testo|%A %-d %B %Y|Formato al passaggio del mouse\n"
    "eventi|si-no|si|Mostra gli eventi del calendario\n"
    "timer|si-no|si|Timer nel foglio\n"
    "suono|si-no|si|Suona quando il timer finisce", "formato|testo|%H:%M|Time format\n"
        "grandezza|scala 80 200 5|120|Size of the time, relative to the rest (%)\n"
        "suggerimento|testo|%A %-d %B %Y|Format on hover\n"
        "eventi|si-no|si|Show calendar events\n"
        "timer|si-no|si|Timer in the popup\n"
        "suono|si-no|si|Play a sound when the timer ends");

typedef struct { gint64 da, a; gboolean tutto; GdkRGBA k; char *tit, *luogo; } Ev;
typedef struct { GtkWidget *l, *b, *conta, *pop, *cal, *giorno, *lista, *fermo, *corre, *campo, *resta; char *f, *s; guint t, tt; gboolean eventi, timer, suono, vert; GPtrArray *ev; int mese, tfd; gint64 quando; GCancellable *stop; GSubprocess *leggo; } Orol;

static gboolean coi_secondi(const char *f)
{
    for (const char *p = f; (p = strchr(p, '%')); ) { p++; while (*p && strchr("-_0EO^#:", *p)) p++; if (!*p) return FALSE; if (strchr("STsXrc", *p)) return TRUE; p++; }
    return FALSE;
}
static gboolean batti(gpointer p)
{
    Orol *o = p; GDateTime *d = g_date_time_new_now_local();
    char *t = g_date_time_format(d, o->f), *s = g_date_time_format(d, o->s);
    if (g_strcmp0(t, gtk_label_get_text(GTK_LABEL(o->l)))) gtk_label_set_text(GTK_LABEL(o->l), t ? t : "?");
    gtk_widget_set_tooltip_text(o->b, s);
    /* con i secondi ogni secondo, altrimenti al prossimo minuto. L'ora assoluta sveglia anche dopo una sospensione o un cambio d'ora */
    gboolean sec = coi_secondi(o->f); int s0 = g_date_time_get_second(d); gint64 poi = g_date_time_to_unix(d) + (sec ? 1 : 60 - s0); struct itimerspec it = { .it_value = { poi, 1000000 } };
    if (o->tfd < 0 || (timerfd_settime(o->tfd, TFD_TIMER_ABSTIME | TFD_TIMER_CANCEL_ON_SET, &it, NULL) && errno != ECANCELED)) { if (o->t && o->tfd >= 0) { g_source_remove(o->t); close(o->tfd); o->tfd = -1; } o->t = g_timeout_add(1005 - g_date_time_get_microsecond(d) / 1000 + (sec ? 0 : (59 - s0) * 1000), batti, o); }
    g_free(t); g_free(s); g_date_time_unref(d);
    return G_SOURCE_REMOVE;
}
static gboolean scatto(gint fd, GIOCondition c, gpointer p) { (void)c; Orol *o = p; guint64 n; if (read(fd, &n, sizeof n) < 0 && errno == EAGAIN) return G_SOURCE_CONTINUE; batti(o); return o->tfd >= 0; }

/* ---------- timer: la fine sta nello stato comune, in secondi Unix ---------- */
static int adesso(void) { return (int)(g_get_real_time() / G_USEC_PER_SEC); }
static gboolean scorre(gpointer p)
{
    Orol *o = p; int f = vetro_stato("timer", 0), r = (int)ceil(f - g_get_real_time() / (double)G_USEC_PER_SEC); o->tt = 0;
    if (f && r <= 0) {
        vetro_stato_scrivi("timer", 0); f = 0;
        if (r > -3600) { avvisa("alarm-symbolic", T("Tempo scaduto", "Time is up"), T("Il timer è arrivato a zero", "The timer reached zero"), 2); if (o->suono) vetro_lancia("canberra-gtk-play -i alarm-clock-elapsed -l 3 2>/dev/null || paplay /usr/share/sounds/freedesktop/stereo/alarm-clock-elapsed.oga"); } }
    gtk_widget_set_visible(o->conta, f > 0); if (o->pop) { gtk_widget_set_visible(o->fermo, !f); gtk_widget_set_visible(o->corre, f > 0); } if (!f) return G_SOURCE_REMOVE;
    char *t = r >= 3600 ? g_strdup_printf("%d:%02d:%02d", r / 3600, r / 60 % 60, r % 60) : g_strdup_printf("%d:%02d", r / 60, r % 60); gtk_label_set_text(GTK_LABEL(o->conta), t); if (o->pop) gtk_label_set_text(GTK_LABEL(o->resta), t); g_free(t);
    o->tt = g_timeout_add(1000 - g_get_real_time() / 1000 % 1000 + 3, scorre, o); return G_SOURCE_REMOVE;
}
static void riparti(Orol *o) { if (o->tt) g_source_remove(o->tt); o->tt = 0; scorre(o); }
static void stato_cambiato(GtkWidget *b) { Orol *o = g_object_get_data(G_OBJECT(b), "orol"); if (o) riparti(o); }
/* "25" minuti, "1:30" minuti e secondi, "1:30:00" ore, "1h 20m", "45s"; 0 se non si capisce */
static int durata(const char *t)
{
    double v[3] = { 0 }, tot = 0; int n = 0; if (strchr(t, ':')) { char **p = g_strsplit(t, ":", 4); for (; p[n] && n < 3; n++) { char *q; g_strstrip(p[n]); v[n] = g_ascii_strtod(p[n], &q); if (q == p[n] || *q) { g_strfreev(p); return 0; } } gboolean troppi = p[n] != NULL; g_strfreev(p); tot = troppi ? 0 : n == 3 ? v[0] * 3600 + v[1] * 60 + v[2] : v[0] * 60 + v[1]; }
    else { char *c = g_ascii_strdown(t, -1), *q = g_strdelimit(c, ",", '.'); while (*q) { char *e; while (*q == ' ') q++; if (!*q) break; double x = g_ascii_strtod(q, &e); if (e == q) { tot = 0; break; } q = e; while (*q == ' ') q++; char u = *q; while (g_ascii_isalpha(*q)) q++; if (u == 'h' || u == 'o') tot += x * 3600; else if (u == 's') tot += x; else if (u == 'm' || !g_ascii_isalpha(u)) tot += x * 60; else { tot = 0; break; } } g_free(c); }
    return tot >= 1 && tot <= 99 * 3600 ? (int)(tot + .5) : 0;
}
static void parte(int s) { vetro_stato_scrivi("timer", adesso() + s); }
static void su_minuti(GtkWidget *b, gpointer m) { (void)b; parte(GPOINTER_TO_INT(m) * 60); }
static void su_campo(GtkEntry *e, Orol *o) { (void)o; int s = durata(gtk_entry_get_text(e)); classe_se(GTK_WIDGET(e), "error", !s); if (s) { gtk_entry_set_text(e, ""); parte(s); } }
static void su_ferma(GtkWidget *b, gpointer x) { (void)b; (void)x; vetro_stato_scrivi("timer", 0); }
static void su_ancora(GtkWidget *b, gpointer x) { (void)b; (void)x; int f = vetro_stato("timer", 0); if (f) vetro_stato_scrivi("timer", f + 60); }

/* ---------- eventi ---------- */
static void ev_via(gpointer p) { Ev *e = p; g_free(e->tit); g_free(e->luogo); g_free(e); }
static int prima_ev(gconstpointer a, gconstpointer b) { const Ev *x = *(Ev *const *)a, *y = *(Ev *const *)b; return x->tutto != y->tutto ? y->tutto - x->tutto : x->da < y->da ? -1 : x->da > y->da; }
static gboolean bollo(GtkWidget *w, cairo_t *c, gpointer k) { gdk_cairo_set_source_rgba(c, k); double a = gtk_widget_get_allocated_height(w), r = 1.5; cairo_arc(c, 1.5, r + 2, r, G_PI, 0); cairo_arc(c, 1.5, a - r - 2, r, 0, G_PI); cairo_close_path(c); cairo_fill(c); return TRUE; }
static GDateTime *scelto(Orol *o) { guint a, m, g; gtk_calendar_get_date(GTK_CALENDAR(o->cal), &a, &m, &g); return g_date_time_new_local(a, m + 1, CLAMP(g, 1, g_date_get_days_in_month(m + 1, MAX(a, 1))), 0, 0, 0); }      /* cambiando mese il 31 puo non esserci */
static void apri_cal(GtkWidget *b, Orol *o) { (void)b; GDateTime *d = scelto(o); char *t = g_date_time_format(d, "gnome-calendar --date=%Y-%m-%d"); vetro_popup_chiudi(o->pop); lancia_se(t); g_free(t); g_date_time_unref(d); }
static void mostra_giorno(Orol *o)
{
    GDateTime *d = scelto(o), *f = g_date_time_add_days(d, 1); gint64 da = g_date_time_to_unix(d), a = g_date_time_to_unix(f); char *t = g_date_time_format(d, "%A %-d %B"); int n = 0; if (*t) *t = g_ascii_toupper(*t); gtk_label_set_text(GTK_LABEL(o->giorno), t); g_free(t); svuota_cassa(o->lista);
    for (guint i = 0; o->ev && i < o->ev->len; i++) {
        Ev *e = o->ev->pdata[i]; if (e->da >= a || (e->a <= da && !(e->a == e->da && e->da >= da))) continue; if (++n > 6) continue;
        GtkWidget *b = gtk_button_new(), *x = cassa(FALSE, 9), *q = gtk_drawing_area_new(), *v = cassa(TRUE, 0); gtk_widget_set_size_request(q, 3, vetro_px(26)); g_signal_connect(q, "draw", G_CALLBACK(bollo), &e->k); metti_in(x, q, FALSE); char *ora = NULL;
        if (!e->tutto) { GDateTime *u = g_date_time_new_from_unix_local(MAX(e->da, da)), *z = g_date_time_new_from_unix_local(e->a); char *p = g_date_time_format(u, "%H:%M"), *s = e->a > a + 86400 ? g_date_time_format(z, "%-d %b") : e->a > a ? g_strdup(T("domani", "tomorrow")) : g_date_time_format(z, "%H:%M"); ora = e->a > e->da ? g_strdup_printf("%s – %s", p, s) : g_strdup(p); g_free(p); g_free(s); g_date_time_unref(u); g_date_time_unref(z); }
        char *s = g_strdup_printf("%s%s%s", ora ? ora : T("Tutto il giorno", "All day"), *e->luogo ? "  ·  " : "", e->luogo); metti_in(v, scritta(*e->tit ? e->tit : T("Senza titolo", "Untitled"), "forte"), FALSE); metti_in(v, scritta(s, "nota"), FALSE); metti_in(x, v, TRUE); gtk_container_add(GTK_CONTAINER(b), x); classe(b, "tasto-piano"); classe(b, "riga-evento"); gtk_widget_set_can_focus(b, FALSE); g_signal_connect(b, "clicked", G_CALLBACK(apri_cal), o); metti_in(o->lista, b, FALSE); g_free(s); g_free(ora);
    }
    if (n > 6) { char *s = g_strdup_printf(T("e altri %d", "and %d more"), n - 6); metti_in(o->lista, scritta(s, "nota"), FALSE); g_free(s); } if (!n) metti_in(o->lista, scritta(o->ev ? T("Nessun evento", "No events") : T("Leggo il calendario…", "Reading the calendar…"), "nota"), FALSE); gtk_widget_show_all(o->lista); g_date_time_unref(d); g_date_time_unref(f);
}
static void letti(GObject *s, GAsyncResult *r, gpointer b)
{
    char *t = NULL; GError *e = NULL; g_subprocess_communicate_utf8_finish(G_SUBPROCESS(s), r, &t, NULL, &e); Orol *o = g_object_get_data(G_OBJECT(b), "orol"); if (e || !o || !o->pop) { g_clear_error(&e); g_free(t); g_object_unref(b); return; }
    if (o->ev) g_ptr_array_unref(o->ev); o->ev = g_ptr_array_new_with_free_func(ev_via); char **v = g_strsplit(t ? t : "", "\n", 2000); gtk_calendar_clear_marks(GTK_CALENDAR(o->cal)); guint a, m; gtk_calendar_get_date(GTK_CALENDAR(o->cal), &a, &m, NULL);
    for (int i = 0; v[i]; i++) {
        char **c = g_strsplit(v[i], "\t", 6); if (g_strv_length(c) == 6) { Ev *x = g_new0(Ev, 1); x->da = g_ascii_strtoll(c[0], NULL, 10); x->a = g_ascii_strtoll(c[1], NULL, 10); x->tutto = *c[2] == '1'; if (!gdk_rgba_parse(&x->k, c[3])) gdk_rgba_parse(&x->k, "#62a0ea"); x->tit = g_strdup(c[4]); x->luogo = g_strdup(c[5]); g_ptr_array_add(o->ev, x);
            for (int g = 1; g <= 31; g++) { GDateTime *d = g_date_time_new_local(a, m + 1, g, 0, 0, 0), *f = d ? g_date_time_add_days(d, 1) : NULL; if (d && x->da < g_date_time_to_unix(f) && (x->a > g_date_time_to_unix(d) || x->da >= g_date_time_to_unix(d))) gtk_calendar_mark_day(GTK_CALENDAR(o->cal), g); if (d) { g_date_time_unref(d); g_date_time_unref(f); } } }
        g_strfreev(c); }
    g_strfreev(v); g_free(t); g_ptr_array_sort(o->ev, prima_ev); mostra_giorno(o); g_object_unref(b);
}
static void leggi_mese(Orol *o)
{
    if (!o->eventi) return; guint a, m; gtk_calendar_get_date(GTK_CALENDAR(o->cal), &a, &m, NULL); int k = a * 12 + m; if (k == o->mese && g_get_monotonic_time() - o->quando < 20 * G_USEC_PER_SEC) { mostra_giorno(o); return; }
    if (k != o->mese) { if (o->ev) g_ptr_array_unref(o->ev); o->ev = NULL; gtk_calendar_clear_marks(GTK_CALENDAR(o->cal)); } o->mese = k; o->quando = g_get_monotonic_time(); g_cancellable_cancel(o->stop); if (o->leggo) g_subprocess_force_exit(o->leggo); g_clear_object(&o->leggo); g_object_unref(o->stop); o->stop = g_cancellable_new(); mostra_giorno(o);
    GDateTime *d = g_date_time_new_local(a, m + 1, 1, 0, 0, 0), *f = g_date_time_add_months(d, 1); char *q = compagno("vetro-eventi"), *x = g_strdup_printf("%" G_GINT64_FORMAT, g_date_time_to_unix(d)), *y = g_strdup_printf("%" G_GINT64_FORMAT, g_date_time_to_unix(f)); GSubprocess *s = g_subprocess_new(G_SUBPROCESS_FLAGS_STDOUT_PIPE | G_SUBPROCESS_FLAGS_STDERR_SILENCE, NULL, q, x, y, NULL);
    if (s) { g_subprocess_communicate_utf8_async(s, NULL, o->stop, letti, g_object_ref(o->b)); o->leggo = s; } g_free(q); g_free(x); g_free(y); g_date_time_unref(d); g_date_time_unref(f);
}

static void clic(GtkWidget *b, Orol *o)
{
    if (!o->pop) {
        o->pop = vetro_popup(contesto_di(b), b); GtkWidget *x = cassa(TRUE, 8), *y; gtk_container_add(GTK_CONTAINER(o->pop), x); metti_in(x, o->cal = gtk_calendar_new(), FALSE); o->lista = cassa(TRUE, 1); o->giorno = scritta("", "titolo");
        if (o->eventi) { y = cassa(FALSE, 6); GtkWidget *q = tasto_piano("x-office-calendar-symbolic", NULL, T("Apri il calendario", "Open the calendar")); g_signal_connect(q, "clicked", G_CALLBACK(apri_cal), o); metti_in(y, o->giorno, TRUE); metti_in(y, q, FALSE); metti_in(x, y, FALSE); metti_in(x, o->lista, FALSE); g_signal_connect_swapped(o->cal, "day-selected", G_CALLBACK(mostra_giorno), o); g_signal_connect_swapped(o->cal, "month-changed", G_CALLBACK(leggi_mese), o); }
        else { butta(o->lista); butta(o->giorno); o->lista = o->giorno = NULL; }
        o->fermo = cassa(FALSE, 5); o->corre = cassa(FALSE, 5); static const int M[] = { 5, 10, 25 }; metti_in(o->fermo, figura("alarm-symbolic", vetro_px(16)), FALSE); for (int i = 0; i < 3; i++) { char t[16]; g_snprintf(t, sizeof t, "%d min", M[i]); GtkWidget *q = tasto_piano(NULL, t, T("Avvia il timer", "Start the timer")); classe(q, "pieno"); g_signal_connect(q, "clicked", G_CALLBACK(su_minuti), GINT_TO_POINTER(M[i])); metti_in(o->fermo, q, FALSE); }
        o->campo = gtk_entry_new(); gtk_entry_set_width_chars(GTK_ENTRY(o->campo), 6); gtk_entry_set_placeholder_text(GTK_ENTRY(o->campo), "1:30"); gtk_widget_set_tooltip_text(o->campo, T("Minuti, minuti:secondi, oppure 1h 20m. Invio lo avvia", "Minutes, minutes:seconds, or 1h 20m. Enter starts it")); g_signal_connect(o->campo, "activate", G_CALLBACK(su_campo), o); metti_in(o->fermo, o->campo, TRUE);
        metti_in(o->corre, figura("alarm-symbolic", vetro_px(16)), FALSE); metti_in(o->corre, o->resta = scritta("", "titolo"), TRUE); GtkWidget *p = tasto_piano(NULL, "+1 min", NULL), *q = tasto_piano(NULL, T("Ferma", "Stop"), NULL); classe(p, "pieno"); classe(q, "pieno"); g_signal_connect(p, "clicked", G_CALLBACK(su_ancora), NULL); g_signal_connect(q, "clicked", G_CALLBACK(su_ferma), NULL); metti_in(o->corre, p, FALSE); metti_in(o->corre, q, FALSE);
        gtk_widget_show_all(o->fermo); gtk_widget_show_all(o->corre); gtk_widget_set_no_show_all(o->fermo, TRUE); gtk_widget_set_no_show_all(o->corre, TRUE); y = cassa(FALSE, 0); metti_in(y, o->fermo, TRUE); metti_in(y, o->corre, TRUE); metti_in(x, y, FALSE); if (!o->timer) { gtk_widget_set_no_show_all(y, TRUE); gtk_widget_hide(y); } else riparti(o);
    }
    if (!gtk_widget_get_visible(o->pop)) {
        GDateTime *d = g_date_time_new_now_local(); g_signal_handlers_block_matched(o->cal, G_SIGNAL_MATCH_DATA, 0, 0, NULL, NULL, o); gtk_calendar_select_day(GTK_CALENDAR(o->cal), 0); gtk_calendar_select_month(GTK_CALENDAR(o->cal), g_date_time_get_month(d) - 1, g_date_time_get_year(d)); gtk_calendar_select_day(GTK_CALENDAR(o->cal), g_date_time_get_day_of_month(d)); g_signal_handlers_unblock_matched(o->cal, G_SIGNAL_MATCH_DATA, 0, 0, NULL, NULL, o); g_date_time_unref(d); leggi_mese(o); }
    vetro_popup_alterna(o->pop);
}
static void via(GtkWidget *w, Orol *o)
{
    g_object_set_data(G_OBJECT(w), "orol", NULL); g_source_remove(o->t); if (o->tfd >= 0) close(o->tfd); if (o->leggo) g_subprocess_force_exit(o->leggo); g_clear_object(&o->leggo); if (o->tt) g_source_remove(o->tt); g_cancellable_cancel(o->stop); g_object_unref(o->stop); if (o->pop && o->cal) g_signal_handlers_disconnect_by_data(o->cal, o); if (o->ev) g_ptr_array_unref(o->ev); g_free(o->f); g_free(o->s); g_free(o);
}
static void apri(GtkWidget *b) { clic(b, g_object_get_data(G_OBJECT(b), "orol")); }
GtkWidget *vetro_crea(VetroContesto *c)
{
    Orol *o = g_new0(Orol, 1); char *q = compagno("vetro-eventi"); o->stop = g_cancellable_new();
    o->f = vetro_testo(c, "formato", c->verticale ? "%H\n%M" : "%H:%M"); o->s = vetro_testo(c, "suggerimento", "%A %-d %B %Y"); o->eventi = vetro_si(c, "eventi", TRUE) && g_file_test(q, G_FILE_TEST_IS_EXECUTABLE); o->timer = vetro_si(c, "timer", TRUE); o->suono = vetro_si(c, "suono", TRUE); g_free(q);
    o->b = vetro_pulsante(NULL, 0, NULL); GtkWidget *x = cassa(c->verticale, c->verticale ? 3 : 8); o->l = gtk_label_new(NULL); classe(o->l, "ora"); PangoAttrList *al = pango_attr_list_new(); pango_attr_list_insert(al, pango_attr_scale_new(CLAMP(vetro_numero(c, "grandezza", 120), 50, 300) / 100.)); gtk_label_set_attributes(GTK_LABEL(o->l), al); pango_attr_list_unref(al); o->conta = gtk_label_new(NULL); classe(o->conta, "conto"); gtk_widget_set_no_show_all(o->conta, TRUE); metti_in(x, o->l, TRUE); metti_in(x, o->conta, FALSE);
    gtk_container_add(GTK_CONTAINER(o->b), x); g_object_set_data(G_OBJECT(o->b), "orol", o);
    g_signal_connect(o->b, "clicked", G_CALLBACK(clic), o); g_signal_connect(o->b, "destroy", G_CALLBACK(via), o); vetro_azione("calendario", o->b, apri);
    if ((o->tfd = timerfd_create(CLOCK_REALTIME, TFD_NONBLOCK | TFD_CLOEXEC)) >= 0) o->t = g_unix_fd_add(o->tfd, G_IO_IN, scatto, o);
    batti(o); if (o->timer) { scorre(o); vetro_su_stato(o->b, stato_cambiato); }
    return o->b;
}
