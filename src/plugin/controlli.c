/* SPDX-License-Identifier: GPL-3.0-only */
/* Controlli rapidi: rete, Bluetooth, volume, uscita audio, luminosita, luce
 * notturna e Non disturbare in un foglio solo. Da chiuso non interroga nessuno;
 * la luce notturna si sveglia solo quando deve cambiare tono. */
#include "vetro-lingua.h"
#include "vetro-utili.h"
#include "vetro-sole.h"
#include <X11/extensions/Xrandr.h>
#include <gdk/gdkx.h>
#include <math.h>
#include <stdlib.h>
#include <time.h>
G_MODULE_EXPORT const char vetro_nome[] = D("Controlli rapidi", "Quick settings");
G_MODULE_EXPORT const char vetro_opzioni[] =
    D("icona|testo||Icona (vuoto: tre cursori)\n"
    "luce|a mano/tramonto/orario|a mano|Luce notturna: quando si accende\n"
    "luce_da|testo|21:00|Accesa dalle (con \"orario\")\n"
    "luce_a|testo|07:00|Spenta dalle (con \"orario\")\n"
    "calore|scala 2000 5500 100|3800|Tono della luce notturna (più basso = più caldo)", "icona|testo||Icon (empty: three sliders)\n"
        "luce|a mano/tramonto/orario|a mano|Night light: when it turns on\n"
        "luce_da|testo|21:00|On from (with \"set times\")\n"
        "luce_a|testo|07:00|Off from (with \"set times\")\n"
        "calore|scala 2000 5500 100|3800|Night light tone (lower = warmer)");

#define NM "org.freedesktop.NetworkManager"
#define NMP "/org/freedesktop/NetworkManager"
#define PROP "org.freedesktop.DBus.Properties"
typedef struct {
    VetroContesto *c; GtkWidget *b, *pop, *pila, *griglia, *lista, *tit, *nota, *vol, *muto, *lum, *riga_lum, *uscite, *p_rete, *p_blu, *p_luce, *p_zitto; gboolean interno; guint giro;
    GCancellable *ferma; GDBusConnection *sis; GVariant *nm, *blu; char *adatt, *disp, *pagina, *chiede, *retro, *usc_ora; int retro_max; GPtrArray *usc; GtkWidget *usc_tit; char *nuova; int prova, vuole; guint inv;
} Con;

/* ================= luce notturna ================= */
static int copie, l_modo, l_da, l_a, l_calore = 3800;
static double l_ora = 0, l_verso;            /* quanto e calda adesso, 0..1, e dove sta andando */
static guint l_timer, l_passo, l_spegni;
static int l_forzata = -1, l_fase = -1;       /* scelta a mano: vale fino al prossimo cambio previsto */
static gboolean l_toccata;

static void tono(double k, double c[3])      /* colore di un corpo nero, approssimazione di T. Helland */
{
    double t = k / 100; c[0] = t <= 66 ? 1 : 329.698727446 * pow(t - 60, -.1332047592) / 255; c[1] = t <= 66 ? (99.4708025861 * log(t) - 161.1195681661) / 255 : 288.1221695283 * pow(t - 60, -.0755148492) / 255;
    c[2] = t >= 66 ? 1 : t <= 19 ? 0 : (138.5177312231 * log(t - 10) - 305.0447927307) / 255; for (int i = 0; i < 3; i++) c[i] = CLAMP(c[i], 0, 1);
}
static void applica_luce(double q)
{
    if (q <= 0 && !l_toccata) return;      /* mai accesa: la gamma di chi ha calibrato lo schermo non si tocca */
    Display *d = GDK_DISPLAY_XDISPLAY(gdk_display_get_default()); XRRScreenResources *r = XRRGetScreenResourcesCurrent(d, DefaultRootWindow(d)); double c[3] = { 1, 1, 1 }; if (!r) { l_ora = q; return; }
    if (q > 0) { double n[3], b[3]; tono(6500, b); tono(6500 - (6500 - l_calore) * q, n); for (int i = 0; i < 3; i++) c[i] = MIN(1, n[i] / b[i]); }
    gdk_x11_display_error_trap_push(gdk_display_get_default());
    for (int i = 0; i < r->ncrtc; i++) {
        int n = XRRGetCrtcGammaSize(d, r->crtcs[i]); if (n < 2) continue; XRRCrtcGamma *g = XRRAllocGamma(n);
        for (int k = 0; k < n; k++) { double v = 65535. * k / (n - 1); g->red[k] = v * c[0]; g->green[k] = v * c[1]; g->blue[k] = v * c[2]; }
        XRRSetCrtcGamma(d, r->crtcs[i], g); XRRFreeGamma(g);
    }
    XRRFreeScreenResources(r); XFlush(d); gdk_x11_display_error_trap_pop_ignored(gdk_display_get_default()); l_toccata = q > 0; l_ora = q;
}
static gboolean sfuma(gpointer x) { (void)x; double d = l_verso - l_ora; if (fabs(d) < .07) { l_passo = 0; applica_luce(l_verso); return G_SOURCE_REMOVE; } applica_luce(l_ora + (d > 0 ? .07 : -.07)); return G_SOURCE_CONTINUE; }
static int minuti(const char *s, int def) { int h, m = 0; return sscanf(s, "%d:%d", &h, &m) >= 1 && h >= 0 && h < 24 && m >= 0 && m < 60 ? h * 60 + m : def; }
#define SALITA 20      /* minuti per scaldarsi e per tornare */
static double prevista(int *fase, int *fra)      /* quanto calda secondo l'orario; fra: secondi al prossimo cambiamento */
{
    time_t ora = time(NULL); struct tm t; localtime_r(&ora, &t); int da = l_da, a = l_a, s = t.tm_hour * 3600 + t.tm_min * 60 + t.tm_sec; if (l_modo == 1) sole(ora, &a, &da);
    int notte = ((a - da) * 60 + 86400) % 86400, k = (s - da * 60 + 86400) % 86400, sal = MIN(SALITA * 60, notte / 2); *fase = k < notte;
    if (!*fase) { *fra = 86400 - k; return 0; }
    if (k < sal) { *fra = 20; return (double)(k + 20) / sal > 1 ? 1 : (double)(k + 20) / sal; }
    if (notte - k <= sal) { *fra = 20; return (double)(notte - k) / sal; }
    *fra = notte - sal - k; return 1;
}
static gboolean valuta(gpointer x)
{
    (void)x; l_timer = 0; int fase = 0, fra = 0; double q = l_modo ? prevista(&fase, &fra) : 0;
    if (l_modo && l_fase >= 0 && fase != l_fase) l_forzata = -1;
    l_fase = l_modo ? fase : -1;
    if (!l_modo) q = vetro_stato("luce", 0); else if (l_forzata >= 0) q = l_forzata;
    if (l_modo) { vetro_stato_scrivi("luce", q > 0); l_timer = g_timeout_add_seconds(CLAMP(fra, 5, 600), valuta, NULL); }      /* al piu ogni 10 minuti: dopo una sospensione l'ora e saltata */
    l_verso = q; if (fabs(q - l_ora) > .1) { if (!l_passo) l_passo = g_timeout_add(25, sfuma, NULL); } else if (q != l_ora || (q > 0 && !l_toccata)) applica_luce(q);
    return G_SOURCE_REMOVE;
}
static void rivaluta(void) { if (l_timer) g_source_remove(l_timer); valuta(NULL); }
static void luce_alterna(GtkWidget *b) { (void)b; gboolean si = !vetro_stato("luce", 0); if (l_modo) l_forzata = si; vetro_stato_scrivi("luce", si); rivaluta(); }
static gboolean luce_via(gpointer x) { (void)x; l_spegni = 0; if (copie) return G_SOURCE_REMOVE; if (l_timer) g_source_remove(l_timer); if (l_passo) g_source_remove(l_passo); l_timer = l_passo = 0; applica_luce(0); return G_SOURCE_REMOVE; }

/* ================= attrezzi ================= */
static GVariant *prop(GVariant *og, const char *in, const char *k, const char *tipo)      /* og: a{sa{sv}} */
{
    GVariant *i = og ? g_variant_lookup_value(og, in, G_VARIANT_TYPE("a{sv}")) : NULL, *v = i ? g_variant_lookup_value(i, k, G_VARIANT_TYPE(tipo)) : NULL; if (i) g_variant_unref(i); return v;
}
static gboolean p_si(GVariant *og, const char *in, const char *k) { GVariant *v = prop(og, in, k, "b"); gboolean r = v && g_variant_get_boolean(v); if (v) g_variant_unref(v); return r; }
static guint p_num(GVariant *og, const char *in, const char *k) { GVariant *v = prop(og, in, k, "u"); guint r = v ? g_variant_get_uint32(v) : 0; if (v) g_variant_unref(v); return r; }
static char *p_str(GVariant *og, const char *in, const char *k, const char *tipo) { GVariant *v = prop(og, in, k, tipo); char *r = v ? g_variant_dup_string(v, NULL) : NULL; if (v) g_variant_unref(v); return r; }
static GVariant *ogg(GVariant *tutti, const char *p) { return tutti && p && *p == '/' ? g_variant_lookup_value(tutti, p, G_VARIANT_TYPE("a{sa{sv}}")) : NULL; }
static void imposta_prop(Con *c, const char *nome, const char *p, const char *in, const char *k, GVariant *v) { chiama(c->sis, nome, p, PROP, "Set", g_variant_new("(ssv)", in, k, v)); }
static GtkWidget *piastra(const char *ic, const char *t, gboolean freccia, GCallback clic, GCallback apre, Con *c)
{
    GtkWidget *f = cassa(FALSE, 0), *b = gtk_button_new(), *x = cassa(FALSE, 10), *v = cassa(TRUE, 0), *i = figura(ic, vetro_px(18)), *a = scritta(t, "forte"), *s = scritta("", "nota"); classe(f, "piastra"); classe(b, "tasto-piano"); gtk_widget_set_can_focus(b, FALSE); gtk_label_set_max_width_chars(GTK_LABEL(s), 14); gtk_label_set_max_width_chars(GTK_LABEL(a), 14); gtk_label_set_width_chars(GTK_LABEL(s), 12);
    metti_in(v, a, FALSE); metti_in(v, s, FALSE); metti_in(x, i, FALSE); metti_in(x, v, TRUE); gtk_container_add(GTK_CONTAINER(b), x); metti_in(f, b, TRUE); g_signal_connect(b, "clicked", clic, c);
    if (freccia) { GtkWidget *q = tasto_piano("go-next-symbolic", NULL, T("Scegli", "Choose")); metti_in(f, q, FALSE); g_signal_connect(q, "clicked", apre, c); g_object_set_data(G_OBJECT(f), "freccia", q); }
    g_object_set_data(G_OBJECT(f), "nota", s); g_object_set_data(G_OBJECT(f), "ic", i); g_object_set_data(G_OBJECT(f), "tit", a); return f;
}
static void stato_piastra(GtkWidget *f, gboolean si, const char *nota, const char *ic, const char *tit)
{
    classe_se(f, "accesa", si); gtk_label_set_text(g_object_get_data(G_OBJECT(f), "nota"), nota); if (ic) gtk_image_set_from_icon_name(g_object_get_data(G_OBJECT(f), "ic"), ic, GTK_ICON_SIZE_MENU); if (tit) gtk_label_set_text(g_object_get_data(G_OBJECT(f), "tit"), tit);
}
static void nota(Con *c, const char *t) { gtk_label_set_text(GTK_LABEL(c->nota), t ? t : ""); gtk_widget_set_visible(c->nota, t && *t); }

/* ================= rete ================= */
static gboolean ssid_uguale(GVariant *a, GVariant *b) { return a && b && g_variant_equal(a, b); }
static char *ssid_testo(GVariant *v) { gsize n; const char *d = g_variant_get_fixed_array(v, &n, 1); char *s = g_strndup(d ? d : "", n), *r = g_utf8_make_valid(s, -1); g_free(s); return r; }
static const char *segnale_di(int f) { return f >= 75 ? "network-wireless-signal-excellent-symbolic" : f >= 50 ? "network-wireless-signal-good-symbolic" : f >= 25 ? "network-wireless-signal-ok-symbolic" : "network-wireless-signal-weak-symbolic"; }
static int forza(GVariant *o) { GVariant *v = prop(o, NM ".AccessPoint", "Strength", "y"); int r = v ? g_variant_get_byte(v) : 0; if (v) g_variant_unref(v); return r; }
static void ricarica_rete(Con *c);
static gboolean con_filo(Con *c, char **nome)      /* la prima rete via cavo attiva */
{
    GVariantIter i; const char *p; GVariant *o; gboolean r = FALSE; if (!c->nm) return FALSE;
    g_variant_iter_init(&i, c->nm); while (g_variant_iter_loop(&i, "{&o@a{sa{sv}}}", &p, &o)) if (!r && p_num(o, NM ".Device", "DeviceType") == 1 && p_num(o, NM ".Device", "State") == 100) { char *a = p_str(o, NM ".Device", "ActiveConnection", "o"); GVariant *q = ogg(c->nm, a); *nome = p_str(q, NM ".Connection.Active", "Id", "s"); if (q) g_variant_unref(q); g_free(a); r = TRUE; }
    return r;
}
static void mostra_rete(Con *c)
{
    GVariantIter i; const char *p; GVariant *o, *ca = c->nm ? ogg(c->nm, NMP) : NULL; gboolean acceso = p_si(ca, NM, "WirelessEnabled"); g_free(c->disp); c->disp = NULL; char *ap = NULL, *t = NULL; guint st = 0;
    if (c->nm) { g_variant_iter_init(&i, c->nm); while (g_variant_iter_loop(&i, "{&o@a{sa{sv}}}", &p, &o)) if (!c->disp && p_num(o, NM ".Device", "DeviceType") == 2) { c->disp = g_strdup(p); st = p_num(o, NM ".Device", "State"); ap = p_str(o, NM ".Device.Wireless", "ActiveAccessPoint", "o"); } }
    gtk_widget_set_visible(c->p_rete, c->nm != NULL); GtkWidget *fr = g_object_get_data(G_OBJECT(c->p_rete), "freccia"); gtk_widget_set_visible(fr, c->disp != NULL);
    if (c->disp) {
        GVariant *a = ogg(c->nm, ap), *s = prop(a, NM ".AccessPoint", "Ssid", "ay"); char *n = s ? ssid_testo(s) : NULL;
        stato_piastra(c->p_rete, acceso, !acceso ? T("Spento", "Off") : st > 30 && st < 100 ? T("Mi collego…", "Connecting…") : n && st == 100 ? n : T("Non collegato", "Not connected"), !acceso ? "network-wireless-disabled-symbolic" : a ? segnale_di(forza(a)) : "network-wireless-symbolic", "Wi-Fi"); if (a) g_variant_unref(a); if (s) g_variant_unref(s); g_free(n);
    } else { gboolean si = con_filo(c, &t); stato_piastra(c->p_rete, si, si ? t ? t : T("Collegata", "Connected") : T("Non collegata", "Not connected"), si ? "network-wired-symbolic" : "network-wired-disconnected-symbolic", T("Rete", "Network")); }
    if (ca) g_variant_unref(ca); g_free(ap); g_free(t);
}
static void rete_clic(GtkWidget *b, Con *c)
{
    (void)b; if (!c->disp) { vetro_popup_chiudi(c->pop); lancia_se("exec nm-connection-editor"); return; }
    GVariant *ca = ogg(c->nm, NMP); imposta_prop(c, NM, NMP, NM, "WirelessEnabled", g_variant_new_boolean(!p_si(ca, NM, "WirelessEnabled"))); if (ca) g_variant_unref(ca);
}
/* La rete gia conosciuta con quel nome, se c'e */
static char *conosciuta(Con *c, GVariant *ssid)
{
    GVariant *d = ogg(c->nm, c->disp), *l = prop(d, NM ".Device", "AvailableConnections", "ao"); GVariantIter i; const char *p; char *r = NULL; if (d) g_variant_unref(d); if (!l) return NULL;
    g_variant_iter_init(&i, l); gint64 fine = g_get_monotonic_time() + G_USEC_PER_SEC;      /* si aspetta la risposta: mai piu di un secondo in tutto */
    while (!r && g_get_monotonic_time() < fine && g_variant_iter_next(&i, "&o", &p)) {
        GVariant *v = g_dbus_connection_call_sync(c->sis, NM, p, NM ".Settings.Connection", "GetSettings", NULL, G_VARIANT_TYPE("(a{sa{sv}})"), G_DBUS_CALL_FLAGS_NO_AUTO_START, 300, NULL, NULL); if (!v) continue;
        GVariant *t = g_variant_get_child_value(v, 0), *s = prop(t, "802-11-wireless", "ssid", "ay"); if (ssid_uguale(s, ssid)) r = g_strdup(p); if (s) g_variant_unref(s); g_variant_unref(t); g_variant_unref(v);
    }
    g_variant_unref(l); return r;
}
/* Dopo aver scritto una parola chiave: se non va, la rete appena creata si toglie, altrimenti riproverebbe sempre con quella sbagliata */
static void controlla_nuova(Con *c)
{
    if (!c->nuova || !c->nm || !c->disp) return; GVariant *d = ogg(c->nm, c->disp); guint st = p_num(d, NM ".Device", "State"); char *a = p_str(d, NM ".Device", "ActiveConnection", "o"), *q = NULL; GVariant *o = a ? ogg(c->nm, a) : NULL; if (o) { q = p_str(o, NM ".Connection.Active", "Connection", "o"); g_variant_unref(o); } if (d) g_variant_unref(d);
    gboolean sua = !g_strcmp0(q, c->nuova), si = st == 100 && sua; g_free(a); g_free(q); if (sua && !si) c->prova++;
    gboolean no = st == 120 || (st == 60 && c->prova > 4) || (c->prova && !sua); if (!si && !no) return;
    if (no) chiama(c->sis, NM, c->nuova, NM ".Settings.Connection", "Delete", NULL);
    nota(c, no ? T("Collegamento non riuscito: controlla la parola chiave", "Connection failed: check the password") : NULL); g_free(c->nuova); c->nuova = NULL;
}
static void collegata(GObject *o, GAsyncResult *r, gpointer p)
{
    GError *e = NULL; GVariant *v = g_dbus_connection_call_finish(G_DBUS_CONNECTION(o), r, &e); if (g_error_matches(e, G_IO_ERROR, G_IO_ERROR_CANCELLED)) { g_error_free(e); return; }
    Con *c = p; if (e) { g_dbus_error_strip_remote_error(e); char *t = g_strdup_printf(T("Non riuscito: %s", "Failed: %s"), e->message); nota(c, t); g_free(t); g_error_free(e); } else { if (g_variant_is_of_type(v, G_VARIANT_TYPE("(oo)"))) { g_free(c->nuova); g_variant_get_child(v, 0, "o", &c->nuova); c->prova = 0; } else nota(c, NULL); g_variant_unref(v); } ricarica_rete(c);
}
static void collega(Con *c, const char *ap, const char *parola)
{
    GVariant *a = ogg(c->nm, ap), *s = prop(a, NM ".AccessPoint", "Ssid", "ay"); if (!s) { if (a) g_variant_unref(a); nota(c, T("Quella rete non si vede più", "That network is no longer in range")); return; }
    char *nota_c = parola ? NULL : conosciuta(c, s); guint chiavi = p_num(a, NM ".AccessPoint", "WpaFlags") | p_num(a, NM ".AccessPoint", "RsnFlags"), prot = chiavi | (p_num(a, NM ".AccessPoint", "Flags") & 1); g_free(c->chiede); c->chiede = NULL;
    if (nota_c) g_dbus_connection_call(c->sis, NM, NMP, NM, "ActivateConnection", g_variant_new("(ooo)", nota_c, c->disp, ap), NULL, 0, 30000, c->ferma, collegata, c);
    else if (prot && !parola) { if ((chiavi & 0x200) || !chiavi) { vetro_popup_chiudi(c->pop); lancia_se("exec nm-connection-editor"); } else { c->chiede = g_strdup(ap); } }      /* rete aziendale o WEP: serve la finestra completa */
    else {
        GVariantBuilder t; g_variant_builder_init(&t, G_VARIANT_TYPE("a{sa{sv}}"));
        if (parola) { GVariantBuilder k; g_variant_builder_init(&k, G_VARIANT_TYPE("a{sv}")); g_variant_builder_add(&k, "{sv}", "key-mgmt", g_variant_new_string(chiavi & 0x100 ? "wpa-psk" : "sae")); g_variant_builder_add(&k, "{sv}", "psk", g_variant_new_string(parola)); g_variant_builder_add(&t, "{sa{sv}}", "802-11-wireless-security", &k); }
        g_dbus_connection_call(c->sis, NM, NMP, NM, "AddAndActivateConnection", g_variant_new("(a{sa{sv}}oo)", &t, c->disp, ap), NULL, 0, 30000, c->ferma, collegata, c); nota(c, T("Mi collego…", "Connecting…"));
    }
    g_free(nota_c); g_variant_unref(s); g_variant_unref(a);
}
static void su_rete(GtkWidget *b, Con *c) { char *a = g_strdup(g_object_get_data(G_OBJECT(b), "ap")); collega(c, a, NULL); g_free(a); ricarica_rete(c); }
static void su_parola(GtkEntry *e, Con *c) { if (strlen(gtk_entry_get_text(e)) < 8) { nota(c, T("La parola chiave ha almeno 8 caratteri", "The password has at least 8 characters")); return; } char *a = g_strdup(c->chiede), *q = g_strdup(gtk_entry_get_text(e)); gtk_entry_set_text(e, ""); collega(c, a, q); memset(q, 0, strlen(q)); g_free(q); g_free(a); ricarica_rete(c); }
static GtkWidget *riga_scelta(const char *ic, const char *t, const char *s, gboolean si)
{
    GtkWidget *b = gtk_button_new(), *x = cassa(FALSE, 10); classe(b, "tasto-piano"); gtk_widget_set_can_focus(b, FALSE); metti_in(x, figura(ic, vetro_px(16)), FALSE); metti_in(x, scritta(t, si ? "forte" : NULL), TRUE); if (s) metti_in(x, scritta(s, "nota"), FALSE); if (si) metti_in(x, figura("object-select-symbolic", vetro_px(14)), FALSE); gtk_container_add(GTK_CONTAINER(b), x); return b;
}
static void campo_via(GtkWidget *l) { g_object_set_data(G_OBJECT(l), "campo", NULL); }
typedef struct { char *ap; GVariant *ssid; int f; gboolean prot, si; } Rete;
static int piu_forte(gconstpointer a, gconstpointer b) { const Rete *x = a, *y = b; return x->si != y->si ? y->si - x->si : y->f - x->f; }
static void rete_libera(gpointer p) { Rete *r = p; g_free(r->ap); g_variant_unref(r->ssid); g_free(r); }
static void elenca_reti(Con *c)
{
    GtkWidget *campo = c->chiede ? g_object_get_data(G_OBJECT(c->lista), "campo") : NULL; if (campo) return;      /* si sta scrivendo la parola chiave */
    svuota_cassa(c->lista); GVariant *d = ogg(c->nm, c->disp), *l = prop(d, NM ".Device.Wireless", "AccessPoints", "ao"), *o; char *ora = p_str(d, NM ".Device.Wireless", "ActiveAccessPoint", "o"); GVariantIter i; const char *p; GList *reti = NULL;
    if (l) { g_variant_iter_init(&i, l); while (g_variant_iter_next(&i, "&o", &p)) if ((o = ogg(c->nm, p))) {
        GVariant *s = prop(o, NM ".AccessPoint", "Ssid", "ay"); int f = forza(o); gboolean si = !g_strcmp0(p, ora); Rete *r = NULL; if (s && !g_variant_n_children(s)) { g_variant_unref(s); s = NULL; }
        for (GList *q = reti; q && s; q = q->next) if (g_variant_equal(((Rete *)q->data)->ssid, s)) r = q->data;      /* piu ripetitori, una riga sola: il piu forte */
        if (s && !r) { r = g_new0(Rete, 1); r->ssid = g_variant_ref(s); r->f = -1; reti = g_list_prepend(reti, r); }
        if (r && (si || (f > r->f && !r->si))) { g_free(r->ap); r->ap = g_strdup(p); r->f = f; r->si |= si; r->prot = p_num(o, NM ".AccessPoint", "Flags") & 1 || p_num(o, NM ".AccessPoint", "RsnFlags") || p_num(o, NM ".AccessPoint", "WpaFlags"); }
        if (s) g_variant_unref(s); g_variant_unref(o); } }
    reti = g_list_sort(reti, piu_forte); int n = 0;
    for (GList *q = reti; q && n < 12; q = q->next, n++) {
        Rete *r = q->data; char *t = ssid_testo(r->ssid); GtkWidget *b = riga_scelta(segnale_di(r->f), t, r->prot ? NULL : T("aperta", "open"), r->si); g_object_set_data_full(G_OBJECT(b), "ap", g_strdup(r->ap), g_free); g_signal_connect(b, "clicked", G_CALLBACK(su_rete), c); metti_in(c->lista, b, FALSE); g_free(t);
        if (!g_strcmp0(c->chiede, r->ap)) { GtkWidget *e = gtk_entry_new(); gtk_entry_set_visibility(GTK_ENTRY(e), FALSE); gtk_entry_set_input_purpose(GTK_ENTRY(e), GTK_INPUT_PURPOSE_PASSWORD); gtk_entry_set_placeholder_text(GTK_ENTRY(e), T("Parola chiave, poi Invio", "Password, then Enter")); g_signal_connect(e, "activate", G_CALLBACK(su_parola), c); metti_in(c->lista, e, FALSE); g_object_set_data(G_OBJECT(c->lista), "campo", e); g_signal_connect_swapped(e, "destroy", G_CALLBACK(campo_via), c->lista); }
    }
    if (!n) metti_in(c->lista, scritta(T("Cerco le reti…", "Looking for networks…"), "tenue"), FALSE);
    gtk_widget_show_all(c->lista); GtkWidget *e = g_object_get_data(G_OBJECT(c->lista), "campo"); if (c->chiede && e) gtk_widget_grab_focus(e);
    g_list_free_full(reti, rete_libera); g_free(ora); if (l) g_variant_unref(l); if (d) g_variant_unref(d);
}

/* ================= Bluetooth ================= */
#define BZ "org.bluez"
static void elenca_blu(Con *c);
static void mostra_blu(Con *c)
{
    GVariantIter i; const char *p; GVariant *o; g_free(c->adatt); c->adatt = NULL; gboolean si = FALSE; int n = 0; char *nome = NULL;
    if (c->blu) { g_variant_iter_init(&i, c->blu); while (g_variant_iter_loop(&i, "{&o@a{sa{sv}}}", &p, &o)) {
        GVariant *a = g_variant_lookup_value(o, BZ ".Adapter1", NULL); if (a) { if (!c->adatt) { c->adatt = g_strdup(p); si = p_si(o, BZ ".Adapter1", "Powered"); } g_variant_unref(a); }
        if (p_si(o, BZ ".Device1", "Connected")) { n++; g_free(nome); nome = p_str(o, BZ ".Device1", "Alias", "s"); } } }
    gtk_widget_set_visible(c->p_blu, c->adatt != NULL); char *t = n > 1 ? g_strdup_printf(T("%d dispositivi", "%d devices"), n) : g_strdup(!si ? T("Spento", "Off") : n && nome ? nome : T("Acceso", "On")); stato_piastra(c->p_blu, si, t, si ? "bluetooth-active-symbolic" : "bluetooth-disabled-symbolic", NULL); g_free(t); g_free(nome);
}
static void blu_fatto(GObject *o, GAsyncResult *r, gpointer p)
{
    GError *e = NULL; GVariant *v = g_dbus_connection_call_finish(G_DBUS_CONNECTION(o), r, &e); if (v) g_variant_unref(v); if (g_error_matches(e, G_IO_ERROR, G_IO_ERROR_CANCELLED)) { g_error_free(e); return; }
    if (e) nota(p, T("Il dispositivo non risponde: è acceso e vicino?", "The device is not responding: is it on and nearby?")); else nota(p, NULL); g_clear_error(&e);
}
static void blu_clic(GtkWidget *b, Con *c)
{
    (void)b; GVariant *a = ogg(c->blu, c->adatt); if (!a) return;
    g_dbus_connection_call(c->sis, BZ, c->adatt, PROP, "Set", g_variant_new("(ssv)", BZ ".Adapter1", "Powered", g_variant_new_boolean(!p_si(a, BZ ".Adapter1", "Powered"))), NULL, G_DBUS_CALL_FLAGS_NO_AUTO_START, 8000, c->ferma, blu_fatto, c); g_variant_unref(a);
}
static void su_blu(GtkWidget *b, Con *c)
{
    gboolean si = g_object_get_data(G_OBJECT(b), "si") != NULL; nota(c, si ? T("Scollego…", "Disconnecting…") : T("Collego…", "Connecting…")); g_dbus_connection_call(c->sis, BZ, g_object_get_data(G_OBJECT(b), "via"), BZ ".Device1", si ? "Disconnect" : "Connect", NULL, NULL, G_DBUS_CALL_FLAGS_NO_AUTO_START, 30000, c->ferma, blu_fatto, c);
}
static void elenca_blu(Con *c)
{
    GVariantIter i; const char *p; GVariant *o; int n = 0; svuota_cassa(c->lista);
    if (c->blu) { g_variant_iter_init(&i, c->blu); while (g_variant_iter_loop(&i, "{&o@a{sa{sv}}}", &p, &o)) if (p_si(o, BZ ".Device1", "Paired")) {
        char *t = p_str(o, BZ ".Device1", "Alias", "s"), *ic = p_str(o, BZ ".Device1", "Icon", "s"), *is = ic ? g_strconcat(ic, "-symbolic", NULL) : NULL; gboolean si = p_si(o, BZ ".Device1", "Connected"); GVariant *q = prop(o, BZ ".Battery1", "Percentage", "y"); char *s = q ? g_strdup_printf("%d%%", g_variant_get_byte(q)) : NULL; if (q) g_variant_unref(q);
        GtkWidget *b = riga_scelta(is && gtk_icon_theme_has_icon(gtk_icon_theme_get_default(), is) ? is : "bluetooth-active-symbolic", t ? t : "?", s, si); g_object_set_data_full(G_OBJECT(b), "via", g_strdup(p), g_free); if (si) g_object_set_data(G_OBJECT(b), "si", b); g_signal_connect(b, "clicked", G_CALLBACK(su_blu), c); metti_in(c->lista, b, FALSE); n++; g_free(t); g_free(ic); g_free(is); g_free(s); } }
    if (!n) metti_in(c->lista, scritta(T("Nessun dispositivo abbinato", "No paired devices"), "tenue"), FALSE);
    gtk_widget_show_all(c->lista);
}

/* ---------- lettura dei due servizi ---------- */
static gboolean premuta(GtkWidget *l) { gboolean r = FALSE; GList *f = gtk_container_get_children(GTK_CONTAINER(l)); for (GList *i = f; i; i = i->next) r |= (gtk_widget_get_state_flags(i->data) & GTK_STATE_FLAG_ACTIVE) != 0; g_list_free(f); return r; }
static void letto(GObject *o, GAsyncResult *r, gpointer p, gboolean blu)
{
    GError *e = NULL; GVariant *v = g_dbus_connection_call_finish(G_DBUS_CONNECTION(o), r, &e); if (g_error_matches(e, G_IO_ERROR, G_IO_ERROR_CANCELLED)) { g_error_free(e); return; }
    g_clear_error(&e); Con *c = p; GVariant **d = blu ? &c->blu : &c->nm, *n = v ? g_variant_get_child_value(v, 0) : NULL; if (v) g_variant_unref(v);
    if (c->pagina && premuta(c->lista)) { if (n) g_variant_unref(n); return; }      /* a clic a meta l'elenco non si rifa: si guarda al prossimo giro */
    gboolean uguale = *d && n && g_variant_equal(*d, n); if (*d) g_variant_unref(*d); *d = n; if (!blu) controlla_nuova(c); if (uguale) return;
    if (blu) mostra_blu(c); else mostra_rete(c);
    if (!g_strcmp0(c->pagina, blu ? "blu" : "rete")) { if (blu) elenca_blu(c); else elenca_reti(c); }
}
static void letto_nm(GObject *o, GAsyncResult *r, gpointer p) { letto(o, r, p, FALSE); }
static void letto_bz(GObject *o, GAsyncResult *r, gpointer p) { letto(o, r, p, TRUE); }
static void chiedi(Con *c, gboolean blu) { if (c->sis) g_dbus_connection_call(c->sis, blu ? BZ : NM, blu ? "/" : "/org/freedesktop", "org.freedesktop.DBus.ObjectManager", "GetManagedObjects", NULL, G_VARIANT_TYPE("(a{oa{sa{sv}}})"), G_DBUS_CALL_FLAGS_NO_AUTO_START, 3000, c->ferma, blu ? letto_bz : letto_nm, c); }
static void ricarica_rete(Con *c) { if (c->nm) { g_variant_unref(c->nm); c->nm = NULL; } chiedi(c, FALSE); }

/* ================= audio ================= */
static gboolean richiedi(gpointer b);
static void pactl(Con *c, const char *cmd, GAsyncReadyCallback f)
{
    GSubprocessLauncher *l = g_subprocess_launcher_new((f ? G_SUBPROCESS_FLAGS_STDOUT_PIPE : G_SUBPROCESS_FLAGS_STDOUT_SILENCE) | G_SUBPROCESS_FLAGS_STDERR_SILENCE); g_subprocess_launcher_setenv(l, "LC_ALL", "C.UTF-8", TRUE); GSubprocess *s = g_subprocess_launcher_spawn(l, NULL, "/bin/sh", "-c", cmd, NULL); g_object_unref(l);
    if (s && f) g_subprocess_communicate_utf8_async(s, NULL, c->ferma, f, c); if (s) g_object_unref(s);
}
static void chiedi_audio(Con *c);
static void su_uscita(GtkWidget *b, Con *c)
{
    char *q = g_shell_quote(g_object_get_data(G_OBJECT(b), "via")), *s = g_strdup_printf("pactl set-default-sink %s; for i in $(pactl list short sink-inputs | cut -f1); do pactl move-sink-input $i %s; done", q, q); pactl(c, s, NULL); g_free(q); g_free(s); g_timeout_add(200, (GSourceFunc)(void (*)(void))richiedi, g_object_ref(c->b));
}
static void elenca_uscite(Con *c)      /* "nome\ndescrizione" per ogni uscita */
{
    svuota_cassa(c->lista); for (guint i = 0; c->usc && i + 1 < c->usc->len; i += 2) { GtkWidget *b = riga_scelta(strstr(c->usc->pdata[i], "head") ? "audio-headphones-symbolic" : "audio-speakers-symbolic", c->usc->pdata[i+1], NULL, !g_strcmp0(c->usc->pdata[i], c->usc_ora)); g_object_set_data_full(G_OBJECT(b), "via", g_strdup(c->usc->pdata[i]), g_free); g_signal_connect(b, "clicked", G_CALLBACK(su_uscita), c); metti_in(c->lista, b, FALSE); }
    gtk_widget_show_all(c->lista);
}
static void letto_audio(GObject *o, GAsyncResult *r, gpointer p)
{
    char *s = NULL; GError *e = NULL; g_subprocess_communicate_utf8_finish(G_SUBPROCESS(o), r, &s, NULL, &e); if (g_error_matches(e, G_IO_ERROR, G_IO_ERROR_CANCELLED)) { g_error_free(e); return; } g_clear_error(&e);
    Con *c = p; char **v = g_strsplit(s ? s : "", "\n", -1), *def = g_strdup(g_strstrip(v[0] ? v[0] : (char[1]){ 0 })), *nome = NULL, *d = NULL; int n = 0, vol = -1; gboolean muto = FALSE; GPtrArray *u = g_ptr_array_new_with_free_func(g_free); c->interno = TRUE;
    for (int i = 1; v[0] && v[i]; i++) {
        char *t = g_strstrip(v[i]); if (g_str_has_prefix(t, "Name: ")) { g_free(nome); nome = g_strdup(t + 6); n++; } else if (g_str_has_prefix(t, "Description: ") && nome) { g_ptr_array_add(u, g_strdup(nome)); g_ptr_array_add(u, g_strdup(t + 13)); if (!strcmp(nome, def)) gtk_label_set_text(GTK_LABEL(c->usc_tit), t + 13); }
        else if (g_str_has_prefix(t, "Mute: ") && !g_strcmp0(nome, def)) muto = !strcmp(t + 6, "yes"); else if (g_str_has_prefix(t, "Volume: ") && !g_strcmp0(nome, def) && (d = strchr(t, '%'))) { while (d > t && g_ascii_isdigit(d[-1])) d--; vol = atoi(d); }
    }
    gboolean uguale = c->usc && c->usc->len == u->len && !g_strcmp0(c->usc_ora, def); for (guint i = 0; uguale && i < u->len; i++) uguale = !strcmp(u->pdata[i], c->usc->pdata[i]);
    if (c->usc) g_ptr_array_unref(c->usc); c->usc = u; g_free(c->usc_ora); c->usc_ora = g_strdup(def); if (!uguale && !g_strcmp0(c->pagina, "uscite")) elenca_uscite(c);
    gtk_widget_set_visible(c->uscite, n > 1); gtk_widget_set_visible(gtk_widget_get_parent(c->vol), vol >= 0); if (vol >= 0 && !(gtk_widget_get_state_flags(c->vol) & GTK_STATE_FLAG_ACTIVE)) gtk_range_set_value(GTK_RANGE(c->vol), vol);
    gtk_button_set_image(GTK_BUTTON(c->muto), figura(muto ? "audio-volume-muted-symbolic" : vol < 34 ? "audio-volume-low-symbolic" : vol < 67 ? "audio-volume-medium-symbolic" : "audio-volume-high-symbolic", vetro_px(18))); c->interno = FALSE; g_strfreev(v); g_free(def); g_free(nome); g_free(s);
}
#define PREDEF "{ pactl get-default-sink || pactl info | sed -n 's/^Default Sink: //p'; }"      /* la prima forma manca prima di PulseAudio 15 */
static void chiedi_audio(Con *c) { pactl(c, PREDEF "; pactl list sinks | grep -E '^\\s*(Name|Description|Mute|Volume): '", letto_audio); }
static gboolean richiedi(gpointer b) { Con *c = g_object_get_data(G_OBJECT(b), "con"); if (c && c->pop) chiedi_audio(c); g_object_unref(b); return G_SOURCE_REMOVE; }
static gboolean manda(gpointer p)      /* al massimo un valore ogni 40 ms, e l'ultimo sempre */
{
    Con *c = p; c->inv = 0; if (c->vuole < 0) return G_SOURCE_REMOVE;
    char *s = g_strdup_printf("exec pactl set-sink-volume @DEFAULT_SINK@ %d%%", c->vuole); pactl(c, s, NULL); g_free(s); c->vuole = -1; c->inv = g_timeout_add(40, manda, c); return G_SOURCE_REMOVE;
}
static void su_volume(GtkRange *r, Con *c) { if (c->interno) return; c->vuole = (int)gtk_range_get_value(r); if (!c->inv) manda(c); }
static void su_muto(GtkWidget *b, Con *c) { (void)b; pactl(c, "pactl set-sink-mute @DEFAULT_SINK@ toggle; " PREDEF "; pactl list sinks | grep -E '^\\s*(Name|Description|Mute|Volume): '", letto_audio); }

/* ================= luminosita ================= */
static const char *cart_luci(void) { const char *e = g_getenv("VETRO_LUCI"); return e ? e : "/sys/class/backlight"; }
static int leggi_num(const char *n, const char *f) { char *p = g_build_filename(cart_luci(), n, f, NULL), *t = NULL; int v = g_file_get_contents(p, &t, NULL, NULL) ? atoi(t) : -1; g_free(p); g_free(t); return v; }
static void cerca_luci(Con *c)
{
    GDir *d = g_dir_open(cart_luci(), 0, NULL); const char *n; g_free(c->retro); c->retro = NULL; if (!d) return;
    while ((n = g_dir_read_name(d))) { int m = leggi_num(n, "max_brightness"); if (m > 0 && (!c->retro || g_str_has_prefix(n, "intel") || g_str_has_prefix(n, "amdgpu"))) { g_free(c->retro); c->retro = g_strdup(n); c->retro_max = m; } }
    g_dir_close(d);
}
static void mostra_lum(Con *c) { gtk_widget_set_visible(c->riga_lum, c->retro != NULL); if (!c->retro || gtk_widget_get_state_flags(c->lum) & GTK_STATE_FLAG_ACTIVE) return; c->interno = TRUE; gtk_range_set_value(GTK_RANGE(c->lum), round(100. * leggi_num(c->retro, "brightness") / c->retro_max)); c->interno = FALSE; }
static void su_lum(GtkRange *r, Con *c) { if (!c->interno && c->retro) chiama(c->sis, "org.freedesktop.login1", "/org/freedesktop/login1/session/auto", "org.freedesktop.login1.Session", "SetBrightness", g_variant_new("(ssu)", "backlight", c->retro, (guint)MAX(1, c->retro_max * gtk_range_get_value(r) / 100))); }

static void passo_lum(GtkWidget *b, int d)
{
    Con *c = g_object_get_data(G_OBJECT(b), "con"); if (!c->retro) cerca_luci(c); if (!c->retro) return; static int voluta = -1; static gint64 quando; gint64 t = g_get_monotonic_time(); int ora = (int)round(100. * leggi_num(c->retro, "brightness") / c->retro_max);
    if (voluta < 0 || t - quando > 400000) voluta = ora; quando = t; int q = voluta < 10 || (voluta == 10 && d < 0) ? 2 : 5; voluta = CLAMP(voluta + d * q, 1, 100);      /* tasto tenuto premuto: si conta da dove si voleva arrivare */
    chiama(c->sis, "org.freedesktop.login1", "/org/freedesktop/login1/session/auto", "org.freedesktop.login1.Session", "SetBrightness", g_variant_new("(ssu)", "backlight", c->retro, (guint)MAX(1, c->retro_max * voluta / 100))); vetro_indicatore("display-brightness-symbolic", voluta, NULL);
}
static void lum_su(GtkWidget *b) { passo_lum(b, 1); }
static void lum_giu(GtkWidget *b) { passo_lum(b, -1); }

/* ================= foglio ================= */
static void mostra_stati(GtkWidget *b)
{
    Con *c = g_object_get_data(G_OBJECT(b), "con"); if (!c->pop) return;
    gboolean l = vetro_stato("luce", 0), z = vetro_stato("silenzio", 0); char t[40]; strcpy(t, T("Spenta", "Off"));
    if (l_modo && l_forzata < 0) { int da = l_da, a = l_a; if (l_modo == 1) sole(time(NULL), &a, &da); g_snprintf(t, sizeof t, l ? T("Fino alle %02d:%02d", "Until %02d:%02d") : T("Dalle %02d:%02d", "From %02d:%02d"), (l ? a : da) / 60, (l ? a : da) % 60); } else if (l) strcpy(t, T("Accesa", "On"));
    stato_piastra(c->p_luce, l, t, NULL, NULL); stato_piastra(c->p_zitto, z, z ? T("Avvisi in silenzio", "Notifications silenced") : T("Spento", "Off"), NULL, NULL);
}
static void vai(Con *c, const char *pag)
{
    g_free(c->pagina); c->pagina = g_strdup(pag); g_free(c->chiede); c->chiede = NULL; nota(c, NULL); svuota_cassa(c->lista);
    if (pag) { gboolean blu = !strcmp(pag, "blu"), usc = !strcmp(pag, "uscite"); gtk_label_set_text(GTK_LABEL(c->tit), blu ? "Bluetooth" : usc ? T("Uscita audio", "Audio output") : "Wi-Fi"); if (blu) elenca_blu(c); else if (usc) elenca_uscite(c); else { chiama(c->sis, NM, c->disp, NM ".Device.Wireless", "RequestScan", g_variant_new("(a{sv})", NULL)); elenca_reti(c); } }
    gtk_stack_set_visible_child_name(GTK_STACK(c->pila), pag ? "elenco" : "tutto");
}
static void apre_rete(GtkWidget *b, Con *c) { (void)b; vai(c, "rete"); }
static void apre_uscite(GtkWidget *b, Con *c) { (void)b; vai(c, "uscite"); }
static void apre_blu(GtkWidget *b, Con *c) { (void)b; vai(c, "blu"); }
static void indietro(GtkWidget *b, Con *c) { (void)b; vai(c, NULL); }
static void altre(GtkWidget *b, Con *c) { (void)b; const char *q = !g_strcmp0(c->pagina, "blu") ? "exec blueman-manager" : !g_strcmp0(c->pagina, "uscite") ? "exec pavucontrol" : "exec nm-connection-editor"; vetro_popup_chiudi(c->pop); lancia_se(q); }
static void su_luce(GtkWidget *b, Con *c) { (void)c; luce_alterna(b); }
static void su_zitto(GtkWidget *b, Con *c) { (void)b; (void)c; vetro_stato_scrivi("silenzio", !vetro_stato("silenzio", 0)); }
static void su_cattura(GtkWidget *b, Con *c) { (void)b; vetro_popup_chiudi(c->pop); lancia_compagno("vetro-cattura", ""); }
static void su_colore(GtkWidget *b, Con *c) { (void)b; vetro_popup_chiudi(c->pop); lancia_compagno("vetro-cattura", "colore"); }
static void su_impost(GtkWidget *b, Con *c) { (void)b; vetro_popup_chiudi(c->pop); lancia_compagno("vetro-pannello", "--preferenze"); }
static gboolean rileggi(gpointer p) { Con *c = p; chiedi(c, FALSE); chiedi(c, TRUE); chiedi_audio(c); mostra_lum(c); return G_SOURCE_CONTINUE; }
static void chiuso(Con *c) { if (c->giro) g_source_remove(c->giro); c->giro = 0; vai(c, NULL); }
static GtkWidget *cursore(Con *c, GCallback f) { GtkWidget *s = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0, 100, 1); gtk_scale_set_draw_value(GTK_SCALE(s), FALSE); gtk_widget_set_can_focus(s, FALSE); g_signal_connect(s, "value-changed", f, c); return s; }
static void costruisci(Con *c)
{
    c->pop = vetro_popup(c->c, c->b); c->pila = gtk_stack_new(); gtk_stack_set_vhomogeneous(GTK_STACK(c->pila), FALSE); gtk_widget_set_size_request(c->pila, vetro_px(356), -1); GtkWidget *v = cassa(TRUE, 10), *g = gtk_flow_box_new(), *y;
    gtk_flow_box_set_selection_mode(GTK_FLOW_BOX(g), GTK_SELECTION_NONE); gtk_flow_box_set_homogeneous(GTK_FLOW_BOX(g), TRUE); gtk_flow_box_set_min_children_per_line(GTK_FLOW_BOX(g), 2); gtk_flow_box_set_max_children_per_line(GTK_FLOW_BOX(g), 2); gtk_flow_box_set_row_spacing(GTK_FLOW_BOX(g), 8); gtk_flow_box_set_column_spacing(GTK_FLOW_BOX(g), 8);
    c->p_rete = piastra("network-wireless-symbolic", "Wi-Fi", TRUE, G_CALLBACK(rete_clic), G_CALLBACK(apre_rete), c); c->p_blu = piastra("bluetooth-active-symbolic", "Bluetooth", TRUE, G_CALLBACK(blu_clic), G_CALLBACK(apre_blu), c);
    c->p_luce = piastra("night-light-symbolic", T("Luce notturna", "Night light"), FALSE, G_CALLBACK(su_luce), NULL, c); c->p_zitto = piastra("notification-disabled-symbolic", T("Non disturbare", "Do not disturb"), FALSE, G_CALLBACK(su_zitto), NULL, c);
    GtkWidget *pi[] = { c->p_rete, c->p_blu, c->p_luce, c->p_zitto }; for (int i = 0; i < 4; i++) { GtkWidget *f = gtk_flow_box_child_new(); gtk_widget_set_can_focus(f, FALSE); g_object_set(f, "margin", 0, NULL); gtk_container_add(GTK_CONTAINER(f), pi[i]); gtk_container_add(GTK_CONTAINER(g), f); g_object_bind_property(pi[i], "visible", f, "visible", G_BINDING_DEFAULT); gtk_widget_show_all(pi[i]); gtk_widget_show(f); if (i < 2) { gtk_widget_hide(pi[i]); gtk_widget_set_no_show_all(f, TRUE); } }
    metti_in(v, g, FALSE); y = cassa(FALSE, 6); c->muto = gtk_button_new(); classe(c->muto, "tasto-piano"); gtk_widget_set_can_focus(c->muto, FALSE); gtk_button_set_always_show_image(GTK_BUTTON(c->muto), TRUE); gtk_widget_set_tooltip_text(c->muto, T("Muto", "Mute")); g_signal_connect(c->muto, "clicked", G_CALLBACK(su_muto), c); c->vol = cursore(c, G_CALLBACK(su_volume)); metti_in(y, c->muto, FALSE); metti_in(y, c->vol, TRUE); gtk_widget_show_all(y); gtk_widget_set_no_show_all(y, TRUE); gtk_widget_hide(y); metti_in(v, y, FALSE);
    c->uscite = gtk_button_new(); classe(c->uscite, "tasto-piano"); classe(c->uscite, "pieno"); gtk_widget_set_can_focus(c->uscite, FALSE); y = cassa(FALSE, 10); c->usc_tit = scritta("", NULL); gtk_label_set_max_width_chars(GTK_LABEL(c->usc_tit), 10); metti_in(y, figura("audio-speakers-symbolic", vetro_px(16)), FALSE); metti_in(y, c->usc_tit, TRUE); metti_in(y, figura("go-next-symbolic", vetro_px(16)), FALSE); gtk_container_add(GTK_CONTAINER(c->uscite), y);
    gtk_widget_set_tooltip_text(c->uscite, T("Uscita audio", "Audio output")); g_signal_connect(c->uscite, "clicked", G_CALLBACK(apre_uscite), c); gtk_widget_show_all(c->uscite); gtk_widget_set_no_show_all(c->uscite, TRUE); gtk_widget_hide(c->uscite); metti_in(v, c->uscite, FALSE);
    c->riga_lum = cassa(FALSE, 6); GtkWidget *il = figura("display-brightness-symbolic", vetro_px(18)); gtk_widget_set_margin_start(il, 9); gtk_widget_set_margin_end(il, 9); c->lum = cursore(c, G_CALLBACK(su_lum)); gtk_range_set_range(GTK_RANGE(c->lum), 1, 100); metti_in(c->riga_lum, il, FALSE); metti_in(c->riga_lum, c->lum, TRUE); gtk_widget_show_all(c->riga_lum); gtk_widget_set_no_show_all(c->riga_lum, TRUE); gtk_widget_hide(c->riga_lum); metti_in(v, c->riga_lum, FALSE);
    y = cassa(FALSE, 6); GtkWidget *t1 = tasto_piano("camera-photo-symbolic", T("Cattura", "Capture"), T("Cattura una parte dello schermo", "Capture part of the screen")), *t2 = tasto_piano("color-select-symbolic", T("Colore", "Color"), T("Prendi un colore dallo schermo", "Pick a color from the screen")), *t3 = tasto_piano("preferences-system-symbolic", NULL, T("Impostazioni Vetro", "Vetro settings")); g_signal_connect(t1, "clicked", G_CALLBACK(su_cattura), c); g_signal_connect(t2, "clicked", G_CALLBACK(su_colore), c); g_signal_connect(t3, "clicked", G_CALLBACK(su_impost), c);
    classe(t1, "pieno"); classe(t2, "pieno"); classe(t3, "pieno"); metti_in(y, t1, TRUE); metti_in(y, t2, TRUE); metti_in(y, t3, FALSE); metti_in(v, y, FALSE); gtk_stack_add_named(GTK_STACK(c->pila), v, "tutto");
    v = cassa(TRUE, 6); y = cassa(FALSE, 6); GtkWidget *in = tasto_piano("go-previous-symbolic", NULL, T("Indietro", "Back")), *al = tasto_piano(NULL, T("Altro…", "More…"), T("Tutte le impostazioni", "All settings")); g_signal_connect(in, "clicked", G_CALLBACK(indietro), c); g_signal_connect(al, "clicked", G_CALLBACK(altre), c); c->tit = scritta("", "titolo"); metti_in(y, in, FALSE); metti_in(y, c->tit, TRUE); metti_in(y, al, FALSE); metti_in(v, y, FALSE);
    c->lista = cassa(TRUE, 2); metti_in(v, c->lista, FALSE); c->nota = scritta("", "nota"); gtk_label_set_line_wrap(GTK_LABEL(c->nota), TRUE); gtk_widget_set_no_show_all(c->nota, TRUE); metti_in(v, c->nota, FALSE); gtk_stack_add_named(GTK_STACK(c->pila), v, "elenco");
    gtk_container_add(GTK_CONTAINER(c->pop), c->pila); g_signal_connect_swapped(c->pop, "hide", G_CALLBACK(chiuso), c); cerca_luci(c); mostra_stati(c->b);
}
static void apri(GtkWidget *b)
{
    Con *c = g_object_get_data(G_OBJECT(b), "con"); if (!c->pop) costruisci(c);
    if (!gtk_widget_get_visible(c->pop)) { mostra_stati(b); rileggi(c); if (c->giro) g_source_remove(c->giro); c->giro = g_timeout_add(1500, rileggi, c); }
    vetro_popup_alterna(c->pop);
}
static gboolean anticipa(gpointer p) { Con *c = p; c->giro = 0; if (!c->pop) { costruisci(c); chiedi(c, FALSE); chiedi(c, TRUE); chiedi_audio(c); mostra_lum(c); } return G_SOURCE_REMOVE; }      /* una volta, a riposo: cosi il primo clic trova tutto pronto */
static void via(GtkWidget *w, Con *c)
{
    (void)w; g_cancellable_cancel(c->ferma); if (c->giro) g_source_remove(c->giro); c->giro = 0; if (c->inv) g_source_remove(c->inv); c->inv = 0; if (c->pop) g_signal_handlers_disconnect_by_data(c->pop, c); c->pop = NULL;
    if (!--copie) { if (l_timer) g_source_remove(l_timer); l_timer = 0; l_spegni = g_timeout_add_seconds(3, luce_via, NULL); }
}
static void libera(gpointer p) { Con *c = p; g_object_unref(c->ferma); g_clear_object(&c->sis); if (c->nm) g_variant_unref(c->nm); if (c->blu) g_variant_unref(c->blu); g_free(c->nuova); g_free(c->adatt); g_free(c->disp); g_free(c->pagina); g_free(c->chiede); g_free(c->retro); g_free(c->usc_ora); if (c->usc) g_ptr_array_unref(c->usc); g_free(c); }
static gboolean cursori(GtkWidget *w, cairo_t *c, gpointer x)      /* tre cursori, uno spostato rispetto all'altro */
{
    (void)x; double l = gtk_widget_get_allocated_width(w), u = l / 16; GdkRGBA k; GtkStyleContext *s = gtk_widget_get_style_context(w); gtk_style_context_get_color(s, gtk_style_context_get_state(s), &k); gdk_cairo_set_source_rgba(c, &k);
    static const double y[] = { 3.2, 8, 12.8 }, p[] = { 10.5, 5, 11 }; cairo_set_line_width(c, 1.5 * u); cairo_set_line_cap(c, CAIRO_LINE_CAP_ROUND);
    for (int i = 0; i < 3; i++) { cairo_move_to(c, 1.5 * u, y[i] * u); cairo_line_to(c, (p[i] - 2.4) * u, y[i] * u); cairo_move_to(c, (p[i] + 2.4) * u, y[i] * u); cairo_line_to(c, 14.5 * u, y[i] * u); cairo_stroke(c); cairo_arc(c, p[i] * u, y[i] * u, 1.9 * u, 0, 2 * G_PI); cairo_stroke(c); }
    return FALSE;
}
GtkWidget *vetro_crea(VetroContesto *x)
{
    Con *c = g_new0(Con, 1); char *i = vetro_testo(x, "icona", ""), *m = vetro_testo(x, "luce", "a mano"), *d = vetro_testo(x, "luce_da", "21:00"), *a = vetro_testo(x, "luce_a", "07:00"); c->c = x; c->b = vetro_pulsante(*i ? i : NULL, x->icona, T("Controlli rapidi", "Quick settings")); if (!*i) { GtkWidget *q = gtk_drawing_area_new(); gtk_widget_set_size_request(q, x->icona, x->icona); gtk_widget_set_valign(q, GTK_ALIGN_CENTER); gtk_widget_set_halign(q, GTK_ALIGN_CENTER); g_signal_connect(q, "draw", G_CALLBACK(cursori), NULL); gtk_container_add(GTK_CONTAINER(c->b), q); } c->ferma = g_cancellable_new(); c->sis = g_bus_get_sync(G_BUS_TYPE_SYSTEM, NULL, NULL); if (c->sis) g_dbus_connection_set_exit_on_close(c->sis, FALSE);      /* se il bus cade il pannello resta */
    int modo = !strcmp(m, "tramonto") ? 1 : !strcmp(m, "orario") ? 2 : 0, da = minuti(d, 21 * 60), al = minuti(a, 7 * 60); if (modo != l_modo || da != l_da || al != l_a) { l_forzata = -1; l_fase = -1; } l_modo = modo; l_da = da; l_a = al; l_calore = CLAMP(vetro_numero(x, "calore", 3800), 1500, 6400);
    copie++; if (l_spegni) { g_source_remove(l_spegni); l_spegni = 0; } g_object_set_data_full(G_OBJECT(c->b), "con", c, libera);
    g_signal_connect(c->b, "clicked", G_CALLBACK(apri), NULL); g_signal_connect(c->b, "destroy", G_CALLBACK(via), c); vetro_azione("controlli", c->b, apri); vetro_azione("luce-notturna", c->b, luce_alterna); vetro_azione("luminosita-su", c->b, lum_su); vetro_azione("luminosita-giu", c->b, lum_giu); vetro_su_stato(c->b, mostra_stati);
    if (l_ora > 0) applica_luce(l_ora); rivaluta(); c->giro = g_timeout_add_full(G_PRIORITY_LOW, 2500, anticipa, c, NULL); g_free(i); g_free(m); g_free(d); g_free(a); return c->b;
}
