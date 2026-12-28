/* SPDX-License-Identifier: GPL-3.0-only */
/* Profili (batteria, gioco, presentazione) e ambienti dell'utente.
 *
 * Un ambiente e una sezione di ~/.config/vetro/ambienti.ini e dice solo che cosa
 * cambia; il resto resta com'e. pannello.ini non viene mai toccato: le voci si
 * sovrappongono in memoria. Di cio che sta fuori (numero di spazi, silenzio,
 * scorciatoie...) si ricorda il valore di prima in ~/.local/share/vetro/modi.ini,
 * scritto PRIMA di cambiarlo: cosi si torna indietro anche dopo uno spegnimento brusco. */
#include "vetro-lingua.h"
#include "vetro-interno.h"
#include "vetro-azioni.h"
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/Xmd.h>
#include <X11/extensions/dpms.h>
#include <gdk/gdkx.h>
#include <stdlib.h>

static GKeyFile *amb, *st; static char *f_st; static void (*rifai)(void); static gboolean (*esegui)(const char *); static guint attesa;
static const char *const PROFILI[] = { "normale", "batteria", "gioco", "presentazione" }, *const NOMI[] = { D("Profilo normale", "Normal profile"), D("Risparmio batteria", "Battery saver"), D("Profilo gioco", "Gaming profile"), D("Presentazione", "Presentation") }, *const ICONE[] = { "user-available-symbolic", "battery-good-symbolic", "input-gaming-symbolic", "video-display-symbolic" };

static void registra(void) { char *d = g_path_get_dirname(f_st); GError *e = NULL; g_mkdir_with_parents(d, 0700); if (!g_key_file_save_to_file(st, f_st, &e)) { g_warning("%s", e->message); g_error_free(e); } g_free(d); }
static void leggi_ambienti(void) { if (amb) g_key_file_unref(amb); amb = g_key_file_new(); char *f = g_build_filename(g_get_user_config_dir(), "vetro", "ambienti.ini", NULL); g_key_file_load_from_file(amb, f, 0, NULL); g_free(f); }
static void pronto(void) { if (st) return; f_st = g_build_filename(g_get_user_data_dir(), "vetro", "modi.ini", NULL); st = g_key_file_new(); g_key_file_load_from_file(st, f_st, 0, NULL); leggi_ambienti(); }
char **vetro_ambienti(void) { pronto(); return g_key_file_get_groups(amb, NULL); }
const char *vetro_ambiente(void)
{
    static char *n; pronto(); g_free(n); n = g_key_file_get_string(st, "stato", "ambiente", NULL); if (n && (!*n || !g_key_file_has_group(amb, n))) { g_free(n); n = NULL; } return n;
}
int vetro_profilo(void) { pronto(); return CLAMP(g_key_file_get_integer(st, "stato", "profilo", NULL), 0, 3); }
static char *voluto(const char *k)      /* cio che dice l'ambiente attivo, o NULL */
{
    const char *a = vetro_ambiente(); char *v = a ? g_key_file_get_string(amb, a, k, NULL) : NULL; if (v && *g_strstrip(v) && strcmp(v, "non cambiare")) return v; g_free(v); return NULL;
}
static int voluto_si(const char *k) { char *v = voluto(k); int r = v ? !strcmp(v, "si") || !strcmp(v, "true") : -1; g_free(v); return r; }
char *vetro_ambiente_icona(const char *n) { char *v = n ? g_key_file_get_string(amb, n, "icona", NULL) : NULL; if (v && *v) return v; g_free(v); return g_strdup(n ? "view-paged-symbolic" : "go-home-symbolic"); }

/* ---------- valori da ricordare ---------- */
static int l_spazi(void) { GVariant *v = xf_leggi("xfwm4", "/general/workspace_count"); int n = v && g_variant_is_of_type(v, G_VARIANT_TYPE_INT32) ? g_variant_get_int32(v) : 4; if (v) g_variant_unref(v); return n; }
static void s_spazi(int n) { xf_scrivi("xfwm4", "/general/workspace_count", g_variant_new_int32(CLAMP(n, 1, 32))); }
static int l_silenzio(void) { return vetro_stato("silenzio", 0); }
static void s_silenzio(int n) { vetro_stato_scrivi("silenzio", n); }
static int l_luce(void) { return vetro_stato("luce", 0); }
static void s_luce(int n) { if (vetro_stato("luce", 0) != n) esegui("luce-notturna"); }
static void s_profilo(int n) { g_key_file_set_integer(st, "stato", "profilo", n); registra(); }
static void voce(const char *k, int val, int (*l)(void), void (*s)(int))      /* val -1: torna com'era */
{
    if (val >= 0) { if (!g_key_file_has_key(st, "prima", k, NULL)) { g_key_file_set_integer(st, "prima", k, l()); registra(); } if (l() != val) s(val); }
    else if (g_key_file_has_key(st, "prima", k, NULL)) { int v = g_key_file_get_integer(st, "prima", k, NULL); if (l() != v) s(v); g_key_file_remove_key(st, "prima", k, NULL); registra(); }
}
#define PP "net.hadess.PowerProfiles"
static GVariant *energia(const char *m, GVariant *a) { GDBusConnection *b = g_bus_get_sync(G_BUS_TYPE_SYSTEM, NULL, NULL); GVariant *r = b ? g_dbus_connection_call_sync(b, PP, "/net/hadess/PowerProfiles", "org.freedesktop.DBus.Properties", m, a, NULL, G_DBUS_CALL_FLAGS_NONE, 1500, NULL, NULL) : NULL; if (!b) g_variant_unref(g_variant_ref_sink(a)); else g_object_unref(b); return r; }
static void potenza(const char *p)      /* power-saver, performance, o NULL per rimettere quello di prima */
{
    GVariant *r = NULL; char *v = NULL;
    if (p && !g_key_file_has_key(st, "prima", "energia", NULL)) { if (!(r = energia("Get", g_variant_new("(ss)", PP, "ActiveProfile")))) return; GVariant *q; g_variant_get(r, "(v)", &q); g_key_file_set_string(st, "prima", "energia", g_variant_get_string(q, NULL)); g_variant_unref(q); g_variant_unref(r); registra(); }
    if (!p) { if (!(v = g_key_file_get_string(st, "prima", "energia", NULL))) return; g_key_file_remove_key(st, "prima", "energia", NULL); registra(); }
    if ((r = energia("Set", g_variant_new("(ssv)", PP, "ActiveProfile", g_variant_new_string(p ? p : v))))) g_variant_unref(r); g_free(v);      /* se il computer non ha quel profilo, resta quello attuale */
}
static void schermo_acceso(gboolean si)
{
    static gboolean ora; Display *d = GDK_DISPLAY_XDISPLAY(gdk_display_get_default()); int t, i, b, e, a, o; CARD16 l; BOOL on = 0; if (si == ora && (si || !g_key_file_has_key(st, "prima", "schermo", NULL))) return; ora = si; gboolean ha = DPMSQueryExtension(d, &a, &o) && DPMSCapable(d); if (ha) DPMSInfo(d, &l, &on); XGetScreenSaver(d, &t, &i, &b, &e);
    if (si) { if (!g_key_file_has_key(st, "prima", "schermo", NULL)) { g_key_file_set_integer(st, "prima", "schermo", t); g_key_file_set_integer(st, "prima", "dpms", on); GVariant *v = xf_leggi("xfce4-power-manager", "/xfce4-power-manager/presentation-mode"); g_key_file_set_integer(st, "prima", "xfpm", v && g_variant_is_of_type(v, G_VARIANT_TYPE_BOOLEAN) && g_variant_get_boolean(v)); if (v) g_variant_unref(v); registra(); }
        XSetScreenSaver(d, 0, i, b, e); if (ha) DPMSDisable(d); xf_scrivi("xfce4-power-manager", "/xfce4-power-manager/presentation-mode", g_variant_new_boolean(TRUE)); }
    else { XSetScreenSaver(d, g_key_file_get_integer(st, "prima", "schermo", NULL), i, b, e); if (ha && g_key_file_get_integer(st, "prima", "dpms", NULL)) DPMSEnable(d); xf_scrivi("xfce4-power-manager", "/xfce4-power-manager/presentation-mode", g_key_file_get_integer(st, "prima", "xfpm", NULL) ? g_variant_new_boolean(TRUE) : NULL);
        g_key_file_remove_key(st, "prima", "schermo", NULL); g_key_file_remove_key(st, "prima", "dpms", NULL); g_key_file_remove_key(st, "prima", "xfpm", NULL); registra(); }
    XFlush(d);
}

/* ---------- scorciatoie dell'ambiente: "tasto:<Super>x = commands|@vetro-pannello --menu" ---------- */
static void tasti(void)
{
    static const char *const S[] = { "commands", "xfwm4" }; const char *a = vetro_ambiente(); gboolean toccati = FALSE; char **k = g_key_file_get_keys(st, "tasti", NULL, NULL);
    for (int giro = 0; giro < 2; giro++) for (int i = 0; k && k[i]; i++) { char *v = g_key_file_get_string(st, "tasti", k[i], NULL); if (!giro && !*v) xf_scrivi(CANALE, k[i], NULL); if (giro && *v) xf_scrivi(CANALE, k[i], g_variant_new_string(v)); toccati = TRUE; g_free(v); }      /* prima si liberano, poi si rimettono */
    g_strfreev(k); if (toccati) { g_key_file_remove_group(st, "tasti", NULL); registra(); }
    GPtrArray *metti = g_ptr_array_new_with_free_func(g_free), *togli = g_ptr_array_new_with_free_func(g_free);
    k = a ? g_key_file_get_keys(amb, a, NULL, NULL) : NULL;
    for (int i = 0; k && k[i]; i++) if (g_str_has_prefix(k[i], "tasto:")) {
        char *v = g_key_file_get_string(amb, a, k[i], NULL), *b = v ? strchr(v, '|') : NULL; if (!b || !b[1]) { g_free(v); continue; } *b++ = 0; int q = !strcmp(v, "xfwm4"); char *cmd = valore(b), *p[2];
        for (int j = 0; j < 2; j++) { p[j] = g_strdup_printf("/%s/custom/%s", S[j], k[i] + 6); GVariant *o = xf_leggi(CANALE, p[j]); g_key_file_set_string(st, "tasti", p[j], o && g_variant_is_of_type(o, G_VARIANT_TYPE_STRING) ? g_variant_get_string(o, NULL) : ""); if (o) g_variant_unref(o); }
        g_ptr_array_add(metti, g_strdup(p[q])); g_ptr_array_add(metti, cmd); g_ptr_array_add(togli, p[!q]); g_free(p[q]); g_free(v);
    }
    gboolean tolti = FALSE; if (metti->len) registra();
    for (guint i = 0; i < togli->len; i++) { GVariant *o = xf_leggi(CANALE, togli->pdata[i]); if (o) { xf_scrivi(CANALE, togli->pdata[i], NULL); g_variant_unref(o); tolti = TRUE; } }
    if (tolti) g_usleep(120000);      /* chi aveva i tasti deve prima lasciarli */
    for (guint i = 0; i + 1 < metti->len; i += 2) { xf_scrivi(CANALE, metti->pdata[i], g_variant_new_string(metti->pdata[i + 1])); toccati = TRUE; }
    g_ptr_array_unref(metti); g_ptr_array_unref(togli);
    g_strfreev(k); if (!toccati) return;
    char *e = g_file_read_link("/proc/self/exe", NULL), *d = g_path_get_dirname(e ? e : "."), *c = g_strdup_printf("exec '%s/vetro-scorciatoie' salva", d); vetro_lancia(c); g_free(c); g_free(d); g_free(e);      /* il custode sappia che e voluto */
}

/* ---------- applicare ---------- */
static void segnali(void)      /* per sfondo e finestre, che sono altri programmi */
{
    Display *d = GDK_DISPLAY_XDISPLAY(gdk_display_get_default()); Window r = DefaultRootWindow(d); int p = vetro_profilo(); char *an = voluto("angoli"), *sf = voluto("sfondo"); long v[2] = { p, p >= 2 || !g_strcmp0(an, "no") };
    XChangeProperty(d, r, XInternAtom(d, "_VETRO_PROFILO", False), XA_CARDINAL, 32, PropModeReplace, (unsigned char *)v, 2); if (sf) XChangeProperty(d, r, XInternAtom(d, "_VETRO_SCENA_VOLUTA", False), XA_STRING, 8, PropModeReplace, (unsigned char *)sf, strlen(sf)); else XDeleteProperty(d, r, XInternAtom(d, "_VETRO_SCENA_VOLUTA", False)); XFlush(d); g_free(an); g_free(sf);
}
static void applica_profilo(void)
{
    int p = vetro_profilo(), z = voluto_si("silenzio"); voce("silenzio", z >= 0 ? z : p >= 2 ? 1 : -1, l_silenzio, s_silenzio); potenza(p == 1 ? "power-saver" : p == 2 ? "performance" : NULL); schermo_acceso(p >= 2); segnali(); vetro_stato_scrivi("modo", vetro_stato("modo", 0) ^ 1);      /* sveglia chi mostra il nome */
}
static gboolean disponi(gpointer n) { char *a = g_strconcat("disposizione-", n, NULL); esegui(a); g_free(a); g_free(n); return G_SOURCE_REMOVE; }
static void applica_ambiente(gboolean nuovo, gboolean anche_tasti)
{
    char *v = voluto("profilo"); int p = -1; for (int i = 0; v && i < 4; i++) if (!strcmp(v, PROFILI[i])) p = i; g_free(v); voce("profilo", p, vetro_profilo, s_profilo);
    v = voluto("spazi"); int n = v ? atoi(v) : 0; g_free(v); voce("spazi", n > 0 ? n : -1, l_spazi, s_spazi); if (anche_tasti) tasti(); segnali(); rifai(); applica_profilo(); voce("luce", voluto_si("luce"), l_luce, s_luce);
    v = nuovo ? voluto("disposizione") : NULL; if (v && atoi(v) > 0) g_timeout_add(500, disponi, v); else g_free(v);
}
static char *prossimo; static int prossimo_p = -1;
static gboolean cambia(gpointer x)      /* mai dentro il clic di un plugin: la ricarica lo distruggerebbe */
{
    (void)x; attesa = 0;
    if (prossimo) { char *n = prossimo; prossimo = NULL; g_key_file_set_string(st, "stato", "ambiente", n); registra(); applica_ambiente(TRUE, TRUE); const char *a = vetro_ambiente(); char *ic = vetro_ambiente_icona(a); vetro_indicatore(ic, -1, a ? a : T("Ambiente di base", "Base environment")); g_free(ic); g_free(n); }
    if (prossimo_p >= 0) { s_profilo(prossimo_p); prossimo_p = -1; applica_profilo(); vetro_indicatore(ICONE[vetro_profilo()], -1, TD(NOMI[vetro_profilo()])); }
    return G_SOURCE_REMOVE;
}
void vetro_ambiente_attiva(const char *n) { pronto(); g_free(prossimo); prossimo = g_strdup(n ? n : ""); if (!attesa) attesa = g_idle_add(cambia, NULL); }
void vetro_profilo_imposta(int p) { pronto(); prossimo_p = CLAMP(p, 0, 3); if (!attesa) attesa = g_idle_add(cambia, NULL); }

static void tocca(GKeyFile *c, const char *g, const char *chiave) { char *v = voluto(chiave); if (v) g_key_file_set_string(c, g, chiave, v); g_free(v); }
void vetro_modi_sovrapponi(GKeyFile *c)
{
    if (!vetro_ambiente()) return; char **g = g_key_file_get_groups(c, NULL), *prima = NULL, *via = voluto("nascosti");
    for (int i = 0; g[i]; i++) if (g_str_has_prefix(g[i], "barra:")) {
        if (!prima) prima = g[i]; static const char *const Z[] = { "inizio", "centro", "fine" };
        for (int z = 0; via && z < 3; z++) { char *s = g_key_file_get_string(c, g[i], Z[z], NULL), **p = g_strsplit(s ? s : "", "|", -1), **no = g_strsplit_set(via, ", ;", -1); GString *n = g_string_new(NULL);
            for (int j = 0; p[j]; j++) { char **q = g_strsplit(p[j], ",", -1); GString *u = g_string_new(NULL); for (int k = 0; q[k]; k++) { g_strstrip(q[k]); if (*q[k] && !g_strv_contains((const char *const *)no, q[k])) g_string_append_printf(u, "%s%s", u->len ? "," : "", q[k]); } if (u->len) g_string_append_printf(n, "%s%s", n->len ? " | " : "", u->str); g_string_free(u, TRUE); g_strfreev(q); }
            if (s) g_key_file_set_string(c, g[i], Z[z], n->str); g_string_free(n, TRUE); g_strfreev(p); g_strfreev(no); g_free(s); }
    }
    if (prima) { static const char *const B[] = { "posizione", "nascondi", "larghezza_piena", "allineamento", "spessore" }; for (guint i = 0; i < G_N_ELEMENTS(B); i++) tocca(c, prima, B[i]); } tocca(c, "aspetto", "tema"); tocca(c, "aspetto", "accento"); tocca(c, "aspetto", "opacita"); g_free(via); g_strfreev(g);
}
static char *voci(gboolean di_tasti)      /* cio che dice l'ambiente attivo, per sapere se e cambiato */
{
    const char *a = vetro_ambiente(); GString *s = g_string_new(NULL); char **k = a ? g_key_file_get_keys(amb, a, NULL, NULL) : NULL;
    for (int i = 0; k && k[i]; i++) if (g_str_has_prefix(k[i], "tasto:") == di_tasti && strcmp(k[i], "icona")) { char *v = g_key_file_get_string(amb, a, k[i], NULL); g_string_append_printf(s, "%s=%s\n", k[i], v ? v : ""); g_free(v); }
    g_strfreev(k); return g_string_free(s, FALSE);
}
void vetro_modi_riletti(void)
{
    pronto(); char *a = g_key_file_get_string(st, "stato", "ambiente", NULL), *v0 = voci(FALSE), *t0 = voci(TRUE); leggi_ambienti(); gboolean c_era = a && *a, via = c_era && !vetro_ambiente(); char *v1 = voci(FALSE), *t1 = voci(TRUE); gboolean dt = via || strcmp(t0, t1);
    if (c_era && (dt || strcmp(v0, v1))) applica_ambiente(FALSE, dt); else vetro_stato_scrivi("modo", vetro_stato("modo", 0) ^ 1);
    if (via) { g_key_file_set_string(st, "stato", "ambiente", ""); registra(); }      /* eliminato: se un giorno ne nasce uno con lo stesso nome non deve attivarsi da solo */
    g_free(a); g_free(v0); g_free(v1); g_free(t0); g_free(t1);
}
void vetro_modi_avvia(void (*r)(void), gboolean (*az)(const char *))
{
    rifai = r; esegui = az; pronto(); Display *d = GDK_DISPLAY_XDISPLAY(gdk_display_get_default()); Atom t; int f; unsigned long n, q; unsigned char *p = NULL; gboolean c = XGetWindowProperty(d, DefaultRootWindow(d), XInternAtom(d, "_VETRO_PROFILO", False), 0, 1, False, XA_CARDINAL, &t, &f, &n, &q, &p) == Success && p && n; if (p) XFree(p);
    if (!c && vetro_profilo() >= 2) s_profilo(0);      /* sessione nuova: gioco e presentazione non sopravvivono all'uscita */
    if (vetro_ambiente() || g_key_file_has_group(st, "prima") || vetro_profilo()) applica_profilo(); else segnali();
}
gboolean vetro_modi_azione(const char *n)
{
    if (g_str_has_prefix(n, "profilo-")) { for (int i = 0; i < 4; i++) if (!strcmp(n + 8, PROFILI[i])) { vetro_profilo_imposta(i && vetro_profilo() == i ? 0 : i); return TRUE; } return FALSE; }      /* lo stesso tasto lo toglie */
    if (!g_str_has_prefix(n, "ambiente-")) return FALSE; n += 9; if (!strcmp(n, "base")) { vetro_ambiente_attiva(NULL); return TRUE; } char **g = vetro_ambienti(); int tot = g_strv_length(g), i = -1;
    if (!strcmp(n, "dopo")) { const char *a = vetro_ambiente(); int ora = -1; for (int k = 0; g[k]; k++) if (a && !strcmp(g[k], a)) ora = k; i = ora + 1; } else i = atoi(n) - 1;
    gboolean ok = i >= 0 && i < tot; if (ok) vetro_ambiente_attiva(g[i]); else if (!strcmp(n, "dopo") && tot) { vetro_ambiente_attiva(NULL); ok = TRUE; } g_strfreev(g); return ok;
}
