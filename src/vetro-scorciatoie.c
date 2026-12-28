/* SPDX-License-Identifier: GPL-3.0-only */
/* vetro-scorciatoie: custodisce le scorciatoie da tastiera di XFCE.
 *
 * Parla direttamente con xfconfd via D-Bus (niente cache di libxfconf, che dopo
 * un riavvio di xfconfd resterebbe vecchia). Tiene un archivio proprio, scritto
 * subito e con fsync, e copie datate.
 *
 *  - Modifica dell'utente (poche voci): viene registrata nell'archivio.
 *  - Perdita (all'accesso, al riavvio di xfconfd, o molte voci sparite insieme
 *    senza che sia aperta una finestra di impostazioni): viene ripristinata.
 *
 * Dipende solo da GLib/GIO: funziona su qualunque XFCE.
 */
#include "vetro-lingua.h"
#include <gio/gio.h>
#include <glib/gstdio.h>
#include <glib-unix.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

#define CANALE "xfce4-keyboard-shortcuts"
#define GRUPPO "scorciatoie"
#define SOGLIA_PERDITA 4      /* voci tolte o cambiate insieme */
#define COPIE_MAX 40
#define COPIA_OGNI (10 * 60)  /* secondi */

static GDBusConnection *bus;
static char *cartella, *archivio, *cartella_copie;
static GHashTable *sospese;   /* chiave -> valore codificato, "" = rimossa */
static guint attesa_id;

/* ---------- valori: "s:testo", "b:1", "i:42" ---------- */
static char *codifica(GVariant *v)
{
    if (g_variant_is_of_type(v, G_VARIANT_TYPE_STRING))
        return g_strconcat("s:", g_variant_get_string(v, NULL), NULL);
    if (g_variant_is_of_type(v, G_VARIANT_TYPE_BOOLEAN))
        return g_strdup(g_variant_get_boolean(v) ? "b:1" : "b:0");
    if (g_variant_is_of_type(v, G_VARIANT_TYPE_INT32))
        return g_strdup_printf("i:%d", g_variant_get_int32(v));
    return NULL;
}

static GVariant *decodifica(const char *s)
{
    if (g_str_has_prefix(s, "b:")) return g_variant_new_boolean(s[2] == '1');
    if (g_str_has_prefix(s, "i:")) return g_variant_new_int32(atoi(s + 2));
    return g_variant_new_string(s[0] && s[1] ? s + 2 : "");
}

static gboolean interessa(const char *p)
{
    return g_str_has_prefix(p, "/commands/custom/") || g_str_has_prefix(p, "/xfwm4/custom/");
}

static GHashTable *mappa(void)
{
    return g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);
}

/* ---------- xfconf ---------- */
static GVariant *chiama(const char *metodo, GVariant *arg, const char *tipo, GError **e)
{
    return g_dbus_connection_call_sync(bus, "org.xfce.Xfconf", "/org/xfce/Xfconf",
        "org.xfce.Xfconf", metodo, arg, tipo ? G_VARIANT_TYPE(tipo) : NULL,
        G_DBUS_CALL_FLAGS_NONE, 5000, NULL, e);
}

static GHashTable *leggi_attuali(void)
{
    GError *e = NULL;
    GVariant *r = chiama("GetAllProperties", g_variant_new("(ss)", CANALE, "/"), "(a{sv})", &e);
    if (!r) { g_warning(T("xfconf non risponde: %s", "xfconf is not responding: %s"), e->message); g_clear_error(&e); return NULL; }
    GHashTable *h = mappa();
    GVariantIter *it; const char *k; GVariant *v;
    g_variant_get(r, "(a{sv})", &it);
    while (g_variant_iter_loop(it, "{&sv}", &k, &v)) {
        char *c = interessa(k) ? codifica(v) : NULL;
        if (c) g_hash_table_insert(h, g_strdup(k), c);
    }
    g_variant_iter_free(it);
    g_variant_unref(r);
    return h;
}

static gboolean imposta(const char *k, const char *cod)
{
    GError *e = NULL;
    GVariant *r = chiama("SetProperty", g_variant_new("(ssv)", CANALE, k, decodifica(cod)), NULL, &e);
    if (!r) { g_warning("%s: %s", k, e->message); g_clear_error(&e); return FALSE; }
    g_variant_unref(r);
    return TRUE;
}

static void rimuovi(const char *k)
{
    GVariant *r = chiama("ResetProperty", g_variant_new("(ssb)", CANALE, k, FALSE), NULL, NULL);
    if (r) g_variant_unref(r);
}

/* ---------- archivio ---------- */
static int blocca(void)
{
    char *p = g_build_filename(cartella, ".blocco", NULL);
    int fd = open(p, O_CREAT | O_RDWR | O_CLOEXEC, 0600);
    g_free(p);
    if (fd >= 0) flock(fd, LOCK_EX);
    return fd;
}

static GHashTable *leggi_file(const char *f)
{
    GKeyFile *kf = g_key_file_new();
    GHashTable *h = NULL;
    if (g_key_file_load_from_file(kf, f, G_KEY_FILE_NONE, NULL)) {
        char **ks = g_key_file_get_keys(kf, GRUPPO, NULL, NULL);
        h = mappa();
        for (int i = 0; ks && ks[i]; i++) {
            char *v = g_key_file_get_string(kf, GRUPPO, ks[i], NULL);
            if (v) g_hash_table_insert(h, g_strdup(ks[i]), v);
        }
        g_strfreev(ks);
    }
    g_key_file_free(kf);
    return h;
}

static gboolean scrivi_file(const char *f, GHashTable *h)
{
    GKeyFile *kf = g_key_file_new();
    GList *ks = g_list_sort(g_hash_table_get_keys(h), (GCompareFunc)strcmp);
    for (GList *l = ks; l; l = l->next)
        g_key_file_set_string(kf, GRUPPO, l->data, g_hash_table_lookup(h, l->data));
    g_list_free(ks);
    gsize n;
    char *d = g_key_file_to_data(kf, &n, NULL);
    /* atomico e durevole: sopravvive a uno spegnimento brusco */
    gboolean ok = g_file_set_contents_full(f, d, n,
        G_FILE_SET_CONTENTS_CONSISTENT | G_FILE_SET_CONTENTS_DURABLE, 0600, NULL);
    if (!ok) g_warning(T("non riesco a scrivere %s", "cannot write %s"), f);
    g_free(d);
    g_key_file_free(kf);
    return ok;
}

static GList *elenco_copie(void)   /* dalla piu recente */
{
    GList *l = NULL; const char *n;
    GDir *d = g_dir_open(cartella_copie, 0, NULL);
    if (!d) return NULL;
    while ((n = g_dir_read_name(d)))
        if (g_str_has_suffix(n, ".ini")) l = g_list_prepend(l, g_strdup(n));
    g_dir_close(d);
    return g_list_reverse(g_list_sort(l, (GCompareFunc)strcmp));
}

static void copia_datata(GHashTable *h, gboolean sempre)
{
    GList *l = elenco_copie();
    if (l && !sempre) {
        GStatBuf st;
        char *p = g_build_filename(cartella_copie, l->data, NULL);
        gboolean recente = g_stat(p, &st) == 0 && time(NULL) - st.st_mtime < COPIA_OGNI;
        g_free(p);
        if (recente) { g_list_free_full(l, g_free); return; }
    }
    GDateTime *t = g_date_time_new_now_local();
    char *n = g_date_time_format(t, "%Y%m%d-%H%M%S.ini");
    char *p = g_build_filename(cartella_copie, n, NULL);
    scrivi_file(p, h);
    g_free(p); g_free(n); g_date_time_unref(t);
    int i = 1;
    for (GList *x = l; x; x = x->next, i++)
        if (i >= COPIE_MAX) {
            char *v = g_build_filename(cartella_copie, x->data, NULL);
            g_unlink(v); g_free(v);
        }
    g_list_free_full(l, g_free);
}

static void avvisa(const char *testo)
{
    g_dbus_connection_call(bus, "org.freedesktop.Notifications", "/org/freedesktop/Notifications",
        "org.freedesktop.Notifications", "Notify",
        g_variant_new("(susssasa{sv}i)", "Vetro", 0, "input-keyboard", T("Scorciatoie ripristinate", "Shortcuts restored"),
                      testo, NULL, NULL, 6000),
        NULL, G_DBUS_CALL_FLAGS_NONE, -1, NULL, NULL, NULL);
}

/* Riporta in xfconf cio che manca rispetto all'archivio, e aggiunge
 * all'archivio cio che e nuovo. */
static int riconcilia(void)
{
    GHashTable *att = leggi_attuali();
    if (!att) return -1;
    int fd = blocca(), persi = 0;
    GHashTable *arc = leggi_file(archivio);
    GHashTableIter it; char *k, *v;
    if (!arc || !g_hash_table_size(arc)) {
        if (g_hash_table_size(att)) { scrivi_file(archivio, att); copia_datata(att, TRUE); }
    } else {
        /* prima "override": senza, XFCE cancella le voci personalizzate */
        const char *ov[] = { "/commands/custom/override", "/xfwm4/custom/override" };
        for (int i = 0; i < 2; i++) {
            const char *a = g_hash_table_lookup(arc, ov[i]), *b = g_hash_table_lookup(att, ov[i]);
            if (a && g_strcmp0(a, b)) imposta(ov[i], a);
        }
        g_hash_table_iter_init(&it, arc);
        while (g_hash_table_iter_next(&it, (gpointer *)&k, (gpointer *)&v))
            if (g_strcmp0(g_hash_table_lookup(att, k), v)) {
                if (!persi) copia_datata(arc, TRUE);
                if (imposta(k, v)) { persi++; g_message(T("ripristinata %s", "restored %s"), k); }
            }
        gboolean nuove = FALSE;
        g_hash_table_iter_init(&it, att);
        while (g_hash_table_iter_next(&it, (gpointer *)&k, (gpointer *)&v))
            if (!g_hash_table_contains(arc, k)) {
                g_hash_table_insert(arc, g_strdup(k), g_strdup(v)); nuove = TRUE;
            }
        if (nuove) scrivi_file(archivio, arc);
    }
    if (arc) g_hash_table_unref(arc);
    g_hash_table_unref(att);
    if (fd >= 0) close(fd);
    if (persi > 0) {
        char *t = persi == 1 ? g_strdup(T("XFCE ne aveva persa una: è di nuovo al suo posto.", "XFCE had lost one: it is back in place.")) : g_strdup_printf(T("XFCE ne aveva perse %d: sono di nuovo al loro posto.", "XFCE had lost %d: they are back in place."), persi);
        g_message("%s", t); avvisa(t); g_free(t);
    }
    return persi;
}

/* ---------- servizio ---------- */
static gboolean impostazioni_aperte(void)
{
    static const char *nomi[] = { "xfce4-keyboard-", "xfwm4-settings", "xfce4-settings-", NULL };
    GDir *d = g_dir_open("/proc", 0, NULL);
    const char *n; gboolean si = FALSE;
    while (d && !si && (n = g_dir_read_name(d))) {
        if (!g_ascii_isdigit(*n)) continue;
        char *p = g_build_filename("/proc", n, "comm", NULL), *c = NULL;
        struct stat st;
        if (stat(p, &st) == 0 && st.st_uid == getuid() && g_file_get_contents(p, &c, NULL, NULL))
            for (int i = 0; nomi[i]; i++) si |= g_str_has_prefix(c, nomi[i]);
        g_free(c); g_free(p);
    }
    if (d) g_dir_close(d);
    return si;
}

static gboolean elabora(gpointer x)
{
    (void)x;
    attesa_id = 0;
    int fd = blocca(), distruttive = 0;
    gboolean override_tolto = FALSE, cambiato = FALSE;
    GHashTable *arc = leggi_file(archivio);
    if (!arc) arc = mappa();
    GHashTableIter it; char *k, *v;
    g_hash_table_iter_init(&it, sospese);
    while (g_hash_table_iter_next(&it, (gpointer *)&k, (gpointer *)&v)) {
        const char *a = g_hash_table_lookup(arc, k);
        if (a && strcmp(a, v)) {
            distruttive++;
            if (g_str_has_suffix(k, "/override")) override_tolto = TRUE;
        }
    }
    gboolean perdita = (distruttive >= SOGLIA_PERDITA || override_tolto) && !impostazioni_aperte();
    if (!perdita) {
        if (distruttive >= SOGLIA_PERDITA) copia_datata(arc, TRUE); /* "Ripristina predefinite": resta una copia */
        g_hash_table_iter_init(&it, sospese);
        while (g_hash_table_iter_next(&it, (gpointer *)&k, (gpointer *)&v)) {
            if (!*v) cambiato |= g_hash_table_remove(arc, k);
            else if (g_strcmp0(g_hash_table_lookup(arc, k), v)) {
                g_hash_table_insert(arc, g_strdup(k), g_strdup(v)); cambiato = TRUE;
            }
        }
        if (cambiato) { scrivi_file(archivio, arc); copia_datata(arc, FALSE); }
    }
    g_hash_table_remove_all(sospese);
    g_hash_table_unref(arc);
    if (fd >= 0) close(fd);
    if (perdita) { g_message(T("sparite %d scorciatoie insieme", "%d shortcuts disappeared at once"), distruttive); riconcilia(); }
    return G_SOURCE_REMOVE;
}

static void segnale(GDBusConnection *c, const char *mitt, const char *ogg, const char *ifa,
                    const char *nome, GVariant *par, gpointer x)
{
    (void)c; (void)mitt; (void)ogg; (void)ifa; (void)x;
    const char *canale = NULL, *k = NULL; GVariant *v = NULL;
    if (!strcmp(nome, "PropertyChanged") && g_variant_is_of_type(par, G_VARIANT_TYPE("(ssv)")))
        g_variant_get(par, "(&s&sv)", &canale, &k, &v);
    else if (!strcmp(nome, "PropertyRemoved") && g_variant_is_of_type(par, G_VARIANT_TYPE("(ss)")))
        g_variant_get(par, "(&s&s)", &canale, &k);
    else return;
    if (!strcmp(canale, CANALE) && interessa(k)) {
        char *cod = v ? codifica(v) : g_strdup("");
        if (cod) {
            g_hash_table_insert(sospese, g_strdup(k), cod);
            if (attesa_id) g_source_remove(attesa_id);
            attesa_id = g_timeout_add(400, elabora, NULL);
        }
    }
    if (v) g_variant_unref(v);
}

static gboolean riconcilia_dopo(gpointer x) { (void)x; riconcilia(); return G_SOURCE_REMOVE; }

static void comparso(GDBusConnection *c, const char *n, const char *o, gpointer x)
{
    (void)c; (void)n; (void)o; (void)x;
    g_timeout_add(300, riconcilia_dopo, NULL);
}

static void svanito(GDBusConnection *c, const char *n, gpointer x)
{
    (void)n; (void)x;
    if (!c) exit(0);
    /* xfconfd e caduto: lo si richiama subito */
    g_dbus_connection_call(bus, "org.freedesktop.DBus", "/org/freedesktop/DBus", "org.freedesktop.DBus",
        "StartServiceByName", g_variant_new("(su)", "org.xfce.Xfconf", 0), NULL,
        G_DBUS_CALL_FLAGS_NONE, -1, NULL, NULL, NULL);
}

static gboolean esci(gpointer l)
{
    if (attesa_id) { g_source_remove(attesa_id); elabora(NULL); }
    g_main_loop_quit(l);
    return G_SOURCE_REMOVE;
}

static void nome_perso(GDBusConnection *c, const char *n, gpointer x)
{
    (void)c; (void)n; (void)x;
    g_printerr(T("Il guardiano è già attivo in questa sessione.\n", "The keeper is already running in this session.\n"));
    exit(0);
}

static int servizio(void)
{
    GMainLoop *l = g_main_loop_new(NULL, FALSE);
    sospese = mappa();
    g_bus_own_name_on_connection(bus, "org.vetro.Scorciatoie", G_BUS_NAME_OWNER_FLAGS_DO_NOT_QUEUE,
                                 NULL, nome_perso, NULL, NULL);
    g_dbus_connection_signal_subscribe(bus, NULL, "org.xfce.Xfconf", NULL, "/org/xfce/Xfconf",
                                       NULL, G_DBUS_SIGNAL_FLAGS_NONE, segnale, NULL, NULL);
    g_bus_watch_name_on_connection(bus, "org.xfce.Xfconf", G_BUS_NAME_WATCHER_FLAGS_AUTO_START,
                                   comparso, svanito, NULL, NULL);
    g_unix_signal_add(SIGTERM, esci, l);
    g_unix_signal_add(SIGINT, esci, l);
    g_unix_signal_add(SIGHUP, esci, l);
    g_main_loop_run(l);
    return 0;
}

/* ---------- comandi ---------- */
static int per_testo(gconstpointer a, gconstpointer b) { return strcmp(*(char *const *)a, *(char *const *)b); }
static char *normalizza(const char *k)   /* ordina i modificatori, Primary = Control */
{
    const char *b = strrchr(k, '/') + 1, *p = b;
    GPtrArray *m = g_ptr_array_new_with_free_func(g_free);
    while (*p == '<') {
        const char *f = strchr(p, '>');
        if (!f) break;
        char *s = g_strndup(p + 1, f - p - 1);
        if (!g_ascii_strcasecmp(s, "Primary")) { g_free(s); s = g_strdup("Control"); }
        g_ptr_array_add(m, s);
        p = f + 1;
    }
    g_ptr_array_sort(m, per_testo);
    GString *r = g_string_new_len(k, b - k);
    for (guint i = 0; i < m->len; i++) g_string_append_printf(r, "<%s>", (char *)m->pdata[i]);
    g_string_append(r, p);
    g_ptr_array_unref(m);
    return g_string_free(r, FALSE);
}

static int doppioni(gboolean togli)
{
    GHashTable *h = leggi_attuali(), *visti = mappa();
    if (!h) return 1;
    int n = 0, conflitti = 0;
    /* ordine inverso: <Primary> viene prima di <Control> e resta */
    GList *ks = g_list_reverse(g_list_sort(g_hash_table_get_keys(h), (GCompareFunc)strcmp));
    for (int giro = 0; giro < 2; giro++)
        for (GList *l = ks; l; l = l->next) {
            const char *k = l->data;
            if (g_str_has_suffix(k, "/override") || g_str_has_suffix(k, "/startup-notify")) continue;
            if ((strstr(k, "<Primary>") != NULL) != (giro == 0)) continue;
            char *nk = normalizza(k);
            const char *gia = g_hash_table_lookup(visti, nk);
            if (!gia) { g_hash_table_insert(visti, nk, g_strdup(k)); continue; }
            if (strcmp(g_hash_table_lookup(h, gia), g_hash_table_lookup(h, k))) {
                conflitti++;
                g_print(T("CONFLITTO  %s  e  %s  fanno cose diverse: decidi tu\n", "CONFLICT  %s  and  %s  do different things: you decide\n"), gia, k);
            } else {
                n++;
                if (togli) rimuovi(k); else g_print("%s  =  %s\n", gia, k);
            }
            g_free(nk);
        }
    g_print(T("Doppioni %s: %d, conflitti: %d\n", "Duplicates %s: %d, conflicts: %d\n"), togli ? T("tolti", "removed") : T("trovati", "found"), n, conflitti);
    g_list_free(ks); g_hash_table_unref(h); g_hash_table_unref(visti);
    return 0;
}

static int salva(void)
{
    GHashTable *h = leggi_attuali();
    if (!h) return 1;
    int fd = blocca();
    gboolean ok = scrivi_file(archivio, h);
    copia_datata(h, TRUE);
    if (fd >= 0) close(fd);
    g_print(T("Salvate %u voci in %s\n", "Saved %u entries to %s\n"), g_hash_table_size(h), archivio);
    g_hash_table_unref(h);
    return !ok;
}

static int ripristina(const char *nome)
{
    GHashTable *h;
    if (nome) {
        char *base = g_path_get_basename(nome);
        char *p = strchr(nome, '/') ? g_strdup(nome) : g_build_filename(cartella_copie, base, NULL);
        h = leggi_file(p);
        g_free(p); g_free(base);
    } else h = leggi_file(archivio);
    if (!h || !g_hash_table_size(h)) { g_printerr(T("Copia non trovata o vuota.\n", "Backup not found or empty.\n")); return 1; }
    int fd = blocca();
    GHashTable *att = leggi_attuali();
    if (!att) return 1;
    copia_datata(att, TRUE);
    scrivi_file(archivio, h);   /* prima l'archivio: cosi il guardiano e d'accordo */
    if (fd >= 0) close(fd);
    GHashTableIter it; char *k, *v;
    g_hash_table_iter_init(&it, h);
    while (g_hash_table_iter_next(&it, (gpointer *)&k, (gpointer *)&v))
        if (g_strcmp0(g_hash_table_lookup(att, k), v)) imposta(k, v);
    g_hash_table_iter_init(&it, att);
    while (g_hash_table_iter_next(&it, (gpointer *)&k, NULL))
        if (!g_hash_table_contains(h, k)) rimuovi(k);
    g_print(T("Ripristinate %u voci.\n", "Restored %u entries.\n"), g_hash_table_size(h));
    return 0;
}

int main(int argc, char **argv)
{
    const char *cmd = argc > 1 ? argv[1] : "";
    GError *e = NULL;
    umask(077);
    cartella = g_build_filename(g_get_user_data_dir(), "vetro", "scorciatoie", NULL);
    archivio = g_build_filename(cartella, "attuali.ini", NULL);
    cartella_copie = g_build_filename(cartella, "copie", NULL);
    g_mkdir_with_parents(cartella_copie, 0700);

    if (!strcmp(cmd, "copie")) {
        for (GList *l = elenco_copie(); l; l = l->next) g_print("%s\n", (char *)l->data);
        return 0;
    }
    bus = g_bus_get_sync(G_BUS_TYPE_SESSION, NULL, &e);
    if (!bus) { g_printerr("%s\n", e->message); return 1; }
    g_dbus_connection_set_exit_on_close(bus, FALSE);

    if (!strcmp(cmd, "servizio"))   return servizio();
    if (!strcmp(cmd, "salva"))      return salva();
    if (!strcmp(cmd, "ripristina")) return ripristina(argc > 2 ? argv[2] : NULL);
    if (!strcmp(cmd, "doppioni"))   return doppioni(argc > 2 && !strcmp(argv[2], "--togli"));
    g_print(T("Uso: vetro-scorciatoie COMANDO\n"
            "  servizio              resta attivo e ripristina le scorciatoie perse\n"
            "  salva                 registra subito quelle attuali\n"
            "  copie                 elenca le copie datate\n"
            "  ripristina [COPIA]    torna all'archivio o a una copia\n"
            "  doppioni [--togli]    trova (o toglie) le voci registrate due volte\n", "Usage: vetro-scorciatoie COMMAND\n"
        "  servizio              stay running and restore lost shortcuts\n"
        "  salva                 record the current ones now\n"
        "  copie                 list the dated backups\n"
        "  ripristina [BACKUP]   go back to the archive or to a backup\n"
        "  doppioni [--togli]    find (or remove) entries registered twice\n"));
    return *cmd ? 1 : 0;
}
