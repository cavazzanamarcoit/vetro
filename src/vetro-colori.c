/* SPDX-License-Identifier: GPL-3.0-only */
/* I colori di Vetro: accento preso dallo sfondo, versione chiara, giorno e sera.
 * Scrive due temi gemelli, Vetro-A e Vetro-B, e li alterna: cambiare nome e
 * l'unico modo perche i programmi GTK gia aperti si ricolorino da soli. */
#include "vetro-interno.h"
#include "vetro-sole.h"
#include <X11/Xatom.h>
#include <glib/gstdio.h>
#include <gdk/gdkx.h>

static Tinte ora = { FALSE, "#f5f4f2", "#121317" };
static void (*avvisa)(void); static guint timer; static gboolean segue, automatico;
const Tinte *vetro_tinte(void) { return &ora; }

GVariant *xf_leggi(const char *canale, const char *voce)
{
    GDBusConnection *b = g_bus_get_sync(G_BUS_TYPE_SESSION, NULL, NULL); GVariant *r = b ? g_dbus_connection_call_sync(b, "org.xfce.Xfconf", "/org/xfce/Xfconf", "org.xfce.Xfconf", "GetProperty", g_variant_new("(ss)", canale, voce), G_VARIANT_TYPE("(v)"), 0, 3000, NULL, NULL) : NULL, *v = NULL;
    if (r) { g_variant_get(r, "(v)", &v); g_variant_unref(r); } if (b) g_object_unref(b); return v;
}
void xf_scrivi(const char *canale, const char *voce, GVariant *v)
{
    GDBusConnection *b = g_bus_get_sync(G_BUS_TYPE_SESSION, NULL, NULL); if (!b) { if (v) g_variant_unref(g_variant_ref_sink(v)); return; }
    GVariant *r = g_dbus_connection_call_sync(b, "org.xfce.Xfconf", "/org/xfce/Xfconf", "org.xfce.Xfconf", v ? "SetProperty" : "ResetProperty", v ? g_variant_new("(ssv)", canale, voce, v) : g_variant_new("(ssb)", canale, voce, FALSE), NULL, 0, 3000, NULL, NULL); if (r) g_variant_unref(r); g_object_unref(b);
}

static void hsl(double r, double g, double b, double *h, double *s, double *l)
{
    double M = MAX(r, MAX(g, b)), m = MIN(r, MIN(g, b)), d = M - m; *l = (M + m) / 2; *s = d > 0 ? d / (1 - fabs(2 * *l - 1)) : 0; *h = d <= 0 ? 0 : M == r ? fmod((g - b) / d + 6, 6) : M == g ? (b - r) / d + 2 : (r - g) / d + 4;
}
static void da_hsl(double h, double s, double l, char *t)
{
    double c = (1 - fabs(2 * l - 1)) * s, x = c * (1 - fabs(fmod(h, 2) - 1)), m = l - c / 2, v[6][3] = { { c, x, 0 }, { x, c, 0 }, { 0, c, x }, { 0, x, c }, { x, 0, c }, { c, 0, x } }; double *q = v[(int)h % 6];
    g_snprintf(t, 8, "#%02x%02x%02x", (int)((q[0] + m) * 255 + .5), (int)((q[1] + m) * 255 + .5), (int)((q[2] + m) * 255 + .5));
}
static long proprieta(const char *n, long manca)
{
    Display *d = GDK_DISPLAY_XDISPLAY(gdk_display_get_default()); Atom t; int f; unsigned long k, r; unsigned char *p = NULL; long v = manca;
    if (XGetWindowProperty(d, DefaultRootWindow(d), XInternAtom(d, n, False), 0, 1, False, XA_CARDINAL, &t, &f, &k, &r, &p) == Success && p) { if (k && f == 32) v = *(long *)p; XFree(p); } return v;
}
static char *testo(GKeyFile *c, const char *k, const char *manca) { char *s = g_key_file_get_string(c, "aspetto", k, NULL); if (s && *g_strstrip(s)) return s; g_free(s); return g_strdup(manca); }

/* ---------- temi ---------- */
static gboolean scrivi(const char *cart, const char *nome, const char *t)      /* TRUE se e cambiato */
{
    char *f = g_build_filename(cart, nome, NULL), *v = NULL; GError *e = NULL; gboolean diverso = !g_file_get_contents(f, &v, NULL, NULL) || strcmp(v, t);
    if (diverso) { g_mkdir_with_parents(cart, 0755); if (!g_file_set_contents(f, t, -1, &e)) { g_warning("%s", e->message); g_error_free(e); } } g_free(f); g_free(v); return diverso;
}
static char *cartella_temi(void)
{
    char *t[] = { g_build_filename(g_get_user_data_dir(), "themes", NULL), g_build_filename(g_get_home_dir(), ".themes", NULL) }, *r = NULL;
    for (int i = 0; i < 2 && !r; i++) { char *v = g_build_filename(t[i], "Vetro", "gtk-3.0", "corpo.css", NULL); if (g_file_test(v, G_FILE_TEST_EXISTS)) r = g_strdup(t[i]); g_free(v); } g_free(t[0]); g_free(t[1]); return r;
}
static const char *const SCURO[] = { "#ffffff", "#0f1013", "#15161a", "#1d1e23", "#24252b", "#1e1f25", "#f5f4f2", "#b9b7be", "#ffffff", "#7d7b82" }, *const CHIARO[] = { "#15161c", "#e4e3e8", "#ffffff", "#f3f2f5", "#e9e8ed", "#fbfafc", "#1d1e23", "#5d5b66", "#ffffff", "#96949d" };
static char *definizioni(const Tinte *t)
{
    static const char *const n[] = { "v_luce", "v_fondo", "v_base", "v_pieno", "v_alto", "v_foglio", "v_testo", "v_tenue", "v_manopola", "insensitive_fg_color" }; const char *const *c = t->chiaro ? CHIARO : SCURO; GString *s = g_string_new(NULL);
    for (guint i = 0; i < G_N_ELEMENTS(n); i++) g_string_append_printf(s, "@define-color %s %s;\n", n[i], c[i]); g_string_append_printf(s, "@define-color v_accento %s;\n@define-color v_su_accento %s;\n@define-color error_color #c8322f;\n", t->accento, t->su); return g_string_free(s, FALSE);
}
static void imposta_tema(const char *nome)
{
    GVariant *v = xf_leggi("xsettings", "/Net/ThemeName"); const char *c = v && g_variant_is_of_type(v, G_VARIANT_TYPE_STRING) ? g_variant_get_string(v, NULL) : "";
    if (g_str_has_prefix(c, "Vetro") && strcmp(c, nome)) xf_scrivi("xsettings", "/Net/ThemeName", g_variant_new_string(nome)); if (v) g_variant_unref(v);      /* se l'utente ha scelto un altro tema non lo si tocca */
}
static void scrivi_temi(const Tinte *t)
{
    char *base = cartella_temi(); if (!base) return;
    if (!t->chiaro && !strcmp(t->accento, "#f5f4f2")) { imposta_tema("Vetro"); g_free(base); return; }
    char *def = definizioni(t), *tre = g_strdup_printf("/* Scritto da vetro-pannello */\n@import url(\"resource:///org/gtk/libgtk/theme/Adwaita/gtk-contained%s.css\");\n@import url(\"../../Vetro/gtk-3.0/corpo.css\");\n@import url(\"../../Vetro/gtk-3.0/prontezza.css\");\n%s", t->chiaro ? "" : "-dark", def);
    char *quattro = g_strdup_printf("/* Scritto da vetro-pannello */\n@import url(\"resource:///org/gtk/libgtk/theme/Default/Default-%s.css\");\n@import url(\"../../Vetro/gtk-4.0/corpo.css\");\n@import url(\"../../Vetro/gtk-4.0/prontezza.css\");\n%s", t->chiaro ? "light" : "dark", def), *nome = NULL, *v = NULL, *f;
    for (int i = 0; i < 2 && !nome; i++) { f = g_build_filename(base, i ? "Vetro-B" : "Vetro-A", "gtk-3.0", "gtk.css", NULL); if (g_file_get_contents(f, &v, NULL, NULL) && !strcmp(v, tre)) nome = g_strdup(i ? "Vetro-B" : "Vetro-A"); g_free(v); v = NULL; g_free(f); }      /* gia pronto? */
    if (!nome) { GVariant *a = xf_leggi("xsettings", "/Net/ThemeName"); nome = g_strdup(a && g_variant_is_of_type(a, G_VARIANT_TYPE_STRING) && !strcmp(g_variant_get_string(a, NULL), "Vetro-A") ? "Vetro-B" : "Vetro-A"); if (a) g_variant_unref(a); }
    char *c3 = g_build_filename(base, nome, "gtk-3.0", NULL), *c4 = g_build_filename(base, nome, "gtk-4.0", NULL), *cc = g_build_filename(base, nome, NULL), *ini = NULL, *idx = g_strdup_printf("[Desktop Entry]\nType=X-GNOME-Metatheme\nName=%s\nComment=Vetro with the wallpaper colors\n\n[X-GNOME-Metatheme]\nGtkTheme=%s\n", nome, nome);
    scrivi(c3, "gtk.css", tre); scrivi(c4, "gtk.css", quattro); scrivi(cc, "index.theme", idx); f = g_build_filename(base, "Vetro", "gtk-3.0", "settings.ini", NULL); if (g_file_get_contents(f, &ini, NULL, NULL)) scrivi(c3, "settings.ini", ini); imposta_tema(nome);
    g_free(f); g_free(ini); g_free(idx); g_free(c3); g_free(c4); g_free(cc); g_free(nome); g_free(def); g_free(tre); g_free(quattro); g_free(base);
}

/* ---------- programmi che non leggono i temi ---------- */
#define FIRMA "/* Scritto da Vetro: cancella questa riga per tenere le tue modifiche */"
static gboolean nostro(const char *f, const char *firma) { char *v = NULL; gboolean r = !g_file_get_contents(f, &v, NULL, NULL) || strstr(v, firma) != NULL; g_free(v); return r; }      /* nostro, o non c'e */
static void programmi_gnome(const Tinte *t, gboolean si)      /* libadwaita ignora i temi ma legge questo file */
{
    const char *const *c = t->chiaro ? CHIARO : SCURO; char *cart = g_build_filename(g_get_user_config_dir(), "gtk-4.0", NULL), *f = g_build_filename(cart, "gtk.css", NULL);
    if (nostro(f, FIRMA)) {
        if (!si) { if (g_file_test(f, G_FILE_TEST_EXISTS)) g_unlink(f); }
        else { GString *s = g_string_new(FIRMA "\n"); static const struct { const char *n; int q; } K[] = { { "window_bg", 3 }, { "window_fg", 6 }, { "view_bg", 2 }, { "view_fg", 6 }, { "headerbar_bg", 4 }, { "headerbar_fg", 6 }, { "headerbar_backdrop", 3 }, { "sidebar_bg", 4 }, { "sidebar_fg", 6 }, { "sidebar_backdrop", 3 }, { "secondary_sidebar_bg", 3 }, { "secondary_sidebar_fg", 6 }, { "popover_bg", 5 }, { "popover_fg", 6 }, { "dialog_bg", 5 }, { "dialog_fg", 6 }, { "overview_bg", 1 }, { "overview_fg", 6 } };
            for (guint i = 0; i < G_N_ELEMENTS(K); i++) g_string_append_printf(s, "@define-color %s_color %s;\n", K[i].n, c[K[i].q]);
            g_string_append_printf(s, "@define-color card_bg_color alpha(%s, .06);\n@define-color card_fg_color %s;\n@define-color accent_color %s;\n@define-color accent_bg_color %s;\n@define-color accent_fg_color %s;\n", c[0], c[6], t->accento, t->accento, t->su); scrivi(cart, "gtk.css", s->str); g_string_free(s, TRUE); }
    }
    g_free(f); g_free(cart); GSettingsSchema *sc = g_settings_schema_source_lookup(g_settings_schema_source_get_default(), "org.gnome.desktop.interface", TRUE); if (!sc) return;
    if (si && g_settings_schema_has_key(sc, "color-scheme")) { GSettings *g = g_settings_new("org.gnome.desktop.interface"); char *v = g_settings_get_string(g, "color-scheme"); const char *w = t->chiaro ? "prefer-light" : "prefer-dark"; if (strcmp(v, w)) g_settings_set_string(g, "color-scheme", w); g_free(v); g_object_unref(g); }
    g_settings_schema_unref(sc);
}
static void programmi_qt(const Tinte *t)      /* tramite qt5ct e qt6ct, se ci sono */
{
    static const char *const P[] = { "qt5ct", "qt6ct" }; const char *const *c = t->chiaro ? CHIARO : SCURO;
    for (int i = 0; i < 2; i++) {
        char *pr = g_find_program_in_path(P[i]); if (!pr) continue; g_free(pr); char *cart = g_build_filename(g_get_user_config_dir(), P[i], NULL), *col = g_build_filename(cart, "colors", NULL), *f = g_strconcat(cart, "/", P[i], ".conf", NULL), *sch = g_build_filename(col, "Vetro.conf", NULL);
        /* nell'ordine di QPalette: testo, pulsante, luce, mezzaluce, scuro, medio, testo, testo vivo, testo pulsante, base, finestra, ombra, selezione, testo selezione, link, link visto, riga alterna, -, suggerimento, testo suggerimento, segnaposto */
        const char *r[] = { c[6], c[4], c[4], c[4], c[1], c[1], c[6], "#ffffff", c[6], c[2], c[3], "#000000", t->accento, t->su, t->accento, t->accento, c[3], c[3], c[4], c[6], c[7] }; GString *a = g_string_new(NULL), *b = g_string_new(NULL);
        for (guint k = 0; k < G_N_ELEMENTS(r); k++) { g_string_append_printf(a, "%s#ff%s", k ? ", " : "", r[k] + 1); g_string_append_printf(b, "%s#ff%s", k ? ", " : "", (k == 0 || k == 6 || k == 8 ? c[9] : r[k]) + 1); }
        char *s = g_strdup_printf("[ColorScheme]\nactive_colors=%s\ndisabled_colors=%s\ninactive_colors=%s\n", a->str, b->str, a->str); scrivi(col, "Vetro.conf", s); g_free(s);
        if (nostro(f, "colors/Vetro.conf")) { GKeyFile *k = g_key_file_new(); g_key_file_load_from_file(k, f, G_KEY_FILE_KEEP_COMMENTS, NULL); g_key_file_set_string(k, "Appearance", "color_scheme_path", sch); g_key_file_set_string(k, "Appearance", "custom_palette", "true"); if (!g_key_file_has_key(k, "Appearance", "style", NULL)) g_key_file_set_string(k, "Appearance", "style", "Fusion"); if (!g_key_file_has_key(k, "Appearance", "icon_theme", NULL)) g_key_file_set_string(k, "Appearance", "icon_theme", "Vetro"); char *n = g_key_file_to_data(k, NULL, NULL), *nome = g_strconcat(P[i], ".conf", NULL); scrivi(cart, nome, n); g_free(n); g_free(nome); g_key_file_unref(k); }
        g_string_free(a, TRUE); g_string_free(b, TRUE); g_free(cart); g_free(col); g_free(f); g_free(sch);
    }
}

/* ---------- calcolo ---------- */
static gboolean e_giorno(GKeyFile *c, int *fra)
{
    time_t t = time(NULL); struct tm q; localtime_r(&t, &q); int a, b, h = q.tm_hour * 60 + q.tm_min, x, y; sole(t, &a, &b); char *da = testo(c, "chiaro_da", ""), *al = testo(c, "chiaro_a", "");
    if (sscanf(da, "%d:%d", &x, &y) == 2) a = x * 60 + y; if (sscanf(al, "%d:%d", &x, &y) == 2) b = x * 60 + y; g_free(da); g_free(al); if (b - a >= 1440) { *fra = 3600; return TRUE; }      /* oltre il circolo polare, d'estate */
    int l = (b - a + 1440) % 1440, k = (h - a + 1440) % 1440; *fra = ((k < l ? l - k : 1440 - k) * 60) - q.tm_sec + 1; return k < l;
}
static gboolean scaduto(gpointer x) { (void)x; timer = 0; if (avvisa) avvisa(); return G_SOURCE_REMOVE; }
gboolean vetro_colori(GKeyFile *conf, gboolean forza)      /* forza: riscrive i temi anche se i colori sono gli stessi */
{
    Tinte n = { 0 }; char *tema = testo(conf, "tema", "scuro"), *acc = testo(conf, "accento", "sfondo"), *col = testo(conf, "colore_accento", "#a99fe6"), *gn = testo(conf, "gnome", "si"); int fra = 0; double h, s, l; GdkRGBA k; if (timer) { g_source_remove(timer); timer = 0; }
    automatico = !strcmp(tema, "automatico"); n.chiaro = automatico ? e_giorno(conf, &fra) : !strcmp(tema, "chiaro"); if (automatico) timer = g_timeout_add_seconds(CLAMP(fra, 5, 600), scaduto, NULL);      /* al piu ogni dieci minuti: dopo una sospensione l'ora e saltata */
    segue = !strcmp(acc, "sfondo"); strcpy(n.su, n.chiaro ? "#ffffff" : "#121317"); strcpy(n.accento, n.chiaro ? "#2b2c33" : "#f5f4f2");
    if (segue) { long v = proprieta("_VETRO_TINTA", 0x808080); hsl((v >> 16 & 255) / 255., (v >> 8 & 255) / 255., (v & 255) / 255., &h, &s, &l); if (s > .05) da_hsl(h, n.chiaro ? CLAMP(s, .35, .62) : CLAMP(s, .5, .85), n.chiaro ? .40 : .79, n.accento); }
    else if (!strcmp(acc, "scelto") && gdk_rgba_parse(&k, col)) { g_snprintf(n.accento, 8, "#%02x%02x%02x", (int)(k.red * 255 + .5), (int)(k.green * 255 + .5), (int)(k.blue * 255 + .5)); strcpy(n.su, .3 * k.red + .59 * k.green + .11 * k.blue > .5 ? "#121317" : "#ffffff"); }
    gboolean diverso = memcmp(&n, &ora, sizeof n) != 0; ora = n; long v = strtol(n.accento + 1, NULL, 16); Display *d = GDK_DISPLAY_XDISPLAY(gdk_display_get_default()); XChangeProperty(d, DefaultRootWindow(d), XInternAtom(d, "_VETRO_ACCENTO", False), XA_CARDINAL, 32, PropModeReplace, (unsigned char *)&v, 1);
    if (diverso || forza) { scrivi_temi(&n); programmi_gnome(&n, strcmp(gn, "no") != 0); programmi_qt(&n); } g_free(tema); g_free(acc); g_free(col); g_free(gn); return diverso;
}
static GdkFilterReturn radice(GdkXEvent *x, GdkEvent *e, gpointer u)
{
    (void)e; (void)u; XEvent *v = x; static Atom a; if (!a) a = XInternAtom(v->xany.display, "_VETRO_TINTA", False); if (v->type == PropertyNotify && v->xproperty.atom == a && segue) { if (timer) g_source_remove(timer); timer = g_timeout_add(50, scaduto, NULL); } return GDK_FILTER_CONTINUE;
}
void vetro_colori_segui(void (*f)(void))
{
    avvisa = f; GdkWindow *r = gdk_get_default_root_window(); gdk_window_set_events(r, gdk_window_get_events(r) | GDK_PROPERTY_CHANGE_MASK); gdk_window_add_filter(r, radice, NULL);
    if (segue) { if (timer) g_source_remove(timer); timer = g_timeout_add(50, scaduto, NULL); }      /* lo sfondo puo aver scritto la tinta prima che ascoltassimo */
}
