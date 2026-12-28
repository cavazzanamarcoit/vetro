/* SPDX-License-Identifier: GPL-3.0-only */
/* Ambienti e profili: un pulsante per passare da una configurazione all'altra.
 * Gli ambienti si creano in Impostazioni Vetro > Ambienti. */
#include "vetro-lingua.h"
#include "vetro-utili.h"
G_MODULE_EXPORT const char vetro_nome[] = D("Ambienti e profili", "Environments and profiles");
G_MODULE_EXPORT const char vetro_opzioni[] = D("nome|si-no|no|Mostra il nome accanto all'icona, quando non è quello di base", "nome|si-no|no|Show the name next to the icon, except for the base one");
typedef struct { VetroContesto *c; GtkWidget *b, *ic, *lab, *pop, *cassa; gboolean nome; } Amb;
static const char *const PN[] = { D("Normale", "Normal"), D("Batteria", "Battery"), D("Gioco", "Gaming"), D("Presentazione", "Presentation") }, *const PI[] = { "user-available-symbolic", "battery-good-symbolic", "input-gaming-symbolic", "video-display-symbolic" },
    *const PS[] = { NULL, D("Sfondo fermo, consumi ridotti", "Still wallpaper, lower power use"), D("Sfondo fermo, avvisi in silenzio, schermo sempre acceso, massima potenza", "Still wallpaper, silent notifications, screen always on, full power"), D("Sfondo fermo, avvisi in silenzio, schermo sempre acceso", "Still wallpaper, silent notifications, screen always on") };

static void mostra(GtkWidget *b)
{
    Amb *a = g_object_get_data(G_OBJECT(b), "amb"); const char *n = vetro_ambiente(); int p = vetro_profilo(); char *i = p ? g_strdup(PI[p]) : vetro_ambiente_icona(n), *t = p && n ? g_strdup_printf("%s · %s", n, TD(PN[p])) : g_strdup(n ? n : p ? TD(PN[p]) : T("Ambienti e profili", "Environments and profiles"));
    if (!n && !p) { g_free(i); i = g_strdup("go-home-symbolic"); } gtk_image_set_from_icon_name(GTK_IMAGE(a->ic), i, GTK_ICON_SIZE_MENU); gtk_image_set_pixel_size(GTK_IMAGE(a->ic), a->c->icona); gtk_widget_set_tooltip_text(b, t); classe_se(b, "attiva", n || p); gtk_label_set_text(GTK_LABEL(a->lab), t); gtk_widget_set_visible(a->lab, a->nome && (n || p)); g_free(i); g_free(t);
}
static void scelto(GtkWidget *w, Amb *a) { const char *n = g_object_get_data(G_OBJECT(w), "nome"); int p = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(w), "profilo")); vetro_popup_chiudi(a->pop); if (p) vetro_profilo_imposta(p - 1); else vetro_ambiente_attiva(n); }
static void modifica(GtkWidget *w, Amb *a) { (void)w; vetro_popup_chiudi(a->pop); lancia_compagno("vetro-pannello", "--preferenze ambienti"); }
static GtkWidget *riga(Amb *a, const char *ic, const char *t, const char *sotto, gboolean attivo)
{
    GtkWidget *b = gtk_button_new(), *x = cassa(FALSE, 11), *v = cassa(TRUE, 0); classe(b, "tasto-piano"); gtk_widget_set_can_focus(b, FALSE); metti_in(x, figura(ic, vetro_px(18)), FALSE); GtkWidget *l = scritta(t, attivo ? "forte" : NULL); metti_in(v, l, TRUE); if (sotto) { l = scritta(sotto, "nota"); gtk_label_set_max_width_chars(GTK_LABEL(l), 34); gtk_label_set_line_wrap(GTK_LABEL(l), TRUE); gtk_label_set_ellipsize(GTK_LABEL(l), PANGO_ELLIPSIZE_NONE); metti_in(v, l, FALSE); }
    metti_in(x, v, TRUE); if (attivo) metti_in(x, figura("object-select-symbolic", vetro_px(16)), FALSE); gtk_container_add(GTK_CONTAINER(b), x); if (attivo) classe(b, "pieno"); g_signal_connect(b, "clicked", G_CALLBACK(scelto), a); metti_in(a->cassa, b, FALSE); return b;
}
static void apri(GtkWidget *b)
{
    Amb *a = g_object_get_data(G_OBJECT(b), "amb");
    if (!a->pop) { a->pop = vetro_popup(a->c, b); a->cassa = cassa(TRUE, 3); gtk_widget_set_size_request(a->cassa, vetro_px(290), -1); gtk_container_add(GTK_CONTAINER(a->pop), a->cassa); }
    if (!gtk_widget_get_visible(a->pop)) {
        svuota_cassa(a->cassa); const char *ora = vetro_ambiente(); char **g = vetro_ambienti(); GtkWidget *t = cassa(FALSE, 6), *m = tasto_piano("document-edit-symbolic", NULL, T("Crea e modifica gli ambienti", "Create and edit environments")); metti_in(t, scritta(T("Ambienti", "Environments"), "sezione"), TRUE); g_signal_connect(m, "clicked", G_CALLBACK(modifica), a); metti_in(t, m, FALSE); metti_in(a->cassa, t, FALSE);
        riga(a, "go-home-symbolic", T("Di base", "Base"), *g ? NULL : T("Con la matita ne crei altri: ognuno cambia solo ciò che decidi tu", "Use the pencil to create more: each one changes only what you choose"), !ora);
        for (int i = 0; g[i]; i++) { char *ic = vetro_ambiente_icona(g[i]); g_object_set_data_full(G_OBJECT(riga(a, ic, g[i], NULL, ora && !strcmp(ora, g[i]))), "nome", g_strdup(g[i]), g_free); g_free(ic); } g_strfreev(g);
        metti_in(a->cassa, scritta(T("Profilo", "Profile"), "sezione"), FALSE); for (int i = 0; i < 4; i++) g_object_set_data(G_OBJECT(riga(a, PI[i], TD(PN[i]), TD(PS[i]), vetro_profilo() == i)), "profilo", GINT_TO_POINTER(i + 1));
    }
    vetro_popup_alterna(a->pop);
}
GtkWidget *vetro_crea(VetroContesto *c)
{
    Amb *a = g_new0(Amb, 1); a->c = c; a->nome = vetro_si(c, "nome", FALSE) && !c->verticale; a->b = vetro_pulsante(NULL, 0, NULL); GtkWidget *x = cassa(FALSE, 7); a->ic = gtk_image_new(); a->lab = gtk_label_new(NULL); gtk_widget_set_no_show_all(a->lab, TRUE); gtk_box_pack_start(GTK_BOX(x), a->ic, TRUE, FALSE, 0); metti_in(x, a->lab, FALSE); gtk_container_add(GTK_CONTAINER(a->b), x);
    g_object_set_data_full(G_OBJECT(a->b), "amb", a, g_free); g_signal_connect(a->b, "clicked", G_CALLBACK(apri), NULL); vetro_azione("ambienti", a->b, apri); vetro_su_stato(a->b, mostra); mostra(a->b); return a->b;
}
