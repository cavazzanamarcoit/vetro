/* SPDX-License-Identifier: GPL-3.0-only */
/* Sessione: blocca, sospendi, esci, riavvia, spegni (tramite XFCE). */
#include "vetro-lingua.h"
#include "vetro-plugin.h"
G_MODULE_EXPORT const char vetro_nome[] = D("Sessione", "Session");
G_MODULE_EXPORT const char vetro_opzioni[] = "";
static const struct { const char *t, *i, *c; } VOCI[] = {
    { D("Blocca", "Lock"), "system-lock-screen-symbolic", "xflock4" }, { D("Sospendi", "Suspend"), "weather-clear-night-symbolic", "xfce4-session-logout --suspend" },
    { D("Esci", "Log out"), "system-log-out-symbolic", "xfce4-session-logout --logout" }, { D("Riavvia", "Restart"), "system-reboot-symbolic", "xfce4-session-logout --reboot" },
    { D("Spegni", "Shut down"), "system-shutdown-symbolic", "xfce4-session-logout --halt" } };
static void fai(GtkWidget *b, const char *c) { vetro_popup_chiudi(gtk_widget_get_toplevel(b)); vetro_lancia(c); }
static void clic(GtkWidget *b, VetroContesto *c)
{
    GtkWidget *p = g_object_get_data(G_OBJECT(b), "pop");
    if (!p) {
        p = vetro_popup(c, b); g_object_set_data(G_OBJECT(b), "pop", p);
        GtkWidget *x = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0); gtk_container_add(GTK_CONTAINER(p), x);
        for (guint i = 0; i < G_N_ELEMENTS(VOCI); i++) {
            GtkWidget *v = vetro_pulsante(NULL, 0, NULL), *r = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
            gtk_box_pack_start(GTK_BOX(r), gtk_image_new_from_icon_name(VOCI[i].i, GTK_ICON_SIZE_MENU), FALSE, FALSE, 4);
            gtk_box_pack_start(GTK_BOX(r), gtk_label_new(TD(VOCI[i].t)), FALSE, FALSE, 0); gtk_widget_set_size_request(r, vetro_px(140), vetro_px(28));
            gtk_container_add(GTK_CONTAINER(v), r); g_signal_connect(v, "clicked", G_CALLBACK(fai), (gpointer)VOCI[i].c);
            gtk_box_pack_start(GTK_BOX(x), v, FALSE, FALSE, 0);
        }
    }
    vetro_popup_alterna(p);
}
GtkWidget *vetro_crea(VetroContesto *c) { GtkWidget *b = vetro_pulsante("system-shutdown-symbolic", c->icona, T("Sessione", "Session")); g_signal_connect(b, "clicked", G_CALLBACK(clic), c); return b; }
