/* SPDX-License-Identifier: GPL-3.0-only */
/* Lanciatori: icone di applicazioni installate (file .desktop). */
#include "vetro-lingua.h"
#include "vetro-plugin.h"
#include <gio/gdesktopappinfo.h>
G_MODULE_EXPORT const char vetro_nome[] = D("Lanciatori", "Launchers");
G_MODULE_EXPORT const char vetro_opzioni[] = D("applicazioni|testo|firefox, xfce4-terminal, thunar|Applicazioni (nomi dei .desktop, separati da virgola)", "applicazioni|testo|firefox, xfce4-terminal, thunar|Applications (.desktop names, comma separated)");
static void avvia(GtkWidget *b, GDesktopAppInfo *a)
{
    vetro_avvia_app(b, G_APP_INFO(a), NULL);
}
GtkWidget *vetro_crea(VetroContesto *c)
{
    GtkWidget *box = gtk_box_new(c->verticale ? GTK_ORIENTATION_VERTICAL : GTK_ORIENTATION_HORIZONTAL, 0);
    char *s = vetro_testo(c, "applicazioni", "firefox, xfce4-terminal, thunar"), **v = g_strsplit_set(s, ",;", -1);
    for (int i = 0; v[i]; i++) {
        if (!*g_strstrip(v[i])) continue;
        char *id = g_str_has_suffix(v[i], ".desktop") ? g_strdup(v[i]) : g_strconcat(v[i], ".desktop", NULL);
        GDesktopAppInfo *a = g_desktop_app_info_new(id);
        if (a) {
            GtkWidget *b = vetro_pulsante("application-x-executable", c->icona + 2, g_app_info_get_display_name(G_APP_INFO(a)));
            GIcon *ic = g_app_info_get_icon(G_APP_INFO(a)); GtkImage *im = GTK_IMAGE(gtk_bin_get_child(GTK_BIN(b)));
            if (ic) { gtk_image_set_from_gicon(im, ic, GTK_ICON_SIZE_MENU); gtk_image_set_pixel_size(im, c->icona + 2); }
            g_signal_connect_data(b, "clicked", G_CALLBACK(avvia), a, (GClosureNotify)(void (*)(void))g_object_unref, 0);
            gtk_box_pack_start(GTK_BOX(box), b, FALSE, FALSE, 0);
        } else g_message(T("lanciatori: %s non e installato", "launchers: %s is not installed"), id);
        g_free(id);
    }
    g_strfreev(v); g_free(s);
    return box;
}
