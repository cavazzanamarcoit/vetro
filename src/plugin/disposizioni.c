/* SPDX-License-Identifier: GPL-3.0-only */
/* Disposizioni: ricorda quali finestre sono aperte e dove, e le rimette al loro
 * posto con un clic o un tasto, aprendo i programmi che mancano. Le misure sono
 * in proporzione allo schermo. Si salvano programma e posizione, mai i titoli. */
#include "vetro-lingua.h"
#include "vetro-utili.h"
#include <X11/Xatom.h>
#include <gdk/gdkx.h>
#include <gio/gdesktopappinfo.h>
#include <libwnck/libwnck.h>
#include <stdlib.h>
G_MODULE_EXPORT const char vetro_nome[] = D("Disposizioni di finestre", "Window layouts");
G_MODULE_EXPORT const char vetro_opzioni[] =
    D("icona|testo|view-grid-symbolic|Icona\n"
    "spazi|si-no|si|Rimetti ogni finestra nel suo spazio di lavoro", "icona|testo|view-grid-symbolic|Icon\nspazi|si-no|si|Put each window back in its workspace");
#define N_TASTI 4
typedef struct { char *app, *classe, *stato; int spazio, mon, x, y, l, a; WnckWindow *w; } Posto;      /* misure in decimillesimi dell'area del monitor */
typedef struct { GtkWidget *b, *pop, *lista, *campo, *nota; WnckScreen *s; gboolean spazi; } Dis;

static GPtrArray *attese;                 /* i posti ancora vuoti: sopravvivono a una ricarica del pannello */
static guint scade_id; static gulong aperta_id; static gboolean con_spazi;

static char *archivio(void) { return g_build_filename(g_get_user_config_dir(), "vetro", "disposizioni.ini", NULL); }
static GKeyFile *leggi(void) { GKeyFile *k = g_key_file_new(); char *f = archivio(); g_key_file_load_from_file(k, f, 0, NULL); g_free(f); return k; }
static void scrivi(GKeyFile *k) { char *f = archivio(), *d = g_path_get_dirname(f); GError *e = NULL; g_mkdir_with_parents(d, 0700); if (!g_key_file_save_to_file(k, f, &e)) { g_warning("%s", e->message); g_error_free(e); } g_free(f); g_free(d); }
static void posto_via(gpointer p) { Posto *q = p; g_free(q->app); g_free(q->classe); g_free(q->stato); g_clear_object(&q->w); g_free(q); }

/* ---------- finestre ---------- */
static long *prop(Window w, const char *n, int min)
{
    Display *d = GDK_DISPLAY_XDISPLAY(gdk_display_get_default()); Atom t; int f; unsigned long k, r; unsigned char *p = NULL; gdk_x11_display_error_trap_push(gdk_display_get_default());
    int e = XGetWindowProperty(d, w, XInternAtom(d, n, False), 0, 64, False, AnyPropertyType, &t, &f, &k, &r, &p); if (gdk_x11_display_error_trap_pop(gdk_display_get_default()) || e != Success || f != 32 || (int)k < min) { if (p) XFree(p); return NULL; } return (long *)p;
}
static GdkRectangle visibile(WnckWindow *w)      /* con la cornice, senza l'ombra che certi programmi si disegnano */
{
    int x, y, l, a; Window id = wnck_window_get_xid(w); long *p; wnck_window_get_client_window_geometry(w, &x, &y, &l, &a);
    if ((p = prop(id, "_NET_FRAME_EXTENTS", 4))) { x -= p[0]; y -= p[2]; l += p[0] + p[1]; a += p[2] + p[3]; XFree(p); }
    if ((p = prop(id, "_GTK_FRAME_EXTENTS", 4))) { x += p[0]; y += p[2]; l -= p[0] + p[1]; a -= p[2] + p[3]; XFree(p); }
    return (GdkRectangle){ x, y, l, a };
}
static gboolean adatta(WnckWindow *w) { WnckWindowType t = wnck_window_get_window_type(w); return (t == WNCK_WINDOW_NORMAL || t == WNCK_WINDOW_UTILITY) && !wnck_window_is_skip_tasklist(w) && !wnck_window_get_transient(w); }
static GdkRectangle area(int mon) { GdkDisplay *d = gdk_display_get_default(); GdkMonitor *m = gdk_display_get_monitor(d, mon); if (!m) m = gdk_display_get_primary_monitor(d); if (!m) m = gdk_display_get_monitor(d, 0); GdkRectangle r; gdk_monitor_get_workarea(m, &r); int s = gdk_monitor_get_scale_factor(m); return (GdkRectangle){ r.x * s, r.y * s, r.width * s, r.height * s }; }
static int monitor_di(GdkRectangle r)
{
    GdkDisplay *d = gdk_display_get_default(); int s = gdk_monitor_get_scale_factor(gdk_display_get_monitor(d, 0)); GdkMonitor *m = gdk_display_get_monitor_at_point(d, (r.x + r.width / 2) / s, (r.y + r.height / 2) / s); for (int i = 0; i < gdk_display_get_n_monitors(d); i++) if (gdk_display_get_monitor(d, i) == m) return i; return 0;
}
/* Quale programma del menu apre questa finestra */
static char *programma(WnckWindow *w, GList *l)
{
    const char *cl = wnck_window_get_class_group_name(w), *is = wnck_window_get_class_instance_name(w); char *pr = g_strdup_printf("/proc/%d/exe", wnck_window_get_pid(w)), *ex = g_file_read_link(pr, NULL), *b = ex ? g_path_get_basename(ex) : NULL, *r = NULL; g_free(pr); int meglio = 0;
    Display *d = GDK_DISPLAY_XDISPLAY(gdk_display_get_default()); XTextProperty tp = { 0 }; char *gid = NULL; gdk_x11_display_error_trap_push(gdk_display_get_default()); if (XGetTextProperty(d, wnck_window_get_xid(w), &tp, XInternAtom(d, "_GTK_APPLICATION_ID", False)) && tp.value) gid = g_strndup((char *)tp.value, tp.nitems); if (tp.value) XFree(tp.value); gdk_x11_display_error_trap_pop_ignored(gdk_display_get_default());
    for (GList *i = l; i; i = i->next) {
        const char *id = g_app_info_get_id(i->data), *wm = g_desktop_app_info_get_startup_wm_class(i->data), *e = g_app_info_get_executable(i->data); if (!id) continue; char *n = g_strndup(id, strlen(id) - (g_str_has_suffix(id, ".desktop") ? 8 : 0)), *eb = e ? g_path_get_basename(e) : NULL; const char *u = strrchr(n, '.'); u = u ? u + 1 : n;
        int p = 0; if (gid && !strcmp(gid, n)) p = 100; else if (wm && ((cl && !g_ascii_strcasecmp(wm, cl)) || (is && !g_ascii_strcasecmp(wm, is)))) p = 80; else if ((cl && !g_ascii_strcasecmp(n, cl)) || (is && !g_ascii_strcasecmp(n, is))) p = 70; else if (cl && !g_ascii_strcasecmp(u, cl)) p = 60; else if (eb && b && !strcmp(eb, b) && strcmp(b, "python3") && !g_str_has_prefix(b, "python3.") && strcmp(b, "bash") && strcmp(b, "env")) p = 40; else if (eb && is && !g_ascii_strcasecmp(eb, is)) p = 35;
        if (p) p += g_app_info_should_show(i->data) ? 5 : 0; if (p > meglio) { meglio = p; g_free(r); r = g_strdup(id); } g_free(n); g_free(eb);
    }
    g_free(ex); g_free(b); g_free(gid); return r;
}

/* ---------- salvare e riaprire ---------- */
static int salva(Dis *d, const char *nome)
{
    GKeyFile *k = leggi(); int n = 0; g_key_file_remove_group(k, nome, NULL); GList *tutti = g_app_info_get_all();
    for (GList *i = wnck_screen_get_windows_stacked(d->s); i; i = i->next) {      /* dal fondo: riaprendo, quella davanti torna davanti */
        WnckWindow *w = i->data; if (!adatta(w)) continue; char *p = programma(w, tutti); const char *cl = wnck_window_get_class_group_name(w); if (!p || !cl) { g_free(p); continue; }
        GdkRectangle r = visibile(w); int m = monitor_di(r); GdkRectangle a = area(m); WnckWorkspace *s = wnck_window_get_workspace(w); char c[32], e[8] = ""; g_snprintf(c, sizeof c, "finestra%d", ++n);
        if (wnck_window_is_fullscreen(w)) strcat(e, "F"); if (wnck_window_is_maximized(w)) strcat(e, "M"); if (wnck_window_is_minimized(w)) strcat(e, "R"); if (wnck_window_is_pinned(w)) strcat(e, "T");
#define DM(v, t) ((int)(10000. * (v) / (t) + ((v) < 0 ? -.5 : .5)))
        char *v = g_strdup_printf("%s|%s|%d|%d|%d|%d|%d|%d|%s", p, cl, s ? wnck_workspace_get_number(s) : -1, m, DM(r.x - a.x, a.width), DM(r.y - a.y, a.height), DM(r.width, a.width), DM(r.height, a.height), e); g_key_file_set_string(k, nome, c, v); g_free(v); g_free(p);
    }
    g_list_free_full(tutti, g_object_unref); if (n) scrivi(k); g_key_file_unref(k); return n;
}
static GPtrArray *posti(GKeyFile *k, const char *nome)
{
    GPtrArray *r = g_ptr_array_new_with_free_func(posto_via); char **c = g_key_file_get_keys(k, nome, NULL, NULL);
    for (int i = 0; c && c[i]; i++) {
        char *s = g_str_has_prefix(c[i], "finestra") ? g_key_file_get_string(k, nome, c[i], NULL) : NULL, **v = g_strsplit(s ? s : "", "|", 9);
        if (g_strv_length(v) == 9) { Posto *p = g_new0(Posto, 1); p->app = g_strdup(v[0]); p->classe = g_strdup(v[1]); p->spazio = atoi(v[2]); p->mon = CLAMP(atoi(v[3]), 0, 16); p->x = atoi(v[4]); p->y = atoi(v[5]); p->l = CLAMP(atoi(v[6]), 100, 20000); p->a = CLAMP(atoi(v[7]), 100, 20000); p->stato = g_strdup(v[8]); g_ptr_array_add(r, p); }
        g_strfreev(v); g_free(s);
    }
    g_strfreev(c); return r;
}
static void colloca(Posto *p, WnckWindow *w)
{
    GdkRectangle a = area(p->mon); WnckWorkspace *s = con_spazi && p->spazio >= 0 ? wnck_screen_get_workspace(wnck_screen_get_default(), p->spazio) : NULL; if (s && wnck_window_get_workspace(w) != s && !strchr(p->stato, 'T')) wnck_window_move_to_workspace(w, s);
    if (wnck_window_is_minimized(w)) wnck_window_unminimize(w, gtk_get_current_event_time());
    char *f = compagno("vetro-finestre"), *q = g_shell_quote(f), *c = g_strdup_printf("exec %s riquadro %d %d %d %d 0x%lx", q, a.x + (int)(p->x / 10000. * a.width + .5), a.y + (int)(p->y / 10000. * a.height + .5), (int)(p->l / 10000. * a.width + .5), (int)(p->a / 10000. * a.height + .5), wnck_window_get_xid(w)); vetro_lancia(c); g_free(f); g_free(q); g_free(c);
}
typedef struct { Posto *p; WnckWindow *w; int giro; } Ritocco;
static gboolean ritocca(gpointer x)      /* certi programmi, appena aperti, rimettono la misura che ricordano loro: si passa due volte */
{
    Ritocco *r = x; gboolean viva = g_list_find(wnck_screen_get_windows(wnck_screen_get_default()), r->w) != NULL;
    if (viva && !r->giro) { r->giro++; colloca(r->p, r->w); return G_SOURCE_CONTINUE; }
    if (viva) { const char *s = r->p->stato; if (strchr(s, 'M')) wnck_window_maximize(r->w); if (strchr(s, 'F')) wnck_window_set_fullscreen(r->w, TRUE); if (strchr(s, 'T')) wnck_window_pin(r->w); if (strchr(s, 'R')) wnck_window_minimize(r->w); }
    posto_via(r->p); g_object_unref(r->w); g_free(r); return G_SOURCE_REMOVE;
}
static void sistema_ora(Posto *p, WnckWindow *w, int ms) { Ritocco *r = g_new0(Ritocco, 1); r->p = p; r->w = g_object_ref(w); if (ms < 300) colloca(p, w); g_timeout_add(ms, ritocca, r); }
static void basta(void) { if (scade_id) g_source_remove(scade_id); scade_id = 0; if (aperta_id) g_signal_handler_disconnect(wnck_screen_get_default(), aperta_id); aperta_id = 0; if (attese) g_ptr_array_unref(attese); attese = NULL; }
static gboolean scaduta(gpointer x) { (void)x; scade_id = 0; g_message(T("disposizioni: %u finestre non si sono aperte", "layouts: %u windows did not open"), attese ? attese->len : 0); basta(); return G_SOURCE_REMOVE; }
static gboolean e_sua(Posto *p, WnckWindow *w) { const char *c = wnck_window_get_class_group_name(w); return c && !g_ascii_strcasecmp(c, p->classe); }
static void arrivata(WnckScreen *s, WnckWindow *w, gpointer x)
{
    (void)s; (void)x; if (!attese || !adatta(w)) return;
    for (guint i = 0; i < attese->len; i++) { Posto *p = attese->pdata[i]; if (!e_sua(p, w)) continue; g_ptr_array_set_free_func(attese, NULL); g_ptr_array_remove_index(attese, i); g_ptr_array_set_free_func(attese, posto_via); colloca(p, w); sistema_ora(p, w, 450); if (!attese->len) basta(); return; }
}
static void apri_dis(Dis *d, const char *nome)
{
    GKeyFile *k = leggi(); GPtrArray *v = posti(k, nome), *mancano = g_ptr_array_new_with_free_func(posto_via); GList *usate = NULL; g_key_file_unref(k); basta(); con_spazi = d->spazi; int primo = -1;
    for (int giro = 0; giro < 2; giro++) for (guint i = 0; i < v->len; i++) {      /* prima le finestre gia aperte: meglio se nello stesso spazio */
        Posto *p = v->pdata[i]; for (GList *l = wnck_screen_get_windows_stacked(d->s); l && !p->w; l = l->next) { WnckWorkspace *s = wnck_window_get_workspace(l->data); if (adatta(l->data) && e_sua(p, l->data) && !g_list_find(usate, l->data) && (giro || (s && wnck_workspace_get_number(s) == p->spazio))) { p->w = g_object_ref(l->data); usate = g_list_prepend(usate, l->data); } } }
    for (guint i = 0; i < v->len; i++) { Posto *p = v->pdata[i]; if (!strchr(p->stato, 'R') && p->spazio >= 0) primo = p->spazio; if (p->w) { WnckWindow *w = p->w; if (!strchr(p->stato, 'R')) wnck_window_activate(w, gdk_x11_get_server_time(gdk_get_default_root_window())); sistema_ora(p, w, 200); } else g_ptr_array_add(mancano, p); }
    WnckWorkspace *s = con_spazi && primo >= 0 ? wnck_screen_get_workspace(d->s, primo) : NULL; if (s && s != wnck_screen_get_active_workspace(d->s)) wnck_workspace_activate(s, gdk_x11_get_server_time(gdk_get_default_root_window()));
    if (mancano->len) {
        attese = mancano; aperta_id = g_signal_connect(d->s, "window-opened", G_CALLBACK(arrivata), NULL); scade_id = g_timeout_add_seconds(30, scaduta, NULL); GString *no = g_string_new(NULL);
        for (guint i = 0; attese && i < attese->len;) { Posto *p = attese->pdata[i]; GDesktopAppInfo *a = g_desktop_app_info_new(p->app); if (a) { vetro_avvia_app(d->b, G_APP_INFO(a), NULL); g_object_unref(a); i++; } else { g_string_append_printf(no, "%s%s", no->len ? ", " : "", p->classe); g_ptr_array_remove_index(attese, i); } }
        if (attese && !attese->len) basta(); if (no->len) avvisa("dialog-information-symbolic", T("Programmi non più installati", "Programs no longer installed"), no->str, 1); g_string_free(no, TRUE);
    } else g_ptr_array_unref(mancano);
    g_ptr_array_set_free_func(v, NULL); g_ptr_array_unref(v); g_list_free(usate);
}

/* ---------- foglio ---------- */
static void riempi(Dis *d);
static const char *nome_di(GtkWidget *b) { return g_object_get_data(G_OBJECT(b), "nome"); }
static void su_apri(GtkWidget *b, Dis *d) { char *n = g_strdup(nome_di(b)); vetro_popup_chiudi(d->pop); apri_dis(d, n); g_free(n); }
static void su_aggiorna(GtkWidget *b, Dis *d) { char *n = g_strdup(nome_di(b)); int k = salva(d, n); char *t = k ? g_strdup_printf(k == 1 ? T("“%s” ora ricorda %d finestra", "“%s” now remembers %d window") : T("“%s” ora ricorda %d finestre", "“%s” now remembers %d windows"), n, k) : g_strdup(T("Non c'è nessuna finestra da ricordare", "There are no windows to remember")); riempi(d); gtk_label_set_text(GTK_LABEL(d->nota), t); g_free(t); g_free(n); }
static gboolean ci_ripensa(gpointer b) { g_object_set_data(G_OBJECT(b), "sicuro", NULL); gtk_widget_set_opacity(b, 1); classe_se(b, "pieno", FALSE); g_object_unref(b); return G_SOURCE_REMOVE; }
static void su_togli(GtkWidget *b, Dis *d)      /* il primo clic chiede, il secondo toglie */
{
    if (!g_object_get_data(G_OBJECT(b), "sicuro")) { g_object_set_data(G_OBJECT(b), "sicuro", b); classe_se(b, "pieno", TRUE); char *t = g_strdup_printf(T("Clic di nuovo per eliminare “%s”", "Click again to delete “%s”"), nome_di(b)); gtk_label_set_text(GTK_LABEL(d->nota), t); g_free(t); g_timeout_add(3000, ci_ripensa, g_object_ref(b)); return; }
    GKeyFile *k = leggi(); g_key_file_remove_group(k, nome_di(b), NULL); scrivi(k); g_key_file_unref(k); riempi(d);
}
static void su_nuova(GtkWidget *w, Dis *d)
{
    (void)w; char *n = g_strdup(gtk_entry_get_text(GTK_ENTRY(d->campo))); g_strdelimit(n, "[]\n\r\t", ' '); g_strstrip(n); if (!*n) { gtk_label_set_text(GTK_LABEL(d->nota), T("Scrivi prima un nome, per esempio “lavoro”", "Type a name first, for example “work”")); g_free(n); return; }
    int k = salva(d, n); if (k) gtk_entry_set_text(GTK_ENTRY(d->campo), ""); char *t = k ? g_strdup_printf(k == 1 ? T("Salvata: %d finestra", "Saved: %d window") : T("Salvata: %d finestre", "Saved: %d windows"), k) : g_strdup(T("Non c'è nessuna finestra da ricordare", "There are no windows to remember")); riempi(d); gtk_label_set_text(GTK_LABEL(d->nota), t); g_free(t); g_free(n);
}
static void riempi(Dis *d)
{
    GKeyFile *k = leggi(); char **g = g_key_file_get_groups(k, NULL); svuota_cassa(d->lista); gtk_label_set_text(GTK_LABEL(d->nota), *g ? T("Un clic riapre le finestre al loro posto", "One click reopens the windows in place") : T("Disponi le finestre come vuoi, poi dai un nome qui sotto", "Arrange the windows as you like, then type a name below"));
    for (int i = 0; g[i]; i++) {
        GPtrArray *v = posti(k, g[i]); GString *s = g_string_new(NULL); for (guint j = 0; j < v->len && s->len < 60; j++) { Posto *p = v->pdata[j]; GDesktopAppInfo *a = g_desktop_app_info_new(p->app); const char *n = a ? g_app_info_get_display_name(G_APP_INFO(a)) : p->classe; if (!strstr(s->str, n)) g_string_append_printf(s, "%s%s", s->len ? ", " : "", n); if (a) g_object_unref(a); }
        GtkWidget *r = cassa(FALSE, 2), *b = gtk_button_new(), *t = cassa(TRUE, 0), *ag = tasto_piano("view-refresh-symbolic", NULL, T("Ricorda le finestre di adesso", "Remember the current windows")), *el = tasto_piano("user-trash-symbolic", NULL, T("Elimina", "Delete")); classe(b, "tasto-piano"); gtk_widget_set_can_focus(b, FALSE); metti_in(t, scritta(g[i], "forte"), FALSE); metti_in(t, scritta(s->str, "nota"), FALSE); gtk_container_add(GTK_CONTAINER(b), t);
        GtkWidget *q[] = { b, ag, el }; GCallback f[] = { G_CALLBACK(su_apri), G_CALLBACK(su_aggiorna), G_CALLBACK(su_togli) }; for (int j = 0; j < 3; j++) { g_object_set_data_full(G_OBJECT(q[j]), "nome", g_strdup(g[i]), g_free); g_signal_connect(q[j], "clicked", f[j], d); metti_in(r, q[j], !j); } metti_in(d->lista, r, FALSE); g_string_free(s, TRUE); g_ptr_array_unref(v);
    }
    g_strfreev(g); g_key_file_unref(k); gtk_widget_show_all(d->lista);
}
static Dis *dis(GtkWidget *b) { return g_object_get_data(G_OBJECT(b), "dis"); }
static void apri(GtkWidget *b)
{
    Dis *d = dis(b);
    if (!d->pop) {
        d->pop = vetro_popup(contesto_di(b), b); GtkWidget *v = cassa(TRUE, 9), *x = cassa(FALSE, 6), *s = tasto_piano("document-save-symbolic", T("Salva", "Save"), T("Ricorda le finestre di adesso", "Remember the current windows")); d->lista = cassa(TRUE, 2); d->campo = gtk_entry_new(); gtk_entry_set_placeholder_text(GTK_ENTRY(d->campo), T("Nome della disposizione", "Layout name")); d->nota = scritta("", "nota"); classe(s, "pieno");
        metti_in(x, d->campo, TRUE); metti_in(x, s, FALSE); metti_in(v, scritta(T("Disposizioni", "Layouts"), "titolo"), FALSE); metti_in(v, d->lista, FALSE); metti_in(v, d->nota, FALSE); metti_in(v, x, FALSE); gtk_widget_set_size_request(v, vetro_px(340), -1); gtk_container_add(GTK_CONTAINER(d->pop), v); g_signal_connect(d->campo, "activate", G_CALLBACK(su_nuova), d); g_signal_connect(s, "clicked", G_CALLBACK(su_nuova), d);
    }
    if (!gtk_widget_get_visible(d->pop)) riempi(d);
    vetro_popup_alterna(d->pop); if (gtk_widget_get_visible(d->pop)) gtk_widget_grab_focus(d->campo);
}
static void numero(GtkWidget *b, int n) { GKeyFile *k = leggi(); gsize q; char **g = g_key_file_get_groups(k, &q); if ((gsize)n < q) apri_dis(dis(b), g[n]); else avvisa("dialog-information-symbolic", T("Nessuna disposizione con questo tasto", "No layout for this key"), T("Si salvano dal plugin Disposizioni: la prima dell'elenco è la 1", "Save them from the Layouts plugin: the first in the list is number 1"), 0); g_strfreev(g); g_key_file_unref(k); }
static void n1(GtkWidget *b) { numero(b, 0); } static void n2(GtkWidget *b) { numero(b, 1); } static void n3(GtkWidget *b) { numero(b, 2); } static void n4(GtkWidget *b) { numero(b, 3); }
GtkWidget *vetro_crea(VetroContesto *c)
{
    static void (*const F[N_TASTI])(GtkWidget *) = { n1, n2, n3, n4 }; Dis *d = g_new0(Dis, 1); char *i = vetro_testo(c, "icona", "view-grid-symbolic"); d->s = wnck_screen_get_default(); d->spazi = vetro_si(c, "spazi", TRUE); d->b = vetro_pulsante(i, c->icona, T("Disposizioni di finestre", "Window layouts")); g_free(i);
    g_object_set_data_full(G_OBJECT(d->b), "dis", d, g_free); g_signal_connect(d->b, "clicked", G_CALLBACK(apri), NULL); vetro_azione("disposizioni", d->b, apri); for (int k = 0; k < N_TASTI; k++) { char n[24]; g_snprintf(n, sizeof n, "disposizione-%d", k + 1); vetro_azione(n, d->b, F[k]); } return d->b;
}
