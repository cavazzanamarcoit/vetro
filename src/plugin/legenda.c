/* SPDX-License-Identifier: GPL-3.0-only */
/* Legenda: un pulsante che mostra tutte le scorciatoie in uso, lette al momento. */
#include "vetro-lingua.h"
#include "vetro-azioni.h"
#include "vetro-plugin.h"
G_MODULE_EXPORT const char vetro_nome[] = D("Legenda dei tasti", "Keyboard guide");
G_MODULE_EXPORT const char vetro_opzioni[] =
    D("icona|testo|input-keyboard-symbolic|Icona\n"
    "colonne|scala 1 4 1|3|Colonne\n"
    "altre|si-no|si|Mostra anche le scorciatoie personali", "icona|testo|input-keyboard-symbolic|Icon\ncolonne|scala 1 4 1|3|Columns\naltre|si-no|si|Show custom shortcuts too");

typedef struct { GtkWidget *b, *pop, *corpo; VetroContesto *c; } Leg;

static void classe(GtkWidget *w, const char *k) { gtk_style_context_add_class(gtk_widget_get_style_context(w), k); }
static GtkWidget *combinazione(const char *acc)      /* Super+C diventa due tasti disegnati */
{
    GtkWidget *b = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 3); guint k; GdkModifierType m; char *base, *mod;
    if (!leggibile(acc, &k, &m)) { base = g_strdup(acc); mod = g_strdup(""); } else { base = nome_tasto(k, m); mod = m ? gtk_accelerator_get_label(0, m) : g_strdup(""); }
    char **v = g_strsplit(mod, "+", -1);
    for (int i = 0; v[i]; i++) if (*v[i]) { GtkWidget *l = gtk_label_new(v[i]); classe(l, "tasto"); gtk_box_pack_start(GTK_BOX(b), l, FALSE, FALSE, 0); }
    GtkWidget *l = gtk_label_new(base); classe(l, "tasto"); gtk_box_pack_start(GTK_BOX(b), l, FALSE, FALSE, 0);
    g_strfreev(v); g_free(base); g_free(mod); gtk_widget_set_valign(b, GTK_ALIGN_CENTER);
    return b;
}
static GtkWidget *riga(const char *nome, GtkWidget *tasti)
{
    GtkWidget *r = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 14), *l = gtk_label_new(nome); gtk_label_set_xalign(GTK_LABEL(l), 0); gtk_label_set_ellipsize(GTK_LABEL(l), PANGO_ELLIPSIZE_END); gtk_label_set_max_width_chars(GTK_LABEL(l), 34);
    gtk_box_pack_start(GTK_BOX(r), l, TRUE, TRUE, 0); gtk_box_pack_end(GTK_BOX(r), tasti, FALSE, FALSE, 0);
    return r;
}
static GtkWidget *sezione(const char *t) { GtkWidget *b = gtk_box_new(GTK_ORIENTATION_VERTICAL, 3), *l = gtk_label_new(t); gtk_label_set_xalign(GTK_LABEL(l), 0); classe(l, "sezione-tasti"); gtk_box_pack_start(GTK_BOX(b), l, FALSE, FALSE, 0); return b; }
static gboolean conosciuta(const char *v) { for (int i = 0; i < N_AZIONI; i++) if (AZIONI[i].val) { if (stessa_azione(i, v)) return TRUE; } return FALSE; }
static void cambia(GtkWidget *b, Leg *g) { (void)b; vetro_popup_chiudi(g->pop); char *c = g_strdup_printf("'%s/.local/bin/vetro-pannello' --preferenze scorciatoie", g_get_home_dir()); vetro_lancia(c); g_free(c); }
static void riempi(Leg *g)
{
    gtk_container_foreach(GTK_CONTAINER(g->corpo), (GtkCallback)(void (*)(void))gtk_widget_destroy, NULL);
    GVariant *t = tutti_i_tasti(); GList *sez = NULL; GtkWidget *s = NULL; int righe = 0, tot = 0, nc = CLAMP(vetro_numero(g->c, "colonne", 3), 1, 4);
    GdkRectangle sc; gdk_monitor_get_workarea(gdk_display_get_monitor_at_window(gtk_widget_get_display(g->b), gtk_widget_get_window(g->b)), &sc); nc = CLAMP((sc.width - 60) / 335, 1, nc);      /* meno colonne sugli schermi stretti */
#define CHIUDI_SEZ() do { if (s && righe) { g_object_set_data(G_OBJECT(s), "righe", GINT_TO_POINTER(righe + 2)); sez = g_list_append(sez, s); tot += righe + 2; } else if (s) { g_object_ref_sink(s); g_object_unref(s); } } while (0)
    char *f = g_build_filename(g_get_user_config_dir(), "vetro", "finestre.ini", NULL), *ini = NULL; g_file_get_contents(f, &ini, NULL, NULL); gboolean misura = ini && g_regex_match_simple("^ *tasti_misura *= *si", ini, G_REGEX_MULTILINE, 0); g_free(f); g_free(ini);      /* + e - del tastierino non passano da XFCE */
    for (int i = 0; i < N_AZIONI; i++) {
        if (!AZIONI[i].val) { CHIUDI_SEZ(); s = sezione(TD(AZIONI[i].nome)); righe = 0; continue; }
        GList *l = tasti_azione(t, i); int n = 0; GtkWidget *b = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 9); gboolean menu = !strcmp(AZIONI[i].val, "@vetro-pannello --menu");
        if (menu) { gboolean si = !g_key_file_has_key(g->c->conf, "menu", "tasto_super", NULL); char *x = si ? NULL : g_key_file_get_string(g->c->conf, "menu", "tasto_super", NULL); if (si || !g_strcmp0(x, "si")) { GtkWidget *q = gtk_label_new("Super"); classe(q, "tasto"); gtk_box_pack_start(GTK_BOX(b), q, FALSE, FALSE, 0); n++; } g_free(x); }
        for (GList *k = l; k && n < 2; k = k->next) { if (di_scorta(tasti_di(k->data)) || (n && strstr(k->data, "XF86"))) continue; gtk_box_pack_start(GTK_BOX(b), combinazione(tasti_di(k->data)), FALSE, FALSE, 0); n++; }
        g_list_free_full(l, g_free); const char *num = !misura ? NULL : !strcmp(AZIONI[i].val, "@vetro-finestre allarga") ? "<Primary><Alt>KP_Add" : !strcmp(AZIONI[i].val, "@vetro-finestre stringi") ? "<Primary><Alt>KP_Subtract" : NULL; if (num) { gtk_box_pack_start(GTK_BOX(b), combinazione(num), FALSE, FALSE, 0); n++; }
        if (n) { gtk_box_pack_start(GTK_BOX(s), riga(TD(AZIONI[i].nome), b), FALSE, FALSE, 0); righe++; } else { g_object_ref_sink(b); g_object_unref(b); }
    }
    CHIUDI_SEZ(); s = NULL; righe = 0;
    if (t && vetro_si(g->c, "altre", TRUE)) {      /* quelle aggiunte a mano */
        GVariantIter *it; const char *p; GVariant *x; s = sezione(T("Personali", "Custom")); g_variant_get(t, "(a{sv})", &it);
        while (g_variant_iter_loop(it, "{&sv}", &p, &x)) {
            if (!g_str_has_prefix(p, "/commands/custom/") || strchr(p + 17, '/') || strstr(p, "XF86") || di_scorta(tasti_di(p)) || !g_variant_is_of_type(x, G_VARIANT_TYPE_STRING) || conosciuta(g_variant_get_string(x, NULL))) continue;
            const char *v = g_variant_get_string(x, NULL); char *n = g_str_has_prefix(v, g_get_home_dir()) ? g_strconcat("~", v + strlen(g_get_home_dir()), NULL) : g_strdup(v);
            gtk_box_pack_start(GTK_BOX(s), riga(n, combinazione(tasti_di(p))), FALSE, FALSE, 0); righe++; g_free(n);
        }
        g_variant_iter_free(it); CHIUDI_SEZ();
    }
    if (t) g_variant_unref(t);
    GtkWidget *col = NULL; int in = 0, c = 0, resto = tot;
    for (GList *k = sez; k; k = k->next) {
        int r = GPOINTER_TO_INT(g_object_get_data(k->data, "righe")), giusto = (resto + nc - c) / MAX(nc - c, 1);
        if (!col || (c < nc - 1 && in + r / 2 > giusto)) { if (col) { c++; resto -= in; } in = 0; col = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12); gtk_box_pack_start(GTK_BOX(g->corpo), col, TRUE, TRUE, 0); }
        gtk_box_pack_start(GTK_BOX(col), k->data, FALSE, FALSE, 0); in += r;
    }
    g_list_free(sez);
}
static void apri(GtkWidget *b)
{
    Leg *g = g_object_get_data(G_OBJECT(b), "leg");
    if (!g->pop) {
        g->pop = vetro_popup(g->c, b); GtkWidget *x = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12), *o = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10), *t = gtk_label_new(T("Scorciatoie da tastiera", "Keyboard shortcuts")), *k = gtk_button_new_with_label(T("Cambia…", "Change…")), *s = gtk_scrolled_window_new(NULL, NULL);
        classe(t, "titolo-legenda"); classe(k, "voce"); classe(x, "legenda"); gtk_box_pack_start(GTK_BOX(o), t, FALSE, FALSE, 4); gtk_box_pack_end(GTK_BOX(o), k, FALSE, FALSE, 0); g_signal_connect(k, "clicked", G_CALLBACK(cambia), g);
        g->corpo = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 34); g_object_set(g->corpo, "margin", 4, NULL); gtk_container_add(GTK_CONTAINER(s), g->corpo); GtkScrolledWindow *w = GTK_SCROLLED_WINDOW(s);
        GdkRectangle m; GdkDisplay *d = gtk_widget_get_display(b); gdk_monitor_get_workarea(gdk_display_get_monitor_at_window(d, gtk_widget_get_window(b)), &m);
        gtk_scrolled_window_set_policy(w, GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC); gtk_scrolled_window_set_propagate_natural_width(w, TRUE); gtk_scrolled_window_set_propagate_natural_height(w, TRUE); gtk_scrolled_window_set_max_content_width(w, m.width - 80); gtk_scrolled_window_set_max_content_height(w, m.height - 190);
        gtk_box_pack_start(GTK_BOX(x), o, FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(x), s, TRUE, TRUE, 0); gtk_container_add(GTK_CONTAINER(g->pop), x);
    }
    if (!gtk_widget_get_visible(g->pop)) riempi(g);
    vetro_popup_alterna(g->pop);
}
GtkWidget *vetro_crea(VetroContesto *c)
{
    Leg *g = g_new0(Leg, 1); char *i = vetro_testo(c, "icona", "input-keyboard-symbolic"); g->c = c; g->b = vetro_pulsante(i, c->icona, T("Scorciatoie da tastiera", "Keyboard shortcuts")); g_free(i);
    g_object_set_data_full(G_OBJECT(g->b), "leg", g, g_free); g_signal_connect(g->b, "clicked", G_CALLBACK(apri), NULL); vetro_azione("legenda", g->b, apri);
    return g->b;
}
