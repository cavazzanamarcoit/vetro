/* SPDX-License-Identifier: GPL-3.0-only */
/* Menu: categorie, ricerca che tollera gli errori, file.
 * Le righe si creano alla prima apertura e si rifanno solo se cambiano le
 * applicazioni. L'elenco dei file vive solo mentre serve: si legge in un
 * thread alla prima ricerca e si libera poco dopo la chiusura del menu. */
#include "vetro-lingua.h"
#include "vetro-utili.h"
#include "vetro-calcolo.h"
#include "emoji-it.h"
#include <X11/XKBlib.h>
#include <X11/Xlib.h>
#include <X11/extensions/XInput2.h>
#include <X11/keysym.h>
#include <dirent.h>
#include <gio/gdesktopappinfo.h>
#include <glib-unix.h>
#ifdef __GLIBC__
#include <malloc.h>
#else
#define malloc_trim(x) ((void)(x))
#endif
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
G_MODULE_EXPORT const char vetro_nome[] = D("Menu applicazioni", "Application menu");
G_MODULE_EXPORT const char vetro_opzioni[] =
    D("icona|testo|view-app-grid-symbolic|Icona\n"
    "testo|testo||Testo accanto all'icona\n"
    "larghezza|numero|600|Larghezza\n"
    "altezza|numero|520|Altezza\n"
    "cerca_file|si-no|si|Cerca anche i file\n"
    "cartelle|testo|~|Cartelle in cui cercare (separate da virgola)\n"
    "calcoli|si-no|si|Calcoli ed emoji nella ricerca\n"
    "tasto_super|si-no|si|Si apre premendo il tasto Super da solo", "icona|testo|view-app-grid-symbolic|Icon\n"
        "testo|testo||Text next to the icon\n"
        "larghezza|numero|600|Width\n"
        "altezza|numero|520|Height\n"
        "cerca_file|si-no|si|Search files too\n"
        "cartelle|testo|~|Folders to search (comma separated)\n"
        "calcoli|si-no|si|Calculations and emoji in the search\n"
        "tasto_super|si-no|si|Opens when the Super key is pressed alone");

enum { C_PREFERITE, C_TUTTE, C_INTERNET, C_UFFICIO, C_MEDIA, C_GRAFICA, C_GIOCHI, C_SVILUPPO, C_ISTRUZIONE, C_ACCESSORI, C_SISTEMA, C_IMPOSTAZIONI, C_ALTRO, C_RECENTI, N_CAT };
static const struct { const char *nome, *icona, *xdg; } CAT[N_CAT] = {
    { D("Preferite", "Favorites"), "starred-symbolic", NULL }, { D("Tutte", "All"), "view-app-grid-symbolic", NULL },
    { "Internet", "applications-internet-symbolic", "Network" }, { D("Ufficio", "Office"), "applications-office-symbolic", "Office" },
    { D("Audio e video", "Audio and video"), "applications-multimedia-symbolic", "AudioVideo;Audio;Video" }, { D("Grafica", "Graphics"), "applications-graphics-symbolic", "Graphics" },
    { D("Giochi", "Games"), "applications-games-symbolic", "Game" }, { D("Sviluppo", "Development"), "applications-development-symbolic", "Development" },
    { D("Istruzione", "Education"), "applications-science-symbolic", "Education;Science" }, { D("Accessori", "Accessories"), "applications-utilities-symbolic", "Utility" },
    { D("Sistema", "System"), "applications-system-symbolic", "System" }, { D("Impostazioni", "Settings"), "preferences-system-symbolic", "Settings" },
    { D("Altro", "Other"), "applications-other-symbolic", NULL }, { D("File recenti", "Recent files"), "document-open-recent-symbolic", NULL },
};
#define MAX_FILE 200000
#define FILE_MOSTRATI 8

typedef struct { const char *via, *piega; guint8 liv, cart; } Voce;
typedef struct { GStringChunk *testo; GArray *voci; } Indice;
enum { G_CALCOLO = -1, G_APP, G_EMOJI, G_FILE };      /* in quest'ordine nei risultati */
typedef struct { GAppInfo *app; char *id, *nome, *parole, *iniziali, *file, *copia; int gruppo; guint cat; int punti; GtkWidget *stella; } Riga;
typedef struct {
    VetroContesto *c; GtkWidget *b, *pop, *cerca, *lista, *sw, *cat, *swcat, *nota; GAppInfoMonitor *mon;
    char *filtro; gboolean vecchio, file, costruisce, calcoli; int categoria;
    GKeyFile *uso; char *f_uso; GPtrArray *preferite;
    Indice *ind; gint64 quando; guint scade; GCancellable *ferma;
    Display *x; int xi, giu; guint fd; gint64 da;
    gboolean pronto; guint attesa, resto; int limite, conto;
} Menu;

/* Il thread dei file puo sopravvivere a una ricarica del pannello */
G_MODULE_EXPORT const char *g_module_check_init(GModule *m);
const char *g_module_check_init(GModule *m) { g_module_make_resident(m); return NULL; }

/* ---------- testo ---------- */
static char *piega(const char *s)          /* minuscole, senza accenti */
{
    if (!s) return g_strdup("");
    if (g_str_is_ascii(s)) return g_ascii_strdown(s, -1);
    char *v = g_utf8_make_valid(s, -1), *n = g_str_to_ascii(v, NULL), *r = g_ascii_strdown(n, -1); g_free(n); g_free(v);
    return r;
}
static gboolean stacco(char c) { return !g_ascii_isalnum(c); }
static const char *a_inizio_parola(const char *t, const char *p)
{
    for (const char *q = t; (q = strstr(q, p)); q++) if (q == t || stacco(q[-1])) return q;
    return NULL;
}
/* Errori fra la parola scritta e l'inizio di w; due lettere scambiate contano uno */
static int errori(const char *p, const char *w, int lw)
{
    int n = strlen(p), D[24][28], r = 99;
    if (n > 22) return 99;
    lw = MIN(lw, MIN(n + 2, 26));
    for (int i = 0; i <= n; i++) for (int j = 0; j <= lw; j++) {
        if (!i || !j) { D[i][j] = i + j; continue; }
        int v = MIN(MIN(D[i-1][j], D[i][j-1]) + 1, D[i-1][j-1] + (p[i-1] != w[j-1]));
        if (i > 1 && j > 1 && p[i-1] == w[j-2] && p[i-2] == w[j-1]) v = MIN(v, D[i-2][j-2] + 1);
        D[i][j] = v;
    }
    for (int j = 0; j <= lw; j++) r = MIN(r, D[n][j]);
    return r;
}
static gboolean quasi(const char *p, const char *t)
{
    int n = strlen(p), max = n >= 7 ? 2 : n >= 4 ? 1 : 0;
    if (!max) return FALSE;
    while (*t) {
        while (*t && stacco(*t)) t++;
        const char *i = t; while (*t && !stacco(*t)) t++;
        if (t - i >= 3 && errori(p, i, t - i) <= max) return TRUE;
    }
    return FALSE;
}
static int punti_parola(Riga *r, const char *p)
{
    size_t n = strlen(p);
    if (!strcmp(r->nome, p)) return 120;
    if (g_str_has_prefix(r->nome, p)) return 100;
    if (a_inizio_parola(r->nome, p)) return 85;
    if (n > 1 && g_str_has_prefix(r->iniziali, p)) return 70;
    if (n > 1 && strstr(r->nome, p)) return 60;
    if (a_inizio_parola(r->parole, p)) return n > 1 ? 45 : 25;
    if (n > 2 && strstr(r->parole, p)) return 25;
    if (quasi(p, r->nome)) return 20;
    return quasi(p, r->parole) ? 10 : 0;
}

/* ---------- uso e preferite ---------- */
static double frequenza(Menu *m, const char *id)     /* quante volte, pesato su quanto di recente */
{
    char *s = g_key_file_get_string(m->uso, "uso", id, NULL); double r = 0;
    if (s) { char *q; double n = g_ascii_strtod(s, &q); gint64 t = *q == ' ' ? g_ascii_strtoll(q, NULL, 10) : 0; double g = (g_get_real_time() / 1000000 - t) / 86400.; r = n / (1 + MAX(g, 0) / 14); g_free(s); }
    return r;
}
static void salva_uso(Menu *m)
{
    char *d = g_path_get_dirname(m->f_uso); GError *e = NULL; g_mkdir_with_parents(d, 0700); g_free(d);
    if (!g_key_file_save_to_file(m->uso, m->f_uso, &e)) { g_warning("%s", e->message); g_error_free(e); }
}
static void usata(Menu *m, const char *id)
{
    char *s = g_key_file_get_string(m->uso, "uso", id, NULL), *n = g_strdup_printf("%d %" G_GINT64_FORMAT, (s ? atoi(s) : 0) + 1, g_get_real_time() / 1000000);
    g_key_file_set_string(m->uso, "uso", id, n); g_free(s); g_free(n); salva_uso(m);
}
static int posto(Menu *m, const char *id) { for (guint i = 0; i < m->preferite->len; i++) if (!strcmp(m->preferite->pdata[i], id)) return (int)i; return -1; }
static void leggi_uso(Menu *m)
{
    g_key_file_load_from_file(m->uso, m->f_uso, 0, NULL);
    char *s = g_key_file_get_string(m->uso, "preferite", "elenco", NULL);
    if (!s) s = g_key_file_get_string(m->c->conf, "lanciatori", "applicazioni", NULL);      /* si parte dai lanciatori */
    char **v = g_strsplit_set(s ? s : "", ",;", -1);
    for (int i = 0; v[i]; i++) if (*g_strstrip(v[i])) g_ptr_array_add(m->preferite, g_str_has_suffix(v[i], ".desktop") ? g_strdup(v[i]) : g_strconcat(v[i], ".desktop", NULL));
    g_strfreev(v); g_free(s);
}

/* ---------- righe ---------- */
static void riga_via(gpointer p) { Riga *r = p; g_clear_object(&r->app); g_free(r->id); g_free(r->nome); g_free(r->parole); g_free(r->iniziali); g_free(r->file); g_free(r->copia); g_free(r); }
static Riga *riga(gpointer w) { return g_object_get_data(G_OBJECT(w), "r"); }
static GtkWidget *crea_riga(Riga *r, GIcon *ic, const char *titolo, const char *sotto, GtkWidget **scatola)
{
    GtkWidget *w = gtk_list_box_row_new(), *x = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12), *t = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0), *n = gtk_label_new(titolo);
    GtkWidget *im = ic ? gtk_image_new_from_gicon(ic, GTK_ICON_SIZE_DND) : gtk_image_new_from_icon_name("application-x-executable", GTK_ICON_SIZE_DND);
    if (r->gruppo == G_EMOJI) { g_object_ref_sink(im); gtk_widget_destroy(im); g_object_unref(im); im = gtk_label_new(NULL); char *mk = g_markup_printf_escaped("<span size=\"19000\">%s</span>", r->copia); gtk_label_set_markup(GTK_LABEL(im), mk); g_free(mk); gtk_widget_set_size_request(im, vetro_px(30), -1); }
    gtk_widget_set_can_focus(w, FALSE); if (GTK_IS_IMAGE(im)) gtk_image_set_pixel_size(GTK_IMAGE(im), vetro_px(30)); gtk_widget_set_valign(t, GTK_ALIGN_CENTER);
    gtk_label_set_xalign(GTK_LABEL(n), 0); gtk_label_set_ellipsize(GTK_LABEL(n), PANGO_ELLIPSIZE_END); gtk_box_pack_start(GTK_BOX(t), n, FALSE, FALSE, 0);
    if (sotto && *sotto) {
        GtkWidget *q = gtk_label_new(NULL); char *mk = g_markup_printf_escaped("<small>%s</small>", sotto); gtk_label_set_markup(GTK_LABEL(q), mk); g_free(mk);
        gtk_label_set_xalign(GTK_LABEL(q), 0); gtk_label_set_ellipsize(GTK_LABEL(q), r->file ? PANGO_ELLIPSIZE_MIDDLE : PANGO_ELLIPSIZE_END);
        gtk_style_context_add_class(gtk_widget_get_style_context(q), "tenue"); gtk_box_pack_start(GTK_BOX(t), q, FALSE, FALSE, 0);
    }
    gtk_box_pack_start(GTK_BOX(x), im, FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(x), t, TRUE, TRUE, 0); gtk_container_add(GTK_CONTAINER(w), x);
    g_object_set_data_full(G_OBJECT(w), "r", r, riga_via);
    if (scatola) *scatola = x;
    return w;
}
static guint categorie_di(GAppInfo *a)
{
    const char *s = G_IS_DESKTOP_APP_INFO(a) ? g_desktop_app_info_get_categories(G_DESKTOP_APP_INFO(a)) : NULL; guint b = 0;
    char **v = g_strsplit(s ? s : "", ";", -1);
    for (int i = C_INTERNET; i <= C_IMPOSTAZIONI; i++) { char **x = g_strsplit(CAT[i].xdg, ";", -1); for (int j = 0; x[j]; j++) if (g_strv_contains((const char *const *)v, x[j])) b |= 1u << i; g_strfreev(x); }
    g_strfreev(v);
    if (b & (1u << C_IMPOSTAZIONI)) b = 1u << C_IMPOSTAZIONI;
    return b ? b : 1u << C_ALTRO;
}
static void aggiorna(Menu *m, gboolean in_cima);
static void stella(Riga *r, gboolean si)
{
    gtk_image_set_from_icon_name(GTK_IMAGE(gtk_bin_get_child(GTK_BIN(r->stella))), si ? "starred-symbolic" : "non-starred-symbolic", GTK_ICON_SIZE_MENU);
    gtk_widget_set_tooltip_text(r->stella, si ? T("Togli dalle preferite", "Remove from favorites") : T("Aggiungi alle preferite", "Add to favorites"));
    GtkStyleContext *c = gtk_widget_get_style_context(r->stella); if (si) gtk_style_context_add_class(c, "accesa"); else gtk_style_context_remove_class(c, "accesa");
}
static void preferisci(GtkWidget *b, Menu *m)
{
    Riga *r = g_object_get_data(G_OBJECT(b), "riga"); int i = posto(m, r->id);
    if (i >= 0) g_ptr_array_remove_index(m->preferite, i); else g_ptr_array_add(m->preferite, g_strdup(r->id));
    GString *s = g_string_new(NULL); for (guint k = 0; k < m->preferite->len; k++) g_string_append_printf(s, "%s%s", k ? "," : "", (char *)m->preferite->pdata[k]);
    g_key_file_set_string(m->uso, "preferite", "elenco", s->str); g_string_free(s, TRUE); salva_uso(m);
    stella(r, i < 0); aggiorna(m, FALSE);
}
static void riempi(Menu *m)
{
    gtk_container_foreach(GTK_CONTAINER(m->lista), (GtkCallback)(void (*)(void))gtk_widget_destroy, NULL);
    gtk_container_foreach(GTK_CONTAINER(m->cat), (GtkCallback)(void (*)(void))gtk_widget_destroy, NULL);
    guint viste = 1u << C_PREFERITE | 1u << C_TUTTE | (m->file ? 1u << C_RECENTI : 0); GList *l = g_app_info_get_all();
    for (GList *i = l; i; i = i->next) {
        GAppInfo *a = i->data; if (!g_app_info_should_show(a) || !g_app_info_get_id(a)) { g_object_unref(a); continue; }
        gboolean dk = G_IS_DESKTOP_APP_INFO(a); const char *d = g_app_info_get_description(a), *g = dk ? g_desktop_app_info_get_generic_name(G_DESKTOP_APP_INFO(a)) : NULL;
        const char *const *kw = dk ? g_desktop_app_info_get_keywords(G_DESKTOP_APP_INFO(a)) : NULL; char *k = kw ? g_strjoinv(" ", (char **)kw) : NULL;
        Riga *r = g_new0(Riga, 1); r->app = a; r->id = g_strdup(g_app_info_get_id(a)); r->nome = piega(g_app_info_get_display_name(a)); r->cat = categorie_di(a); viste |= r->cat;
        GString *t = g_string_new(NULL), *z = g_string_new(NULL); const char *ex = g_app_info_get_executable(a);
        g_string_printf(t, "%s %s %s %s", g ? g : "", k ? k : "", ex ? ex : "", d ? d : "");
        for (int c = C_INTERNET; c < C_ALTRO; c++) if (r->cat & (1u << c)) g_string_append_printf(t, " %s", TD(CAT[c].nome));
        for (char *q = r->nome; *q; q++) if (!stacco(*q) && (q == r->nome || stacco(q[-1]))) g_string_append_c(z, *q);
        r->parole = piega(t->str); g_string_free(t, TRUE); r->iniziali = g_string_free(z, FALSE); g_free(k);
        GtkWidget *x, *w = crea_riga(r, g_app_info_get_icon(a), g_app_info_get_display_name(a), d && *d ? d : g, &x);
        r->stella = gtk_button_new(); gtk_container_add(GTK_CONTAINER(r->stella), gtk_image_new()); gtk_widget_set_can_focus(r->stella, FALSE); gtk_widget_set_valign(r->stella, GTK_ALIGN_CENTER);
        gtk_style_context_add_class(gtk_widget_get_style_context(r->stella), "stella"); stella(r, posto(m, r->id) >= 0);
        g_object_set_data(G_OBJECT(r->stella), "riga", r); g_signal_connect(r->stella, "clicked", G_CALLBACK(preferisci), m); gtk_box_pack_end(GTK_BOX(x), r->stella, FALSE, FALSE, 0);
        gtk_container_add(GTK_CONTAINER(m->lista), w);
    }
    g_list_free(l);
    for (int i = 0; i < N_CAT; i++) if (viste & (1u << i)) {
        GtkWidget *w = gtk_list_box_row_new(), *x = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 9), *n = gtk_label_new(TD(CAT[i].nome)); GIcon *ic = g_themed_icon_new_with_default_fallbacks(CAT[i].icona);
        GtkWidget *im = gtk_image_new_from_gicon(ic, GTK_ICON_SIZE_MENU); gtk_image_set_pixel_size(GTK_IMAGE(im), vetro_px(16)); g_object_unref(ic);
        gtk_label_set_xalign(GTK_LABEL(n), 0); gtk_box_pack_start(GTK_BOX(x), im, FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(x), n, TRUE, TRUE, 0);
        gtk_widget_set_can_focus(w, FALSE); gtk_container_add(GTK_CONTAINER(w), x); g_object_set_data(G_OBJECT(w), "cat", GINT_TO_POINTER(i)); gtk_container_add(GTK_CONTAINER(m->cat), w);
    }
    gtk_widget_show_all(m->lista); gtk_widget_show_all(m->cat); m->vecchio = FALSE;
    gtk_container_foreach(GTK_CONTAINER(m->lista), (GtkCallback)(void (*)(void))gtk_widget_set_no_show_all, GINT_TO_POINTER(TRUE));      /* le mostra scopri() */
}

/* ---------- file ---------- */
static void indice_via(Indice *i) { g_string_chunk_free(i->testo); g_array_free(i->voci, TRUE); g_free(i); }
typedef struct { char *via; dev_t dev; guint8 liv; } Cart;
static void esplora(GTask *t, gpointer o, gpointer dati, GCancellable *stop)
{
    (void)o; char **rad = dati; Indice *in = g_new(Indice, 1); in->testo = g_string_chunk_new(65536); in->voci = g_array_new(FALSE, FALSE, sizeof(Voce));
    GQueue q = G_QUEUE_INIT; struct stat s;
    for (int i = 0; rad[i]; i++) if (!stat(rad[i], &s) && S_ISDIR(s.st_mode)) { Cart *c = g_new0(Cart, 1); c->via = g_strdup(rad[i]); c->dev = s.st_dev; g_queue_push_tail(&q, c); }
    for (Cart *c; (c = g_queue_pop_head(&q)); g_free(c->via), g_free(c)) {        /* in ampiezza: prima le cartelle vicine */
        DIR *d = in->voci->len < MAX_FILE && !g_cancellable_is_cancelled(stop) ? opendir(c->via) : NULL; struct dirent *e;
        if (!d) continue;
        while ((e = readdir(d)) && in->voci->len < MAX_FILE) {
            if (*e->d_name == '.' || e->d_type == DT_LNK) continue;
            char *v = g_build_filename(c->via, e->d_name, NULL); gboolean cart = e->d_type == DT_DIR;
            if ((cart || e->d_type == DT_UNKNOWN) && !lstat(v, &s)) cart = S_ISDIR(s.st_mode);
            char *p = piega(v); Voce x = { g_string_chunk_insert(in->testo, v), g_string_chunk_insert(in->testo, p), c->liv, cart }; g_array_append_val(in->voci, x); g_free(p);
            if (cart && s.st_dev == c->dev && c->liv < 30 && strcmp(e->d_name, "node_modules") && strcmp(e->d_name, "__pycache__")) {
                Cart *n = g_new(Cart, 1); n->via = v; n->dev = c->dev; n->liv = c->liv + 1; g_queue_push_tail(&q, n);      /* niente altri dischi o reti montate dentro */
            } else g_free(v);
        }
        closedir(d);
    }
    g_task_return_pointer(t, in, (GDestroyNotify)(void (*)(void))indice_via);
}
static void esplorato(GObject *o, GAsyncResult *r, gpointer p)
{
    (void)p; Menu *m = g_object_get_data(o, "menu"); Indice *i = g_task_propagate_pointer(G_TASK(r), NULL);
    m->costruisce = FALSE;
    if (!i) return;
    if (m->ind) indice_via(m->ind);
    m->ind = i; m->quando = g_get_monotonic_time();
    if (m->pop && gtk_widget_get_visible(m->pop) && m->filtro && *m->filtro) aggiorna(m, FALSE);
}
static void prepara_file(Menu *m)
{
    if (!m->file || m->costruisce || (m->ind && g_get_monotonic_time() - m->quando < 60 * G_USEC_PER_SEC)) return;
    char *s = vetro_testo(m->c, "cartelle", "~"), **v = g_strsplit(*s ? s : "~", ",", -1);
    for (int i = 0; v[i]; i++) { g_strstrip(v[i]); if (*v[i] == '~') { char *n = g_strconcat(g_get_home_dir(), v[i] + 1, NULL); g_free(v[i]); v[i] = n; } }
    GTask *t = g_task_new(m->b, m->ferma, esplorato, NULL); g_task_set_task_data(t, v, (GDestroyNotify)g_strfreev); g_task_run_in_thread(t, esplora); g_object_unref(t);
    g_free(s); m->costruisce = TRUE;
}
static gboolean dimentica(gpointer p) { Menu *m = p; m->scade = 0; if (m->ind) indice_via(m->ind); m->ind = NULL; malloc_trim(0); return G_SOURCE_REMOVE; }
static void presto(Menu *m, guint ms);
static void chiuso(Menu *m) { if (m->resto) { g_source_remove(m->resto); m->resto = 0; } presto(m, 120); if (m->ind && !m->scade) m->scade = g_timeout_add_seconds(45, dimentica, m); }

static void aggiungi_file(Menu *m, const char *via, gboolean cart, int punti)
{
    GIcon *ic = NULL;
    if (cart) ic = g_themed_icon_new("folder");
    else { char *t = g_content_type_guess(via, NULL, 0, NULL); ic = g_content_type_get_icon(t); g_free(t); }
    Riga *r = g_new0(Riga, 1); r->file = g_strdup(via); r->gruppo = G_FILE; r->punti = punti;
    char *n = g_path_get_basename(via), *d = g_path_get_dirname(via), *u = g_filename_display_name(n), *h; const char *casa = g_get_home_dir(); size_t l = strlen(casa);
    h = !strncmp(d, casa, l) && (d[l] == '/' || !d[l]) ? g_strconcat("~", d + l, NULL) : g_strdup(d); char *hu = g_filename_display_name(h); r->nome = piega(n);
    GtkWidget *w = crea_riga(r, ic, u, hu, NULL); gtk_widget_show_all(w); gtk_widget_set_no_show_all(w, TRUE); gtk_container_add(GTK_CONTAINER(m->lista), w);
    g_object_unref(ic); g_free(n); g_free(d); g_free(u); g_free(h); g_free(hu);
}
static void cerca_file(Menu *m, char **p)
{
    struct { const Voce *v; int p; } top[FILE_MOSTRATI]; int n = 0;
    for (guint i = 0; i < m->ind->voci->len; i++) {
        const Voce *v = &g_array_index(m->ind->voci, Voce, i); const char *nome = strrchr(v->piega, '/') + 1; int tot = 0, k = 0, nel_nome = 0;
        for (; p[k]; k++) {
            const char *q = strstr(nome, p[k]); int s;
            if (!q) { if (!strstr(v->piega, p[k])) break; s = 15; }          /* le altre parole possono stare nella cartella */
            else { nel_nome++; size_t l = strlen(p[k]); s = q == nome ? (!nome[l] || nome[l] == '.' ? 100 : 80) : a_inizio_parola(nome, p[k]) ? 60 : 35; }
            tot += s;
        }
        if (p[k] || !nel_nome) continue;
        tot = tot / k * 10 - v->liv * 25 - (int)MIN(strlen(nome), 80) + (v->cart ? 20 : 0);
        if (n == FILE_MOSTRATI && tot <= top[n-1].p) continue;
        int j = n < FILE_MOSTRATI ? n++ : n - 1;
        for (; j > 0 && top[j-1].p < tot; j--) top[j] = top[j-1];
        top[j].v = v; top[j].p = tot;
    }
    for (int i = 0; i < n; i++) if (g_file_test(top[i].v->via, G_FILE_TEST_EXISTS)) aggiungi_file(m, top[i].v->via, top[i].v->cart, 1000 - i);
}
static int piu_recente(gconstpointer a, gconstpointer b) { time_t x = gtk_recent_info_get_modified((GtkRecentInfo *)a), y = gtk_recent_info_get_modified((GtkRecentInfo *)b); return x < y ? 1 : x > y ? -1 : 0; }
static void recenti(Menu *m)
{
    GList *l = g_list_sort(gtk_recent_manager_get_items(gtk_recent_manager_get_default()), piu_recente); int n = 0;
    for (GList *i = l; i && n < 20; i = i->next) {
        char *v = gtk_recent_info_is_local(i->data) ? g_filename_from_uri(gtk_recent_info_get_uri(i->data), NULL, NULL) : NULL;
        if (v && !strstr(v, "/gvfs/") && g_file_test(v, G_FILE_TEST_EXISTS))      /* i dischi in rete possono far aspettare */
            aggiungi_file(m, v, g_file_test(v, G_FILE_TEST_IS_DIR), 1000 - n++);
        g_free(v);
    }
    g_list_free_full(l, (GDestroyNotify)gtk_recent_info_unref);
}

/* ---------- calcoli ed emoji: Invio li copia ---------- */
static void aggiungi_copia(Menu *m, int gruppo, const char *copia, const char *titolo, const char *sotto, int punti)
{
    Riga *r = g_new0(Riga, 1); r->copia = g_strdup(copia); r->gruppo = gruppo; r->punti = punti; r->nome = g_strdup(titolo); GIcon *ic = gruppo == G_CALCOLO ? g_themed_icon_new("accessories-calculator") : NULL;
    GtkWidget *w = crea_riga(r, ic, titolo, sotto, NULL); if (ic) g_object_unref(ic); gtk_widget_show_all(w); gtk_widget_set_no_show_all(w, TRUE); gtk_container_add(GTK_CONTAINER(m->lista), w);
}
static gboolean tutte_dentro(const char *t, char **p, int n) { for (int i = 0; i < n; i++) if (!a_inizio_parola(t, p[i])) return FALSE; return TRUE; }
static void cerca_emoji(Menu *m, const char *q, int max, gboolean inglese)      /* q gia piegato */
{
    char **p = g_strsplit(q, " ", -1); int np = 0, n = 0; for (int i = 0; p[i]; i++) if (*p[i]) { char *t = p[i]; p[i] = p[np]; p[np++] = t; } GHashTable *viste = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
    if (vetro_en()) inglese = TRUE;
    for (int giro = 0; giro < 2; giro++) for (guint i = 0; i < G_N_ELEMENTS(EMOJI) && n < max && !(vetro_en() && np); i++) {      /* prima quelle che cominciano cosi */
        const char *nome = strchr(EMOJI[i], ' ') + 1; char *e = g_strndup(EMOJI[i], nome - 1 - EMOJI[i]), *t = piega(nome); if (vetro_en()) nome = ""; gboolean inizia = !np || g_str_has_prefix(t, p[0]); if (inizia == !giro && tutte_dentro(t, p, np)) { aggiungi_copia(m, G_EMOJI, e, nome, NULL, 1000 - n++); g_hash_table_add(viste, g_strdup(e)); } g_free(e); g_free(t); }
    GBytes *b = inglese && np && n < max ? g_resources_lookup_data("/org/gtk/libgtk/emoji/en.data", 0, NULL) : NULL; if (!b) b = inglese && np && n < max ? g_resources_lookup_data("/org/gtk/libgtk/emoji/emoji.data", 0, NULL) : NULL;
    if (b) {
        GVariant *v = g_variant_ref_sink(g_variant_new_from_bytes(G_VARIANT_TYPE("a(ausasu)"), b, TRUE)); gsize k = g_variant_n_children(v);
        for (gsize i = 0; i < k && n < max; i++) {
            GVariant *u = g_variant_get_child_value(v, i), *c, *w; const char *nome; guint32 g; g_variant_get(u, "(@au&s@asu)", &c, &nome, &w, &g); GString *t = g_string_new(nome), *e = g_string_new(NULL); for (gsize j = 0; j < g_variant_n_children(w); j++) { const char *x; g_variant_get_child(w, j, "&s", &x); g_string_append_printf(t, " %s", x); } char *l = g_ascii_strdown(t->str, -1);
            if (tutte_dentro(l, p, np)) { for (gsize j = 0; j < g_variant_n_children(c); j++) { guint32 x; g_variant_get_child(c, j, "u", &x); if (x) g_string_append_unichar(e, x); } if (e->len && !g_hash_table_contains(viste, e->str)) aggiungi_copia(m, G_EMOJI, e->str, nome, NULL, 1000 - n++); }
            g_free(l); g_string_free(t, TRUE); g_string_free(e, TRUE); g_variant_unref(c); g_variant_unref(w); g_variant_unref(u); }
        g_variant_unref(v); g_bytes_unref(b); }
    g_hash_table_unref(viste); g_strfreev(p);
}

/* ---------- elenco ---------- */
/* Prima le righe che si vedono, poi le altre a gruppi nei momenti liberi. Vanno nascoste
 * davvero: di quelle solo filtrate GTK ricalcola comunque lo stile, e cento insieme si sentono. */
static gboolean filtra(GtkListBoxRow *w, gpointer p) { (void)p; return riga(w)->punti > 0; }
static gboolean si_vede(GtkListBoxRow *r) { return gtk_widget_get_visible(GTK_WIDGET(r)) && gtk_widget_get_child_visible(GTK_WIDGET(r)); }
static void scopri(Menu *m)
{
    GtkListBoxRow *r; m->conto = 0;
    for (int i = 0; (r = gtk_list_box_get_row_at_index(GTK_LIST_BOX(m->lista), i)); i++) { gboolean si = riga(r)->punti > 0 && m->conto++ < m->limite; if (si != gtk_widget_get_visible(GTK_WIDGET(r))) gtk_widget_set_visible(GTK_WIDGET(r), si); }
}
static gboolean altre(gpointer p)
{
    Menu *m = p; m->limite += 12; scopri(m);
    if (m->conto > m->limite) return G_SOURCE_CONTINUE;
    m->limite = G_MAXINT; m->resto = 0; return G_SOURCE_REMOVE;
}
static void il_resto(Menu *m) { if (!m->resto && m->limite != G_MAXINT) m->resto = g_timeout_add_full(G_PRIORITY_LOW, 16, altre, m, NULL); }
static int ordina(GtkListBoxRow *a, GtkListBoxRow *b, gpointer p)
{
    (void)p; Riga *x = riga(a), *y = riga(b);
    if (x->gruppo != y->gruppo) return x->gruppo - y->gruppo;
    return x->punti != y->punti ? y->punti - x->punti : strcmp(x->nome, y->nome);
}
static void sezioni(GtkListBoxRow *w, GtkListBoxRow *pr, gpointer p)
{
    Menu *m = p; const char *t = NULL; Riga *r = riga(w);
    if (m->filtro && *m->filtro) { static const char *const N[] = { D("Calcolo", "Calculation"), D("Applicazioni", "Applications"), "Emoji", D("File e cartelle", "Files and folders") }; if (!pr || riga(pr)->gruppo != r->gruppo) t = TD(N[r->gruppo + 1]); }
    if (!t) { gtk_list_box_row_set_header(w, NULL); return; }
    GtkWidget *l = gtk_label_new(t); gtk_label_set_xalign(GTK_LABEL(l), 0); gtk_style_context_add_class(gtk_widget_get_style_context(l), "sezione"); gtk_widget_show(l); gtk_list_box_row_set_header(w, l);
}
static void togli_file(GtkWidget *w, gpointer x) { (void)x; if (riga(w)->gruppo != G_APP) gtk_widget_destroy(w); }
static GtkListBoxRow *prima(Menu *m) { GtkListBoxRow *r; for (int i = 0; (r = gtk_list_box_get_row_at_index(GTK_LIST_BOX(m->lista), i)); i++) if (si_vede(r)) return r; return NULL; }

static void aggiorna(Menu *m, gboolean in_cima)
{
    char **p = g_strsplit_set(m->filtro ? m->filtro : "", " \t", -1); int np = 0, lungo = 0, massimo = 0;
    for (int i = 0; p[i]; i++) if (*p[i]) { p[np++] = p[i]; lungo = MAX(lungo, (int)strlen(p[i])); } else g_free(p[i]);
    p[np] = NULL;
    gtk_container_foreach(GTK_CONTAINER(m->lista), togli_file, NULL);
    GList *l = gtk_container_get_children(GTK_CONTAINER(m->lista));
    for (GList *i = l; i; i = i->next) {
        Riga *r = riga(i->data); double f = frequenza(m, r->id); r->punti = 0;
        if (np) {
            int t = 0, k = 0, s;
            for (; k < np && (s = punti_parola(r, p[k])); k++) t += s;
            if (k == np) { r->punti = t / np; massimo = MAX(massimo, r->punti); }
        } else if (m->categoria == C_PREFERITE) { int q = posto(m, r->id); r->punti = q >= 0 ? 100000 - q : (int)ceil(MIN(f, 900) * 10); }
        else if (m->categoria == C_TUTTE || r->cat & (1u << m->categoria)) r->punti = 1;
    }
    for (GList *i = l; np && i; i = i->next) {        /* con risultati sicuri, quelli incerti spariscono */
        Riga *r = riga(i->data); if (massimo >= 45 && r->punti < 25) r->punti = 0;
        if (r->punti) r->punti = r->punti * 10 + (int)MIN(frequenza(m, r->id) * 25, 200);
    }
    g_list_free(l);
    gboolean emoji = m->calcoli && np && *m->filtro == ':';
    if (emoji) cerca_emoji(m, m->filtro + 1, 60, TRUE);
    else if (np && m->calcoli) { gboolean g = FALSE; char *c = calcola(gtk_entry_get_text(GTK_ENTRY(m->cerca)), &g); if (c) { char *t = g_strconcat("= ", c, NULL); aggiungi_copia(m, G_CALCOLO, c, t, g ? T("Angoli in gradi", "Angles in degrees") : NULL, 1); g_free(t); g_free(c); } else if (np == 1 && lungo > 2) cerca_emoji(m, m->filtro, 3, FALSE); }
    if (np && !emoji && m->file && lungo > 1) { prepara_file(m); if (m->ind) cerca_file(m, p); }
    if (!np && m->categoria == C_RECENTI) recenti(m);
    g_strfreev(p);
    gtk_widget_set_visible(m->swcat, !np);
    gtk_label_set_text(GTK_LABEL(m->nota), !np ? (m->calcoli ? T("Scrivi per cercare o fare un calcolo   ·   : per le emoji   ·   Tab cambia categoria", "Type to search or calculate   ·   : for emoji   ·   Tab switches category") : T("Scrivi per cercare   ·   Tab cambia categoria", "Type to search   ·   Tab switches category")) : m->costruisce && !m->ind ? T("Leggo l'elenco dei file…", "Reading the file list…") : T("Invio apre   ·   Ctrl+Invio mostra il file nella sua cartella", "Enter opens   ·   Ctrl+Enter shows the file in its folder"));
    GtkListBox *L = GTK_LIST_BOX(m->lista); gtk_list_box_invalidate_sort(L); if (in_cima) m->limite = CLAMP(vetro_numero(m->c, "altezza", 520), 200, 1600) / 40 + 1; scopri(m); gtk_list_box_invalidate_filter(L); if (gtk_widget_get_visible(m->pop)) il_resto(m); gtk_list_box_invalidate_headers(L);
    GtkListBoxRow *s = prima(m); if (s && riga(s)->copia) gtk_label_set_text(GTK_LABEL(m->nota), T("Invio copia", "Enter copies")); s = gtk_list_box_get_selected_row(L);
    if (in_cima || !s || !si_vede(s)) { gtk_list_box_select_row(L, prima(m)); gtk_adjustment_set_value(gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(m->sw)), 0); }
}
static void cercato(GtkEditable *e, Menu *m) { g_free(m->filtro); m->filtro = piega(gtk_entry_get_text(GTK_ENTRY(e))); g_strstrip(m->filtro); aggiorna(m, TRUE); }
static void scelta_cat(GtkListBox *l, GtkListBoxRow *r, Menu *m)
{
    (void)l; if (!r) return;
    int c = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(r), "cat")); if (c == m->categoria) return;
    m->categoria = c; aggiorna(m, TRUE);
}

static gboolean premi_cat(GtkWidget *l, GdkEventButton *e, gpointer x)      /* senza aspettare il rilascio */
{
    (void)x; GtkListBoxRow *r = e->button == 1 && e->window == gtk_widget_get_window(l) ? gtk_list_box_get_row_at_y(GTK_LIST_BOX(l), (int)e->y) : NULL;
    if (r) gtk_list_box_select_row(GTK_LIST_BOX(l), r);
    return FALSE;
}

/* ---------- avvio ---------- */
static void nella_cartella(const char *via)
{
    char *u = g_filename_to_uri(via, NULL, NULL); const char *v[] = { u, NULL }; GDBusConnection *b = u ? g_bus_get_sync(G_BUS_TYPE_SESSION, NULL, NULL) : NULL;
    if (b) { g_dbus_connection_call(b, "org.freedesktop.FileManager1", "/org/freedesktop/FileManager1", "org.freedesktop.FileManager1", "ShowItems", g_variant_new("(^ass)", v, ""), NULL, 0, -1, NULL, NULL, NULL); g_object_unref(b); }
    g_free(u);
}
static void apri_riga(Menu *m, GtkListBoxRow *w, gboolean cartella)
{
    Riga *r = w ? riga(w) : NULL; if (!r) return;
    vetro_popup_chiudi(m->pop);
    if (r->copia) { gtk_clipboard_set_text(gtk_clipboard_get(GDK_SELECTION_CLIPBOARD), r->copia, -1); return; }
    if (r->app) { usata(m, r->id); vetro_avvia_app(m->b, r->app, NULL); return; }
    if (cartella) { nella_cartella(r->file); return; }
    GFile *f = g_file_new_for_path(r->file); GAppInfo *a = g_file_query_default_handler(f, NULL, NULL);
    if (a) { char *u = g_file_get_uri(f); GList l = { u, NULL, NULL }; vetro_avvia_app(m->b, a, &l); g_free(u); g_object_unref(a); } else nella_cartella(r->file);
    g_object_unref(f);
}
static void avvia(GtkListBox *l, GtkListBoxRow *r, Menu *m) { (void)l; GdkModifierType s = 0; gtk_get_current_event_state(&s); apri_riga(m, r, (s & GDK_CONTROL_MASK) != 0); }
static void invio(GtkEntry *e, Menu *m) { (void)e; GtkListBoxRow *r = gtk_list_box_get_selected_row(GTK_LIST_BOX(m->lista)); apri_riga(m, r ? r : prima(m), FALSE); }
static GtkListBoxRow *sposta(GtkWidget *lista, int d)
{
    GtkListBox *L = GTK_LIST_BOX(lista); GtkListBoxRow *r = gtk_list_box_get_selected_row(L); int i = r ? gtk_list_box_row_get_index(r) : -1;
    while (i + d >= 0 && (r = gtk_list_box_get_row_at_index(L, i += d))) if (si_vede(r)) { gtk_list_box_select_row(L, r); return r; }
    return NULL;
}
static gboolean tasto(GtkWidget *w, GdkEventKey *e, Menu *m)
{
    (void)w; guint k = e->keyval; GtkListBoxRow *r;
    if ((k == GDK_KEY_Return || k == GDK_KEY_KP_Enter) && e->state & GDK_CONTROL_MASK) { r = gtk_list_box_get_selected_row(GTK_LIST_BOX(m->lista)); apri_riga(m, r, TRUE); return TRUE; }
    if (k == GDK_KEY_Tab || k == GDK_KEY_ISO_Left_Tab) {
        if (m->filtro && *m->filtro) return TRUE;
        if (!sposta(m->cat, k == GDK_KEY_Tab ? 1 : -1) && k == GDK_KEY_Tab) gtk_list_box_select_row(GTK_LIST_BOX(m->cat), gtk_list_box_get_row_at_index(GTK_LIST_BOX(m->cat), 0));
        return TRUE;
    }
    if (k != GDK_KEY_Down && k != GDK_KEY_Up) return FALSE;
    if ((r = sposta(m->lista, k == GDK_KEY_Down ? 1 : -1))) { int y = 0; GtkWidget *q = GTK_WIDGET(r); gtk_widget_translate_coordinates(q, m->lista, 0, 0, NULL, &y); gtk_adjustment_clamp_page(gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(m->sw)), y - 28, y + gtk_widget_get_allocated_height(q)); }
    return TRUE;
}
static GtkWidget *scorrevole(GtkWidget *l) { GtkWidget *s = gtk_scrolled_window_new(NULL, NULL); gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(s), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC); gtk_container_add(GTK_CONTAINER(s), l); return s; }
/* Il "pannello di controllo" di XFCE, a portata di clic come nel suo menu */
static void impostazioni_xfce(GtkWidget *b, Menu *m) { (void)b; vetro_popup_chiudi(m->pop); vetro_lancia("exec xfce4-settings-manager"); }
/* Costruisce il foglio e lo riporta allo stato iniziale. Si fa in anticipo, a riposo:
 * rifare e misurare cento righe al momento del clic si sentirebbe. */
static void prepara(Menu *m)
{
    if (!m->pop) {
        GtkWidget *b = m->b;
        m->pop = vetro_popup(m->c, b); GtkWidget *x = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10), *o = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10), *n = gtk_label_new(T("Nessun risultato", "No results"));
        m->cerca = gtk_search_entry_new(); gtk_entry_set_placeholder_text(GTK_ENTRY(m->cerca), m->file ? T("Cerca applicazioni e file", "Search applications and files") : T("Cerca un'applicazione", "Search for an application"));
        m->lista = gtk_list_box_new(); m->cat = gtk_list_box_new(); m->sw = scorrevole(m->lista); m->swcat = scorrevole(m->cat); m->nota = gtk_label_new(NULL);
        gtk_widget_set_can_focus(m->lista, FALSE); gtk_widget_set_can_focus(m->cat, FALSE); gtk_widget_set_size_request(m->swcat, vetro_px(158), -1);
        GdkRectangle sc; gdk_monitor_get_workarea(gdk_display_get_monitor_at_window(gtk_widget_get_display(m->b), gtk_widget_get_window(m->b)), &sc);      /* mai piu grande dello schermo */
        gtk_widget_set_size_request(x, MIN(vetro_px(CLAMP(vetro_numero(m->c, "larghezza", 600), 320, 1600)), sc.width - 40), MIN(vetro_px(CLAMP(vetro_numero(m->c, "altezza", 520), 200, 1600)), sc.height - 40));
        gtk_style_context_add_class(gtk_widget_get_style_context(m->nota), "nota"); gtk_style_context_add_class(gtk_widget_get_style_context(n), "tenue"); g_object_set(n, "margin", 30, NULL); gtk_widget_show(n);
        gtk_list_box_set_placeholder(GTK_LIST_BOX(m->lista), n); gtk_style_context_add_class(gtk_widget_get_style_context(m->cat), "categorie");
        gtk_list_box_set_filter_func(GTK_LIST_BOX(m->lista), filtra, m, NULL); gtk_list_box_set_sort_func(GTK_LIST_BOX(m->lista), ordina, m, NULL); gtk_list_box_set_header_func(GTK_LIST_BOX(m->lista), sezioni, m, NULL);
        gtk_box_pack_start(GTK_BOX(o), m->swcat, FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(o), m->sw, TRUE, TRUE, 0);
        GtkWidget *su = cassa(FALSE, 8); metti_in(su, m->cerca, TRUE); char *gi = g_find_program_in_path("xfce4-settings-manager");
        if (gi) { GtkWidget *im = tasto_piano("preferences-system-symbolic", NULL, T("Gestore delle impostazioni", "Settings Manager")); gtk_widget_set_can_focus(im, FALSE); g_signal_connect(im, "clicked", G_CALLBACK(impostazioni_xfce), m); metti_in(su, im, FALSE); g_free(gi); }
        metti_in(x, su, FALSE); gtk_box_pack_start(GTK_BOX(x), o, TRUE, TRUE, 0); gtk_box_pack_start(GTK_BOX(x), m->nota, FALSE, FALSE, 0); gtk_container_add(GTK_CONTAINER(m->pop), x);
        g_signal_connect(m->cerca, "changed", G_CALLBACK(cercato), m); g_signal_connect(m->cerca, "activate", G_CALLBACK(invio), m); g_signal_connect(m->cerca, "key-press-event", G_CALLBACK(tasto), m);
        g_signal_connect(m->lista, "row-activated", G_CALLBACK(avvia), m); g_signal_connect(m->cat, "row-selected", G_CALLBACK(scelta_cat), m); g_signal_connect(m->cat, "button-press-event", G_CALLBACK(premi_cat), NULL); g_signal_connect_swapped(m->pop, "hide", G_CALLBACK(chiuso), m); m->vecchio = TRUE;
    }
    if (m->vecchio) riempi(m);
    m->categoria = C_PREFERITE; gtk_list_box_select_row(GTK_LIST_BOX(m->cat), gtk_list_box_get_row_at_index(GTK_LIST_BOX(m->cat), 0));
    gtk_entry_set_text(GTK_ENTRY(m->cerca), ""); cercato(GTK_EDITABLE(m->cerca), m);
    if (!prima(m)) gtk_list_box_select_row(GTK_LIST_BOX(m->cat), gtk_list_box_get_row_at_index(GTK_LIST_BOX(m->cat), 1));
    GtkRequisition r; gtk_widget_show_all(gtk_bin_get_child(GTK_BIN(m->pop))); gtk_widget_set_visible(m->swcat, TRUE); gtk_widget_realize(m->pop); gtk_widget_get_preferred_size(m->pop, NULL, &r); m->pronto = TRUE;
}
static gboolean a_riposo(gpointer p) { Menu *m = p; m->attesa = 0; if (!m->pronto && (!m->pop || !gtk_widget_get_visible(m->pop)) && gtk_widget_get_window(m->b)) prepara(m); return G_SOURCE_REMOVE; }
static void presto(Menu *m, guint ms) { m->pronto = FALSE; if (m->attesa) g_source_remove(m->attesa); m->attesa = g_timeout_add_full(G_PRIORITY_LOW, ms, a_riposo, m, NULL); }
static void apri(GtkWidget *b)
{
    Menu *m = g_object_get_data(G_OBJECT(b), "menu");
    if (!m->pop || !gtk_widget_get_visible(m->pop)) { if (m->scade) { g_source_remove(m->scade); m->scade = 0; } if (!m->pronto) prepara(m); }
    vetro_popup_alterna(m->pop); if (gtk_widget_get_visible(m->pop)) { gtk_widget_grab_focus(m->cerca); il_resto(m); }
}
/* Super premuto da solo. XFCE 4.18 lo farebbe scattare anche con Super+altro,
 * quindi lo si osserva da qui: conta solo se nel mentre non si preme altro. */
static gboolean tastiera_presa(Menu *m)      /* da un blocco schermo o da un gioco: allora Super non e per noi */
{
    if (m->pop && gtk_widget_get_visible(m->pop)) return FALSE;
    int r = XGrabKeyboard(m->x, DefaultRootWindow(m->x), False, GrabModeAsync, GrabModeAsync, CurrentTime); if (r == GrabSuccess) XUngrabKeyboard(m->x, CurrentTime); XFlush(m->x); return r == AlreadyGrabbed;
}
static gboolean tasti(gint fd, GIOCondition c, gpointer p)
{
    (void)fd; (void)c; Menu *m = p; gboolean apre = FALSE;
    while (XPending(m->x)) {
        XEvent e; XNextEvent(m->x, &e);
        if (e.type != GenericEvent || e.xcookie.extension != m->xi || !XGetEventData(m->x, &e.xcookie)) continue;
        XIRawEvent *r = e.xcookie.data;
        if (e.xcookie.evtype == XI_RawKeyPress) {
            KeySym k = XkbKeycodeToKeysym(m->x, r->detail, 0, 0);
            if (k == XK_Super_L && !m->giu) { m->giu = 1; m->da = g_get_monotonic_time(); } else if (k != XK_Super_L) m->giu = m->giu ? 2 : 0;
        } else if (e.xcookie.evtype == XI_RawKeyRelease) {
            if (XkbKeycodeToKeysym(m->x, r->detail, 0, 0) == XK_Super_L) { apre = m->giu == 1 && g_get_monotonic_time() - m->da < 600000; m->giu = 0; }
        } else if (m->giu) m->giu = 2;   /* clic o rotella con Super premuto */
        XFreeEventData(m->x, &e.xcookie);
    }
    if (apre && !tastiera_presa(m)) apri(m->b);
    return G_SOURCE_CONTINUE;
}
static void ascolta(Menu *m)
{
    int ev, er, a = 2, b = 1;
    if (!(m->x = XOpenDisplay(NULL))) return;
    if (!XQueryExtension(m->x, "XInputExtension", &m->xi, &ev, &er) || XIQueryVersion(m->x, &a, &b) != Success) { XCloseDisplay(m->x); m->x = NULL; return; }
    unsigned char bit[XIMaskLen(XI_LASTEVENT)] = { 0 }; XIEventMask k = { XIAllMasterDevices, sizeof bit, bit };
    XISetMask(bit, XI_RawKeyPress); XISetMask(bit, XI_RawKeyRelease); XISetMask(bit, XI_RawButtonPress);
    XISelectEvents(m->x, DefaultRootWindow(m->x), &k, 1); XFlush(m->x);
    m->fd = g_unix_fd_add(ConnectionNumber(m->x), G_IO_IN, tasti, m);
}
static void cambiate(Menu *m) { m->vecchio = TRUE; presto(m, 1500); }
static void via(GtkWidget *w, Menu *m)
{
    (void)w; g_cancellable_cancel(m->ferma); if (m->pop) g_signal_handlers_disconnect_by_data(m->pop, m);
    if (m->fd) g_source_remove(m->fd);
    if (m->x) XCloseDisplay(m->x);
    if (m->scade) g_source_remove(m->scade);
    if (m->attesa) g_source_remove(m->attesa);
    if (m->resto) g_source_remove(m->resto);
    m->fd = m->scade = m->attesa = m->resto = 0; m->x = NULL; m->pop = NULL; g_signal_handlers_disconnect_by_data(m->mon, m);
}
static void libera(gpointer p)
{
    Menu *m = p; if (m->ind) indice_via(m->ind);
    g_object_unref(m->mon); g_object_unref(m->ferma); g_key_file_unref(m->uso); g_ptr_array_unref(m->preferite); g_free(m->f_uso); g_free(m->filtro); g_free(m);
}
GtkWidget *vetro_crea(VetroContesto *c)
{
    Menu *m = g_new0(Menu, 1); char *i = vetro_testo(c, "icona", "view-app-grid-symbolic"), *t = vetro_testo(c, "testo", ""); m->c = c; m->b = vetro_pulsante(NULL, 0, T("Applicazioni", "Applications"));
    m->file = vetro_si(c, "cerca_file", TRUE); m->calcoli = vetro_si(c, "calcoli", TRUE); m->ferma = g_cancellable_new(); m->uso = g_key_file_new(); m->preferite = g_ptr_array_new_with_free_func(g_free);
    m->f_uso = g_build_filename(g_get_user_data_dir(), "vetro", "menu.ini", NULL); leggi_uso(m);
    GtkWidget *x = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 7), *im = figura_o_file(i, c->icona);
    gtk_box_pack_start(GTK_BOX(x), im, TRUE, FALSE, 0); if (*t) gtk_box_pack_start(GTK_BOX(x), gtk_label_new(t), FALSE, FALSE, 0); gtk_container_add(GTK_CONTAINER(m->b), x);
    m->mon = g_app_info_monitor_get(); g_signal_connect_swapped(m->mon, "changed", G_CALLBACK(cambiate), m); g_object_set_data_full(G_OBJECT(m->b), "menu", m, libera);
    g_signal_connect(m->b, "clicked", G_CALLBACK(apri), NULL); g_signal_connect(m->b, "destroy", G_CALLBACK(via), m); vetro_azione("menu", m->b, apri); if (vetro_si(c, "tasto_super", TRUE)) ascolta(m); g_free(i); g_free(t);
    presto(m, 2000);
    return m->b;
}
