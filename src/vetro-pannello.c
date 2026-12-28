/* SPDX-License-Identifier: GPL-3.0-only */
/* vetro-pannello: barre divisibili in pezzi, con plugin caricati solo se usati.
 * Si configura da ~/.config/vetro/pannello.ini, riletto a ogni salvataggio. */
#define _GNU_SOURCE
#include "vetro-lingua.h"
#include "vetro-interno.h"
#if defined(__GLIBC__)
#include <dlfcn.h>
#include <execinfo.h>
#endif
#include <gdk/gdkx.h>
#include <glib/gstdio.h>
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

int vetro_preferenze(int argc, char **argv, const char *cartella_plugin);

typedef struct {
    GtkWidget *fin, *corpo;
    char *lato;
    int margine, spessore, nascosta;
    gboolean autonascondi, piena;
    char *allinea;
    GdkRectangle mon, messa;      /* messa: dove e stata collocata l'ultima volta */
    gulong strut[12]; gboolean riservato;
    guint timer, forma;
    GList *pezzi;
} Barra;

typedef struct { GtkWidget *w; void (*f)(GtkWidget *); } Azione;

static GKeyFile *conf;
static char *file_conf, *file_stile, *cartella_plugin;
static GList *barre;
static GHashTable *moduli, *azioni;
static GtkCssProvider *stile;
static guint ricarica_id;
static int popup_aperti, ritardo;

/* ================= grandezza ================= */
static double ingr = 1, ingr_testo = 1;
int vetro_px(int n) { return (int)(n * ingr + .5); }
/* Da [aspetto] ingrandimento, in %. Senza, dipende dallo schermo: 100 fino a 1080 righe, 140 a 2160; dove XFCE
 * raddoppia gia tutto basta un ritocco. Il testo tiene conto dei DPI scelti in XFCE, per non ingrandirlo due volte. */
double vetro_ingrandimento(GKeyFile *c, double *testo)
{
    int v = c ? g_key_file_get_integer(c, "aspetto", "ingrandimento", NULL) : 0; if (v > 0) return *testo = CLAMP(v, 50, 300) / 100.;
    GdkDisplay *d = gdk_display_get_default(); GdkMonitor *m = gdk_display_get_primary_monitor(d); GdkRectangle g = { 0, 0, 1920, 1080 }; int s = 1, dpi = -1; if (!m) m = gdk_display_get_monitor(d, 0);
    if (m) { gdk_monitor_get_geometry(m, &g); s = gdk_monitor_get_scale_factor(m); }
    int h = MIN(g.width, g.height); double f = s > 1 ? (h * s >= 2000 ? 1.15 : 1) : floor((1 + .4 * (CLAMP(h, 1080, 2160) - 1080) / 1080) * 20 + .5) / 20;
    g_object_get(gtk_settings_get_default(), "gtk-xft-dpi", &dpi, NULL); double q = dpi > 0 ? dpi / 1024. / 96 : 1;
    *testo = q > 1 ? MAX(f / q, f > 1 ? 1.1 : 1) : f; return f;
}
static gboolean px_piu(const GMatchInfo *i, GString *r, gpointer x) { (void)x; char *n = g_match_info_fetch(i, 1); g_string_append_printf(r, "%dpx", MAX(vetro_px(atoi(n)), atoi(n) > 0)); g_free(n); return FALSE; }

/* ================= servizi per i plugin ================= */
char *vetro_testo(VetroContesto *c, const char *k, const char *def)
{
    char *s = g_key_file_get_string(c->conf, c->id, k, NULL);
    return s ? s : g_strdup(def);
}
int vetro_numero(VetroContesto *c, const char *k, int def)
{
    GError *e = NULL; int n = g_key_file_get_integer(c->conf, c->id, k, &e);
    if (e) { g_error_free(e); return def; }
    return n;
}
static gboolean si(GKeyFile *f, const char *g, const char *k, gboolean def)
{
    char *s = g_key_file_get_string(f, g, k, NULL);
    gboolean r = s ? !g_ascii_strcasecmp(s, "si") || !g_ascii_strcasecmp(s, "true") || !strcmp(s, "1") : def;
    g_free(s);
    return r;
}
gboolean vetro_si(VetroContesto *c, const char *k, gboolean def) { return si(c->conf, c->id, k, def); }

static Barra *barra_di(GtkWidget *w) { return g_object_get_data(G_OBJECT(gtk_widget_get_toplevel(w)), "barra"); }
/* Con risposta istantanea i pulsanti delle barre agiscono alla pressione, non al rilascio.
 * Nei fogli no: li ci sono anche Spegni e Riavvia. */
typedef struct { GtkButton b; } VetroPulsante;
typedef struct { GtkButtonClass c; } VetroPulsanteClass;
static GType vetro_pulsante_get_type(void);
G_DEFINE_TYPE(VetroPulsante, vetro_pulsante, GTK_TYPE_BUTTON)
static gboolean premuto(GtkWidget *b, GdkEventButton *e)      /* metodo di classe: arriva dopo i gestori dei plugin e prima di quello di GTK */
{
    if (ritardo || e->button != 1 || !barra_di(b)) return GTK_WIDGET_CLASS(vetro_pulsante_parent_class)->button_press_event(b, e);
    if (e->type == GDK_BUTTON_PRESS) gtk_button_clicked(GTK_BUTTON(b));
    return TRUE;
}
static void vetro_pulsante_class_init(VetroPulsanteClass *c) { GTK_WIDGET_CLASS(c)->button_press_event = premuto; }
static void vetro_pulsante_init(VetroPulsante *p) { (void)p; }

GtkWidget *vetro_pulsante(const char *icona, int lato, const char *sugg)
{
    GtkWidget *b = g_object_new(vetro_pulsante_get_type(), NULL);
    gtk_button_set_relief(GTK_BUTTON(b), GTK_RELIEF_NONE);
    gtk_widget_set_can_focus(b, FALSE);
    gtk_style_context_add_class(gtk_widget_get_style_context(b), "voce");
    if (icona) {
        GtkWidget *i = *icona == '/' ? gtk_image_new() : gtk_image_new_from_icon_name(icona, GTK_ICON_SIZE_MENU);
        if (*icona == '/') {
            GdkPixbuf *p = gdk_pixbuf_new_from_file_at_size(icona, lato, lato, NULL);
            gtk_image_set_from_pixbuf(GTK_IMAGE(i), p);
            if (p) g_object_unref(p);
        } else gtk_image_set_pixel_size(GTK_IMAGE(i), lato);
        gtk_container_add(GTK_CONTAINER(b), i);
    }
    if (sugg) gtk_widget_set_tooltip_text(b, sugg);
    return b;
}

void vetro_lancia(const char *cmd)
{
    if (!cmd || !*cmd) return;
    char *argv[] = { "/bin/sh", "-c", (char *)cmd, NULL }; GError *e = NULL;
    if (!g_spawn_async(g_get_home_dir(), argv, NULL, G_SPAWN_DEFAULT, (GSpawnChildSetupFunc)(void (*)(void))setsid, NULL, NULL, &e)) {
        g_warning("%s", e->message); g_error_free(e);
    }
}

static GList *su_avvio;
static void avvio_via(GtkWidget *w, gpointer x)
{
    (void)x;
    for (GList *i = su_avvio; i; i = i->next) if (((Azione *)i->data)->w == w) { g_free(i->data); su_avvio = g_list_delete_link(su_avvio, i); return; }
}
void vetro_su_avvio(GtkWidget *w, void (*f)(GtkWidget *, GAppInfo *))
{
    Azione *a = g_new(Azione, 1); a->w = w; a->f = (void (*)(GtkWidget *))(void (*)(void))f;
    su_avvio = g_list_prepend(su_avvio, a);
    g_signal_connect(w, "destroy", G_CALLBACK(avvio_via), NULL);
}
void vetro_avvia_app(GtkWidget *da, GAppInfo *app, GList *uris)
{
    GdkAppLaunchContext *x = gdk_display_get_app_launch_context(gtk_widget_get_display(da)); GError *e = NULL;
    if (!g_app_info_launch_uris(app, uris, G_APP_LAUNCH_CONTEXT(x), &e)) { g_warning("%s", e->message); g_error_free(e); }
    else for (GList *i = su_avvio; i; i = i->next) { Azione *a = i->data; ((void (*)(GtkWidget *, GAppInfo *))(void (*)(void))a->f)(a->w, app); }
    g_object_unref(x);
}

/* Interruttori condivisi, in ~/.local/share/vetro/stato.ini */
static GList *su_stato;
static GKeyFile *stato_kf;
static char *file_stato(void) { return g_build_filename(g_get_user_data_dir(), "vetro", "stato.ini", NULL); }
static GKeyFile *stato_leggi(void)
{
    if (!stato_kf) { char *f = file_stato(); stato_kf = g_key_file_new(); g_key_file_load_from_file(stato_kf, f, 0, NULL); g_free(f); }
    return stato_kf;
}
int vetro_stato(const char *n, int def) { GError *e = NULL; int v = g_key_file_get_integer(stato_leggi(), "stato", n, &e); if (e) { g_error_free(e); return def; } return v; }
void vetro_stato_scrivi(const char *n, int v)
{
    if (g_key_file_has_key(stato_leggi(), "stato", n, NULL) && vetro_stato(n, 0) == v) return;
    char *f = file_stato(), *d = g_path_get_dirname(f); GError *e = NULL; g_mkdir_with_parents(d, 0700); g_key_file_set_integer(stato_kf, "stato", n, v);
    if (!g_key_file_save_to_file(stato_kf, f, &e)) { g_warning("%s", e->message); g_error_free(e); }
    g_free(f); g_free(d);
    GList *c = NULL; for (GList *i = su_stato; i; i = i->next) c = g_list_prepend(c, g_object_ref(((Azione *)i->data)->w));      /* chi ascolta puo sparire nel frattempo */
    for (GList *i = c; i; i = i->next) for (GList *j = su_stato; j; j = j->next) if (((Azione *)j->data)->w == i->data) { ((Azione *)j->data)->f(i->data); break; }
    g_list_free_full(c, g_object_unref);
}
static void stato_via(GtkWidget *w, gpointer x)
{
    (void)x;
    for (GList *i = su_stato; i; i = i->next) if (((Azione *)i->data)->w == w) { g_free(i->data); su_stato = g_list_delete_link(su_stato, i); return; }
}
void vetro_su_stato(GtkWidget *w, void (*f)(GtkWidget *))
{
    Azione *a = g_new(Azione, 1); a->w = w; a->f = f; su_stato = g_list_prepend(su_stato, a); g_signal_connect(w, "destroy", G_CALLBACK(stato_via), NULL);
}

static void azione_via(GtkWidget *w, gpointer nome)
{
    Azione *a = g_hash_table_lookup(azioni, nome);
    if (a && a->w == w) g_hash_table_remove(azioni, nome);
}
void vetro_azione(const char *nome, GtkWidget *w, void (*f)(GtkWidget *))
{
    Azione *a = g_new(Azione, 1); a->w = w; a->f = f;
    g_hash_table_replace(azioni, g_strdup(nome), a);
    g_signal_connect_data(w, "destroy", G_CALLBACK(azione_via), g_strdup(nome), (GClosureNotify)(void (*)(void))g_free, 0);
}

/* ================= finestrelle ================= */
static void rendi_trasparente(GtkWidget *w)
{
    GdkVisual *v = gdk_screen_get_rgba_visual(gtk_widget_get_screen(w));
    if (v) gtk_widget_set_visual(w, v);
    gtk_widget_set_app_paintable(w, TRUE);
}

static gboolean nascondi_dopo(gpointer b);
static void colloca_popup(GtkWidget *p);
static gboolean ricolloca(gpointer p) { g_object_set_data(G_OBJECT(p), "colloca", NULL); if (gtk_widget_get_visible(p)) colloca_popup(p); return G_SOURCE_REMOVE; }
static void popup_misura(GtkWidget *p, GtkAllocation *a, gpointer x)      /* un foglio che cresce mentre e aperto resta attaccato alla barra */
{
    (void)x; int m = a->width << 16 | a->height; if (GPOINTER_TO_INT(g_object_get_data(G_OBJECT(p), "misura")) == m) return;
    g_object_set_data(G_OBJECT(p), "misura", GINT_TO_POINTER(m)); if (gtk_widget_get_visible(p) && !g_object_get_data(G_OBJECT(p), "colloca")) g_object_set_data(G_OBJECT(p), "colloca", GUINT_TO_POINTER(g_idle_add_full(G_PRIORITY_HIGH_IDLE, ricolloca, p, NULL)));
}

static void popup_giu(GtkWidget *p) { if (g_object_get_data(G_OBJECT(p), "aperto")) { g_object_set_data(G_OBJECT(p), "aperto", NULL); popup_aperti--; } }      /* chi lo ha contato lo toglie, una volta sola */
void vetro_popup_chiudi(GtkWidget *p)
{
    if (!gtk_widget_get_visible(p)) return;
    gtk_widget_hide(p);
    popup_giu(p);
    GtkWidget *anc = g_object_get_data(G_OBJECT(p), "ancora");
    Barra *b = barra_di(anc);
    if (b && b->autonascondi && !b->timer) b->timer = g_timeout_add(500, nascondi_dopo, b);
}

static gboolean chiudi_se_inattivo(gpointer p)
{
    g_object_set_data(G_OBJECT(p), "verifica", NULL);
    if (!gtk_window_is_active(GTK_WINDOW(p))) vetro_popup_chiudi(p);
    return G_SOURCE_REMOVE;
}
static gboolean popup_fuoco(GtkWidget *p, GdkEvent *e, gpointer x)
{
    (void)e; (void)x;
    if (!g_object_get_data(G_OBJECT(p), "verifica"))
        g_object_set_data(G_OBJECT(p), "verifica", GUINT_TO_POINTER(g_timeout_add(20, chiudi_se_inattivo, p)));
    return FALSE;
}
static gboolean popup_tasto(GtkWidget *p, GdkEventKey *e, gpointer x)
{
    (void)x;
    if (e->keyval != GDK_KEY_Escape) return FALSE;
    vetro_popup_chiudi(p);
    return TRUE;
}
static gboolean popup_chiesto(GtkWidget *p, GdkEvent *e, gpointer x) { (void)e; (void)x; vetro_popup_chiudi(p); return TRUE; }      /* chiuso dal gestore delle finestre */
static void popup_via(GtkWidget *p, gpointer x)
{
    (void)x;
    guint t = GPOINTER_TO_UINT(g_object_get_data(G_OBJECT(p), "verifica"));
    if (t) { g_source_remove(t); g_object_set_data(G_OBJECT(p), "verifica", NULL); }
    if ((t = GPOINTER_TO_UINT(g_object_get_data(G_OBJECT(p), "colloca")))) { g_source_remove(t); g_object_set_data(G_OBJECT(p), "colloca", NULL); }
    popup_giu(p);
}

GtkWidget *vetro_popup(VetroContesto *c, GtkWidget *ancora)
{
    (void)c;
    GtkWidget *p = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    GtkWindow *w = GTK_WINDOW(p);
    rendi_trasparente(p);
    gtk_window_set_decorated(w, FALSE); gtk_window_set_resizable(w, FALSE);
    gtk_window_set_skip_taskbar_hint(w, TRUE); gtk_window_set_skip_pager_hint(w, TRUE);
    gtk_window_set_type_hint(w, GDK_WINDOW_TYPE_HINT_UTILITY);
    gtk_window_set_keep_above(w, TRUE); gtk_window_stick(w);
    gtk_window_set_title(w, "Vetro");
    gtk_style_context_add_class(gtk_widget_get_style_context(p), "vetro-popup");
    g_object_set_data(G_OBJECT(p), "ancora", ancora);
    g_signal_connect(p, "focus-out-event", G_CALLBACK(popup_fuoco), NULL);
    g_signal_connect(p, "key-press-event", G_CALLBACK(popup_tasto), NULL);
    g_signal_connect(p, "delete-event", G_CALLBACK(popup_chiesto), NULL);
    g_signal_connect(p, "destroy", G_CALLBACK(popup_via), NULL); g_signal_connect(p, "size-allocate", G_CALLBACK(popup_misura), NULL);
    g_signal_connect_object(ancora, "destroy", G_CALLBACK(gtk_widget_destroy), p, G_CONNECT_SWAPPED);
    return p;
}

static void mostra_barra(Barra *b);

void vetro_popup_alterna(GtkWidget *p)
{
    if (gtk_widget_get_visible(p)) { vetro_popup_chiudi(p); return; }
    GtkWidget *figlio = gtk_bin_get_child(GTK_BIN(p)); Barra *b = barra_di(g_object_get_data(G_OBJECT(p), "ancora"));
    if (!b) return;
    mostra_barra(b);
    if (figlio) { gtk_style_context_add_class(gtk_widget_get_style_context(figlio), "vetro-foglio"); gtk_widget_show_all(figlio); }
    colloca_popup(p);
    gtk_widget_realize(p);
    if (!g_object_get_data(G_OBJECT(p), "aperto")) { g_object_set_data(G_OBJECT(p), "aperto", p); popup_aperti++; }
    gtk_widget_show(p);
    gtk_window_present_with_time(GTK_WINDOW(p), gdk_x11_get_server_time(gtk_widget_get_window(p)));
}
static void colloca_popup(GtkWidget *p)
{
    GtkWidget *anc = g_object_get_data(G_OBJECT(p), "ancora"); Barra *b = barra_di(anc);
    if (!b) return;
    GtkRequisition r; GtkAllocation a; int x, y, ax = 0, ay = 0, s = 6;
    gtk_widget_get_preferred_size(p, NULL, &r);
    gtk_window_get_position(GTK_WINDOW(b->fin), &x, &y);
    gtk_widget_get_allocation(anc, &a);
    gtk_widget_translate_coordinates(anc, b->fin, 0, 0, &ax, &ay);
    GdkRectangle m = b->mon;
    if (!strcmp(b->lato, "alto"))          { x += ax + (a.width - r.width) / 2; y += b->spessore + s; }      /* centrato sul suo pulsante */
    else if (!strcmp(b->lato, "sinistra")) { x += b->spessore + s; y += ay + (a.height - r.height) / 2; }
    else if (!strcmp(b->lato, "destra"))   { x -= r.width + s; y += ay + (a.height - r.height) / 2; }
    else                                   { x += ax + (a.width - r.width) / 2; y -= r.height + s; }
    int mg = MAX(b->margine, 4);
    x = CLAMP(x, m.x + mg, MAX(m.x + mg, m.x + m.width - r.width - mg));
    y = CLAMP(y, m.y + mg, MAX(m.y + mg, m.y + m.height - r.height - mg));
    gtk_window_move(GTK_WINDOW(p), x, y);
}

/* ================= tempo di risposta ================= */
static void scrivi_se_diverso(const char *cart, const char *nome, const char *t)
{
    char *f = g_build_filename(cart, nome, NULL), *v = NULL; GError *e = NULL;
    if (g_file_test(cart, G_FILE_TEST_IS_DIR) && (!g_file_get_contents(f, &v, NULL, NULL) || strcmp(v, t)) && !g_file_set_contents(f, t, -1, &e)) { g_warning("%s", e->message); g_error_free(e); }
    g_free(f); g_free(v);
}
/* Quanto durano le evidenziazioni e quanto aspettano i sottomenu. Vale qui subito; negli
 * altri programmi passa dal tema Vetro, che lo leggono quando si aprono. */
void vetro_ritardo(int ms)
{
    static GtkCssProvider *p; ms = CLAMP(ms, 0, 300);
    char *css = g_strdup_printf("/* Scritto da vetro-pannello: Impostazioni Vetro > Aspetto > Tempo di risposta */\n"
        "*:not(#v):not(switch):not(slider):not(progress):not(trough):not(scrollbar):not(spinner) { transition-duration: %dms; }\n", ms);
    char *ini = g_strdup_printf("[Settings]\ngtk-menu-popup-delay=%d\n", ms), *qui = g_strdup_printf("%s.voce.finestra:not(#v):not(#w) { transition-duration: 240ms, %dms; }\n", css, ms);      /* il trattino sotto le finestre resta animato */
    if (!p) { p = gtk_css_provider_new(); gtk_style_context_add_provider_for_screen(gdk_screen_get_default(), GTK_STYLE_PROVIDER(p), GTK_STYLE_PROVIDER_PRIORITY_USER); }
    gtk_css_provider_load_from_data(p, qui, -1, NULL); g_object_set(gtk_settings_get_default(), "gtk-menu-popup-delay", ms, NULL);
    char *t[] = { g_build_filename(g_get_user_data_dir(), "themes", "Vetro", NULL), g_build_filename(g_get_home_dir(), ".themes", "Vetro", NULL) };
    for (int i = 0; i < 2; i++) if (g_file_test(t[i], G_FILE_TEST_IS_DIR)) {
        char *a = g_build_filename(t[i], "gtk-3.0", NULL), *b = g_build_filename(t[i], "gtk-4.0", NULL);
        scrivi_se_diverso(a, "prontezza.css", css); scrivi_se_diverso(a, "settings.ini", ini); scrivi_se_diverso(b, "prontezza.css", css); g_free(a); g_free(b);
        for (const char *g = "AB"; *g; g++) { char *c = g_strdup_printf("%s-%c/gtk-3.0", t[i], *g); scrivi_se_diverso(c, "settings.ini", ini); g_free(c); } break;
    }
    g_free(t[0]); g_free(t[1]); g_free(css); g_free(ini); g_free(qui);
}

/* ================= stile ================= */
static void applica_stile(void)
{
    char *colore = g_key_file_get_string(conf, "aspetto", "colore", NULL), *testo = g_key_file_get_string(conf, "aspetto", "testo", NULL);
    GError *e = NULL;
    int op = g_key_file_get_integer(conf, "aspetto", "opacita", &e); if (e) { op = 65; g_clear_error(&e); }
    int rg = g_key_file_get_integer(conf, "aspetto", "raggio", &e); if (e) { rg = 16; g_clear_error(&e); }
    GdkRGBA prova;
    if (!colore || !gdk_rgba_parse(&prova, colore)) { g_free(colore); colore = g_strdup("#24252b"); }
    if (!testo || !gdk_rgba_parse(&prova, testo)) { g_free(testo); testo = g_strdup("#f5f4f2"); }
    const Tinte *ti = vetro_tinte(); if (ti->chiaro) { g_free(colore); g_free(testo); colore = g_strdup("#f6f5f8"); testo = g_strdup("#1d1e23"); op = MIN(100, op + 12); }      /* sul chiaro i colori scelti per lo scuro non si leggerebbero */
    op = CLAMP(op, 0, 100); rg = CLAMP(rg, 0, 60);
    /* --v-vetro, --v-bordo e gli stati al passaggio vengono da vetro.css */
    char *css = g_strdup_printf(
        "@define-color vetro_colore %s; @define-color vetro_testo %s; @define-color vetro_luce %s; @define-color vetro_foglio %s; @define-color vetro_tenue %s; @define-color vetro_nota %s; @define-color vetro_accento %s; @define-color vetro_su_accento %s;\n"
        "window.vetro-barra, window.vetro-popup { background: transparent; box-shadow: none; }\n"
        ".pezzo { background: alpha(@vetro_colore, %d.%02d); color: @vetro_testo; border-radius: %dpx; padding: 0 5px;"
        "  box-shadow: inset 0 0 0 1px alpha(@vetro_luce,.12), inset 0 1px alpha(@vetro_luce,.12); }\n"
        ".pezzo label { color: @vetro_testo; font-weight: 500; }\n"
        ".pezzo .ora { font-weight: 600; } .pezzo label.sigla { color: @vetro_tenue; font-size: 85%%; } .pezzo label.caldo { color: #f0a45b; } .pezzo label.rovente { color: #ff7b72; font-weight: 700; }\n"
        ".voce { background: transparent; background-image: none; border: none; box-shadow: none; outline: none;"
        "  min-width: 0; min-height: 0; padding: 0 7px; margin: 4px 1px; border-radius: %dpx; color: @vetro_testo;"
        "  text-shadow: none; -gtk-icon-shadow: none; }\n"
        ".verticale .voce { padding: 7px 0; margin: 1px 4px; }\n"
        ".voce:hover { background: alpha(@vetro_luce,.14); }\n"
        ".voce.attiva { background: alpha(@vetro_luce,.18); }\n"
        ".voce.urgente { background: #c8322f; }\n"
        ".voce.tenue { opacity: .55; }\n"
        ".vetro-foglio { background: @vetro_foglio; color: @vetro_testo; border-radius: %dpx; padding: 12px;"
        "  box-shadow: inset 0 0 0 1px alpha(@vetro_luce,.12), inset 0 1px alpha(@vetro_luce,.12); }\n"
        ".vetro-foglio list, .vetro-foglio scrolledwindow, .vetro-foglio viewport, .vetro-foglio calendar { background: transparent; border: none; }\n"
        ".vetro-foglio row { border-radius: 10px; padding: 5px 8px; }\n"
        ".vetro-foglio .tenue { color: @vetro_tenue; }\n"
        ".vetro-foglio .sezione { color: @vetro_tenue; font-weight: 600; font-size: 90%%; padding: 8px 8px 4px; }\n"
        ".vetro-foglio .nota { color: @vetro_nota; font-size: 85%%; }\n"
        ".vetro-foglio .categorie row { padding: 7px 9px; }\n"
        ".vetro-foglio .stella { background: transparent; border: none; box-shadow: none; padding: 4px; min-width: 0; min-height: 0; opacity: 0; transition: opacity 120ms; }\n"
        ".vetro-foglio row:hover .stella, .vetro-foglio row:selected .stella { opacity: .45; }\n"
        ".vetro-foglio row .stella:hover { opacity: 1; }\n"
        ".vetro-foglio row:hover .stella.accesa, .vetro-foglio row:selected .stella.accesa { opacity: .9; }\n"
        ".legenda .tasto { background: alpha(@vetro_luce,.11); border-radius: 6px; padding: 1px 7px; font-size: 88%%; box-shadow: inset 0 -2px rgba(0,0,0,.28), inset 0 0 0 1px alpha(@vetro_luce,.10); }\n"
        ".legenda .sezione-tasti { color: @vetro_tenue; font-weight: 600; font-size: 90%%; padding: 0 0 3px; } .legenda .titolo-legenda { font-weight: 700; font-size: 115%%; }\n"
        ".appunti row { padding: 7px 4px 7px 10px; } .appunti .stella.accesa { opacity: .9; } .appunti .miniatura { margin: 2px 0; }\n"
        /* pallino, piastrelle, avvisi, miniature */
        ".pallino { background: #ff6b5e; border-radius: 99px; min-width: 8px; min-height: 8px; margin: 1px; }\n"
        ".vetro-foglio .titolo { font-weight: 700; font-size: 108%%; } .vetro-foglio .grande { font-weight: 300; font-size: 260%%; } .vetro-foglio .forte { font-weight: 600; }\n"
        ".vetro-foglio .tasto-piano { background: transparent; background-image: none; border: none; box-shadow: none; border-radius: 9px; padding: 5px 9px; min-width: 0; min-height: 0; color: @vetro_testo; text-shadow: none; -gtk-icon-shadow: none; }\n"
        ".vetro-foglio .tasto-piano:hover { background: alpha(@vetro_luce,.14); } .vetro-foglio .tasto-piano:disabled { opacity: .4; }\n"
        ".vetro-foglio .pieno { background: alpha(@vetro_luce,.10); } .vetro-foglio .pieno:hover { background: alpha(@vetro_luce,.18); }\n"
        ".vetro-foglio .piastra { background: alpha(@vetro_luce,.08); border-radius: 13px; } .vetro-foglio .piastra .tasto-piano { padding: 10px 11px; border-radius: 13px; }\n"
        ".vetro-foglio .piastra.accesa { background: @vetro_accento; } .vetro-foglio .piastra.accesa label, .vetro-foglio .piastra.accesa image { color: @vetro_su_accento; } .vetro-foglio .piastra.accesa .tasto-piano:hover { background: rgba(0,0,0,.10); }\n"
        ".vetro-foglio flowboxchild { padding: 0; }\n"
        ".vetro-foglio .notifica { background: alpha(@vetro_luce,.06); border-radius: 12px; padding: 10px; margin: 0 0 7px; } .vetro-foglio .notifica:hover { background: alpha(@vetro_luce,.11); }\n"
        ".vetro-foglio .notifica.nuova { box-shadow: inset 3px 0 #ff6b5e; }\n"
        ".vetro-foglio.avviso.critico { box-shadow: inset 0 0 0 1px #ff6b5e; } .vetro-foglio progress { min-height: 5px; } .vetro-foglio trough { min-height: 5px; }\n"
        ".vetro-foglio calendar { padding: 4px; } .vetro-foglio calendar.header { font-weight: 600; } .vetro-foglio .riga-evento { padding: 3px 4px; }\n"
        ".pezzo .conto { background: alpha(@vetro_luce,.16); border-radius: 8px; padding: 1px 7px; margin: 5px 0; } .vetro-foglio calendar:indeterminate { color: alpha(@vetro_testo, .3); }\n"
        ".panoramica { background: rgba(14,15,19,.90); color: #f5f4f2; } .panoramica.barretta { background: transparent; }\n"
        /* finestre aperte: un trattino sotto l'icona, che si allarga su quella attiva */
        ".voce.finestra { border-bottom: 2px solid transparent; background-color: transparent; background-clip: border-box; background-origin: padding-box;"
        "  background-image: linear-gradient(alpha(@vetro_testo, .55), alpha(@vetro_testo, .55)); background-repeat: no-repeat;"
        "  background-position: 50%% 100%%; background-size: 5px 2px; transition: background-size 240ms ease-out, background-color 180ms; }\n"
        ".voce.finestra:hover { background-color: alpha(@vetro_luce,.12); background-size: 11px 2px; }\n"
        ".voce.finestra.attiva { background-color: alpha(@vetro_luce,.16); background-image: linear-gradient(@vetro_accento, @vetro_accento); background-size: 20px 2px; }\n"
        ".voce.finestra.urgente { background-color: #c8322f; }\n"
        ".vetro-foglio calendar:selected { background: @vetro_accento; color: @vetro_su_accento; border-radius: 8px; } .vetro-foglio progress, .vetro-foglio highlight { background: @vetro_accento; }\n"
        ".indicatore { padding: 13px 18px; } .indicatore label { font-weight: 600; } .indicatore trough, .indicatore progress { min-height: 6px; border-radius: 9px; } .indicatore trough { min-width: 190px; background: alpha(@vetro_luce,.16); }\n"
        ".emergenza { background: #c8322f; } .emergenza label, .emergenza image { color: white; }\n"
        "@keyframes vetro-avvio { from { opacity: .3; -gtk-icon-transform: scale(.72); } to { opacity: 1; -gtk-icon-transform: scale(1); } }\n"
        ".voce.avvio image { animation: vetro-avvio 520ms ease-in-out infinite alternate; }\n",
        colore, testo, ti->chiaro ? "#15161c" : "#ffffff", ti->chiaro ? "rgba(250,249,252,.96)" : "rgba(30,31,37,.94)", ti->chiaro ? "#5d5b66" : "#b9b7be", ti->chiaro ? "#7a7883" : "#8f8d95", ti->accento, ti->su, op / 100, op % 100, rg, MAX(rg - 4, 0), rg + 2);
    if (ingr != 1) { static GRegex *re; if (!re) re = g_regex_new("\\b([0-9]+)px", 0, 0, NULL); char *t = g_regex_replace_eval(re, css, -1, 0, 0, px_piu, NULL, NULL); if (t) { g_free(css); css = t; } }
    if (ingr_testo != 1) { char *t = g_strdup_printf("%s window.vetro-barra, window.vetro-popup { font-size: %d%%; }\n", css, (int)(ingr_testo * 100 + .5)); g_free(css); css = t; }
    char *utente = NULL;
    if (g_file_get_contents(file_stile, &utente, NULL, NULL)) { char *t = g_strconcat(css, utente, NULL); g_free(css); css = t; g_free(utente); }
    if (!stile) {
        stile = gtk_css_provider_new();
        gtk_style_context_add_provider_for_screen(gdk_screen_get_default(), GTK_STYLE_PROVIDER(stile), GTK_STYLE_PROVIDER_PRIORITY_USER - 1);
    }
    if (!gtk_css_provider_load_from_data(stile, css, -1, &e)) { g_warning("stile.css: %s", e->message); g_error_free(e); }
    g_free(css); g_free(colore); g_free(testo);
    ritardo = g_key_file_get_integer(conf, "aspetto", "ritardo", NULL); vetro_ritardo(ritardo);
}

/* GTK 3 ignora gtk-menu-popup-delay e aspetta 225 ms: almeno i menu del pannello seguono il ritardo scelto */
static gint attesa_sottomenu(GtkMenuShell *m) { (void)m; return conf ? CLAMP(g_key_file_get_integer(conf, "aspetto", "ritardo", NULL), 0, 225) : 0; }

/* ================= indicatore a schermo ================= */
static struct { GtkWidget *fin, *ic, *barra, *lab; guint timer; double op; } ind;
static gboolean ind_sfuma(gpointer x) { (void)x; ind.op -= .2; if (ind.op > .05) { gtk_widget_set_opacity(ind.fin, ind.op); return G_SOURCE_CONTINUE; } ind.timer = 0; gtk_widget_hide(ind.fin); return G_SOURCE_REMOVE; }
static gboolean ind_basta(gpointer x) { (void)x; ind.op = 1; ind.timer = g_timeout_add(24, ind_sfuma, NULL); return G_SOURCE_REMOVE; }
void vetro_indicatore(const char *icona, int valore, const char *testo)
{
    if (!conf || !si(conf, "aspetto", "indicatore", TRUE)) return;
    if (!ind.fin) {
        ind.fin = gtk_window_new(GTK_WINDOW_POPUP); rendi_trasparente(ind.fin); gtk_window_set_title(GTK_WINDOW(ind.fin), "vetro-indicatore"); gtk_window_set_type_hint(GTK_WINDOW(ind.fin), GDK_WINDOW_TYPE_HINT_NOTIFICATION); gtk_window_set_resizable(GTK_WINDOW(ind.fin), FALSE); gtk_style_context_add_class(gtk_widget_get_style_context(ind.fin), "vetro-popup");
        GtkWidget *x = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 14); gtk_style_context_add_class(gtk_widget_get_style_context(x), "vetro-foglio"); gtk_style_context_add_class(gtk_widget_get_style_context(x), "indicatore"); ind.ic = gtk_image_new(); gtk_image_set_pixel_size(GTK_IMAGE(ind.ic), vetro_px(22)); ind.barra = gtk_progress_bar_new(); gtk_widget_set_valign(ind.barra, GTK_ALIGN_CENTER); ind.lab = gtk_label_new(NULL);
        gtk_box_pack_start(GTK_BOX(x), ind.ic, FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(x), ind.barra, TRUE, TRUE, 0); gtk_box_pack_start(GTK_BOX(x), ind.lab, FALSE, FALSE, 0); gtk_container_add(GTK_CONTAINER(ind.fin), x); gtk_widget_show_all(x); gtk_widget_realize(ind.fin); cairo_region_t *r = cairo_region_create(); gdk_window_input_shape_combine_region(gtk_widget_get_window(ind.fin), r, 0, 0); cairo_region_destroy(r);      /* i clic passano sotto */
    }
    char t[16]; g_snprintf(t, sizeof t, "%d%%", valore); gtk_image_set_from_icon_name(GTK_IMAGE(ind.ic), icona, GTK_ICON_SIZE_MENU); gtk_widget_set_visible(ind.barra, valore >= 0); if (valore >= 0) gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(ind.barra), CLAMP(valore, 0, 100) / 100.); gtk_label_set_text(GTK_LABEL(ind.lab), testo ? testo : t); gtk_label_set_width_chars(GTK_LABEL(ind.lab), valore >= 0 ? 4 : -1);
    GdkDisplay *d = gtk_widget_get_display(ind.fin); int px, py; GdkRectangle m; GtkRequisition r; gdk_device_get_position(gdk_seat_get_pointer(gdk_display_get_default_seat(d)), NULL, &px, &py); gdk_monitor_get_geometry(gdk_display_get_monitor_at_point(d, px, py), &m); gtk_widget_get_preferred_size(ind.fin, NULL, &r); gtk_window_move(GTK_WINDOW(ind.fin), m.x + (m.width - r.width) / 2, m.y + m.height - r.height - m.height / 9);
    gtk_widget_set_opacity(ind.fin, 1); gtk_widget_show(ind.fin); if (ind.timer) g_source_remove(ind.timer); ind.timer = g_timeout_add(1300, ind_basta, NULL);
}

/* ================= emergenza ================= */
#define RIPROVA 77      /* codice d'uscita: il guardiano riparte con il pannello completo */
static const char *esclusi; static int emergenza;      /* 0: pannello completo (al piu senza "esclusi"); 1: essenziale; 2: nessun plugin */
static gboolean escluso(const char *tipo) { char **v = g_strsplit(esclusi ? esclusi : "", ",", -1); gboolean r = g_strv_contains((const char *const *)v, tipo); g_strfreev(v); return r; }
static void apri_preferenze(void);
static void riprova(void) { exit(RIPROVA); }
static void avviso_emergenza(GtkWidget *b)
{
    GtkWidget *p = g_object_get_data(G_OBJECT(b), "foglio");
    if (!p) {
        p = vetro_popup(NULL, b); g_object_set_data(G_OBJECT(b), "foglio", p); GtkWidget *v = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10), *l = gtk_label_new(NULL), *x = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8), *k = gtk_button_new_with_label(T("Riprova", "Retry")), *i = gtk_button_new_with_label(T("Personalizza…", "Customize…"));
        char *t = emergenza ? g_strdup(T("<b>Pannello di emergenza</b>\n\nIl pannello si chiudeva di continuo, così ne è partito uno essenziale. La tua configurazione è intatta.", "<b>Emergency panel</b>\n\nThe panel kept closing, so a minimal one was started. Your configuration is untouched.")) : g_markup_printf_escaped(T("<b>Ho messo da parte: %s</b>\n\nFaceva chiudere il pannello di continuo. Il resto funziona e la configurazione è intatta: «Riprova» lo rimette, oppure lo togli da Personalizza.", "<b>Set aside: %s</b>\n\nIt kept closing the panel. Everything else works and your configuration is untouched: “Retry” puts it back, or you can remove it from Customize."), esclusi);
        gtk_label_set_markup(GTK_LABEL(l), t); g_free(t); gtk_label_set_line_wrap(GTK_LABEL(l), TRUE); gtk_label_set_max_width_chars(GTK_LABEL(l), 44); gtk_label_set_xalign(GTK_LABEL(l), 0); g_signal_connect(k, "clicked", G_CALLBACK(riprova), NULL); g_signal_connect(i, "clicked", G_CALLBACK(apri_preferenze), NULL);
        gtk_box_pack_end(GTK_BOX(x), k, FALSE, FALSE, 0); gtk_box_pack_end(GTK_BOX(x), i, FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(v), l, FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(v), x, FALSE, FALSE, 0); gtk_container_add(GTK_CONTAINER(p), v);
    }
    vetro_popup_alterna(p);
}
static GtkWidget *pulsante_emergenza(int icona)
{
    GtkWidget *b = vetro_pulsante("dialog-warning-symbolic", icona, T("Qualcosa faceva chiudere il pannello: clic per saperne di più", "Something kept closing the panel: click to learn more")); gtk_style_context_add_class(gtk_widget_get_style_context(b), "emergenza"); g_signal_connect(b, "clicked", G_CALLBACK(avviso_emergenza), NULL); vetro_azione("emergenza", b, avviso_emergenza); return b;
}

/* ================= plugin ================= */
static void contesto_via(gpointer p) { VetroContesto *c = p; g_free(c->id); g_key_file_unref(c->conf); g_free(c); }

static GtkWidget *crea_plugin(const char *id, Barra *b)
{
    char *tipo = g_key_file_get_string(conf, id, "tipo", NULL);
    if (!tipo) tipo = g_strndup(id, strcspn(id, ":"));
    for (char *p = tipo; *p; p++)
        if (!g_ascii_isalnum(*p) && *p != '-' && *p != '_') { g_warning(T("nome di plugin non valido: %s", "invalid plugin name: %s"), tipo); g_free(tipo); return NULL; }
    if (!strcmp(tipo, "emergenza")) { g_free(tipo); return pulsante_emergenza(MAX(12, b->spessore * 5 / 10)); }
    if (emergenza > 1 || escluso(tipo)) { g_free(tipo); return NULL; }
    GtkWidget *(*crea)(VetroContesto *) = g_hash_table_lookup(moduli, tipo);
    if (!crea) {
        char *f = g_strdup_printf("%s/%s.so", cartella_plugin, tipo);
        GModule *m = g_module_open(f, G_MODULE_BIND_LAZY | G_MODULE_BIND_LOCAL);
        if (!m || !g_module_symbol(m, "vetro_crea", (gpointer *)&crea)) {
            g_warning("plugin \"%s\": %s", tipo, g_module_error());
            if (m) g_module_close(m);
            crea = NULL;
        } else { g_module_make_resident(m); g_hash_table_insert(moduli, g_strdup(tipo), crea); }
        g_free(f);
    }
    g_free(tipo);
    if (!crea) return NULL;
    VetroContesto *c = g_new0(VetroContesto, 1);
    c->conf = g_key_file_ref(conf); c->id = g_strdup(id);
    c->lato = g_intern_string(b->lato);
    c->verticale = !strcmp(b->lato, "sinistra") || !strcmp(b->lato, "destra");
    c->spessore = b->spessore; c->icona = MAX(12, b->spessore * 5 / 10);
    GtkWidget *w = crea(c);
    if (w) g_object_set_data_full(G_OBJECT(w), "contesto", c, contesto_via);
    else contesto_via(c);
    return w;
}

/* ================= barre ================= */
static void colloca(Barra *b)
{
    GtkRequisition r; gtk_widget_get_preferred_size(b->fin, NULL, &r);
    gboolean v = !strcmp(b->lato, "sinistra") || !strcmp(b->lato, "destra");
    GdkRectangle m = b->mon; int mg = b->margine;
    int w = v ? b->spessore : b->piena ? m.width - 2 * mg : MIN(r.width, m.width - 2 * mg);
    int h = v ? (b->piena ? m.height - 2 * mg : MIN(r.height, m.height - 2 * mg)) : b->spessore;
    int x = m.x + mg, y = m.y + mg;
    if (!strcmp(b->lato, "basso")) y = m.y + m.height - mg - h;
    if (!strcmp(b->lato, "destra")) x = m.x + m.width - mg - w;
    int libero = v ? m.height - 2 * mg - h : m.width - 2 * mg - w;
    int sp = !strcmp(b->allinea, "inizio") ? 0 : !strcmp(b->allinea, "fine") ? libero : libero / 2;
    if (v) y = m.y + mg + sp; else x = m.x + mg + sp;
    if (b->nascosta) {
        int d = b->spessore + mg - 2;
        if (!strcmp(b->lato, "alto")) y -= d; else if (!strcmp(b->lato, "basso")) y += d;
        else if (!strcmp(b->lato, "sinistra")) x -= d; else x += d;
    }
    GdkRectangle qui = { x, y, MAX(w, 1), MAX(h, 1) };
    if (!gdk_rectangle_equal(&qui, &b->messa)) { b->messa = qui; gtk_window_resize(GTK_WINDOW(b->fin), qui.width, qui.height); gtk_window_move(GTK_WINDOW(b->fin), x, y); }

    GdkWindow *g = gtk_widget_get_window(b->fin);
    if (!g) return;
    gulong s[12] = { 0 }; int sc = gtk_widget_get_scale_factor(b->fin);
    if (!b->autonascondi) {
        int L, H; GdkRectangle t = { 0, 0, 0, 0 };
        GdkDisplay *dp = gdk_display_get_default();
        for (int i = 0; i < gdk_display_get_n_monitors(dp); i++) {
            GdkRectangle q; gdk_monitor_get_geometry(gdk_display_get_monitor(dp, i), &q); gdk_rectangle_union(&t, &q, &t);
        }
        L = t.x + t.width; H = t.y + t.height;
        int e = b->spessore + mg;
        if (!strcmp(b->lato, "sinistra")) { s[0] = m.x + e; s[4] = m.y; s[5] = m.y + m.height - 1; }
        else if (!strcmp(b->lato, "destra")) { s[1] = L - m.x - m.width + e; s[6] = m.y; s[7] = m.y + m.height - 1; }
        else if (!strcmp(b->lato, "alto")) { s[2] = m.y + e; s[8] = m.x; s[9] = m.x + m.width - 1; }
        else { s[3] = H - m.y - m.height + e; s[10] = m.x; s[11] = m.x + m.width - 1; }
        for (int i = 0; i < 12; i++) s[i] *= sc;
    }
    if (b->riservato && !memcmp(s, b->strut, sizeof s)) return;      /* scriverlo di nuovo farebbe ricalcolare lo spazio a tutte le finestre */
    memcpy(b->strut, s, sizeof s); b->riservato = TRUE;
    gdk_property_change(g, gdk_atom_intern("_NET_WM_STRUT_PARTIAL", FALSE), gdk_atom_intern("CARDINAL", FALSE), 32, GDK_PROP_MODE_REPLACE, (guchar *)s, 12);
    gdk_property_change(g, gdk_atom_intern("_NET_WM_STRUT", FALSE), gdk_atom_intern("CARDINAL", FALSE), 32, GDK_PROP_MODE_REPLACE, (guchar *)s, 4);
}

/* Lo spazio fra i pezzi lascia passare i clic a cio che sta sotto */
static gboolean aggiorna_forma(gpointer p)
{
    Barra *b = p; b->forma = 0;
    GdkWindow *g = gtk_widget_get_window(b->fin);
    if (!g) return G_SOURCE_REMOVE;
    if (!b->piena) colloca(b);
    if (b->autonascondi) return G_SOURCE_REMOVE;
    cairo_region_t *r = cairo_region_create();
    for (GList *l = b->pezzi; l; l = l->next) {
        GtkAllocation a; int x = 0, y = 0;
        gtk_widget_get_allocation(l->data, &a);
        if (!gtk_widget_is_visible(l->data) || !gtk_widget_translate_coordinates(l->data, b->fin, 0, 0, &x, &y)) continue;
        a.x = x; a.y = y;
        cairo_region_union_rectangle(r, &a);
    }
    gdk_window_input_shape_combine_region(g, r, 0, 0);
    cairo_region_destroy(r);
    return G_SOURCE_REMOVE;
}
static void ridimensionato(GtkWidget *w, GtkAllocation *a, gpointer p)
{
    (void)w; (void)a; Barra *b = p;
    if (!b->forma) b->forma = g_idle_add(aggiorna_forma, b);
}

static gboolean nascondi_dopo(gpointer p)
{
    Barra *b = p; b->timer = 0;
    if (popup_aperti) return G_SOURCE_REMOVE;
    GdkWindow *g = gtk_widget_get_window(b->fin); int x = -1, y = -1;
    if (g && !b->nascosta) gdk_window_get_device_position(g, gdk_seat_get_pointer(gdk_display_get_default_seat(gdk_window_get_display(g))), &x, &y, NULL);
    if (g && x >= 0 && y >= 0 && x < gdk_window_get_width(g) && y < gdk_window_get_height(g)) return G_SOURCE_REMOVE;      /* il cursore e sopra: ci pensera quando esce */
    b->nascosta = TRUE; colloca(b);
    return G_SOURCE_REMOVE;
}
static void mostra_barra(Barra *b)
{
    if (b->timer) { g_source_remove(b->timer); b->timer = 0; }
    if (b->nascosta) { b->nascosta = FALSE; colloca(b); }
}
static gboolean mouse_barra(GtkWidget *w, GdkEventCrossing *e, gpointer p)
{
    (void)w; Barra *b = p;
    if (e->detail == GDK_NOTIFY_INFERIOR) return FALSE;
    if (e->type == GDK_ENTER_NOTIFY) mostra_barra(b);
    else if (!b->timer) b->timer = g_timeout_add(500, nascondi_dopo, b);
    return FALSE;
}

static void apri_preferenze(void)
{
    char *exe = g_file_read_link("/proc/self/exe", NULL), *q = g_shell_quote(exe), *c = g_strconcat(q, " --preferenze pannello", NULL);
    vetro_lancia(c);
    g_free(c); g_free(q); g_free(exe);
}
static gboolean pianifica_ricarica(gpointer x);

static gboolean clic_barra(GtkWidget *w, GdkEventButton *e, gpointer p)
{
    (void)w; (void)p;
    if (e->button != 3 || e->type != GDK_BUTTON_PRESS) return FALSE;
    static GtkWidget *m;
    if (!m) {
        m = g_object_ref_sink(gtk_menu_new());
        GtkWidget *a = gtk_menu_item_new_with_label(T("Personalizza il pannello…", "Customize the panel…")), *r = gtk_menu_item_new_with_label(T("Ricarica", "Reload"));
        g_signal_connect(a, "activate", G_CALLBACK(apri_preferenze), NULL);
        g_signal_connect_swapped(r, "activate", G_CALLBACK(pianifica_ricarica), NULL);
        gtk_menu_shell_append(GTK_MENU_SHELL(m), a); gtk_menu_shell_append(GTK_MENU_SHELL(m), r);
        gtk_widget_show_all(m);
    }
    gtk_menu_popup_at_pointer(GTK_MENU(m), (GdkEvent *)e);
    return TRUE;
}

static void barra_via(gpointer p)
{
    Barra *b = p;
    if (b->timer) g_source_remove(b->timer);
    if (b->forma) g_source_remove(b->forma);
    b->timer = b->forma = 0;
    GtkWidget *f = b->fin;
    g_signal_handlers_disconnect_by_data(f, b);
    gtk_widget_destroy(f);
    g_list_free(b->pezzi); g_free(b->lato); g_free(b->allinea); g_free(b);
}

/* Un pezzo senza nulla da mostrare sparisce */
static void visibilita(GtkWidget *w, GParamSpec *ps, GtkWidget *pezzo)
{
    (void)w; (void)ps; gboolean v = FALSE;
    GList *f = gtk_container_get_children(GTK_CONTAINER(pezzo));
    for (GList *i = f; i; i = i->next) v |= gtk_widget_get_visible(i->data);
    g_list_free(f);
    gtk_widget_set_visible(pezzo, v);
}

/* "menu,lanciatori | finestre" -> due pezzi */
static GtkWidget *crea_zona(Barra *b, const char *g, const char *chiave, GtkOrientation o, int spazio, gboolean *si_espande)
{
    char *s = g_key_file_get_string(conf, g, chiave, NULL);
    if (!s) return NULL;
    GtkWidget *zona = gtk_box_new(o, spazio); gboolean qualcosa = FALSE;
    char **pz = g_strsplit(s, "|", -1);
    for (int i = 0; pz[i]; i++) {
        GtkWidget *pezzo = gtk_box_new(o, 0); int n = 0; gboolean esp = FALSE;
        gtk_style_context_add_class(gtk_widget_get_style_context(pezzo), "pezzo");
        char **id = g_strsplit_set(pz[i], ",;", -1);
        for (int j = 0; id[j]; j++) {
            if (!*g_strstrip(id[j])) continue;
            GtkWidget *w = crea_plugin(id[j], b);
            if (!w) continue;
            g_object_set_data_full(G_OBJECT(w), "vetro-id", g_strdup(id[j]), g_free);
            gboolean e = o == GTK_ORIENTATION_HORIZONTAL ? gtk_widget_get_hexpand(w) : gtk_widget_get_vexpand(w);
            gtk_box_pack_start(GTK_BOX(pezzo), w, e, e, 0);
            if (!gtk_widget_get_no_show_all(w)) gtk_widget_show_all(w);
            g_signal_connect_object(w, "notify::visible", G_CALLBACK(visibilita), pezzo, 0);
            esp |= e; n++;
        }
        g_strfreev(id);
        if (n) { gtk_widget_set_no_show_all(pezzo, TRUE); visibilita(NULL, NULL, pezzo); gtk_box_pack_start(GTK_BOX(zona), pezzo, esp, esp, 0); b->pezzi = g_list_prepend(b->pezzi, pezzo); qualcosa = TRUE; *si_espande |= esp; }
        else { g_object_ref_sink(pezzo); gtk_widget_destroy(pezzo); g_object_unref(pezzo); }
    }
    g_strfreev(pz); g_free(s);
    if (!qualcosa) { g_object_ref_sink(zona); gtk_widget_destroy(zona); g_object_unref(zona); return NULL; }
    return zona;
}

static int num(const char *g, const char *k, int def)
{
    GError *e = NULL; int n = g_key_file_get_integer(conf, g, k, &e);
    if (e) { g_error_free(e); return def; }
    return n;
}

/* Schermi stretti: se non ci sta tutto si rinuncia prima ai grafici, poi agli spazi, poi ai lanciatori.
 * La configurazione non cambia: su uno schermo piu largo tornano da soli. */
static void sfoltisci(Barra *b, gboolean v)
{
    static const char *const RINUNCE[] = { "sistema", "temperatura", "spazi", "lanciatori" };
    int posto = (v ? b->mon.height : b->mon.width) - 2 * b->margine - 120;      /* 120: un minimo per le finestre aperte */
    for (guint k = 0; k < G_N_ELEMENTS(RINUNCE); k++) {
        GtkRequisition r; gtk_widget_get_preferred_size(b->corpo, &r, NULL);
        if ((v ? r.height : r.width) <= posto) return;
        for (GList *p = b->pezzi; p; p = p->next) {
            GList *f = gtk_container_get_children(GTK_CONTAINER(p->data));
            for (GList *i = f; i; i = i->next) if (!g_strcmp0(g_object_get_data(i->data, "vetro-id"), RINUNCE[k])) gtk_widget_hide(i->data);
            g_list_free(f);
        }
    }
}

static void crea_barra(const char *g)
{
    static const char *lati[] = { "alto", "basso", "sinistra", "destra", NULL };
    Barra *b = g_new0(Barra, 1);
    b->lato = g_key_file_get_string(conf, g, "posizione", NULL);
    if (!b->lato || !g_strv_contains(lati, b->lato)) { g_free(b->lato); b->lato = g_strdup("basso"); }
    b->allinea = g_key_file_get_string(conf, g, "allineamento", NULL);
    if (!b->allinea) b->allinea = g_strdup("centro");
    b->spessore = vetro_px(CLAMP(num(g, "spessore", 38), 20, 128));
    b->margine = CLAMP(num(g, "margine", 8), 0, 200);
    b->piena = si(conf, g, "larghezza_piena", TRUE);
    b->autonascondi = si(conf, g, "nascondi", FALSE);
    int spazio = CLAMP(num(g, "spazio", 8), 0, 200), nm = num(g, "monitor", -1);
    gboolean v = !strcmp(b->lato, "sinistra") || !strcmp(b->lato, "destra");
    GtkOrientation o = v ? GTK_ORIENTATION_VERTICAL : GTK_ORIENTATION_HORIZONTAL;

    GdkDisplay *dp = gdk_display_get_default();
    GdkMonitor *m = nm >= 0 ? gdk_display_get_monitor(dp, nm) : gdk_display_get_primary_monitor(dp);
    if (!m) m = gdk_display_get_monitor(dp, 0);
    if (m) gdk_monitor_get_geometry(m, &b->mon);

    b->fin = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    GtkWindow *w = GTK_WINDOW(b->fin);
    g_object_set_data(G_OBJECT(b->fin), "barra", b);
    rendi_trasparente(b->fin);
    gtk_window_set_title(w, "vetro-pannello");
    gtk_window_set_type_hint(w, GDK_WINDOW_TYPE_HINT_DOCK);
    gtk_window_set_decorated(w, FALSE); gtk_window_set_accept_focus(w, FALSE);
    gtk_window_set_skip_taskbar_hint(w, TRUE); gtk_window_set_skip_pager_hint(w, TRUE);
    gtk_window_stick(w);   /* il tipo DOCK basta: "sempre in primo piano" coprirebbe lo schermo intero */
    gtk_style_context_add_class(gtk_widget_get_style_context(b->fin), "vetro-barra");
    if (v) gtk_style_context_add_class(gtk_widget_get_style_context(b->fin), "verticale");
    gtk_widget_add_events(b->fin, GDK_BUTTON_PRESS_MASK | GDK_ENTER_NOTIFY_MASK | GDK_LEAVE_NOTIFY_MASK);

    b->corpo = gtk_box_new(o, spazio);
    gtk_container_add(GTK_CONTAINER(b->fin), b->corpo);
    gboolean e1 = FALSE, e2 = FALSE, e3 = FALSE;
    GtkWidget *z1 = crea_zona(b, g, "inizio", o, spazio, &e1), *z2 = crea_zona(b, g, "centro", o, spazio, &e2), *z3 = crea_zona(b, g, "fine", o, spazio, &e3);
    if (z1) gtk_box_pack_start(GTK_BOX(b->corpo), z1, e1, e1, 0);
    if (z2) { if (e2) gtk_box_pack_start(GTK_BOX(b->corpo), z2, TRUE, TRUE, 0); else gtk_box_set_center_widget(GTK_BOX(b->corpo), z2); }
    if (z3) gtk_box_pack_end(GTK_BOX(b->corpo), z3, e3, e3, 0);

    g_signal_connect(b->fin, "size-allocate", G_CALLBACK(ridimensionato), b);
    g_signal_connect(b->fin, "button-press-event", G_CALLBACK(clic_barra), b);
    if (b->autonascondi) {
        g_signal_connect(b->fin, "enter-notify-event", G_CALLBACK(mouse_barra), b);
        g_signal_connect(b->fin, "leave-notify-event", G_CALLBACK(mouse_barra), b);
        b->timer = g_timeout_add(1500, nascondi_dopo, b);
    }
    gtk_widget_set_size_request(b->fin, v ? b->spessore : -1, v ? -1 : b->spessore);
    gtk_widget_show_all(b->corpo);
    gtk_widget_realize(b->fin);
    sfoltisci(b, v);
    colloca(b);
    gtk_widget_show(b->fin);
    barre = g_list_prepend(barre, b);
}

static char *senza_aspetto(GKeyFile *c)      /* il testo della configurazione, tolti i soli colori */
{
    char *t = g_key_file_to_data(c, NULL, NULL), *r; GKeyFile *k = g_key_file_new(); g_key_file_load_from_data(k, t, -1, G_KEY_FILE_NONE, NULL); g_free(t);
    g_key_file_remove_group(k, "aspetto", NULL); r = g_key_file_to_data(k, NULL, NULL); g_key_file_unref(k); return r;
}
static gboolean tutto;      /* rifare le barre anche se la configurazione e la stessa: monitor cambiati, stile.css, richiesta esplicita */
static gboolean ricarica(gpointer x)
{
    (void)x; ricarica_id = 0; gboolean rifa = tutto || !barre || emergenza || (esclusi && *esclusi); tutto = FALSE;
    GKeyFile *n = g_key_file_new(); GError *e = NULL;
    if (!g_key_file_load_from_file(n, file_conf, G_KEY_FILE_NONE, &e)) {
        g_warning("%s: %s", file_conf, e->message); g_error_free(e);
        if (conf) { g_key_file_unref(n); return G_SOURCE_REMOVE; }   /* resta quella valida */
        g_key_file_load_from_data(n, "[barra:principale]\ninizio=menu\ncentro=finestre\nfine=vassoio,orologio\n", -1, G_KEY_FILE_NONE, NULL);
    }
    double te, f = vetro_ingrandimento(n, &te); if (f != ingr || te != ingr_testo) { rifa = TRUE; ingr = f; ingr_testo = te; }
    if (!rifa) {
        vetro_modi_sovrapponi(n); char *a = senza_aspetto(n), *b = senza_aspetto(conf); gboolean uguali = !strcmp(a, b); g_free(a); g_free(b);
        if (uguali) { g_key_file_unref(conf); conf = n; vetro_colori(conf, TRUE); applica_stile(); return G_SOURCE_REMOVE; }      /* solo colori, vetro o tempi: i plugin restano dove sono */
    }
    g_list_free_full(barre, barra_via); barre = NULL;
    if (conf) g_key_file_unref(conf);
    conf = n;
    if (emergenza) { g_key_file_unref(conf); conf = g_key_file_new(); g_key_file_load_from_data(conf, emergenza > 1 ? "[barra:emergenza]\nfine=emergenza\n" : "[barra:emergenza]\ninizio=menu\ncentro=finestre\nfine=vassoio,orologio | emergenza\n", -1, 0, NULL); }
    else if (rifa) vetro_modi_sovrapponi(conf);
    if (!emergenza && esclusi && *esclusi) { char **q = g_key_file_get_groups(conf, NULL); for (int i = 0; q[i]; i++) if (g_str_has_prefix(q[i], "barra:") && si(conf, q[i], "attiva", TRUE)) { char *f = g_key_file_get_string(conf, q[i], "fine", NULL), *w = g_strconcat(f ? f : "", f && *f ? " | " : "", "emergenza", NULL); g_key_file_set_string(conf, q[i], "fine", w); g_free(f); g_free(w); break; } g_strfreev(q); }
    vetro_colori(conf, TRUE); applica_stile();
    char **gr = g_key_file_get_groups(conf, NULL); gboolean una = FALSE; for (int i = 0; gr[i]; i++) una |= g_str_has_prefix(gr[i], "barra:");
    if (!una) { g_strfreev(gr); g_key_file_set_string(conf, "barra:1", "inizio", "menu"); g_key_file_set_string(conf, "barra:1", "centro", "finestre"); g_key_file_set_string(conf, "barra:1", "fine", "vassoio,orologio"); gr = g_key_file_get_groups(conf, NULL); }      /* file vuoto o svuotato: non si resta senza pannello */
    for (int i = 0; gr[i]; i++)
        if (g_str_has_prefix(gr[i], "barra:") && si(conf, gr[i], "attiva", TRUE)) crea_barra(gr[i]);
    g_strfreev(gr);
    return G_SOURCE_REMOVE;
}
static void ricarica_ora(void) { if (ricarica_id) g_source_remove(ricarica_id); ricarica(NULL); }
static void colori_cambiati(void) { if (conf && vetro_colori(conf, FALSE)) applica_stile(); }
static gboolean esegui_azione(const char *n) { Azione *a = g_hash_table_lookup(azioni, n); if (a) a->f(a->w); return a != NULL; }
static gboolean modi_riletti(gpointer x) { (void)x; if (!emergenza) vetro_modi_riletti(); return G_SOURCE_REMOVE; }
static void rileggi_dopo(void) { if (ricarica_id) g_source_remove(ricarica_id); ricarica_id = g_timeout_add(60, ricarica, NULL); }
static gboolean pianifica_ricarica(gpointer x) { (void)x; tutto = TRUE; rileggi_dopo(); return TRUE; }
static void file_cambiato(GFileMonitor *m, GFile *f, GFile *a, GFileMonitorEvent ev, gpointer x)
{
    (void)m; (void)x;
    if (ev != G_FILE_MONITOR_EVENT_CHANGES_DONE_HINT && ev != G_FILE_MONITOR_EVENT_RENAMED && ev != G_FILE_MONITOR_EVENT_CREATED) return;
    char *n1 = g_file_get_basename(f), *n2 = a ? g_file_get_basename(a) : NULL;
    if (!g_strcmp0(n1, "pannello.ini") || !g_strcmp0(n2, "pannello.ini") || !g_strcmp0(n1, "stile.css") || !g_strcmp0(n2, "stile.css")) { if (emergenza || (esclusi && *esclusi)) riprova(); if (!g_strcmp0(n1, "stile.css") || !g_strcmp0(n2, "stile.css")) tutto = TRUE; rileggi_dopo(); }      /* corretta la configurazione, si riprova da soli */
    if (!g_strcmp0(n1, "ambienti.ini") || !g_strcmp0(n2, "ambienti.ini")) { static guint t; if (t) { GSource *q = g_main_context_find_source_by_id(NULL, t); if (q) g_source_destroy(q); } t = g_timeout_add(80, modi_riletti, NULL); }
    g_free(n1); g_free(n2);
}

/* ================= comandi via D-Bus ================= */
static void metodo(GDBusConnection *c, const char *s, const char *o, const char *i, const char *m, GVariant *p, GDBusMethodInvocation *inv, gpointer x)
{
    (void)c; (void)s; (void)o; (void)i; (void)m; (void)x;
    const char *n; g_variant_get(p, "(&s)", &n);
    Azione *a = g_hash_table_lookup(azioni, n); gboolean ok = TRUE;
    if (!strcmp(n, "ricarica")) pianifica_ricarica(NULL);
    else if (!strcmp(n, "esci")) gtk_main_quit();
    else if (a) a->f(a->w);
    else if (!emergenza && vetro_modi_azione(n)) ;
    else ok = FALSE;
    g_dbus_method_invocation_return_value(inv, g_variant_new("(b)", ok));
}
static void nome_perso(GDBusConnection *c, const char *n, gpointer x)
{
    (void)c; (void)n; (void)x;
    g_printerr(T("vetro-pannello è già attivo\n", "vetro-pannello is already running\n"));
    gtk_main_quit();
}
static void nome_avuto(GDBusConnection *c, const char *n, gpointer x)
{
    (void)n; (void)x;
    static const char xml[] = "<node><interface name='org.vetro.Pannello'><method name='Azione'><arg type='s' direction='in'/><arg type='b' direction='out'/></method></interface></node>";
    static const GDBusInterfaceVTable vt = { .method_call = metodo };
    GDBusNodeInfo *ni = g_dbus_node_info_new_for_xml(xml, NULL);
    g_dbus_connection_register_object(c, "/org/vetro/Pannello", ni->interfaces[0], &vt, NULL, NULL, NULL);
    ricarica(NULL); if (!emergenza) { vetro_modi_avvia(ricarica_ora, esegui_azione); vetro_colori_segui(colori_cambiati); }
}

static int invia(const char *azione)
{
    GError *e = NULL; gboolean ok = FALSE;
    GDBusConnection *c = g_bus_get_sync(G_BUS_TYPE_SESSION, NULL, &e);
    GVariant *r = c ? g_dbus_connection_call_sync(c, "org.vetro.Pannello", "/org/vetro/Pannello", "org.vetro.Pannello", "Azione",
        g_variant_new("(s)", azione), G_VARIANT_TYPE("(b)"), G_DBUS_CALL_FLAGS_NO_AUTO_START, 3000, NULL, &e) : NULL;
    if (!r || !(g_variant_get(r, "(b)", &ok), ok)) if (g_str_has_prefix(azione, "finestra-")) { char *x = g_file_read_link("/proc/self/exe", NULL), *d = g_path_get_dirname(x ? x : "."), *f = g_build_filename(d, "vetro-finestre", NULL); execl(f, f, "altra", (char *)NULL); }      /* senza pannello, Alt+Tab deve funzionare lo stesso */
    if (!r) { g_printerr(T("Il pannello non risponde: %s\n", "The panel is not responding: %s\n"), e->message); return 1; }
    g_variant_get(r, "(b)", &ok);
    if (!ok) g_printerr(T("Azione sconosciuta: %s\n", "Unknown action: %s\n"), azione);
    return !ok;
}

/* Un plugin difettoso puo far cadere il pannello: questo processo minimo lo riavvia.
 * Alla terza caduta in un minuto smette di riprovare uguale: se le tracce portano a
 * un plugin toglie quello, altrimenti parte un pannello essenziale, poi uno senza plugin. */
static volatile pid_t figlio; static int filo[2] = { -1, -1 };
static void inoltra(int s) { if (figlio > 0) kill(figlio, s); }
static void caduta(int s)
{
#if defined(__GLIBC__)
    void *v[64]; int n = backtrace(v, 64); size_t l = cartella_plugin ? strlen(cartella_plugin) : 0; Dl_info q;
    for (int i = 0; l && i < n; i++) if (dladdr(v[i], &q) && q.dli_fname && !strncmp(q.dli_fname, cartella_plugin, l)) { const char *b = strrchr(q.dli_fname, '/') + 1; if (write(filo[1], b, strcspn(b, "."))) { } break; }
#endif
    raise(s);      /* SA_RESETHAND: ora vale l'effetto normale */
}
static void sorveglia(void)
{
    int cadute = 0, livello = 0, volte = 0; time_t da = time(NULL); char via[256] = "", ultimo[64] = "";
    signal(SIGTERM, inoltra); signal(SIGINT, inoltra); signal(SIGCHLD, SIG_DFL);      /* ereditato come "ignora", waitpid non vedrebbe le cadute */
    for (;;) {
        if (pipe2(filo, O_CLOEXEC | O_NONBLOCK)) filo[0] = filo[1] = -1;
        figlio = fork();
        if (figlio <= 0) {
            signal(SIGTERM, SIG_DFL); signal(SIGINT, SIG_DFL);
            prctl(PR_SET_PDEATHSIG, SIGTERM); esclusi = g_strdup(via); emergenza = livello;
#if defined(__GLIBC__)
            void *v[2]; backtrace(v, 2);      /* la prima volta alloca memoria: meglio adesso */
#endif
            static char pila[65536]; stack_t p = { .ss_sp = pila, .ss_size = sizeof pila }; sigaltstack(&p, NULL); struct sigaction a = { .sa_handler = caduta, .sa_flags = SA_RESETHAND | SA_ONSTACK | SA_NODEFER }; static const int S[] = { SIGSEGV, SIGBUS, SIGABRT, SIGFPE, SIGILL, SIGTRAP }; for (guint i = 0; i < G_N_ELEMENTS(S); i++) sigaction(S[i], &a, NULL);
            return;
        }
        int st = 0; while (waitpid(figlio, &st, 0) < 0) if (errno != EINTR) exit(1);
        char chi[64] = ""; if (filo[0] >= 0) { ssize_t n = read(filo[0], chi, sizeof chi - 1); chi[n > 0 ? n : 0] = 0; close(filo[0]); close(filo[1]); }
        if (WIFEXITED(st) && WEXITSTATUS(st) == RIPROVA) { cadute = livello = 0; *via = 0; da = time(NULL); continue; }
        if (WIFEXITED(st) || WTERMSIG(st) == SIGTERM || WTERMSIG(st) == SIGINT) exit(WIFEXITED(st) ? WEXITSTATUS(st) : 0);
        if (time(NULL) - da > 60) { da = time(NULL); cadute = 0; }
        fprintf(stderr, T("vetro-pannello caduto (segnale %d%s%s), lo riavvio\n", "vetro-pannello crashed (signal %d%s%s), restarting it\n"), WTERMSIG(st), *chi ? ", plugin " : "", chi);
        volte = *chi && !strcmp(chi, ultimo) ? volte + 1 : 1; g_strlcpy(ultimo, chi, sizeof ultimo);
        if (++cadute >= 3) {
            if (*chi && volte >= 2 && !livello && strlen(via) + strlen(chi) + 2 < sizeof via) { if (*via) strcat(via, ","); strcat(via, chi); fprintf(stderr, T("Riparto senza il plugin %s\n", "Restarting without the %s plugin\n"), chi); }
            else if (++livello > 2) { fprintf(stderr, T("Cade anche senza plugin: mi fermo\n", "It crashes even without plugins: giving up\n")); exit(1); } else fprintf(stderr, T("Troppe cadute: pannello di emergenza (%d)\n", "Too many crashes: emergency panel (%d)\n"), livello);
            cadute = 0; da = time(NULL);
        }
        g_usleep(cadute == 1 ? 200000 : 600000);
    }
}

int main(int argc, char **argv)
{
    char *exe = g_file_read_link("/proc/self/exe", NULL), *dir = g_path_get_dirname(exe ? exe : argv[0]);
    char *cand[] = { g_build_filename(g_get_home_dir(), ".local/lib/vetro/plugin", NULL), g_build_filename(dir, "../lib/vetro/plugin", NULL), g_build_filename(dir, "plugin", NULL) };
    const char *amb = g_getenv("VETRO_PLUGIN");
    cartella_plugin = g_strdup(amb);
    for (int i = 0; i < 3 && !cartella_plugin; i++) if (g_file_test(cand[i], G_FILE_TEST_IS_DIR)) cartella_plugin = g_strdup(cand[i]);
    if (!cartella_plugin) cartella_plugin = g_strdup(cand[0]);

    if (argc > 1) {
        if (!strcmp(argv[1], "--preferenze")) return vetro_preferenze(argc, argv, cartella_plugin);
        if (g_str_has_prefix(argv[1], "--") && strcmp(argv[1], "--help")) return invia(argv[1] + 2);
        g_print(T("Uso: vetro-pannello [--AZIONE | --ricarica | --preferenze [PAGINA] | --esci]\n"
                "Azioni, se il loro plugin è nel pannello: menu legenda appunti notifiche non-disturbare controlli luce-notturna\n"
                "  musica-pausa musica-avanti musica-indietro panoramica disposizioni disposizione-1 ... disposizione-4\n"
                "  finestra-dopo finestra-prima luminosita-su luminosita-giu ambienti\n"
                "Sempre: ambiente-1 ... ambiente-9, ambiente-dopo, ambiente-base, profilo-normale, profilo-batteria, profilo-gioco, profilo-presentazione\n", "Usage: vetro-pannello [--ACTION | --ricarica (reload) | --preferenze [PAGE] (settings) | --esci (quit)]\n"
        "Actions, if their plugin is in the panel: menu legenda appunti notifiche non-disturbare controlli luce-notturna\n"
        "  musica-pausa musica-avanti musica-indietro panoramica disposizioni disposizione-1 ... disposizione-4\n"
        "  finestra-dopo finestra-prima luminosita-su luminosita-giu ambienti\n"
        "Always: ambiente-1 ... ambiente-9, ambiente-dopo, ambiente-base, profilo-normale, profilo-batteria, profilo-gioco, profilo-presentazione\n"));
        return 0;
    }
    sorveglia();
    if (!g_getenv("QT_QPA_PLATFORMTHEME")) { char *a = g_find_program_in_path("qt5ct"), *b = g_find_program_in_path("qt6ct"); if (a || b) g_setenv("QT_QPA_PLATFORMTHEME", a ? "qt5ct" : "qt6ct", TRUE); g_free(a); g_free(b); }      /* vale per i programmi avviati da qui; per gli altri c'e ~/.xprofile */
    gdk_set_allowed_backends("x11");
    gtk_init(&argc, &argv);
    GTK_MENU_SHELL_CLASS(g_type_class_ref(GTK_TYPE_MENU))->get_popup_delay = attesa_sottomenu;
    char *cc = g_build_filename(g_get_user_config_dir(), "vetro", NULL);
    g_mkdir_with_parents(cc, 0700);
    file_conf = g_build_filename(cc, "pannello.ini", NULL);
    file_stile = g_build_filename(cc, "stile.css", NULL);
    moduli = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
    azioni = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);

    GFile *f = g_file_new_for_path(cc);
    GFileMonitor *mon = g_file_monitor_directory(f, G_FILE_MONITOR_WATCH_MOVES, NULL, NULL);
    if (mon) g_signal_connect(mon, "changed", G_CALLBACK(file_cambiato), NULL);
    GdkScreen *s = gdk_screen_get_default();
    g_signal_connect_swapped(s, "monitors-changed", G_CALLBACK(pianifica_ricarica), NULL);
    g_signal_connect_swapped(s, "size-changed", G_CALLBACK(pianifica_ricarica), NULL);
    g_signal_connect(gtk_settings_get_default(), "notify::gtk-xft-dpi", G_CALLBACK(rileggi_dopo), NULL);
    g_bus_own_name(G_BUS_TYPE_SESSION, "org.vetro.Pannello", G_BUS_NAME_OWNER_FLAGS_DO_NOT_QUEUE, NULL, nome_avuto, nome_perso, NULL, NULL);
    gtk_main();
    g_list_free_full(barre, barra_via);
    return 0;
}
