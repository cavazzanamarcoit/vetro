/* SPDX-License-Identifier: GPL-3.0-only */
/* Temperatura di processore e scheda grafica. Il processore e le schede AMD, Intel e nouveau si
 * leggono dal kernel (/sys/class/hwmon), le NVIDIA dalla libreria del loro driver, caricata solo se
 * c'e. Si legge in un altro thread: una scheda lenta a rispondere non ferma il pannello. Una scheda
 * spenta per risparmiare energia (portatili) non viene svegliata. */
#include "vetro-lingua.h"
#include "vetro-utili.h"
#include <dlfcn.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
G_MODULE_EXPORT const char vetro_nome[] = D("Temperature", "Temperatures");
G_MODULE_EXPORT const char vetro_opzioni[] =
    D("mostra|entrambi/processore/grafica|entrambi|Mostra\n"
    "nomi|si-no|si|Scrivi CPU e GPU accanto ai gradi\n"
    "gradi|celsius/fahrenheit|celsius|Gradi\n"
    "ogni|scala 1 30 1|3|Aggiorna ogni (secondi)\n"
    "caldo|scala 50 100 5|75|Diventa arancione da (°C)\n"
    "rovente|scala 60 110 5|88|Diventa rosso da (°C)", "mostra|entrambi/processore/grafica|entrambi|Show\n"
        "nomi|si-no|si|Write CPU and GPU next to the degrees\n"
        "gradi|celsius/fahrenheit|celsius|Degrees\n"
        "ogni|scala 1 30 1|3|Update every (seconds)\n"
        "caldo|scala 50 100 5|75|Turns orange from (°C)\n"
        "rovente|scala 60 110 5|88|Turns red from (°C)");

#define MAX_GPU 8
#define FREDDA -1000.                   /* nessun valore */
#define SPENTA -2000.                   /* scheda a riposo */
typedef struct { char nome[80]; double t; int grado; } Scheda;     /* grado: fra due schede conta quella piu importante */
typedef struct { double cpu; int n; Scheda g[MAX_GPU]; gboolean lenta; } Letto;
typedef struct { GtkWidget *b, *c[2], *l[2]; guint t; int ogni, caldo, rovente; gboolean mostra[2], fahr, nomi, corre; gint64 riposo; } Temp;

/* ---------- lettura, nel thread ---------- */
static const char *radice(void) { const char *r = g_getenv("VETRO_SYS"); return r ? r : "/sys"; }      /* per le prove */
static char *testo_di(const char *cart, const char *nome)
{
    char *f = g_build_filename(cart, nome, NULL), *t = NULL; if (g_file_get_contents(f, &t, NULL, NULL)) g_strstrip(t); g_free(f); return t;
}
static double gradi_di(const char *cart, const char *nome)      /* millesimi di grado; un valore assurdo e un sensore non collegato */
{
    char *t = testo_di(cart, nome), *e; if (!t) return FREDDA; double v = g_ascii_strtod(t, &e) / 1000; if (e == t || v <= 0 || v > 150) v = FREDDA; g_free(t); return v;
}
static gboolean dorme(const char *pci) { char *t = testo_di(pci, "power/runtime_status"); gboolean r = !g_strcmp0(t, "suspended"); g_free(t); return r; }
static gboolean uno_di(const char *n, const char *const *v) { return n && g_strv_contains(v, n); }

static double cpu_da(const char *cart)      /* l'intero processore, se il sensore lo dice; altrimenti il nucleo piu caldo */
{
    static const char *const TUTTO[] = { "Tdie", "Package id 0", "Tctl", "CPU", NULL }; double max = FREDDA, scelto = FREDDA; int posto = 99;
    for (int i = 1; i <= 64; i++) {
        char n[32]; g_snprintf(n, sizeof n, "temp%d_input", i); double v = gradi_di(cart, n); if (v == FREDDA) continue; max = MAX(max, v);
        g_snprintf(n, sizeof n, "temp%d_label", i); char *l = testo_di(cart, n); for (int k = 0; l && TUTTO[k]; k++) if (k < posto && !strcmp(l, TUTTO[k])) { posto = k; scelto = v; } g_free(l);
    }
    return scelto != FREDDA ? scelto : max;
}
static void aggiungi(Letto *r, const char *nome, double t, int grado) { if (r->n < MAX_GPU) { Scheda *s = &r->g[r->n++]; g_strlcpy(s->nome, nome, sizeof s->nome); s->t = t; s->grado = grado; } }

/* NVIDIA: solo le funzioni che servono, senza bisogno dei suoi file per compilare */
typedef struct { char id[32]; unsigned dominio, bus, disp, pci, sub; char lungo[32]; } NvPci;
static struct { void *h; gboolean cercata, attiva; int (*su)(void), (*giu)(void), (*quante)(unsigned *), (*quale)(unsigned, void **), (*nome)(void *, char *, unsigned), (*gradi)(void *, int, unsigned *); } nv;
static void nvidia(Letto *r)
{
    char *p = g_build_filename(radice(), "bus/pci/drivers/nvidia", NULL); GDir *d = g_dir_open(p, 0, NULL); const char *n; int schede = 0, sveglie = 0; gboolean riposa = FALSE;
    while (d && (n = g_dir_read_name(d))) if (strchr(n, ':')) { char *q = g_build_filename(p, n, NULL), *c = testo_di(q, "power/control"); schede++; sveglie += !dorme(q); riposa |= !g_strcmp0(c, "auto"); g_free(c); g_free(q); }
    if (d) g_dir_close(d);
    g_free(p); if (!schede) return;
    if (!sveglie) { aggiungi(r, "NVIDIA", SPENTA, 3); return; }
    if (!nv.cercata) {
        nv.cercata = TRUE; nv.h = dlopen("libnvidia-ml.so.1", RTLD_LAZY | RTLD_LOCAL);
#define PRENDI(c, s) if (nv.h && !(*(void **)&nv.c = dlsym(nv.h, s))) { dlclose(nv.h); nv.h = NULL; }
        PRENDI(su, "nvmlInit_v2") PRENDI(giu, "nvmlShutdown") PRENDI(quante, "nvmlDeviceGetCount_v2") PRENDI(quale, "nvmlDeviceGetHandleByIndex_v2") PRENDI(nome, "nvmlDeviceGetName") PRENDI(gradi, "nvmlDeviceGetTemperature")
    }
    if (!nv.h || (!nv.attiva && nv.su())) return;
    nv.attiva = TRUE; unsigned q = 0; if (nv.quante(&q)) q = 0;
    int buone = 0; for (unsigned i = 0; i < q && i < MAX_GPU; i++) { void *s; unsigned t; char nm[96] = "NVIDIA"; if (nv.quale(i, &s) || nv.gradi(s, 0, &t)) continue; nv.nome(s, nm, sizeof nm); buone++; aggiungi(r, nm, t, 3); }
    if (riposa || !buone) { nv.giu(); nv.attiva = FALSE; }      /* tenendola aperta non potrebbe spegnersi; e se il driver e stato aggiornato si riparte da capo */
    r->lenta |= riposa;
}
static void leggi(GTask *k, gpointer o, gpointer x, GCancellable *stop)
{
    (void)o; (void)x; (void)stop; Letto *r = g_new0(Letto, 1); r->cpu = FREDDA; int posto = 99;
    static const char *const CPU[] = { "coretemp", "k10temp", "zenpower", "fam15h_power", "cpu_thermal", "cputemp", "via_cputemp", NULL }, *const GPU[] = { "amdgpu", "radeon", "nouveau", "xe", "i915", NULL };
    static GMutex uno; g_mutex_lock(&uno);      /* due copie del plugin non toccano insieme la libreria NVIDIA */
    char *b = g_build_filename(radice(), "class/hwmon", NULL); GDir *d = g_dir_open(b, 0, NULL); const char *n;
    while (d && (n = g_dir_read_name(d))) {
        char *c = g_build_filename(b, n, NULL), *nome = testo_di(c, "name");
        if (uno_di(nome, CPU)) { double v = cpu_da(c); r->cpu = MAX(r->cpu, v); if (v != FREDDA) posto = 0; }      /* due processori: il piu caldo */
        else if (uno_di(nome, GPU)) {
            char *p = g_build_filename(c, "device", NULL); gboolean amd = !strcmp(nome, "amdgpu") || !strcmp(nome, "radeon"); const char *marca = amd ? "AMD" : *nome == 'n' ? "NVIDIA" : "Intel";
            if (dorme(p)) aggiungi(r, marca, SPENTA, 1);
            else { double v = FREDDA; for (int i = 1; i <= 3 && v == FREDDA; i++) { char q[24]; g_snprintf(q, sizeof q, "temp%d_input", i); v = gradi_di(c, q); }
                char *m = testo_di(p, "mem_info_vram_total"); double giga = m ? g_ascii_strtod(m, NULL) / 1073741824. : 0; g_free(m); if (v != FREDDA) aggiungi(r, marca, v, !amd || giga > 2.5 ? 2 : 1); }      /* la grafica dentro il processore ha poca memoria sua */
            g_free(p);
        }
        g_free(nome); g_free(c);
    }
    if (d) g_dir_close(d);
    g_free(b);
    if (posto) {      /* macchine senza quei sensori: le zone termiche del kernel */
        static const char *const Z[] = { "x86_pkg_temp", "cpu-thermal", "cpu_thermal", "TCPU", "acpitz" }; b = g_build_filename(radice(), "class/thermal", NULL); d = g_dir_open(b, 0, NULL);
        while (d && (n = g_dir_read_name(d))) { if (!g_str_has_prefix(n, "thermal_zone")) continue; char *c = g_build_filename(b, n, NULL), *t = testo_di(c, "type"); double v = gradi_di(c, "temp"); for (int i = 0; t && i < (int)G_N_ELEMENTS(Z); i++) if (v != FREDDA && i < posto && !strcmp(t, Z[i])) { posto = i; r->cpu = v; } g_free(t); g_free(c); }
        if (d) g_dir_close(d);
        g_free(b);
    }
    nvidia(r); g_mutex_unlock(&uno); g_task_return_pointer(k, r, g_free);
}

/* ---------- pannello ---------- */
static char *scrivi(Temp *s, double t) { return t == SPENTA ? g_strdup("–") : g_strdup_printf("%d°", (int)lround(s->fahr ? t * 1.8 + 32 : t)); }
static void metti(Temp *s, int i, double t)
{
    gboolean c = s->mostra[i] && t != FREDDA; gtk_widget_set_visible(s->c[i], c); if (!c) return;
    char *v = scrivi(s, t); if (strcmp(v, gtk_label_get_text(GTK_LABEL(s->l[i])))) gtk_label_set_text(GTK_LABEL(s->l[i]), v);
    g_free(v); classe_se(s->l[i], "caldo", t >= s->caldo && t < s->rovente); classe_se(s->l[i], "rovente", t >= s->rovente);
}
static void letto(GObject *b, GAsyncResult *k, gpointer x)
{
    (void)x; Letto *r = g_task_propagate_pointer(G_TASK(k), NULL); Temp *s = g_object_get_data(b, "temp"); if (!r || !s) { g_free(r); return; }      /* il pannello si e ricaricato nel frattempo */
    s->corre = FALSE; if (r->lenta) s->riposo = g_get_monotonic_time() + 20 * G_USEC_PER_SEC;
    const Scheda *g = NULL; for (int i = 0; i < r->n; i++) if (!g || r->g[i].grado > g->grado || (r->g[i].grado == g->grado && r->g[i].t > g->t)) g = &r->g[i];
    metti(s, 0, r->cpu); metti(s, 1, g ? g->t : FREDDA); gtk_widget_set_visible(s->b, gtk_widget_get_visible(s->c[0]) || gtk_widget_get_visible(s->c[1]));      /* nessun sensore (macchine virtuali): sparisce */
    GString *t = g_string_new(NULL); if (r->cpu != FREDDA) { char *v = scrivi(s, r->cpu); g_string_append_printf(t, T("Processore: %s", "CPU: %s"), v); g_free(v); }
    for (int i = 0; i < r->n; i++) { char *v = scrivi(s, r->g[i].t); g_string_append_printf(t, "%s%s: %s", t->len ? "\n" : "", r->g[i].nome, r->g[i].t == SPENTA ? T("a riposo", "asleep") : v); g_free(v); }
    char *p = gtk_widget_get_tooltip_text(s->b); if (g_strcmp0(p, t->str)) gtk_widget_set_tooltip_text(s->b, t->str);
    g_free(p); g_string_free(t, TRUE); g_free(r);
}
static gboolean giro(gpointer q)
{
    Temp *s = q; if (s->corre || g_get_monotonic_time() < s->riposo) return G_SOURCE_CONTINUE;      /* la lettura di prima non e finita, oppure la scheda deve potersi addormentare */
    s->corre = TRUE; GTask *k = g_task_new(s->b, NULL, letto, NULL); g_task_run_in_thread(k, leggi); g_object_unref(k); return G_SOURCE_CONTINUE;
}
static void apri(GtkWidget *b, gpointer x) { (void)b; (void)x; vetro_lancia("command -v xfce4-taskmanager >/dev/null && exec xfce4-taskmanager"); }
static void via(GtkWidget *b, Temp *s) { g_source_remove(s->t); g_object_set_data(G_OBJECT(b), "temp", NULL); g_free(s); }
GtkWidget *vetro_crea(VetroContesto *c)
{
    Temp *s = g_new0(Temp, 1); char *m = vetro_testo(c, "mostra", "entrambi"), *g = vetro_testo(c, "gradi", "celsius"); s->mostra[0] = strcmp(m, "grafica"); s->mostra[1] = strcmp(m, "processore"); s->fahr = !strcmp(g, "fahrenheit"); g_free(m); g_free(g);
    s->nomi = vetro_si(c, "nomi", TRUE); s->ogni = CLAMP(vetro_numero(c, "ogni", 3), 1, 3600); s->caldo = vetro_numero(c, "caldo", 75); s->rovente = vetro_numero(c, "rovente", 88);
    s->b = vetro_pulsante(NULL, 0, NULL); GtkWidget *x = cassa(c->verticale, c->verticale ? 4 : 10); gtk_container_add(GTK_CONTAINER(s->b), x);
    for (int i = 0; i < 2; i++) {
        s->c[i] = cassa(c->verticale, c->verticale ? 0 : 5); if (s->nomi) { GtkWidget *n = gtk_label_new(i ? "GPU" : "CPU"); classe(n, "sigla"); metti_in(s->c[i], n, FALSE); }
        s->l[i] = gtk_label_new(NULL); if (!c->verticale) gtk_label_set_width_chars(GTK_LABEL(s->l[i]), 3); metti_in(s->c[i], s->l[i], FALSE); metti_in(x, s->c[i], FALSE); gtk_widget_show_all(s->c[i]); gtk_widget_set_no_show_all(s->c[i], TRUE); gtk_widget_hide(s->c[i]);
    }
    gtk_widget_show(x); gtk_widget_set_no_show_all(s->b, TRUE); g_object_set_data(G_OBJECT(s->b), "temp", s);
    giro(s); s->t = g_timeout_add_seconds(s->ogni, giro, s); g_signal_connect(s->b, "clicked", G_CALLBACK(apri), NULL); g_signal_connect(s->b, "destroy", G_CALLBACK(via), s);
    return s->b;
}
