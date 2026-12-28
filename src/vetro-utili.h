/* SPDX-License-Identifier: GPL-3.0-only */
/* Pezzi che servono a piu plugin */
#pragma once
#include "vetro-lingua.h"
#include "vetro-plugin.h"
#include <gio/gio.h>
#include <string.h>

G_GNUC_UNUSED static void classe(GtkWidget *w, const char *k) { gtk_style_context_add_class(gtk_widget_get_style_context(w), k); }
G_GNUC_UNUSED static void classe_se(GtkWidget *w, const char *k, gboolean si) { GtkStyleContext *c = gtk_widget_get_style_context(w); if (si) gtk_style_context_add_class(c, k); else gtk_style_context_remove_class(c, k); }
G_GNUC_UNUSED static GtkWidget *cassa(gboolean vert, int sp) { return gtk_box_new(vert ? GTK_ORIENTATION_VERTICAL : GTK_ORIENTATION_HORIZONTAL, sp); }
G_GNUC_UNUSED static void metti_in(GtkWidget *b, GtkWidget *w, gboolean espandi) { gtk_box_pack_start(GTK_BOX(b), w, espandi, espandi, 0); }
G_GNUC_UNUSED static GtkWidget *scritta(const char *t, const char *k)
{
    GtkWidget *l = gtk_label_new(t); gtk_label_set_xalign(GTK_LABEL(l), 0); gtk_label_set_ellipsize(GTK_LABEL(l), PANGO_ELLIPSIZE_END); if (k) classe(l, k);
    return l;
}
G_GNUC_UNUSED static GtkWidget *figura(const char *n, int lato) { GtkWidget *i = gtk_image_new_from_icon_name(n, GTK_ICON_SIZE_MENU); gtk_image_set_pixel_size(GTK_IMAGE(i), lato); return i; }
/* Pulsante piatto dei fogli: icona, testo o entrambi */
G_GNUC_UNUSED static GtkWidget *tasto_piano(const char *ic, const char *t, const char *sugg)
{
    GtkWidget *b = gtk_button_new(), *x = cassa(FALSE, 7); gtk_widget_set_can_focus(b, FALSE); classe(b, "tasto-piano");
    if (ic) gtk_box_pack_start(GTK_BOX(x), figura(ic, vetro_px(16)), !t, FALSE, 0);
    if (t) gtk_box_pack_start(GTK_BOX(x), gtk_label_new(t), !ic, FALSE, 0);
    gtk_container_add(GTK_CONTAINER(b), x); if (sugg) gtk_widget_set_tooltip_text(b, sugg);
    return b;
}
G_GNUC_UNUSED static void svuota_cassa(GtkWidget *b) { gtk_container_foreach(GTK_CONTAINER(b), (GtkCallback)(void (*)(void))gtk_widget_destroy, NULL); }
G_GNUC_UNUSED static VetroContesto *contesto_di(GtkWidget *b) { return g_object_get_data(G_OBJECT(b), "contesto"); }
/* Un elemento costruito e non usato */
G_GNUC_UNUSED static void scarta(gpointer w) { gtk_widget_destroy(w); g_object_unref(w); }
G_GNUC_UNUSED static void butta(GtkWidget *w) { g_object_ref_sink(w); scarta(w); }
/* Icona dal nome o da un file, sempre della misura chiesta */
G_GNUC_UNUSED static GtkWidget *figura_o_file(const char *n, int lato)
{
    if (*n != '/') return figura(n, lato);
    GdkMonitor *m = gdk_display_get_monitor(gdk_display_get_default(), 0); int s = m ? gdk_monitor_get_scale_factor(m) : 1; GdkPixbuf *p = gdk_pixbuf_new_from_file_at_size(n, lato * s, lato * s, NULL); if (!p) return figura("image-missing-symbolic", lato);
    cairo_surface_t *f = gdk_cairo_surface_create_from_pixbuf(p, s, NULL); GtkWidget *i = gtk_image_new_from_surface(f); cairo_surface_destroy(f); g_object_unref(p); return i;
}
/* Chiamata D-Bus senza aspettare risposta e senza avviare servizi spenti */
G_GNUC_UNUSED static void chiama(GDBusConnection *c, const char *nome, const char *ogg, const char *in, const char *m, GVariant *a)
{
    if (c) g_dbus_connection_call(c, nome, ogg, in, m, a, NULL, G_DBUS_CALL_FLAGS_NO_AUTO_START, 10000, NULL, NULL, NULL); else if (a) g_variant_unref(g_variant_ref_sink(a));
}
/* Il programma compagno, accanto al pannello */
G_GNUC_UNUSED static char *compagno(const char *nome)
{
    char *e = g_file_read_link("/proc/self/exe", NULL), *d = g_path_get_dirname(e ? e : "."), *f = g_build_filename(d, nome, NULL); g_free(e); g_free(d);
    return f;
}
G_GNUC_UNUSED static void lancia_compagno(const char *nome, const char *arg) { char *f = compagno(nome), *q = g_shell_quote(f), *c = g_strconcat("exec ", q, " ", arg, NULL); vetro_lancia(c); g_free(f); g_free(q); g_free(c); }
/* Avviso mandato dal pannello stesso */
G_GNUC_UNUSED static void avvisa(const char *ic, const char *titolo, const char *testo, int urgenza)
{
    GDBusConnection *c = g_bus_get_sync(G_BUS_TYPE_SESSION, NULL, NULL); GVariantBuilder a, h; if (!c) return;
    g_variant_builder_init(&a, G_VARIANT_TYPE("as")); g_variant_builder_init(&h, G_VARIANT_TYPE("a{sv}")); g_variant_builder_add(&h, "{sv}", "urgency", g_variant_new_byte(urgenza));
    g_dbus_connection_call(c, "org.freedesktop.Notifications", "/org/freedesktop/Notifications", "org.freedesktop.Notifications", "Notify", g_variant_new("(susssasa{sv}i)", "Vetro", 0, ic, titolo, testo, &a, &h, -1), NULL, 0, -1, NULL, NULL, NULL); g_object_unref(c);
}
/* Avvia un programma facoltativo; se non c'e lo dice, invece di non fare niente */
G_GNUC_UNUSED static void lancia_se(const char *cmd)
{
    char **v = NULL; if (!cmd || !g_shell_parse_argv(cmd, NULL, &v, NULL)) { vetro_lancia(cmd); return; }
    const char *n = v[0] && !strcmp(v[0], "exec") && v[1] ? v[1] : v[0]; char *p = g_find_program_in_path(n); if (p || strpbrk(n, "=$;&|~")) vetro_lancia(cmd); else { char *t = g_strdup_printf(T("Per questa funzione serve %s", "This feature needs %s"), n); avvisa("dialog-warning-symbolic", T("Programma non installato", "Program not installed"), t, 1); g_free(t); } g_free(p); g_strfreev(v);
}
