/* SPDX-License-Identifier: GPL-3.0-only */
/* Batteria via UPower. Sparisce da sola dove non c'e. */
#include "vetro-lingua.h"
#include "vetro-utili.h"
G_MODULE_EXPORT const char vetro_nome[] = D("Batteria", "Battery");
G_MODULE_EXPORT const char vetro_opzioni[] = D("percentuale|si-no|si|Mostra la percentuale", "percentuale|si-no|si|Show the percentage");
typedef struct { GtkWidget *b, *i, *l; GDBusProxy *p; GCancellable *c; gboolean perc; } Bat;
static void agg(Bat *s)
{
    GVariant *q = g_dbus_proxy_get_cached_property(s->p, "Percentage"), *pr = g_dbus_proxy_get_cached_property(s->p, "IsPresent"), *ic = g_dbus_proxy_get_cached_property(s->p, "IconName");
    gtk_widget_set_visible(s->b, pr && g_variant_get_boolean(pr));
    if (q) { char *t = g_strdup_printf("%.0f%%", g_variant_get_double(q)); gtk_label_set_text(GTK_LABEL(s->l), t); gtk_widget_set_tooltip_text(s->b, t); g_free(t); }
    if (ic) gtk_image_set_from_icon_name(GTK_IMAGE(s->i), g_variant_get_string(ic, NULL), GTK_ICON_SIZE_MENU);
    g_clear_pointer(&q, g_variant_unref); g_clear_pointer(&pr, g_variant_unref); g_clear_pointer(&ic, g_variant_unref);
}
static void pronto(GObject *o, GAsyncResult *r, gpointer u)
{
    (void)o; GError *e = NULL; GDBusProxy *p = g_dbus_proxy_new_for_bus_finish(r, &e);
    if (!p) { g_error_free(e); return; }
    Bat *s = u; s->p = p; g_signal_connect_swapped(p, "g-properties-changed", G_CALLBACK(agg), s); agg(s);
}
static void apri(void) { lancia_se("xfce4-power-manager-settings"); }
static void via(GtkWidget *w, Bat *s) { (void)w; g_cancellable_cancel(s->c); g_object_unref(s->c); if (s->p) { g_signal_handlers_disconnect_by_data(s->p, s); g_object_unref(s->p); } g_free(s); }
GtkWidget *vetro_crea(VetroContesto *c)
{
    Bat *s = g_new0(Bat, 1); GtkWidget *x = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 5);
    s->b = vetro_pulsante(NULL, 0, NULL); s->i = gtk_image_new(); gtk_image_set_pixel_size(GTK_IMAGE(s->i), c->icona); s->l = gtk_label_new(NULL);
    gtk_box_pack_start(GTK_BOX(x), s->i, FALSE, FALSE, 0); if (vetro_si(c, "percentuale", TRUE) && !c->verticale) gtk_box_pack_start(GTK_BOX(x), s->l, FALSE, FALSE, 0); else g_object_set_data_full(G_OBJECT(s->b), "testo", g_object_ref_sink(s->l), g_object_unref);
    gtk_container_add(GTK_CONTAINER(s->b), x); gtk_widget_show_all(x); gtk_widget_set_no_show_all(s->b, TRUE);
    s->c = g_cancellable_new(); g_signal_connect(s->b, "clicked", G_CALLBACK(apri), NULL); g_signal_connect(s->b, "destroy", G_CALLBACK(via), s);
    g_dbus_proxy_new_for_bus(G_BUS_TYPE_SYSTEM, G_DBUS_PROXY_FLAGS_NONE, NULL, "org.freedesktop.UPower", "/org/freedesktop/UPower/devices/DisplayDevice", "org.freedesktop.UPower.Device", s->c, pronto, s);
    return s->b;
}
