/* SPDX-License-Identifier: GPL-3.0-only */
/* Vassoio: icone XApp (Linux Mint) e StatusNotifierItem (la maggior parte
 * delle altre applicazioni). Tutto via D-Bus, a eventi. */
#include "vetro-lingua.h"
#include "vetro-plugin.h"
#include <gio/gio.h>
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
G_MODULE_EXPORT const char vetro_nome[] = D("Icone di stato", "Status icons");
G_MODULE_EXPORT const char vetro_opzioni[] = D("nascondi|testo||Icone da nascondere (nomi separati da virgola)", "nascondi|testo||Icons to hide (comma separated names)");
#define SNI "org.kde.StatusNotifierItem"
#define WAT "org.kde.StatusNotifierWatcher"
#define XA "org.x.StatusIcon"
typedef struct { VetroContesto *c; GtkWidget *box; GDBusConnection *bus; GHashTable *voci; GCancellable *canc; guint sub_nomi, reg, nome_w, nome_m; GDBusNodeInfo *ni; gboolean mio; char **nasc; } Vas;
typedef struct { Vas *v; char *nome, *path; gboolean xapp, ha_menu; char *menu; GDBusProxy *p; GtkWidget *b, *im, *la, *gtkmenu; } Ico;

static void emetti(Vas *v, const char *seg, const char *arg) { if (v->reg) g_dbus_connection_emit_signal(v->bus, NULL, "/StatusNotifierWatcher", WAT, seg, arg ? g_variant_new("(s)", arg) : NULL, NULL); }
static void ico_via(gpointer q)
{
    Ico *i = q; if (i->p) { g_signal_handlers_disconnect_by_data(i->p, i); g_object_unref(i->p); }
    g_object_set_data(G_OBJECT(i->b), "ico", NULL); if (i->gtkmenu) gtk_widget_destroy(i->gtkmenu);
    gtk_widget_destroy(i->b); g_free(i->nome); g_free(i->path); g_free(i->menu); g_free(i);
}
static char *ps(GVariant *d, const char *k) { char *s = NULL; if (!g_variant_lookup(d, k, "s", &s)) g_variant_lookup(d, k, "o", &s); return s; }
static gboolean da_pixmap(Ico *i, GVariant *d)
{
    GVariant *a = g_variant_lookup_value(d, "IconPixmap", G_VARIANT_TYPE("a(iiay)")); gboolean ok = FALSE; int mg = 0; GVariant *best = NULL;
    for (gsize k = 0; a && k < g_variant_n_children(a); k++) { int w, h; GVariant *x = g_variant_get_child_value(a, k); g_variant_get(x, "(iiay)", &w, &h, NULL); if (w > mg && w <= 512 && h > 0 && h <= 512) { mg = w; if (best) g_variant_unref(best); best = x; } else g_variant_unref(x); }
    if (best) {
        int w, h; gsize n; GVariant *by; g_variant_get(best, "(ii@ay)", &w, &h, &by); const guchar *s = g_variant_get_fixed_array(by, &n, 1);
        if (n >= (gsize)w * h * 4) {
            guchar *o = g_malloc((gsize)w * h * 4); for (int k = 0; k < w * h; k++) { o[k*4] = s[k*4+1]; o[k*4+1] = s[k*4+2]; o[k*4+2] = s[k*4+3]; o[k*4+3] = s[k*4]; }
            GdkPixbuf *p = gdk_pixbuf_new_from_data(o, GDK_COLORSPACE_RGB, TRUE, 8, w, h, w * 4, (GdkPixbufDestroyNotify)(void (*)(void))g_free, NULL), *q = gdk_pixbuf_scale_simple(p, i->v->c->icona, i->v->c->icona, GDK_INTERP_BILINEAR);
            gtk_image_set_from_pixbuf(GTK_IMAGE(i->im), q); g_object_unref(p); g_object_unref(q); ok = TRUE;
        }
        g_variant_unref(by); g_variant_unref(best);
    }
    if (a) g_variant_unref(a);
    return ok;
}
static void icona(Ico *i, const char *n, const char *tema)
{
    int l = i->v->c->icona;
    if (*n == '/') { GdkPixbuf *p = gdk_pixbuf_new_from_file_at_size(n, l, l, NULL); if (p) { gtk_image_set_from_pixbuf(GTK_IMAGE(i->im), p); g_object_unref(p); } return; }
    if (tema && *tema) { GtkIconTheme *t = gtk_icon_theme_get_default(); char **p; int k; gboolean c = FALSE; gtk_icon_theme_get_search_path(t, &p, &k); for (int j = 0; j < k; j++) c |= !strcmp(p[j], tema); if (!c) gtk_icon_theme_append_search_path(t, tema); g_strfreev(p); }
    gtk_image_set_from_icon_name(GTK_IMAGE(i->im), n, GTK_ICON_SIZE_MENU); gtk_image_set_pixel_size(GTK_IMAGE(i->im), l);
}
static void avute(GObject *o, GAsyncResult *r, gpointer q)
{
    GError *e = NULL; GVariant *t = g_dbus_connection_call_finish(G_DBUS_CONNECTION(o), r, &e); char *key = q;
    if (!t) { gboolean canc = g_error_matches(e, G_IO_ERROR, G_IO_ERROR_CANCELLED); g_error_free(e); (void)canc; g_free(key); return; }
    /* la voce puo essere sparita nel frattempo: la si ricerca per chiave */
    char *sep = strchr(key, '\n'); Vas *v = NULL; sscanf(key, "%p", (void **)&v); Ico *i = g_hash_table_lookup(v->voci, sep + 1); g_free(key);
    GVariant *d = g_variant_get_child_value(t, 0);
    if (i) {
        char *n = ps(d, "IconName"), *tip = NULL, *id, *lab = NULL; gboolean vis = TRUE;
        if (i->xapp) { tip = ps(d, "TooltipText"); id = ps(d, "Name"); lab = ps(d, "Label"); g_variant_lookup(d, "Visible", "b", &vis); if (n && *n) icona(i, n, NULL); else vis = FALSE; }
        else {
            char *st = ps(d, "Status"), *tema = ps(d, "IconThemePath"), *att = ps(d, "AttentionIconName"); id = ps(d, "Id"); tip = ps(d, "Title"); g_free(i->menu); i->menu = ps(d, "Menu"); g_variant_lookup(d, "ItemIsMenu", "b", &i->ha_menu);
            vis = g_strcmp0(st, "Passive") != 0; if (!g_strcmp0(st, "NeedsAttention") && att && *att) icona(i, att, tema); else if (n && *n) icona(i, n, tema); else if (!da_pixmap(i, d)) icona(i, "application-x-executable", NULL);
            g_free(st); g_free(tema); g_free(att);
        }
        if (id && g_strv_contains((const char *const *)v->nasc, id)) vis = FALSE;
        gtk_widget_set_tooltip_text(i->b, tip && *tip ? tip : id); gtk_label_set_text(GTK_LABEL(i->la), lab ? lab : ""); gtk_widget_set_visible(i->la, lab && *lab); gtk_widget_set_visible(i->b, vis);
        g_free(n); g_free(tip); g_free(id); g_free(lab);
    }
    g_variant_unref(d); g_variant_unref(t);
}
static void aggiorna(Ico *i)
{
    char *k = g_strdup_printf("%p\n%s%s", (void *)i->v, i->nome, i->path);
    g_dbus_connection_call(i->v->bus, i->nome, i->path, "org.freedesktop.DBus.Properties", "GetAll", g_variant_new("(s)", i->xapp ? XA : SNI), G_VARIANT_TYPE("(a{sv})"), G_DBUS_CALL_FLAGS_NONE, 5000, i->v->canc, avute, k);
}
static gboolean apri_menu(Ico *i, GdkEvent *e)
{
    static GtkWidget *(*nuovo)(char *, char *); static gboolean provato;
    if (!provato) { provato = TRUE; void *l = dlopen("libdbusmenu-gtk3.so.4", RTLD_LAZY | RTLD_LOCAL); if (l) nuovo = (GtkWidget *(*)(char *, char *))dlsym(l, "dbusmenu_gtkmenu_new"); }
    if (!nuovo || !i->menu || !*i->menu || !strcmp(i->menu, "/NO_DBUSMENU")) return FALSE;
    if (!i->gtkmenu) { i->gtkmenu = nuovo(i->nome, i->menu); gtk_menu_attach_to_widget(GTK_MENU(i->gtkmenu), i->b, NULL); g_signal_connect(i->gtkmenu, "destroy", G_CALLBACK(gtk_widget_destroyed), &i->gtkmenu); }
    gtk_menu_popup_at_widget(GTK_MENU(i->gtkmenu), i->b, GDK_GRAVITY_NORTH_WEST, GDK_GRAVITY_SOUTH_WEST, e);
    return TRUE;
}
static void chiama(Ico *i, const char *m, GVariant *a) { g_dbus_connection_call(i->v->bus, i->nome, i->path, i->xapp ? XA : SNI, m, a, NULL, G_DBUS_CALL_FLAGS_NONE, -1, NULL, NULL, NULL); }
/* Certi programmi hanno solo il menu e non sanno cosa sia "Activate" */
static void attivata(GObject *o, GAsyncResult *r, gpointer b)
{
    GError *e = NULL; GVariant *t = g_dbus_connection_call_finish(G_DBUS_CONNECTION(o), r, &e); Ico *i = g_object_get_data(G_OBJECT(b), "ico"); if (t) g_variant_unref(t);
    if (i && (g_error_matches(e, G_DBUS_ERROR, G_DBUS_ERROR_UNKNOWN_METHOD) || g_error_matches(e, G_DBUS_ERROR, G_DBUS_ERROR_NOT_SUPPORTED))) { i->ha_menu = TRUE; apri_menu(i, NULL); }
    g_clear_error(&e); g_object_unref(b);
}
static gboolean premi(GtkWidget *b, GdkEventButton *e, Ico *i)
{
    if (e->type != GDK_BUTTON_PRESS && e->type != GDK_BUTTON_RELEASE) return FALSE;
    int x, y; GtkAllocation a; const char *l = i->v->c->lato; GtkWidget *t = gtk_widget_get_toplevel(b); int bx = 0, by = 0; gtk_window_get_position(GTK_WINDOW(t), &x, &y); gtk_widget_translate_coordinates(b, t, 0, 0, &bx, &by); gtk_widget_get_allocation(b, &a);
    gtk_widget_set_has_tooltip(b, FALSE);   /* non deve coprire il menu */
    x += bx; y += by; if (!strcmp(l, "alto")) y += a.height; else if (!strcmp(l, "sinistra")) x += a.width;
    int pos = !strcmp(l, "alto") ? GTK_POS_TOP : !strcmp(l, "sinistra") ? GTK_POS_LEFT : !strcmp(l, "destra") ? GTK_POS_RIGHT : GTK_POS_BOTTOM;
    if (i->xapp) { gdk_seat_ungrab(gdk_event_get_seat((GdkEvent *)e)); chiama(i, e->type == GDK_BUTTON_PRESS ? "ButtonPress" : "ButtonRelease", g_variant_new("(iiuui)", x, y, e->button, e->time, pos)); }
    else if (e->type == GDK_BUTTON_PRESS) {
        if (e->button == 3 || (e->button == 1 && i->ha_menu)) { if (!apri_menu(i, (GdkEvent *)e)) chiama(i, "ContextMenu", g_variant_new("(ii)", x, y)); }
        else if (e->button == 2) chiama(i, "SecondaryActivate", g_variant_new("(ii)", x, y));
        else g_dbus_connection_call(i->v->bus, i->nome, i->path, SNI, "Activate", g_variant_new("(ii)", x, y), NULL, G_DBUS_CALL_FLAGS_NONE, 5000, NULL, attivata, g_object_ref(b));
    }
    return TRUE;
}
static gboolean rot(GtkWidget *w, GdkEventScroll *e, Ico *i)
{
    (void)w; int s = e->direction == GDK_SCROLL_UP ? -1 : e->direction == GDK_SCROLL_DOWN ? 1 : 0; if (!s) return FALSE;
    if (i->xapp) chiama(i, "Scroll", g_variant_new("(iiu)", s, s < 0 ? 0 : 1, e->time)); else chiama(i, "Scroll", g_variant_new("(is)", s * 120, "vertical"));
    return TRUE;
}
static gboolean esce(GtkWidget *w, GdkEvent *e, gpointer q) { (void)e; (void)q; gtk_widget_set_has_tooltip(w, TRUE); return FALSE; }
static void segn(GDBusConnection *c, const char *s, const char *o, const char *ifa, const char *n, GVariant *p, gpointer q)
{
    (void)c; (void)p; Vas *v = q; GHashTableIter it; gpointer x; if (!strcmp(ifa, "org.freedesktop.DBus.Properties") ? strcmp(n, "PropertiesChanged") : !g_str_has_prefix(n, "New")) return;
    g_hash_table_iter_init(&it, v->voci); while (g_hash_table_iter_next(&it, NULL, &x)) { Ico *i = x; const char *own = g_object_get_data(G_OBJECT(i->b), "unico"); if (!strcmp(i->path, o) && (!own || !strcmp(own, s))) aggiorna(i); }
}
static void unico(GObject *o, GAsyncResult *r, gpointer b) { GVariant *t = g_dbus_connection_call_finish(G_DBUS_CONNECTION(o), r, NULL); if (t) { char *s; g_variant_get(t, "(s)", &s); g_object_set_data_full(G_OBJECT(b), "unico", s, g_free); g_variant_unref(t); } g_object_unref(b); }
static void nuova(Vas *v, const char *nome, const char *path, gboolean xapp)
{
    char *k = g_strconcat(nome, path, NULL); if (g_hash_table_contains(v->voci, k)) { g_free(k); return; }
    Ico *i = g_new0(Ico, 1); i->v = v; i->nome = g_strdup(nome); i->path = g_strdup(path); i->xapp = xapp;
    i->b = vetro_pulsante(NULL, 0, NULL); g_object_set_data(G_OBJECT(i->b), "ico", i); GtkWidget *x = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4); i->im = gtk_image_new(); i->la = gtk_label_new(NULL);
    gtk_box_pack_start(GTK_BOX(x), i->im, TRUE, FALSE, 0); gtk_box_pack_start(GTK_BOX(x), i->la, FALSE, FALSE, 0); gtk_container_add(GTK_CONTAINER(i->b), x); gtk_widget_show(x); gtk_widget_show(i->im); gtk_widget_set_no_show_all(i->b, TRUE);
    gtk_widget_add_events(i->b, GDK_SCROLL_MASK); g_signal_connect(i->b, "leave-notify-event", G_CALLBACK(esce), NULL); g_signal_connect(i->b, "button-press-event", G_CALLBACK(premi), i); g_signal_connect(i->b, "button-release-event", G_CALLBACK(premi), i); g_signal_connect(i->b, "scroll-event", G_CALLBACK(rot), i);
    gtk_box_pack_start(GTK_BOX(v->box), i->b, FALSE, FALSE, 0); g_hash_table_insert(v->voci, k, i);
    g_dbus_connection_call(v->bus, "org.freedesktop.DBus", "/org/freedesktop/DBus", "org.freedesktop.DBus", "GetNameOwner", g_variant_new("(s)", nome), G_VARIANT_TYPE("(s)"), 0, -1, NULL, unico, g_object_ref(i->b));
    aggiorna(i);
}
typedef struct { Vas *v; char *nome; } Ric;
static void oggetti(GObject *o, GAsyncResult *r, gpointer q)
{
    Ric *x = q; GError *e = NULL; GVariant *t = g_dbus_connection_call_finish(G_DBUS_CONNECTION(o), r, &e);
    if (t) { GVariantIter *it; const char *p; GVariant *d; g_variant_get(t, "(a{oa{sa{sv}}})", &it); while (g_variant_iter_loop(it, "{&o@a{sa{sv}}}", &p, &d)) { GVariant *z = g_variant_lookup_value(d, XA, NULL); if (z) { nuova(x->v, x->nome, p, TRUE); g_variant_unref(z); } } g_variant_iter_free(it); g_variant_unref(t); }
    else { if (!g_error_matches(e, G_IO_ERROR, G_IO_ERROR_CANCELLED)) g_message("vassoio: %s: %s", x->nome, e->message); g_error_free(e); }
    g_free(x->nome); g_free(x);
}
static void cerca_xapp(Vas *v, const char *n) { Ric *x = g_new(Ric, 1); x->v = v; x->nome = g_strdup(n); g_dbus_connection_call(v->bus, n, "/org/x/StatusIcon", "org.freedesktop.DBus.ObjectManager", "GetManagedObjects", NULL, G_VARIANT_TYPE("(a{oa{sa{sv}}})"), 0, 5000, v->canc, oggetti, x); }
static void ogg_cambiati(GDBusConnection *c, const char *s, const char *o, const char *i, const char *n, GVariant *p, gpointer q)
{
    (void)c; (void)o; (void)i; Vas *v = q; const char *path; if (!g_variant_is_of_type(p, G_VARIANT_TYPE("(oa{sa{sv}})")) && !g_variant_is_of_type(p, G_VARIANT_TYPE("(oas)"))) return; g_variant_get_child(p, 0, "&o", &path); if (!g_str_has_prefix(path, "/org/x/StatusIcon")) return;
    GHashTableIter it; gpointer x; char *nome = NULL; g_hash_table_iter_init(&it, v->voci);
    while (g_hash_table_iter_next(&it, NULL, &x)) { Ico *k = x; if (k->xapp && !g_strcmp0(g_object_get_data(G_OBJECT(k->b), "unico"), s)) { if (!nome) nome = g_strdup(k->nome); if (!strcmp(n, "InterfacesRemoved") && !strcmp(k->path, path)) { g_hash_table_iter_remove(&it); } } }
    if (nome && !strcmp(n, "InterfacesAdded")) nuova(v, nome, path, TRUE);
    g_free(nome);
}
static void nome_cambiato(GDBusConnection *c, const char *s, const char *o, const char *i, const char *m, GVariant *p, gpointer q)
{
    (void)c; (void)s; (void)o; (void)i; (void)m; Vas *v = q; const char *n, *pr, *nu; g_variant_get(p, "(&s&s&s)", &n, &pr, &nu);
    if (!*nu) { GHashTableIter it; gpointer k, x; g_hash_table_iter_init(&it, v->voci); while (g_hash_table_iter_next(&it, &k, &x)) if (!strcmp(((Ico *)x)->nome, n)) { emetti(v, "StatusNotifierItemUnregistered", k); g_hash_table_iter_remove(&it); } }
    else if (g_str_has_prefix(n, XA ".")) cerca_xapp(v, n);
}
static void nomi(GObject *o, GAsyncResult *r, gpointer q) { GVariant *t = g_dbus_connection_call_finish(G_DBUS_CONNECTION(o), r, NULL); if (!t) return; Vas *v = q; GVariantIter *it; const char *n; g_variant_get(t, "(as)", &it); while (g_variant_iter_loop(it, "&s", &n)) if (g_str_has_prefix(n, XA ".")) cerca_xapp(v, n); g_variant_iter_free(it); g_variant_unref(t); }
/* ---- osservatore SNI ---- */
static void met(GDBusConnection *c, const char *mitt, const char *o, const char *i, const char *m, GVariant *p, GDBusMethodInvocation *inv, gpointer q)
{
    (void)c; (void)o; (void)i; Vas *v = q; const char *s; g_variant_get(p, "(&s)", &s);
    if (!strcmp(m, "RegisterStatusNotifierItem")) { const char *n = *s == '/' ? mitt : s, *pt = *s == '/' ? s : "/StatusNotifierItem"; if (g_dbus_is_name(n) && g_variant_is_object_path(pt)) { nuova(v, n, pt, FALSE); char *k = g_strconcat(n, pt, NULL); emetti(v, "StatusNotifierItemRegistered", k); g_free(k); } }
    g_dbus_method_invocation_return_value(inv, NULL);
}
static GVariant *pro(GDBusConnection *c, const char *s, const char *o, const char *i, const char *n, GError **e, gpointer q)
{
    (void)c; (void)s; (void)o; (void)i; (void)e; Vas *v = q; if (!strcmp(n, "IsStatusNotifierHostRegistered")) return g_variant_new_boolean(TRUE); if (!strcmp(n, "ProtocolVersion")) return g_variant_new_int32(0);
    GVariantBuilder b; g_variant_builder_init(&b, G_VARIANT_TYPE("as")); GHashTableIter it; gpointer k, x; g_hash_table_iter_init(&it, v->voci); while (g_hash_table_iter_next(&it, &k, &x)) if (!((Ico *)x)->xapp) g_variant_builder_add(&b, "s", k); return g_variant_builder_end(&b);
}
static void w_avuto(GDBusConnection *c, const char *n, gpointer q) { (void)c; (void)n; Vas *v = q; v->mio = TRUE; emetti(v, "StatusNotifierHostRegistered", NULL); }
static void via(GtkWidget *w, Vas *v)
{
    (void)w; g_cancellable_cancel(v->canc); if (v->nome_w) g_bus_unown_name(v->nome_w); if (v->nome_m) g_bus_unown_name(v->nome_m); if (v->reg) g_dbus_connection_unregister_object(v->bus, v->reg);
    guint *s = g_object_get_data(G_OBJECT(v->box), "sub"); for (int i = 0; i < 4; i++) g_dbus_connection_signal_unsubscribe(v->bus, s[i]);
    g_hash_table_destroy(v->voci); g_dbus_node_info_unref(v->ni); g_strfreev(v->nasc); g_object_unref(v->canc); g_object_unref(v->bus); g_free(v);
}
GtkWidget *vetro_crea(VetroContesto *c)
{
    GDBusConnection *bus = g_bus_get_sync(G_BUS_TYPE_SESSION, NULL, NULL); if (!bus) return NULL;
    Vas *v = g_new0(Vas, 1); v->c = c; v->bus = bus; v->canc = g_cancellable_new(); v->voci = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, ico_via); v->box = gtk_box_new(c->verticale ? GTK_ORIENTATION_VERTICAL : GTK_ORIENTATION_HORIZONTAL, 0);
    char *h = vetro_testo(c, "nascondi", ""); v->nasc = g_strsplit(h, ",", -1); for (int i = 0; v->nasc[i]; i++) g_strstrip(v->nasc[i]); g_free(h);
    static const char xml[] = "<node><interface name='" WAT "'><method name='RegisterStatusNotifierItem'><arg type='s' direction='in'/></method><method name='RegisterStatusNotifierHost'><arg type='s' direction='in'/></method>"
        "<property name='RegisteredStatusNotifierItems' type='as' access='read'/><property name='IsStatusNotifierHostRegistered' type='b' access='read'/><property name='ProtocolVersion' type='i' access='read'/>"
        "<signal name='StatusNotifierItemRegistered'><arg type='s'/></signal><signal name='StatusNotifierItemUnregistered'><arg type='s'/></signal><signal name='StatusNotifierHostRegistered'/></interface></node>";
    static const GDBusInterfaceVTable vt = { .method_call = met, .get_property = pro }; v->ni = g_dbus_node_info_new_for_xml(xml, NULL);
    guint *s = g_new0(guint, 4);
    s[0] = g_dbus_connection_signal_subscribe(bus, "org.freedesktop.DBus", "org.freedesktop.DBus", "NameOwnerChanged", "/org/freedesktop/DBus", NULL, 0, nome_cambiato, v, NULL);
    s[1] = g_dbus_connection_signal_subscribe(bus, NULL, "org.freedesktop.DBus.Properties", "PropertiesChanged", NULL, XA, 0, segn, v, NULL);
    s[2] = g_dbus_connection_signal_subscribe(bus, NULL, SNI, NULL, NULL, NULL, 0, segn, v, NULL);
    s[3] = g_dbus_connection_signal_subscribe(bus, NULL, "org.freedesktop.DBus.ObjectManager", NULL, NULL, NULL, 0, ogg_cambiati, v, NULL);
    g_object_set_data_full(G_OBJECT(v->box), "sub", s, g_free);
    v->reg = g_dbus_connection_register_object(bus, "/StatusNotifierWatcher", v->ni->interfaces[0], &vt, v, NULL, NULL);
    v->nome_w = g_bus_own_name_on_connection(bus, WAT, G_BUS_NAME_OWNER_FLAGS_NONE, w_avuto, NULL, v, NULL);
    char *mn = g_strdup_printf("org.x.StatusIconMonitor.vetro_%d", getpid()); v->nome_m = g_bus_own_name_on_connection(bus, mn, 0, NULL, NULL, NULL, NULL); g_free(mn);
    g_dbus_connection_call(bus, "org.freedesktop.DBus", "/org/freedesktop/DBus", "org.freedesktop.DBus", "ListNames", NULL, G_VARIANT_TYPE("(as)"), 0, -1, v->canc, nomi, v);
    g_signal_connect(v->box, "destroy", G_CALLBACK(via), v);
    return v->box;
}
