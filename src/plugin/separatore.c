/* SPDX-License-Identifier: GPL-3.0-only */
/* Separatore: una riga sottile, uno spazio fisso o uno spazio che si allarga. */
#include "vetro-lingua.h"
#include "vetro-plugin.h"
#include <string.h>
G_MODULE_EXPORT const char vetro_nome[] = D("Separatore", "Separator");
G_MODULE_EXPORT const char vetro_opzioni[] = D("aspetto|riga/spazio/elastico|riga|Aspetto\ndimensione|numero|8|Dimensione", "aspetto|riga/spazio/elastico|riga|Appearance\ndimensione|numero|8|Size");
GtkWidget *vetro_crea(VetroContesto *c)
{
    char *a = vetro_testo(c, "aspetto", "riga"); int n = CLAMP(vetro_numero(c, "dimensione", 8), 0, 2000); GtkWidget *w;
    if (!strcmp(a, "riga")) {
        w = gtk_separator_new(c->verticale ? GTK_ORIENTATION_HORIZONTAL : GTK_ORIENTATION_VERTICAL);
        g_object_set(w, c->verticale ? "margin-top" : "margin-start", n / 2, c->verticale ? "margin-bottom" : "margin-end", n / 2,
                     c->verticale ? "margin-start" : "margin-top", 9, c->verticale ? "margin-end" : "margin-bottom", 9, NULL);
    } else {
        w = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
        gtk_widget_set_size_request(w, c->verticale ? -1 : n, c->verticale ? n : -1);
        if (!strcmp(a, "elastico")) { if (c->verticale) gtk_widget_set_vexpand(w, TRUE); else gtk_widget_set_hexpand(w, TRUE); }
    }
    g_free(a);
    return w;
}
