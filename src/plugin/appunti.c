/* SPDX-License-Identifier: GPL-3.0-only */
/* Appunti: le ultime cose copiate (testo, immagini, file), da ritrovare e incollare.
 * Si sveglia solo quando qualcuno copia. Tutto resta in memoria; su disco vanno
 * soltanto i testi fissati, e solo con l'opzione "ricorda". */
#include "vetro-lingua.h"
#include "vetro-plugin.h"
#include <X11/XKBlib.h>
#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <dlfcn.h>
#include <gdk/gdkx.h>
#include <glib/gstdio.h>
#include <string.h>
G_MODULE_EXPORT const char vetro_nome[] = D("Appunti", "Clipboard");
G_MODULE_EXPORT const char vetro_opzioni[] =
    D("icona|testo|edit-paste-symbolic|Icona\n"
    "quante|scala 5 200 5|50|Quante cose ricordare\n"
    "immagini|si-no|si|Ricorda anche le immagini\n"
    "incolla|si-no|si|Incolla subito nella finestra in uso\n"
    "ricorda|si-no|no|Conserva i testi fissati anche dopo l'uscita (su disco)", "icona|testo|edit-paste-symbolic|Icon\n"
        "quante|scala 5 200 5|50|How many items to remember\n"
        "immagini|si-no|si|Remember images too\n"
        "incolla|si-no|si|Paste straight into the active window\n"
        "ricorda|si-no|no|Keep pinned texts after logging out (on disk)");

#define MAX_TESTO (1 << 20)
#define MAX_IMMAGINE (16 << 20)
#define MAX_TOTALE (64 << 20)
enum { TESTO, IMMAGINE, ARCHIVI };
typedef struct {
    int rif, tipo;
    gboolean fissa;
    char *testo, *mostra, *nota, *cerca;      /* per i file, "testo" sono i percorsi */
    GBytes *dati, *html;                      /* immagine PNG o elenco di file cosi com'era; testo formattato */
    GdkPixbuf *mini;
} Voce;
typedef struct { GtkWidget *b, *pop, *cerca, *lista, *sw, *vuoto, *svuota; VetroContesto *c; } App;

/* La cronologia vive fuori dai widget: il pannello li rifa a ogni ricarica */
static GList *storia;              /* la piu recente in testa */
static Voce *attuale, *fuori;      /* cio che c'e ora negli appunti; cio che offriamo noi */
static GObject *io;                /* noi, come proprietari degli appunti */
static gulong ascolto;
static guint giro, leggi_id, spegni_id;
static int copie, quante = 50;
static gboolean segreto, vuole_immagini = TRUE, incolla = TRUE, ricorda, caricate;

static GtkClipboard *appunti(void) { return gtk_clipboard_get(GDK_SELECTION_CLIPBOARD); }
static void classe(GtkWidget *w, const char *k) { gtk_style_context_add_class(gtk_widget_get_style_context(w), k); }

/* ---------- voci ---------- */
static Voce *prendi(Voce *v) { v->rif++; return v; }
static void lascia(Voce *v)
{
    if (!v || --v->rif) return;
    g_free(v->testo); g_free(v->mostra); g_free(v->nota); g_free(v->cerca);
    if (v->dati) g_bytes_unref(v->dati);
    if (v->html) g_bytes_unref(v->html);
    if (v->mini) g_object_unref(v->mini);
    g_free(v);
}
static void tieni(Voce **dove, Voce *v) { if (v) prendi(v); lascia(*dove); *dove = v; }
static gsize peso(Voce *v) { return (v->testo ? strlen(v->testo) : 0) + (v->dati ? g_bytes_get_size(v->dati) : 0) + (v->html ? g_bytes_get_size(v->html) : 0); }
static gboolean uguali(Voce *a, Voce *b) { return a->tipo == b->tipo && !g_strcmp0(a->testo, b->testo) && !a->dati == !b->dati && (!a->dati || g_bytes_equal(a->dati, b->dati)); }
static char *minuscolo(const char *s) { char *n = g_utf8_normalize(s, -1, G_NORMALIZE_ALL), *o = n ? n : g_strdup(s), *w = o, *r; for (const char *p = o; *p; p = g_utf8_next_char(p)) { gunichar c = g_utf8_get_char(p); int l = g_utf8_next_char(p) - p; if (g_unichar_ismark(c)) continue; memmove(w, p, l); w += l; } *w = 0; r = g_utf8_casefold(o, -1); g_free(o); return r; }      /* senza maiuscole ne accenti */

static char *archivio_testo(void) { return g_build_filename(g_get_user_data_dir(), "vetro", "appunti-fissati.ini", NULL); }
static void salva(void)
{
    char *f = archivio_testo(); GPtrArray *a = g_ptr_array_new();
    if (ricorda) for (GList *i = storia; i; i = i->next) { Voce *v = i->data; if (v->fissa && v->tipo == TESTO) g_ptr_array_add(a, v->testo); }
    if (!a->len) g_unlink(f);
    else {
        GKeyFile *k = g_key_file_new(); gsize n; GError *e = NULL; char *d = g_path_get_dirname(f), *t; g_mkdir_with_parents(d, 0700); g_free(d);
        g_key_file_set_string_list(k, "fissati", "testi", (const char *const *)a->pdata, a->len); t = g_key_file_to_data(k, &n, NULL);
        if (!g_file_set_contents_full(f, t, n, G_FILE_SET_CONTENTS_CONSISTENT, 0600, &e)) { g_warning("%s", e->message); g_error_free(e); }
        g_free(t); g_key_file_unref(k);
    }
    g_ptr_array_free(a, TRUE); g_free(f);
}
static void togli(Voce *v)
{
    GList *l = g_list_find(storia, v); if (!l) return;
    storia = g_list_delete_link(storia, l);
    if (attuale == v) tieni(&attuale, NULL);
    lascia(v);
}
static void sfoltisci(void)      /* le piu vecchie escono per prime, quelle fissate restano */
{
    int n = 0; gsize tot = 0; GList *l = storia;
    while (l) {
        Voce *v = l->data; l = l->next; tot += peso(v);
        if (v->fissa || v == attuale) { n += !v->fissa; continue; }
        if (++n > quante || tot > MAX_TOTALE) { tot -= peso(v); togli(v); }
    }
}
/* Mette una voce in testa (il riferimento passa alla cronologia); una gia presente torna su */
static Voce *aggiungi(Voce *n)
{
    for (GList *i = storia; i; i = i->next) if (uguali(i->data, n)) {
        Voce *v = i->data; storia = g_list_remove_link(storia, i); storia = g_list_concat(i, storia);
        if (n->html) { if (v->html) g_bytes_unref(v->html); v->html = g_bytes_ref(n->html); }
        lascia(n); return v;
    }
    storia = g_list_prepend(storia, n); return n;
}
static Voce *nuova(int tipo) { Voce *v = g_new0(Voce, 1); v->rif = 1; v->tipo = tipo; return v; }
static Voce *voce_testo(const char *s)
{
    Voce *v = nuova(TESTO); v->testo = g_strdup(s); GString *m = g_string_new(NULL); int righe = 0, piene = 0;
    for (const char *p = s; *p;) {      /* si mostrano le prime due righe piene */
        const char *f = strchr(p, '\n'); gsize l = f ? (gsize)(f - p) : strlen(p); righe++;
        if (piene < 2) { char *r = g_strndup(p, MIN(l, 1200)), *q; if (!g_utf8_validate(r, -1, (const char **)&q)) *q = 0; g_strstrip(r); g_strdelimit(r, "\t\r", ' '); if (*r) { if (piene++) g_string_append_c(m, '\n'); if (g_utf8_strlen(r, -1) > 220) *g_utf8_offset_to_pointer(r, 220) = 0; g_string_append(m, r); } g_free(r); }
        p += l + (f != NULL);
    }
    v->mostra = g_string_free(m, FALSE);
    if (righe > 2) v->nota = g_strdup_printf(T("%d righe", "%d lines"), righe);
    char *b = g_strndup(s, MIN(strlen(s), 65536)), *q; if (!g_utf8_validate(b, -1, (const char **)&q)) *q = 0; v->cerca = minuscolo(b); g_free(b);
    return v;
}
static Voce *voce_archivi(const char *d, gsize n)      /* "copy\nfile:///a\nfile:///b", come lo scrivono Thunar e Nemo */
{
    char *s = g_strndup(d, n), **r = g_strsplit(s, "\n", -1); GString *p = g_string_new(NULL), *m = g_string_new(NULL), *g = g_string_new("copy"); int k = 0;      /* "cut" diventa "copy": lo spostamento vale una volta sola */
    for (int i = 0; r[i]; i++) {
        char *f = g_filename_from_uri(g_strstrip(r[i]), NULL, NULL); if (!f) continue;
        char *b = g_filename_display_basename(f), *u = g_filename_display_name(f); g_string_append_printf(p, "%s%s", k ? "\n" : "", u); if (k < 4) g_string_append_printf(m, "%s%s", k ? ", " : "", b); g_string_append_printf(g, "\n%s", r[i]); k++; g_free(b); g_free(u); g_free(f);
    }
    Voce *v = NULL;
    if (k) { v = nuova(ARCHIVI); v->testo = g_strdup(p->str); v->mostra = g_strdup(m->str); v->nota = k == 1 ? g_strdup("File") : g_strdup_printf(T("%d file", "%d files"), k); v->cerca = minuscolo(p->str); v->dati = g_bytes_new(g->str, g->len); }
    g_string_free(p, TRUE); g_string_free(m, TRUE); g_string_free(g, TRUE); g_strfreev(r); g_free(s);
    return v;
}

/* ---------- offrire una voce agli altri programmi ---------- */
static void offri(GtkClipboard *c, GtkSelectionData *s, guint info, gpointer x)
{
    (void)c; (void)x; Voce *v = fuori; if (!v) return;
    if (info == 0) { if (v->testo) gtk_selection_data_set_text(s, v->testo, -1); return; }
    if (info == 3) {
        gsize n; const char *q = g_bytes_get_data(v->dati, &n); char *z = g_strndup(q, n), **p = g_strsplit(z, "\n", -1), *u = g_strjoinv("\r\n", p + 1), *t = g_strconcat(u, "\r\n", NULL);
        gtk_selection_data_set(s, gtk_selection_data_get_target(s), 8, (guchar *)t, strlen(t)); g_free(t); g_free(u); g_strfreev(p); g_free(z); return;
    }
    GBytes *b = info == 1 ? v->html : v->dati; gsize n; if (!b) return;
    const guchar *d = g_bytes_get_data(b, &n); gtk_selection_data_set(s, gtk_selection_data_get_target(s), 8, d, n);
}
static void non_piu(GtkClipboard *c, gpointer x) { (void)c; (void)x; }
static void metti(Voce *v, gboolean semplice)
{
    GtkTargetList *l = gtk_target_list_new(NULL, 0); int n; GtkTargetEntry *t;
    if (v->tipo == IMMAGINE) gtk_target_list_add(l, gdk_atom_intern("image/png", FALSE), 0, 2);
    if (v->tipo == ARCHIVI && !semplice) { gtk_target_list_add(l, gdk_atom_intern("x-special/gnome-copied-files", FALSE), 0, 2); gtk_target_list_add(l, gdk_atom_intern("text/uri-list", FALSE), 0, 3); }
    if (v->html && !semplice) gtk_target_list_add(l, gdk_atom_intern("text/html", FALSE), 0, 1);
    if (v->testo) gtk_target_list_add_text_targets(l, 0);
    t = gtk_target_table_new_from_list(l, &n); tieni(&attuale, v); tieni(&fuori, v); segreto = FALSE; giro++;
    gtk_clipboard_set_with_owner(appunti(), t, n, offri, non_piu, io); gtk_target_table_free(t, n); gtk_target_list_unref(l);
}

/* ---------- ascoltare le copie ---------- */
typedef struct { guint giro; Voce *v; } Attesa;
static Attesa *attesa(Voce *v) { Attesa *a = g_new(Attesa, 1); a->giro = giro; a->v = v; return a; }
static void accogli(Voce *v) { v = aggiungi(v); tieni(&attuale, v); sfoltisci(); }
static void avuto_html(GtkClipboard *c, GtkSelectionData *s, gpointer x)
{
    (void)c; Attesa *a = x; int n = gtk_selection_data_get_length(s);
    if (a->giro == giro) { if (n > 0 && n <= MAX_TESTO) a->v->html = g_bytes_new(gtk_selection_data_get_data(s), n); accogli(a->v); } else lascia(a->v);
    g_free(a);
}
static gboolean con_html;
static void avuto_testo(GtkClipboard *c, const char *t, gpointer x)
{
    Attesa *a = x; const char *p = t; while (p && g_ascii_isspace(*p)) p++;
    if (a->giro != giro || !p || !*p || strlen(t) > MAX_TESTO) { g_free(a); return; }
    a->v = voce_testo(t);
    if (con_html) gtk_clipboard_request_contents(c, gdk_atom_intern("text/html", FALSE), avuto_html, a);
    else { accogli(a->v); g_free(a); }
}
/* Non gtk_clipboard_request_text: se chi ha copiato un testo lungo cambia appunti a meta trasferimento, GTK consegna
 * dati vuoti e la sua lettura cade. "ultimo" e il formato antico, per i programmi che non offrono UTF-8 */
static void avuto_ultimo(GtkClipboard *c, GtkSelectionData *s, gpointer x) { guchar *t = gtk_selection_data_get_length(s) > 0 ? gtk_selection_data_get_text(s) : NULL; avuto_testo(c, (char *)t, x); g_free(t); }
static void avuto_utf8(GtkClipboard *c, GtkSelectionData *s, gpointer x)
{
    int n = gtk_selection_data_get_length(s); if (n < 0) { gtk_clipboard_request_contents(c, GDK_TARGET_STRING, avuto_ultimo, x); return; }
    char *t = n > 0 && gtk_selection_data_get_format(s) == 8 ? g_strndup((const char *)gtk_selection_data_get_data(s), n) : NULL; if (t && !g_utf8_validate(t, -1, NULL)) { char *v = g_utf8_make_valid(t, -1); g_free(t); t = v; }
    avuto_testo(c, t, x); g_free(t);
}
static void avuti_archivi(GtkClipboard *c, GtkSelectionData *s, gpointer x)
{
    (void)c; Attesa *a = x; int n = gtk_selection_data_get_length(s); Voce *v = a->giro == giro && n > 0 && n <= MAX_TESTO ? voce_archivi((const char *)gtk_selection_data_get_data(s), n) : NULL;
    if (v) accogli(v);
    g_free(a);
}
/* La miniatura si prepara in un altro filo: una schermata grande non deve fermare il pannello */
#define MINI_L vetro_px(330)
#define MINI_A vetro_px(84)
typedef struct { GBytes *b; GdkPixbuf *p, *mini; int scala, l, a; guint giro; } Foto;
static void foto_via(gpointer x) { Foto *f = x; if (f->b) g_bytes_unref(f->b); if (f->p) g_object_unref(f->p); if (f->mini) g_object_unref(f->mini); g_free(f); }
static void misure(GdkPixbufLoader *q, int l, int a, gpointer x)
{
    Foto *f = x; f->l = l; f->a = a; if ((gint64)l * a > 100000000) { gdk_pixbuf_loader_set_size(q, 0, 0); return; }
    double k = MIN(1., MIN((double)MINI_L * f->scala / l, (double)MINI_A * f->scala / a)); gdk_pixbuf_loader_set_size(q, MAX(1, (int)(l * k)), MAX(1, (int)(a * k)));
}
static void rimpicciolisci(GTask *t, gpointer o, gpointer x, GCancellable *z)
{
    (void)o; (void)z; Foto *f = x; char *d; gsize n;
    if (f->p) { if (gdk_pixbuf_save_to_buffer(f->p, &d, &n, "png", NULL, "compression", "3", NULL)) f->b = g_bytes_new_take(d, n); g_clear_object(&f->p); }
    if (f->b && g_bytes_get_size(f->b) <= MAX_IMMAGINE) {
        GdkPixbufLoader *q = gdk_pixbuf_loader_new_with_type("png", NULL);
        if (q) { g_signal_connect(q, "size-prepared", G_CALLBACK(misure), f); gboolean ok = gdk_pixbuf_loader_write_bytes(q, f->b, NULL); ok = gdk_pixbuf_loader_close(q, NULL) && ok; GdkPixbuf *p = ok ? gdk_pixbuf_loader_get_pixbuf(q) : NULL; if (p) f->mini = g_object_ref(p); g_object_unref(q); }
    }
    g_task_return_boolean(t, f->mini != NULL);
}
static void foto_pronta(GObject *o, GAsyncResult *r, gpointer x)
{
    (void)o; (void)x; Foto *f = g_task_get_task_data(G_TASK(r)); if (!g_task_propagate_boolean(G_TASK(r), NULL) || f->giro != giro || !copie) return;
    Voce *v = nuova(IMMAGINE); v->dati = g_bytes_ref(f->b); v->mini = g_object_ref(f->mini); v->nota = g_strdup_printf(T("Immagine %d × %d", "Image %d × %d"), f->l, f->a); v->cerca = minuscolo(T("immagine foto schermata", "image picture screenshot")); accogli(v);
}
static void prepara_foto(GBytes *b, GdkPixbuf *p, guint g)
{
    Foto *f = g_new0(Foto, 1); f->b = b; f->p = p; f->giro = g; f->scala = gdk_monitor_get_scale_factor(gdk_display_get_monitor(gdk_display_get_default(), 0));
    GTask *t = g_task_new(NULL, NULL, foto_pronta, NULL); g_task_set_task_data(t, f, foto_via); g_task_run_in_thread(t, rimpicciolisci); g_object_unref(t);
}
static void avuto_png(GtkClipboard *c, GtkSelectionData *s, gpointer x)
{
    (void)c; Attesa *a = x; int n = gtk_selection_data_get_length(s); if (a->giro == giro && n > 0 && n <= MAX_IMMAGINE) prepara_foto(g_bytes_new(gtk_selection_data_get_data(s), n), NULL, a->giro); g_free(a);
}
static void avuta_immagine(GtkClipboard *c, GdkPixbuf *p, gpointer x) { (void)c; Attesa *a = x; if (a->giro == giro && p) prepara_foto(NULL, g_object_ref(p), a->giro); g_free(a); }
static void avuti_tipi(GtkClipboard *c, GdkAtom *t, int n, gpointer x)
{
    Attesa *a = x; gboolean testo = FALSE, png = FALSE, imm = FALSE, arc = FALSE, html = FALSE, seg = FALSE; if (a->giro != giro || !t) { g_free(a); return; }
    for (int i = 0; i < n; i++) {
        char *s = gdk_atom_name(t[i]);
        testo |= !strcmp(s, "UTF8_STRING") || !strcmp(s, "STRING") || g_str_has_prefix(s, "text/plain"); png |= !strcmp(s, "image/png"); imm |= g_str_has_prefix(s, "image/"); html |= !strcmp(s, "text/html");
        arc |= !strcmp(s, "x-special/gnome-copied-files"); seg |= !strcmp(s, "x-kde-passwordManagerHint"); g_free(s);      /* KeePassXC, Firefox e altri marcano cosi le password */
    }
    if (seg) { segreto = TRUE; g_free(a); return; }
    con_html = html;
    if (arc) gtk_clipboard_request_contents(c, gdk_atom_intern("x-special/gnome-copied-files", FALSE), avuti_archivi, a);
    else if (testo) gtk_clipboard_request_contents(c, gdk_atom_intern("UTF8_STRING", FALSE), avuto_utf8, a);
    else if (png && vuole_immagini) gtk_clipboard_request_contents(c, gdk_atom_intern("image/png", FALSE), avuto_png, a);
    else if (imm && vuole_immagini) gtk_clipboard_request_image(c, avuta_immagine, a);
    else g_free(a);
}
static Window padrone(void) { Display *d = GDK_DISPLAY_XDISPLAY(gdk_display_get_default()); return XGetSelectionOwner(d, XInternAtom(d, "CLIPBOARD", False)); }
static gboolean leggi(gpointer perso)
{
    leggi_id = 0; Window p = padrone();
    if (p == None) { if (perso && !segreto && attuale) metti(attuale, FALSE); return G_SOURCE_REMOVE; }      /* il programma si e chiuso: cio che aveva copiato resta disponibile */
    if (gtk_clipboard_get_owner(appunti()) == io) return G_SOURCE_REMOVE;
    segreto = FALSE; tieni(&attuale, NULL); gtk_clipboard_request_targets(appunti(), avuti_tipi, attesa(NULL));
    return G_SOURCE_REMOVE;
}
static void cambiato(GtkClipboard *c, GdkEventOwnerChange *e, gpointer x)
{
    (void)x; if (gtk_clipboard_get_owner(c) == io) return;
    giro++; tieni(&fuori, NULL); if (leggi_id) g_source_remove(leggi_id);
    leggi_id = g_timeout_add(70, leggi, GINT_TO_POINTER(e->reason != GDK_OWNER_CHANGE_NEW_OWNER));      /* alcuni programmi copiano a raffica */
}

/* ---------- incollare nella finestra di prima ---------- */
static struct { Window w; int fase, giri; GtkWidget *pop; } inc;
static guint inc_id;
static Window finestra_attiva(void)
{
    Display *d = GDK_DISPLAY_XDISPLAY(gdk_display_get_default()); Atom t; int f; unsigned long n, r; unsigned char *p = NULL; Window w = None;
    if (!XGetWindowProperty(d, DefaultRootWindow(d), XInternAtom(d, "_NET_ACTIVE_WINDOW", False), 0, 1, False, XA_WINDOW, &t, &f, &n, &r, &p) && p) { if (n) w = *(Window *)p; XFree(p); }
    return w;
}
static gboolean terminale(Window w)
{
    static const char *const N[] = { "term", "konsole", "kitty", "tilix", "guake", "tilda" }; GdkDisplay *g = gdk_display_get_default(); XClassHint h = { 0 }; gboolean si = FALSE;
    gdk_x11_display_error_trap_push(g); int ok = XGetClassHint(GDK_DISPLAY_XDISPLAY(g), w, &h); if (gdk_x11_display_error_trap_pop(g) || !ok) return FALSE;
    char *s = g_ascii_strdown(h.res_class ? h.res_class : "", -1); for (guint i = 0; i < G_N_ELEMENTS(N); i++) si |= strstr(s, N[i]) != NULL;
    g_free(s); XFree(h.res_name); XFree(h.res_class); return si;
}
static void batti_incolla(Window w)
{
    static int (*premi)(Display *, unsigned, Bool, unsigned long); static void *lib; Display *d = GDK_DISPLAY_XDISPLAY(gdk_display_get_default());
    if (!lib && (lib = dlopen("libXtst.so.6", RTLD_LAZY))) *(void **)&premi = dlsym(lib, "XTestFakeKeyEvent");
    if (!premi) return;
    KeyCode k[3]; int n = 0; k[n++] = XKeysymToKeycode(d, XK_Control_L); if (terminale(w)) k[n++] = XKeysymToKeycode(d, XK_Shift_L); k[n++] = XKeysymToKeycode(d, XK_v);
    for (int i = 0; i < n; i++) if (!k[i]) return;
    for (int i = 0; i < n; i++) premi(d, k[i], True, 0);
    for (int i = n; i--;) premi(d, k[i], False, 0);
    XFlush(d);
}
static gboolean passo(gpointer x)
{
    (void)x; Display *d = GDK_DISPLAY_XDISPLAY(gdk_display_get_default()); inc.giri++;
    if (inc.fase == 0) {      /* prima si lasciano i tasti: un Invio tenuto premuto non deve arrivare alla finestra */
        char t[32]; gboolean giu = FALSE; XQueryKeymap(d, t); for (int i = 0; i < 32; i++) giu |= t[i] != 0;
        if (giu && inc.giri < 800) return G_SOURCE_CONTINUE;
        if (inc.pop) vetro_popup_chiudi(inc.pop);
        if (giu || !incolla || inc.w == None) goto fine;
        XEvent e = { .xclient = { .type = ClientMessage, .window = inc.w, .message_type = XInternAtom(d, "_NET_ACTIVE_WINDOW", False), .format = 32, .data.l = { 2, CurrentTime } } };
        XSendEvent(d, DefaultRootWindow(d), False, SubstructureRedirectMask | SubstructureNotifyMask, &e); XFlush(d); inc.fase = 1; inc.giri = 0; return G_SOURCE_CONTINUE;
    }
    if (inc.fase == 1) { if (finestra_attiva() == inc.w) { inc.fase = 2; inc.giri = 0; } else if (inc.giri > 50) goto fine; return G_SOURCE_CONTINUE; }
    if (inc.giri < 4) return G_SOURCE_CONTINUE;
    if (finestra_attiva() == inc.w) batti_incolla(inc.w);
fine:
    if (inc.pop) g_object_remove_weak_pointer(G_OBJECT(inc.pop), (gpointer *)&inc.pop);
    inc.pop = NULL; inc_id = 0; return G_SOURCE_REMOVE;
}
static void scegli(App *p, GtkListBoxRow *r, gboolean semplice)
{
    Voce *v = r ? g_object_get_data(G_OBJECT(r), "voce") : NULL; if (!v || inc_id || !g_list_find(storia, v)) return;
    storia = g_list_remove(storia, v); storia = g_list_prepend(storia, v); metti(v, semplice);
    inc.fase = inc.giri = 0; inc.pop = p->pop; g_object_add_weak_pointer(G_OBJECT(p->pop), (gpointer *)&inc.pop); inc_id = g_timeout_add(12, passo, NULL);
}

/* ---------- foglio ---------- */
static void riempi(App *p, Voce *scelta);
static Voce *voce_di(GtkWidget *b) { return g_object_get_data(G_OBJECT(gtk_widget_get_ancestor(b, GTK_TYPE_LIST_BOX_ROW)), "voce"); }
static gboolean mostrata(GtkListBoxRow *r, gpointer x)
{
    App *p = x; Voce *v = g_object_get_data(G_OBJECT(r), "voce"); char *q = minuscolo(gtk_entry_get_text(GTK_ENTRY(p->cerca))), **w = g_strsplit(q, " ", -1); gboolean si = TRUE;
    for (int i = 0; w[i]; i++) si &= !*w[i] || strstr(v->cerca, w[i]) != NULL;
    g_strfreev(w); g_free(q); return si;
}
static void intesta(GtkListBoxRow *r, GtkListBoxRow *prima, gpointer x)
{
    (void)x; Voce *v = g_object_get_data(G_OBJECT(r), "voce"), *u = prima ? g_object_get_data(G_OBJECT(prima), "voce") : NULL; const char *t = v->fissa ? (u ? NULL : T("Fissati", "Pinned")) : u && u->fissa ? T("Recenti", "Recent") : NULL;
    if (!t) { gtk_list_box_row_set_header(r, NULL); return; }
    GtkWidget *l = gtk_label_new(t); gtk_label_set_xalign(GTK_LABEL(l), 0); classe(l, "sezione"); gtk_widget_show(l); gtk_list_box_row_set_header(r, l);
}
static GtkListBoxRow *vicina(App *p, GtkListBoxRow *r, int verso)
{
    int i = r ? gtk_list_box_row_get_index(r) + verso : 0;
    for (;; i += verso) { GtkListBoxRow *q = i < 0 ? NULL : gtk_list_box_get_row_at_index(GTK_LIST_BOX(p->lista), i); if (!q) return NULL; if (gtk_widget_get_child_visible(GTK_WIDGET(q))) return q; }
}
static void seleziona(App *p, GtkListBoxRow *r)
{
    int y = 0; if (!r) return; gtk_list_box_select_row(GTK_LIST_BOX(p->lista), r);
    if (gtk_widget_translate_coordinates(GTK_WIDGET(r), p->lista, 0, 0, NULL, &y)) gtk_adjustment_clamp_page(gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(p->sw)), y - 30, y + gtk_widget_get_allocated_height(GTK_WIDGET(r)));
}
static void stato(App *p)
{
    gboolean c = vicina(p, NULL, 1) != NULL, tolgo = FALSE; for (GList *i = storia; i; i = i->next) tolgo |= !((Voce *)i->data)->fissa;
    gtk_label_set_text(GTK_LABEL(p->vuoto), storia ? T("Nessun risultato", "No results") : T("Quello che copi comparirà qui", "What you copy will show up here")); gtk_widget_set_visible(p->vuoto, !c); gtk_widget_set_sensitive(p->svuota, tolgo);
}
static void cercato(GtkWidget *e, App *p) { (void)e; gtk_list_box_invalidate_filter(GTK_LIST_BOX(p->lista)); gtk_list_box_unselect_all(GTK_LIST_BOX(p->lista)); seleziona(p, vicina(p, NULL, 1)); stato(p); }
static void elimina(App *p, Voce *v)
{
    GtkListBoxRow *r = gtk_list_box_get_selected_row(GTK_LIST_BOX(p->lista)), *n = r ? vicina(p, r, 1) : NULL; if (r && !n) n = vicina(p, r, -1);
    Voce *dopo = r && g_object_get_data(G_OBJECT(r), "voce") != v ? g_object_get_data(G_OBJECT(r), "voce") : n ? g_object_get_data(G_OBJECT(n), "voce") : NULL;
    if (v == fuori && gtk_clipboard_get_owner(appunti()) == io) { tieni(&fuori, NULL); gtk_clipboard_clear(appunti()); }
    gboolean f = v->fissa; if (dopo) prendi(dopo); togli(v); if (f) salva(); riempi(p, dopo); lascia(dopo);
}
static void fissa(App *p, Voce *v) { v->fissa = !v->fissa; salva(); sfoltisci(); riempi(p, g_list_find(storia, v) ? v : NULL); }
static void su_elimina(GtkWidget *b, App *p) { elimina(p, voce_di(b)); }
static void su_fissa(GtkWidget *b, App *p) { fissa(p, voce_di(b)); }
static void su_svuota(GtkWidget *b, App *p)
{
    (void)b; if (fuori && !fuori->fissa && gtk_clipboard_get_owner(appunti()) == io) { tieni(&fuori, NULL); gtk_clipboard_clear(appunti()); }
    for (GList *l = storia; l;) { Voce *v = l->data; l = l->next; if (!v->fissa) togli(v); }
    riempi(p, NULL);
}
static void su_riga(GtkListBox *l, GtkListBoxRow *r, App *p) { (void)l; scegli(p, r, FALSE); }
static GtkWidget *tastino(const char *icona, const char *sugg, GCallback f, App *p)
{
    GtkWidget *b = gtk_button_new_from_icon_name(icona, GTK_ICON_SIZE_MENU); gtk_image_set_pixel_size(GTK_IMAGE(gtk_button_get_image(GTK_BUTTON(b))), vetro_px(14)); gtk_widget_set_can_focus(b, FALSE); gtk_widget_set_valign(b, GTK_ALIGN_CENTER); gtk_widget_set_tooltip_text(b, sugg); classe(b, "stella"); g_signal_connect(b, "clicked", f, p); return b;
}
static GtkWidget *riga(App *p, Voce *v)
{
    GtkWidget *r = gtk_list_box_row_new(), *x = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2), *t = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2), *f = tastino("view-pin-symbolic", v->fissa ? T("Non fissare più", "Unpin") : T("Fissa in cima", "Pin to top"), G_CALLBACK(su_fissa), p); prendi(v); g_object_set_data_full(G_OBJECT(r), "voce", v, (GDestroyNotify)lascia); gtk_widget_set_can_focus(r, FALSE);
    if (v->mini) { cairo_surface_t *s = gdk_cairo_surface_create_from_pixbuf(v->mini, gtk_widget_get_scale_factor(p->b), NULL); GtkWidget *i = gtk_image_new_from_surface(s); cairo_surface_destroy(s); gtk_widget_set_halign(i, GTK_ALIGN_START); classe(i, "miniatura"); gtk_box_pack_start(GTK_BOX(t), i, FALSE, FALSE, 0); }
    if (v->mostra) { GtkWidget *l = gtk_label_new(v->mostra); GtkLabel *L = GTK_LABEL(l); gtk_label_set_xalign(L, 0); gtk_label_set_line_wrap(L, TRUE); gtk_label_set_line_wrap_mode(L, PANGO_WRAP_WORD_CHAR); gtk_label_set_lines(L, 2); gtk_label_set_ellipsize(L, PANGO_ELLIPSIZE_END); gtk_label_set_width_chars(L, 1); gtk_label_set_max_width_chars(L, 40); gtk_box_pack_start(GTK_BOX(t), l, FALSE, FALSE, 0); }
    if (v->nota) { GtkWidget *l = gtk_label_new(v->nota); gtk_label_set_xalign(GTK_LABEL(l), 0); classe(l, "nota"); gtk_box_pack_start(GTK_BOX(t), l, FALSE, FALSE, 0); }
    if (v->fissa) classe(f, "accesa");
    gtk_widget_set_valign(t, GTK_ALIGN_CENTER); gtk_box_pack_start(GTK_BOX(x), t, TRUE, TRUE, 0); gtk_box_pack_end(GTK_BOX(x), tastino("window-close-symbolic", T("Togli (Canc)", "Remove (Del)"), G_CALLBACK(su_elimina), p), FALSE, FALSE, 0); gtk_box_pack_end(GTK_BOX(x), f, FALSE, FALSE, 0);
    gtk_container_add(GTK_CONTAINER(r), x); gtk_widget_show_all(r); return r;
}
static void riempi(App *p, Voce *scelta)
{
    gtk_container_foreach(GTK_CONTAINER(p->lista), (GtkCallback)(void (*)(void))gtk_widget_destroy, NULL); GtkWidget *prima = NULL, *quale = NULL;
    for (int k = 1; k >= 0; k--) for (GList *i = storia; i; i = i->next) {
        Voce *v = i->data; if ((v->fissa != 0) != k) continue;
        GtkWidget *r = riga(p, v); gtk_list_box_insert(GTK_LIST_BOX(p->lista), r, -1); if (v == scelta) quale = r; if (!prima || (k == 0 && !g_object_get_data(G_OBJECT(prima), "recente"))) { prima = r; if (!k) g_object_set_data(G_OBJECT(r), "recente", r); }
    }
    GtkListBoxRow *q = quale ? GTK_LIST_BOX_ROW(quale) : *gtk_entry_get_text(GTK_ENTRY(p->cerca)) ? vicina(p, NULL, 1) : prima ? GTK_LIST_BOX_ROW(prima) : NULL;      /* all'apertura e scelta l'ultima cosa copiata */
    seleziona(p, q); stato(p);
}
static gboolean tasto(GtkWidget *w, GdkEventKey *e, App *p)
{
    (void)w; guint k = e->keyval, m = e->state & (GDK_CONTROL_MASK | GDK_SHIFT_MASK); GtkListBoxRow *r = gtk_list_box_get_selected_row(GTK_LIST_BOX(p->lista)); Voce *v = r ? g_object_get_data(G_OBJECT(r), "voce") : NULL;
    if (inc_id) return TRUE;
    if (k == GDK_KEY_Return || k == GDK_KEY_KP_Enter) { scegli(p, r, (m & GDK_SHIFT_MASK) != 0); return TRUE; }
    if (k == GDK_KEY_Down || k == GDK_KEY_Up) { seleziona(p, vicina(p, r, k == GDK_KEY_Down ? 1 : -1)); return TRUE; }
    if (k == GDK_KEY_Delete && v && ((m & GDK_CONTROL_MASK) || !*gtk_entry_get_text(GTK_ENTRY(p->cerca)))) { elimina(p, v); return TRUE; }
    if ((k == GDK_KEY_p || k == GDK_KEY_P) && (m & GDK_CONTROL_MASK)) { if (v) fissa(p, v); return TRUE; }
    return FALSE;
}
static void apri(GtkWidget *b)
{
    App *p = g_object_get_data(G_OBJECT(b), "app");
    if (!p->pop) {
        p->pop = vetro_popup(p->c, b); GtkWidget *x = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8), *o = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8), *s = gtk_overlay_new(), *n = gtk_label_new(incolla ? T("Invio incolla  ·  Maiusc+Invio senza formato  ·  Ctrl+P fissa", "Enter pastes  ·  Shift+Enter plain text  ·  Ctrl+P pins") : T("Invio copia  ·  Maiusc+Invio senza formato  ·  Ctrl+P fissa", "Enter copies  ·  Shift+Enter plain text  ·  Ctrl+P pins")); classe(x, "appunti");
        p->cerca = gtk_search_entry_new(); gtk_entry_set_placeholder_text(GTK_ENTRY(p->cerca), T("Cerca negli appunti", "Search the clipboard")); p->svuota = gtk_button_new_with_label(T("Svuota", "Clear")); classe(p->svuota, "voce"); gtk_widget_set_can_focus(p->svuota, FALSE); gtk_widget_set_tooltip_text(p->svuota, T("Dimentica tutto tranne le voci fissate", "Forget everything except pinned items"));
        gtk_box_pack_start(GTK_BOX(o), p->cerca, TRUE, TRUE, 0); gtk_box_pack_end(GTK_BOX(o), p->svuota, FALSE, FALSE, 0);
        p->sw = gtk_scrolled_window_new(NULL, NULL); gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(p->sw), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC); p->lista = gtk_list_box_new(); gtk_list_box_set_activate_on_single_click(GTK_LIST_BOX(p->lista), TRUE); gtk_list_box_set_filter_func(GTK_LIST_BOX(p->lista), mostrata, p, NULL); gtk_list_box_set_header_func(GTK_LIST_BOX(p->lista), intesta, NULL, NULL); gtk_container_add(GTK_CONTAINER(p->sw), p->lista);
        p->vuoto = gtk_label_new(NULL); classe(p->vuoto, "tenue"); gtk_widget_set_no_show_all(p->vuoto, TRUE); gtk_container_add(GTK_CONTAINER(s), p->sw); gtk_overlay_add_overlay(GTK_OVERLAY(s), p->vuoto); gtk_overlay_set_overlay_pass_through(GTK_OVERLAY(s), p->vuoto, TRUE); classe(n, "nota");
        gtk_box_pack_start(GTK_BOX(x), o, FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(x), s, TRUE, TRUE, 0); gtk_box_pack_start(GTK_BOX(x), n, FALSE, FALSE, 0); gtk_container_add(GTK_CONTAINER(p->pop), x); gtk_widget_show_all(x);
        g_signal_connect(p->cerca, "changed", G_CALLBACK(cercato), p); g_signal_connect(p->svuota, "clicked", G_CALLBACK(su_svuota), p); g_signal_connect(p->lista, "row-activated", G_CALLBACK(su_riga), p); g_signal_connect(p->pop, "key-press-event", G_CALLBACK(tasto), p);
    }
    if (!gtk_widget_get_visible(p->pop)) {
        if (inc_id) return;
        inc.w = finestra_attiva(); gtk_entry_set_text(GTK_ENTRY(p->cerca), ""); riempi(p, NULL);
        GdkRectangle m; int h; gdk_monitor_get_workarea(gdk_display_get_monitor_at_window(gtk_widget_get_display(b), gtk_widget_get_window(b)), &m);
        gtk_widget_get_preferred_height_for_width(p->lista, vetro_px(396), NULL, &h); gtk_widget_set_size_request(p->sw, MIN(vetro_px(396), m.width - 60), CLAMP(h + 4, 150, MAX(150, MIN(vetro_px(460), m.height - 170))));      /* alto quanto serve */
        gtk_adjustment_set_value(gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(p->sw)), 0); gtk_widget_grab_focus(p->cerca);
    }
    vetro_popup_alterna(p->pop);
}

/* ---------- vita del plugin ---------- */
static gboolean spegni(gpointer x)      /* tolto dal pannello, non solo ricaricato: si dimentica tutto */
{
    (void)x; spegni_id = 0; if (copie) return G_SOURCE_REMOVE;
    if (ascolto) { g_signal_handler_disconnect(appunti(), ascolto); ascolto = 0; }
    if (leggi_id) { g_source_remove(leggi_id); leggi_id = 0; }
    giro++; tieni(&attuale, NULL); g_list_free_full(storia, (GDestroyNotify)lascia); storia = NULL; caricate = FALSE; return G_SOURCE_REMOVE;
}
static void via(GtkWidget *w, gpointer x) { (void)w; (void)x; if (!--copie && !spegni_id) spegni_id = g_timeout_add(3000, spegni, NULL); }
static void carica(void)
{
    caricate = TRUE; if (!ricorda) return;
    char *f = archivio_testo(), **t; GKeyFile *k = g_key_file_new(); gsize n = 0;
    if (g_key_file_load_from_file(k, f, G_KEY_FILE_NONE, NULL) && (t = g_key_file_get_string_list(k, "fissati", "testi", &n, NULL))) { for (gsize i = n; i--;) aggiungi(voce_testo(t[i]))->fissa = TRUE; g_strfreev(t); }
    g_key_file_unref(k); g_free(f);
}
GtkWidget *vetro_crea(VetroContesto *c)
{
    App *p = g_new0(App, 1); char *i = vetro_testo(c, "icona", "edit-paste-symbolic"); p->c = c; p->b = vetro_pulsante(i, c->icona, T("Appunti", "Clipboard")); g_free(i);
    quante = CLAMP(vetro_numero(c, "quante", 50), 5, 200); vuole_immagini = vetro_si(c, "immagini", TRUE); incolla = vetro_si(c, "incolla", TRUE); ricorda = vetro_si(c, "ricorda", FALSE);
    if (!io) io = g_object_new(G_TYPE_OBJECT, NULL);
    copie++; if (!caricate) carica(); else salva();      /* l'opzione "ricorda" puo essere appena cambiata */
    sfoltisci(); if (!ascolto) { ascolto = g_signal_connect(appunti(), "owner-change", G_CALLBACK(cambiato), NULL); leggi_id = g_timeout_add(300, leggi, NULL); }
    g_object_set_data_full(G_OBJECT(p->b), "app", p, g_free); g_signal_connect(p->b, "clicked", G_CALLBACK(apri), NULL); g_signal_connect(p->b, "destroy", G_CALLBACK(via), NULL); vetro_azione("appunti", p->b, apri);
    return p->b;
}
