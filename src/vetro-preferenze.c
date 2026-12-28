/* SPDX-License-Identifier: GPL-3.0-only */
/* Finestra "Personalizza": scrive i file .ini, che i programmi rileggono da soli.
 * I plugin compaiono con le opzioni che dichiarano in vetro_opzioni. */
#include "vetro-lingua.h"
#include "vetro-interno.h"
#include "vetro-azioni.h"
#include <gdk/gdkx.h>
#include <gio/gdesktopappinfo.h>
#include <gio/gio.h>
#include <libwnck/libwnck.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

typedef struct { GKeyFile *kf; char *file, *nostro; } Doc;      /* nostro: il testo come lo abbiamo letto o scritto l'ultima volta */
typedef struct { Doc *doc; char *gruppo, *chiave; } Campo;
typedef struct { char *barra, *chiave; GtkWidget *box; } Zona;

static Doc pan, sfo, fin, reg, amb;
static const char *cart_plugin;
static GtkWidget *finestra, *schede;
static GList *zone;
static GtkWidget *trascinato;
static guint salva_id;

static const char OP_BARRA[] =
    D("posizione|basso/alto/sinistra/destra|basso|Posizione\n"
    "allineamento|centro/inizio/fine|centro|Allineamento (se non piena)\n"
    "larghezza_piena|si-no|si|Occupa tutto il lato\n"
    "nascondi|si-no|no|Nascondi quando non serve\n"
    "spessore|numero|38|Spessore\n"
    "margine|numero|8|Distanza dal bordo\n"
    "spazio|numero|8|Spazio fra i pezzi\n"
    "monitor|numero|-1|Monitor (-1 = principale)", "posizione|basso/alto/sinistra/destra|basso|Position\n"
        "allineamento|centro/inizio/fine|centro|Alignment (when not full width)\n"
        "larghezza_piena|si-no|si|Fill the whole side\n"
        "nascondi|si-no|no|Hide when not needed\n"
        "spessore|numero|38|Thickness\n"
        "margine|numero|8|Distance from the edge\n"
        "spazio|numero|8|Space between the pieces\n"
        "monitor|numero|-1|Monitor (-1 = primary)");
static const char OP_COLORE[] =
    D("tema|scuro/chiaro/automatico|scuro|Versione (automatico: chiara di giorno, scura dal tramonto)\n"
    "accento|sfondo/neutro/scelto|sfondo|Colore d'accento: preso dallo sfondo, neutro o scelto qui sotto\n"
    "colore_accento|colore|#a99fe6|Colore scelto\n"
    "gnome|si-no|si|Anche nei programmi GNOME recenti (alla prossima apertura)\n"
    "indicatore|si-no|si|Indicatore a schermo quando cambi volume, luminosità o ambiente", "tema|scuro/chiaro/automatico|scuro|Version (automatic: light by day, dark from sunset)\n"
        "accento|sfondo/neutro/scelto|sfondo|Accent color: from the wallpaper, neutral, or chosen below\n"
        "colore_accento|colore|#a99fe6|Chosen color\n"
        "gnome|si-no|si|Also in recent GNOME programs (next time they open)\n"
        "indicatore|si-no|si|On-screen indicator when you change volume, brightness or environment");
static const char OP_ASPETTO[] =
    D("ingrandimento|scala 0 250 5|0|Grandezza di testo, icone e pannello, in % (0 = adatta allo schermo)\n"
    "opacita|scala 0 100 5|65|Opacità del vetro (%)\n"
    "raggio|scala 0 40 1|16|Arrotondamento\n"
    "colore|colore|#24252b|Colore di fondo\n"
    "testo|colore|#f5f4f2|Colore del testo\n"
    "ritardo|scala 0 300 10|0|Tempo di risposta a clic e cursore, in millesimi di secondo (0 = istantaneo)", "ingrandimento|scala 0 250 5|0|Size of text, icons and panel, in % (0 = fit the screen)\n"
        "opacita|scala 0 100 5|65|Glass opacity (%)\n"
        "raggio|scala 0 40 1|16|Rounding\n"
        "colore|colore|#24252b|Background color\n"
        "testo|colore|#f5f4f2|Text color\n"
        "ritardo|scala 0 300 10|0|Response time to clicks and hover, in milliseconds (0 = instant)");
static const char OP_MOTO[] =
    D("fps|scala 10 60 5|60|Fluidità (fotogrammi al secondo)\n"
    "velocita|scala 0.2 3 0.1|1.0|Velocità\n"
    "ferma|si-no|no|Immagine ferma, senza animazione\n"
    "copertura|scala 20 101 1|88|In pausa quando le finestre coprono oltre (%)", "fps|scala 10 60 5|60|Smoothness (frames per second)\nvelocita|scala 0.2 3 0.1|1.0|Speed\nferma|si-no|no|Still image, no animation\ncopertura|scala 20 101 1|88|Pause when windows cover more than (%)");
static const char OP_COLORI[] =
    D("intensita|scala 0.2 2 0.1|1.0|Intensità\n"
    "fondo|colore|#0f1013|Colore di fondo\n"
    "colore1|colore|#2b2a35|Alone 1\n"
    "colore2|colore|#1f2730|Alone 2\n"
    "colore3|colore|#26232f|Alone 3\n"
    "colore4|colore|#1b2429|Alone 4\n"
    "colore5|colore|#514b72|Luce 1\n"
    "colore6|colore|#33596a|Luce 2", "intensita|scala 0.2 2 0.1|1.0|Intensity\n"
        "fondo|colore|#0f1013|Background color\n"
        "colore1|colore|#2b2a35|Glow 1\n"
        "colore2|colore|#1f2730|Glow 2\n"
        "colore3|colore|#26232f|Glow 3\n"
        "colore4|colore|#1b2429|Glow 4\n"
        "colore5|colore|#514b72|Light 1\n"
        "colore6|colore|#33596a|Light 2");
static const char OP_FINESTRE[] =
    D("gap|scala 0 40 1|8|Spazio fra le finestre\n"
    "margine|scala 0 40 1|8|Spazio dal bordo, per le finestre affiancate\n"
    "raggio|scala 0 40 1|12|Arrotondamento degli angoli (0 = squadrati)\n"
    "aggancio|si-no|si|Trascinando ai bordi si aggancia, con anteprima\n"
    "vicine|si-no|si|Ridimensionando una finestra affiancata, le vicine si adattano\n"
    "tasti_misura|si-no|no|Ctrl + Alt con + e − del tastierino: allarga e stringi la finestra\n"
    "mai_chiudere|si-no|no|Ctrl + Alt + Backspace non chiude più la sessione\n"
    "evidenzia|sempre/lampo/mai|sempre|Contorno sulla finestra attiva (lampo: solo quando cambia)\n"
    "evidenzia_spessore|scala 1 6 1|2|Spessore del contorno", "gap|scala 0 40 1|8|Gap between windows\n"
        "margine|scala 0 40 1|8|Gap from the edge, for tiled windows\n"
        "raggio|scala 0 40 1|12|Corner rounding (0 = square)\n"
        "aggancio|si-no|si|Snap when dragging to the edges, with a preview\n"
        "vicine|si-no|si|When resizing a tiled window, its neighbors adapt\n"
        "tasti_misura|si-no|no|Ctrl + Alt with numpad + and −: widen and narrow the window\n"
        "mai_chiudere|si-no|no|Ctrl + Alt + Backspace no longer ends the session\n"
        "evidenzia|sempre/lampo/mai|sempre|Outline on the active window (flash: only when it changes)\n"
        "evidenzia_spessore|scala 1 6 1|2|Outline thickness");
#define SCELTE_AZIONE "nessuna/panoramica/scrivania/menu/spazio-prima/spazio-dopo/ambienti/controlli/notifiche/appunti/calendario/blocca"
#define ANGOLI(a, b, c, d, e) "angolo_alto_sinistra|" SCELTE_AZIONE "|nessuna|" a "\nangolo_alto_destra|" SCELTE_AZIONE "|nessuna|" b "\nangolo_basso_sinistra|" SCELTE_AZIONE "|nessuna|" c \
    "\nangolo_basso_destra|" SCELTE_AZIONE "|nessuna|" d "\nangoli_attesa|scala 0 1000 50|0|" e
static const char OP_ANGOLI[] = D(ANGOLI("In alto a sinistra", "In alto a destra", "In basso a sinistra", "In basso a destra", "Attesa prima di agire, in millesimi di secondo"),
    ANGOLI("Top left", "Top right", "Bottom left", "Bottom right", "Delay before acting, in milliseconds"));
#define GESTI(a, b, c, d) "gesti|si-no|si|" a "\ndita|scala 3 4 1|3|" b "\ngesto_su|" SCELTE_AZIONE "|panoramica|" c "\ngesto_giu|" SCELTE_AZIONE "|scrivania|" d
static const char OP_GESTI[] = D(GESTI("Gesti sul touchpad", "Quante dita", "Verso l'alto", "Verso il basso"), GESTI("Touchpad gestures", "Number of fingers", "Swipe up", "Swipe down"));
#define NC "non cambiare"
#define AMBIENTE(pos, lar, nas, nti, spa, sfo, tem, acc, pro, sil, luc, ang, dis) \
    "posizione|" NC "/basso/alto/sinistra/destra|" NC "|" pos "\nlarghezza_piena|" NC "/si/no|" NC "|" lar "\nnascondi|" NC "/si/no|" NC "|" nas "\nnascosti|testo||" nti \
    "\nspazi|" NC "/1/2/3/4/5/6/7/8/9/10|" NC "|" spa "\nsfondo|%s|" NC "|" sfo "\ntema|" NC "/scuro/chiaro/automatico|" NC "|" tem "\naccento|" NC "/sfondo/neutro/scelto|" NC "|" acc \
    "\nprofilo|" NC "/normale/batteria/gioco/presentazione|" NC "|" pro "\nsilenzio|" NC "/si/no|" NC "|" sil "\nluce|" NC "/si/no|" NC "|" luc "\nangoli|" NC "/no|" NC "|" ang "\ndisposizione|" NC "/1/2/3/4|" NC "|" dis
#define OP_AMBIENTE T(AMBIENTE("Posizione del pannello", "Il pannello occupa tutto il lato", "Il pannello si nasconde quando non serve", "Elementi da togliere dal pannello (per esempio: meteo, musica)", "Numero di spazi di lavoro", "Sfondo", \
        "Versione dei colori", "Colore d'accento", "Profilo", "Non disturbare", "Luce notturna", "Angoli attivi e gesti", "Apri una disposizione di finestre salvata"), \
    AMBIENTE("Panel position", "The panel fills the whole side", "The panel hides when not needed", "Items to remove from the panel (for example: meteo, musica)", "Number of workspaces", "Wallpaper", \
        "Color version", "Accent color", "Profile", "Do not disturb", "Night light", "Hot corners and gestures", "Open a saved window layout"))

static void carica(Doc *d, const char *nome)
{
    d->file = g_build_filename(g_get_user_config_dir(), "vetro", nome, NULL);
    d->kf = g_key_file_new();
    GError *e = NULL; char *t = NULL; gsize n;
    if (!g_key_file_load_from_file(d->kf, d->file, G_KEY_FILE_KEEP_COMMENTS, &e) && e->domain == G_KEY_FILE_ERROR && g_file_get_contents(d->file, &t, &n, NULL)) {      /* una riga sbagliata: si tiene il buono, ma l'originale non va perso */
        char *r = g_strconcat(d->file, ".rotto", NULL); if (n) { g_file_set_contents(r, t, n, NULL); g_warning(T("%s: %s; copia in %s", "%s: %s; backup in %s"), d->file, e->message, r); } g_free(r);
        g_key_file_unref(d->kf); d->kf = g_key_file_new(); char **v = g_strsplit(t, "\n", -1); GString *s = g_string_new(NULL); gboolean g = FALSE;
        for (int i = 0; v[i]; i++) { char *l = g_strstrip(v[i]); if (*l == '[' && l[strlen(l) - 1] == ']' && l[2]) g = TRUE; else if (*l && *l != '#' && (!g || *l == '=' || !strchr(l, '='))) continue; g_string_append_printf(s, "%s\n", l); }
        g_key_file_load_from_data(d->kf, s->str, -1, G_KEY_FILE_KEEP_COMMENTS, NULL); g_string_free(s, TRUE); g_strfreev(v);
    }
    g_clear_error(&e); g_free(t); d->nostro = g_key_file_to_data(d->kf, NULL, NULL);
}
void vetro_ritardo(int ms);
static void applica_ritardo(void)
{
    int ms = g_key_file_get_integer(pan.kf, "aspetto", "ritardo", NULL); vetro_ritardo(ms);
    if (schede) gtk_stack_set_transition_duration(GTK_STACK(schede), CLAMP(ms, 0, 300));
}
static gboolean salva_ora(gpointer x)
{
    (void)x; salva_id = 0; gboolean c_pan = FALSE, c_fin = FALSE;
    Doc *t[] = { &pan, &sfo, &fin, &reg, &amb };
    for (int i = 0; i < 5; i++) {
        char *n = g_key_file_to_data(t[i]->kf, NULL, NULL); GError *e = NULL;
        if (!strcmp(n, t[i]->nostro)) { g_free(n); continue; }      /* non toccato da qui: chi lo ha cambiato altrove ha ragione */
        if (!g_file_set_contents(t[i]->file, n, -1, &e)) { g_warning("%s", e->message); g_error_free(e); g_free(n); continue; }
        g_free(t[i]->nostro); t[i]->nostro = n; c_pan |= t[i] == &pan; c_fin |= t[i] == &fin;
    }
    if (c_pan) applica_ritardo();
    if (!c_fin) return G_SOURCE_REMOVE;
    char *ag = g_key_file_get_string(fin.kf, "finestre", "aggancio", NULL); gboolean xfce = !g_strcmp0(ag, "no"); GVariant *q = xf_leggi("xfwm4", "/general/tile_on_move"); g_free(ag);      /* chi aggancia ai bordi: o Vetro o XFCE */
    if (q && g_variant_is_of_type(q, G_VARIANT_TYPE_BOOLEAN) && g_variant_get_boolean(q) != xfce) xf_scrivi("xfwm4", "/general/tile_on_move", g_variant_new_boolean(xfce)); if (q) g_variant_unref(q);
    return G_SOURCE_REMOVE;
}
static void salva(void)
{
    if (salva_id) g_source_remove(salva_id);
    salva_id = g_timeout_add(150, salva_ora, NULL);
}

/* ---------- campi generati dalle descrizioni ---------- */
static void campo_via(gpointer p, GClosure *c) { (void)c; Campo *k = p; g_free(k->gruppo); g_free(k->chiave); g_free(k); }
static void scrivi(Campo *c, const char *v) { g_key_file_set_string(c->doc->kf, c->gruppo, c->chiave, v); salva(); }
static void su_testo(GtkEditable *e, Campo *c) { scrivi(c, gtk_entry_get_text(GTK_ENTRY(e))); }
static void su_numero(GtkSpinButton *s, Campo *c) { char *t = g_strdup_printf("%d", gtk_spin_button_get_value_as_int(s)); scrivi(c, t); g_free(t); }
static void su_si(GtkSwitch *s, GParamSpec *p, Campo *c) { (void)p; scrivi(c, gtk_switch_get_active(s) ? "si" : "no"); }
static void su_scelta(GtkComboBox *b, Campo *c) { const char *t = gtk_combo_box_get_active_id(b); if (t) scrivi(c, t); }
static GHashTable *titoli_scene;      /* "vivo" -> "Vivo" */
/* Nel file i valori restano questi, qualunque sia la lingua; cambia solo come si mostrano */
static const char *mostra_valore(const char *v)
{
    static const char *const V[] = { "basso", "bottom", "alto", "top", "sinistra", "left", "destra", "right", "centro", "center", "inizio", "start", "fine", "end", "scuro", "dark", "chiaro", "light", "automatico", "automatic", "sfondo", "from wallpaper", "neutro", "neutral", "scelto", "chosen",
        "sempre", "always", "lampo", "flash", "mai", "never", "nessuna", "none", "panoramica", "overview", "scrivania", "desktop", "spazio-prima", "previous workspace", "spazio-dopo", "next workspace", "ambienti", "environments", "controlli", "quick settings", "notifiche", "notifications", "appunti", "clipboard", "calendario", "calendar", "blocca", "lock",
        "a mano", "manual", "tramonto", "sunset", "orario", "set times", "attiva", "active", "tutti", "all", "nessuno", "none", "alto-destra", "top right", "alto-centro", "top center", "alto-sinistra", "top left", "basso-destra", "bottom right", "basso-centro", "bottom center", "basso-sinistra", "bottom left",
        "riga", "line", "spazio", "space", "elastico", "stretch", "testo", "text", "barre", "bars", "anelli", "rings", "grafico", "graph", "entrambi", "both", "processore", "CPU", "memoria", "memory", "numeri", "numbers", "pallini", "dots", NC, "do not change", "si", "yes", "normale", "normal", "batteria", "battery", "gioco", "gaming", "presentazione", "presentation" };
    const char *t = titoli_scene ? g_hash_table_lookup(titoli_scene, v) : NULL; if (t) return t;
    if (vetro_en()) for (guint i = 0; i < G_N_ELEMENTS(V); i += 2) if (!strcmp(V[i], v)) return V[i + 1];
    return v;
}

static void su_scala(GtkRange *s, Campo *c) { char t[32]; g_ascii_formatd(t, sizeof t, gtk_scale_get_digits(GTK_SCALE(s)) ? "%.1f" : "%.0f", gtk_range_get_value(s)); scrivi(c, t); }
static void su_colore(GtkColorButton *b, Campo *c) { GdkRGBA k; gtk_color_chooser_get_rgba(GTK_COLOR_CHOOSER(b), &k); char t[16]; g_snprintf(t, sizeof t, "#%02x%02x%02x", (int)(k.red * 255 + .5), (int)(k.green * 255 + .5), (int)(k.blue * 255 + .5)); scrivi(c, t); }

static GtkWidget *modulo(Doc *d, const char *gruppo, const char *descr)
{
    GtkWidget *g = gtk_grid_new();
    gtk_grid_set_column_spacing(GTK_GRID(g), 18); gtk_grid_set_row_spacing(GTK_GRID(g), 8);
    char **righe = g_strsplit(TD(descr), "\n", -1); int n = 0;
    for (int i = 0; righe[i]; i++) {
        char **p = g_strsplit(righe[i], "|", 4);
        if (g_strv_length(p) == 4) {
            Campo *c = g_new0(Campo, 1); c->doc = d; c->gruppo = g_strdup(gruppo); c->chiave = g_strdup(p[0]);
            char *v = g_key_file_get_string(d->kf, gruppo, p[0], NULL);
            if (!v) v = g_strdup(p[2]);
            GtkWidget *l = gtk_label_new(p[3]), *w;
            gtk_widget_set_halign(l, GTK_ALIGN_START); gtk_widget_set_hexpand(l, TRUE);
            gtk_label_set_line_wrap(GTK_LABEL(l), TRUE); gtk_label_set_xalign(GTK_LABEL(l), 0);
            if (!strcmp(p[1], "numero")) {
                w = gtk_spin_button_new_with_range(-1, 9999, 1);
                gtk_spin_button_set_value(GTK_SPIN_BUTTON(w), atoi(v));
                g_signal_connect_data(w, "value-changed", G_CALLBACK(su_numero), c, campo_via, 0);
            } else if (!strcmp(p[1], "si-no")) {
                w = gtk_switch_new(); gtk_switch_set_active(GTK_SWITCH(w), !strcmp(v, "si") || !strcmp(v, "true"));
                g_signal_connect_data(w, "notify::active", G_CALLBACK(su_si), c, campo_via, 0);
            } else if (g_str_has_prefix(p[1], "scala ")) {
                char **s = g_strsplit(p[1], " ", 4); double pa = g_ascii_strtod(s[3], NULL);
                w = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, g_ascii_strtod(s[1], NULL), g_ascii_strtod(s[2], NULL), pa); g_strfreev(s);
                gtk_scale_set_digits(GTK_SCALE(w), pa < 1 ? 1 : 0); gtk_scale_set_value_pos(GTK_SCALE(w), GTK_POS_LEFT); gtk_widget_set_size_request(w, 260, -1); gtk_range_set_value(GTK_RANGE(w), g_ascii_strtod(v, NULL));
                g_signal_connect_data(w, "value-changed", G_CALLBACK(su_scala), c, campo_via, 0);
            } else if (!strcmp(p[1], "colore")) {
                GdkRGBA k = { 0 }; gdk_rgba_parse(&k, v); w = gtk_color_button_new_with_rgba(&k);
                g_signal_connect_data(w, "color-set", G_CALLBACK(su_colore), c, campo_via, 0);
            } else if (strchr(p[1], '/')) {
                w = gtk_combo_box_text_new(); char **s = g_strsplit(p[1], "/", -1);
                for (int j = 0; s[j]; j++) { gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(w), s[j], mostra_valore(s[j])); if (!strcmp(s[j], v)) gtk_combo_box_set_active(GTK_COMBO_BOX(w), j); }
                g_strfreev(s);
                g_signal_connect_data(w, "changed", G_CALLBACK(su_scelta), c, campo_via, 0);
            } else {
                w = gtk_entry_new(); gtk_entry_set_text(GTK_ENTRY(w), v); gtk_entry_set_width_chars(GTK_ENTRY(w), 26);
                g_signal_connect_data(w, "changed", G_CALLBACK(su_testo), c, campo_via, 0);
            }
            gtk_widget_set_halign(w, GTK_ALIGN_END);
            gtk_grid_attach(GTK_GRID(g), l, 0, n, 1, 1); gtk_grid_attach(GTK_GRID(g), w, 1, n++, 1, 1);
            g_free(v);
        }
        g_strfreev(p);
    }
    g_strfreev(righe);
    return g;
}

static char *simbolo(const char *tipo, const char *nome)   /* testo dichiarato dal plugin */
{
    char *f = g_strdup_printf("%s/%s.so", cart_plugin, tipo), *r = NULL; const char *s;
    GModule *m = g_module_open(f, G_MODULE_BIND_LAZY | G_MODULE_BIND_LOCAL);
    if (m) { if (g_module_symbol(m, nome, (gpointer *)&s)) r = g_strdup(TD(s)); g_module_make_resident(m); }
    g_free(f);
    return r;
}
static char *tipo_di(const char *id)
{
    char *t = g_key_file_get_string(pan.kf, id, "tipo", NULL);
    return t ? t : g_strndup(id, strcspn(id, ":"));
}

/* ---------- pezzi trascinabili ---------- */
static const GtkTargetEntry bersaglio[] = { { "x-vetro/gettone", GTK_TARGET_SAME_APP, 0 } };

static void scrivi_zone(void)
{
    for (GList *l = zone; l; l = l->next) {
        Zona *z = l->data; GString *s = g_string_new(NULL); gboolean inizio = TRUE;
        GList *f = gtk_container_get_children(GTK_CONTAINER(z->box));
        for (GList *i = f; i; i = i->next) {
            const char *id = g_object_get_data(i->data, "id");
            if (!strcmp(id, "|")) { g_string_append(s, " | "); inizio = TRUE; }
            else { g_string_append_printf(s, "%s%s", inizio ? "" : ",", id); inizio = FALSE; }
        }
        g_list_free(f);
        g_key_file_set_string(pan.kf, z->barra, z->chiave, s->str);
        g_string_free(s, TRUE);
    }
    salva();
}

static void opzioni_plugin(const char *id)
{
    char *t = tipo_di(id), *op = simbolo(t, "vetro_opzioni"), *nome = simbolo(t, "vetro_nome");
    GtkWidget *d = gtk_dialog_new_with_buttons(nome ? nome : id, GTK_WINDOW(finestra), GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT, T("Chiudi", "Close"), GTK_RESPONSE_CLOSE, NULL);
    GtkWidget *a = gtk_dialog_get_content_area(GTK_DIALOG(d));
    GtkWidget *w = op && *op ? modulo(&pan, id, op) : gtk_label_new(T("Questo plugin non ha opzioni.", "This plugin has no options."));
    g_object_set(w, "margin", 18, NULL);
    gtk_box_pack_start(GTK_BOX(a), w, TRUE, TRUE, 0);
    gtk_widget_show_all(d); gtk_dialog_run(GTK_DIALOG(d)); gtk_widget_destroy(d);
    g_free(t); g_free(op); g_free(nome);
}

static void togli_gettone(GtkWidget *g) { gtk_widget_destroy(g); scrivi_zone(); }
static void apri_opzioni(GtkWidget *g) { opzioni_plugin(g_object_get_data(G_OBJECT(g), "id")); }

static gboolean clic_gettone(GtkWidget *w, GdkEventButton *e, gpointer x)
{
    (void)x;
    gboolean div = !strcmp(g_object_get_data(G_OBJECT(w), "id"), "|");
    if (e->type == GDK_2BUTTON_PRESS && e->button == 1 && !div) { apri_opzioni(w); return TRUE; }
    if (e->type != GDK_BUTTON_PRESS || e->button != 3) return FALSE;
    GtkWidget *m = gtk_menu_new(), *o = gtk_menu_item_new_with_label(T("Opzioni…", "Options…")), *r = gtk_menu_item_new_with_label(T("Togli", "Remove"));
    if (!div) { gtk_menu_shell_append(GTK_MENU_SHELL(m), o); g_signal_connect_swapped(o, "activate", G_CALLBACK(apri_opzioni), w); }
    gtk_menu_shell_append(GTK_MENU_SHELL(m), r); g_signal_connect_swapped(r, "activate", G_CALLBACK(togli_gettone), w);
    gtk_menu_attach_to_widget(GTK_MENU(m), finestra, NULL);
    g_signal_connect(m, "selection-done", G_CALLBACK(gtk_widget_destroy), NULL);
    gtk_widget_show_all(m); gtk_menu_popup_at_pointer(GTK_MENU(m), (GdkEvent *)e);
    return TRUE;
}
static void inizia(GtkWidget *w, GdkDragContext *c, gpointer x) { (void)c; (void)x; trascinato = w; gtk_widget_set_opacity(w, .4); }
static void finisce(GtkWidget *w, GdkDragContext *c, gpointer x) { (void)c; (void)x; trascinato = NULL; gtk_widget_set_opacity(w, 1); }

static GtkWidget *gettone(const char *id)
{
    GtkWidget *e = gtk_event_box_new(); gboolean div = !strcmp(id, "|");
    char *t = tipo_di(id), *n = div ? g_strdup("┊") : simbolo(t, "vetro_nome"), *dp = strchr(id, ':') ? g_strconcat(n ? n : id, " · ", strchr(id, ':') + 1, NULL) : g_strdup(n ? n : id);
    GtkWidget *l = gtk_label_new(dp);
    g_object_set(l, "margin-start", div ? 8 : 13, "margin-end", div ? 8 : 13, "margin-top", 6, "margin-bottom", 6, NULL);
    gtk_widget_set_valign(e, GTK_ALIGN_CENTER);
    gtk_container_add(GTK_CONTAINER(e), l);
    gtk_style_context_add_class(gtk_widget_get_style_context(e), div ? "divisione" : "gettone");
    gtk_widget_set_tooltip_text(e, div ? T("Divide il pannello in due pezzi. Trascina per spostare, tasto destro per togliere.", "Splits the panel into two pieces. Drag to move, right click to remove.") : T("Trascina per spostare, doppio clic per le opzioni, tasto destro per togliere.", "Drag to move, double click for options, right click to remove."));
    g_object_set_data_full(G_OBJECT(e), "id", g_strdup(id), g_free);
    gtk_drag_source_set(e, GDK_BUTTON1_MASK, bersaglio, 1, GDK_ACTION_MOVE);
    g_signal_connect(e, "drag-begin", G_CALLBACK(inizia), NULL);
    g_signal_connect(e, "drag-end", G_CALLBACK(finisce), NULL);
    g_signal_connect(e, "button-press-event", G_CALLBACK(clic_gettone), NULL);
    g_free(t); g_free(n); g_free(dp);
    gtk_widget_show_all(e);
    return e;
}

static gboolean lasciato(GtkWidget *box, GdkDragContext *c, int x, int y, guint t, gpointer u)
{
    (void)y; (void)u;
    if (!trascinato) { gtk_drag_finish(c, FALSE, FALSE, t); return TRUE; }
    int pos = 0;
    GtkWidget *cont = gtk_bin_get_child(GTK_BIN(box)); GList *f = gtk_container_get_children(GTK_CONTAINER(cont));
    for (GList *i = f; i; i = i->next) {
        if (i->data == trascinato) continue;
        GtkAllocation a; int px = 0, py; gtk_widget_get_allocation(i->data, &a);
        gtk_widget_translate_coordinates(i->data, box, 0, 0, &px, &py);
        if (x > px + a.width / 2) pos++;
    }
    g_list_free(f);
    GtkWidget *w = g_object_ref(trascinato);
    gtk_container_remove(GTK_CONTAINER(gtk_widget_get_parent(w)), w);
    gtk_box_pack_start(GTK_BOX(cont), w, FALSE, FALSE, 0);
    gtk_box_reorder_child(GTK_BOX(cont), w, pos);
    g_object_unref(w);
    gtk_drag_finish(c, TRUE, FALSE, t);
    scrivi_zone();
    return TRUE;
}

static gboolean gia_usato(const char *id)
{
    for (GList *l = zone; l; l = l->next) {
        GList *f = gtk_container_get_children(GTK_CONTAINER(((Zona *)l->data)->box)); gboolean si = FALSE;
        for (GList *i = f; i; i = i->next) si |= !strcmp(g_object_get_data(i->data, "id"), id);
        g_list_free(f);
        if (si) return TRUE;
    }
    return FALSE;
}
static void aggiungi(GtkMenuItem *m, GtkWidget *box)
{
    const char *t = g_object_get_data(G_OBJECT(m), "tipo"); char *id = g_strdup(t);
    /* una seconda copia dello stesso plugin ha opzioni sue */
    for (int n = 2; strcmp(t, "|") && gia_usato(id); n++) { g_free(id); id = g_strdup_printf("%s:%d", t, n); }
    gtk_box_pack_start(GTK_BOX(box), gettone(id), FALSE, FALSE, 0);
    g_free(id);
    scrivi_zone();
}
static GtkWidget *menu_aggiungi(GtkWidget *box)
{
    GtkWidget *m = gtk_menu_new(), *i = gtk_menu_item_new_with_label(T("┊ Divisione fra pezzi", "┊ Split between pieces"));
    g_object_set_data(G_OBJECT(i), "tipo", "|"); g_signal_connect(i, "activate", G_CALLBACK(aggiungi), box);
    gtk_menu_shell_append(GTK_MENU_SHELL(m), i); gtk_menu_shell_append(GTK_MENU_SHELL(m), gtk_separator_menu_item_new());
    GDir *d = g_dir_open(cart_plugin, 0, NULL); const char *n; GList *l = NULL;
    while (d && (n = g_dir_read_name(d))) if (g_str_has_suffix(n, ".so")) l = g_list_insert_sorted(l, g_strndup(n, strlen(n) - 3), (GCompareFunc)strcmp);
    if (d) g_dir_close(d);
    for (GList *k = l; k; k = k->next) {
        char *nome = simbolo(k->data, "vetro_nome");
        i = gtk_menu_item_new_with_label(nome ? nome : k->data);
        g_object_set_data_full(G_OBJECT(i), "tipo", k->data, g_free);
        g_signal_connect(i, "activate", G_CALLBACK(aggiungi), box);
        gtk_menu_shell_append(GTK_MENU_SHELL(m), i); g_free(nome);
    }
    g_list_free(l); gtk_widget_show_all(m);
    return m;
}

static GtkWidget *riga_zona(const char *barra, const char *chiave, const char *titolo)
{
    Zona *z = g_new0(Zona, 1); z->barra = g_strdup(barra); z->chiave = g_strdup(chiave);
    GtkWidget *r = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10), *l = gtk_label_new(titolo), *area = gtk_event_box_new();
    z->box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_widget_set_size_request(l, 56, -1); gtk_label_set_xalign(GTK_LABEL(l), 0);
    g_object_set(z->box, "margin", 6, NULL);
    gtk_container_add(GTK_CONTAINER(area), z->box);
    gtk_style_context_add_class(gtk_widget_get_style_context(area), "zona");
    gtk_widget_set_size_request(area, 200, 46); GtkWidget *sc = gtk_scrolled_window_new(NULL, NULL); gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sc), GTK_POLICY_AUTOMATIC, GTK_POLICY_NEVER); gtk_container_add(GTK_CONTAINER(sc), area);
    gtk_drag_dest_set(area, GTK_DEST_DEFAULT_MOTION | GTK_DEST_DEFAULT_HIGHLIGHT, bersaglio, 1, GDK_ACTION_MOVE);
    g_signal_connect(area, "drag-drop", G_CALLBACK(lasciato), NULL);
    char *s = g_key_file_get_string(pan.kf, barra, chiave, NULL);
    char **pz = g_strsplit(s ? s : "", "|", -1);
    for (int i = 0; pz[i]; i++) {
        if (i) gtk_box_pack_start(GTK_BOX(z->box), gettone("|"), FALSE, FALSE, 0);
        char **id = g_strsplit_set(pz[i], ",;", -1);
        for (int j = 0; id[j]; j++) if (*g_strstrip(id[j])) gtk_box_pack_start(GTK_BOX(z->box), gettone(id[j]), FALSE, FALSE, 0);
        g_strfreev(id);
    }
    g_strfreev(pz); g_free(s);
    GtkWidget *b = gtk_menu_button_new();
    gtk_button_set_image(GTK_BUTTON(b), gtk_image_new_from_icon_name("list-add-symbolic", GTK_ICON_SIZE_BUTTON));
    gtk_widget_set_tooltip_text(b, T("Aggiungi", "Add"));
    gtk_widget_set_valign(b, GTK_ALIGN_CENTER);
    gtk_menu_button_set_popup(GTK_MENU_BUTTON(b), menu_aggiungi(z->box));
    gtk_box_pack_start(GTK_BOX(r), l, FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(r), sc, TRUE, TRUE, 0); gtk_box_pack_start(GTK_BOX(r), b, FALSE, FALSE, 0);
    zone = g_list_append(zone, z);
    return r;
}

static GtkWidget *titolo(const char *t)
{
    GtkWidget *l = gtk_label_new(t); gtk_widget_set_halign(l, GTK_ALIGN_START);
    gtk_style_context_add_class(gtk_widget_get_style_context(l), "titolo");
    return l;
}
static GtkWidget *pagina(void) { GtkWidget *b = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12); g_object_set(b, "margin", 20, NULL); return b; }

static void ricostruisci(void);
static GtkWidget *pag_amb; static void pagina_ambienti(GtkWidget *p);
static gboolean rifai_ambienti(gpointer x) { (void)x; gtk_container_foreach(GTK_CONTAINER(pag_amb), (GtkCallback)(void (*)(void))gtk_widget_destroy, NULL); pagina_ambienti(pag_amb); gtk_widget_show_all(pag_amb); return G_SOURCE_REMOVE; }
static void rifai_ambienti_dopo(void) { g_idle_add(rifai_ambienti, NULL); }
static gboolean ricostruisci_ora(gpointer x) { (void)x; ricostruisci(); return G_SOURCE_REMOVE; }
static void ricostruisci_dopo(void) { g_idle_add(ricostruisci_ora, NULL); }      /* mai dentro il segnale di un widget che sparisce */
static void nuova_barra(void)
{
    char *g = NULL;
    for (int i = 2; ; i++) { g = g_strdup_printf("barra:%d", i); if (!g_key_file_has_group(pan.kf, g)) break; g_free(g); }
    g_key_file_set_string(pan.kf, g, "posizione", "alto");
    g_key_file_set_string(pan.kf, g, "larghezza_piena", "no");
    g_key_file_set_string(pan.kf, g, "centro", "orologio:2");
    g_free(g); salva(); ricostruisci();
}
static void elimina_barra(GtkWidget *w, const char *g)
{
    (void)w;
    GtkWidget *d = gtk_message_dialog_new(GTK_WINDOW(finestra), GTK_DIALOG_MODAL, GTK_MESSAGE_QUESTION, GTK_BUTTONS_OK_CANCEL, T("Eliminare questa barra?", "Delete this bar?"));
    int r = gtk_dialog_run(GTK_DIALOG(d)); gtk_widget_destroy(d);
    if (r != GTK_RESPONSE_OK) return;
    g_key_file_remove_group(pan.kf, g, NULL); salva();
    ricostruisci_dopo();
}

/* ---------- scorciatoie ---------- */
/* Si leggono e scrivono in xfconf: sono le stesse di Impostazioni > Tastiera. */
static void riempi_tasti(void);

static void xf_metti(const char *p, const char *v) { GVariant *r = xfconf("SetProperty", g_variant_new("(ssv)", CANALE, p, g_variant_new_string(v)), NULL); if (r) g_variant_unref(r); }
static void xf_togli(const char *p) { GVariant *r = xfconf("ResetProperty", g_variant_new("(ssb)", CANALE, p, FALSE), NULL); if (r) g_variant_unref(r); }
typedef struct { char *nuova; gboolean togli; GtkWidget *d; } Cattura;
static gboolean preso(GtkWidget *w, GdkEventKey *e, Cattura *c)
{
    GdkKeymap *km = gdk_keymap_get_for_display(gtk_widget_get_display(w)); GdkModifierType s = e->state;
    if (e->is_modifier) return TRUE;
    gdk_keymap_add_virtual_modifiers(km, &s); s &= gtk_accelerator_get_default_mod_mask();
    if (s & GDK_MOD1_MASK) s &= ~GDK_META_MASK;          /* spesso sullo stesso tasto */
    if (s & GDK_SUPER_MASK) s &= ~GDK_HYPER_MASK;
    if (e->keyval == GDK_KEY_Escape && !s) { gtk_dialog_response(GTK_DIALOG(c->d), GTK_RESPONSE_CANCEL); return TRUE; }
    if (e->keyval == GDK_KEY_BackSpace && !s) { c->togli = TRUE; gtk_dialog_response(GTK_DIALOG(c->d), GTK_RESPONSE_OK); return TRUE; }
    GdkKeymapKey q = { e->hardware_keycode, e->group, 0 }; guint k = gdk_keymap_lookup_key(km, &q);
    if (!k || (e->keyval >= GDK_KEY_KP_Space && e->keyval <= GDK_KEY_KP_9)) k = e->keyval;   /* tastierino: conta BlocNum */
    gboolean funzione = (k >= GDK_KEY_F1 && k <= GDK_KEY_F35) || k > 0x1000000 || k == GDK_KEY_Print || k == GDK_KEY_Pause;
    if (!(s & ~GDK_SHIFT_MASK) && !funzione) return TRUE;   /* una lettera da sola bloccherebbe la scrittura */
    c->nuova = gtk_accelerator_name(gdk_keyval_to_lower(k), s);
    gtk_dialog_response(GTK_DIALOG(c->d), GTK_RESPONSE_OK);
    return TRUE;
}
static void afferra(GtkWidget *w, gpointer x) { (void)x; gdk_seat_grab(gdk_display_get_default_seat(gtk_widget_get_display(w)), gtk_widget_get_window(w), GDK_SEAT_CAPABILITY_KEYBOARD, TRUE, NULL, NULL, NULL, NULL); }
static gboolean mappata(GtkWidget *w, GdkEvent *e, gpointer x) { (void)e; afferra(w, x); return FALSE; }

/* Chi usa gia questa combinazione? Primary e Control sono lo stesso tasto. */
static char *occupata(const char *t, const char *tranne, char **val)
{
    guint k, k2; GdkModifierType m, m2; char *r = NULL; const char *p; GVariant *v; GVariantIter *it;
    GVariant *g = leggibile(t, &k, &m) ? xfconf("GetAllProperties", g_variant_new("(ss)", CANALE, "/"), "(a{sv})") : NULL;
    if (!g) return NULL;
    g_variant_get(g, "(a{sv})", &it);
    while (g_variant_iter_loop(it, "{&sv}", &p, &v))
        if (!r && strstr(p, "/custom/") && g_variant_is_of_type(v, G_VARIANT_TYPE_STRING) && g_strcmp0(p, tranne) && leggibile(tasti_di(p), &k2, &m2) && k == k2 && m == m2) { r = g_strdup(p); *val = g_variant_dup_string(v, NULL); }
    g_variant_iter_free(it); g_variant_unref(g);
    return r;
}
static char *nome_azione(const char *val)
{
    for (guint i = 0; i < G_N_ELEMENTS(AZIONI); i++) if (AZIONI[i].val) { if (stessa_azione(i, val)) return g_strdup(TD(AZIONI[i].nome)); }
    return g_strdup(val);
}
/* Un solo tasto per azione: XFCE ne ascolta uno e, se ne trova due, quale dei due e un caso. Il tastierino ha due nomi
 * per lo stesso tasto (con e senza BlocNum): si scrivono e si tolgono insieme. */
static const guint GEMELLI[][2] = { { GDK_KEY_KP_0, GDK_KEY_KP_Insert }, { GDK_KEY_KP_1, GDK_KEY_KP_End }, { GDK_KEY_KP_2, GDK_KEY_KP_Down }, { GDK_KEY_KP_3, GDK_KEY_KP_Next }, { GDK_KEY_KP_4, GDK_KEY_KP_Left }, { GDK_KEY_KP_5, GDK_KEY_KP_Begin }, { GDK_KEY_KP_6, GDK_KEY_KP_Right }, { GDK_KEY_KP_7, GDK_KEY_KP_Home }, { GDK_KEY_KP_8, GDK_KEY_KP_Up }, { GDK_KEY_KP_9, GDK_KEY_KP_Page_Up }, { GDK_KEY_KP_Decimal, GDK_KEY_KP_Delete } };
static char *gemello(const char *p)      /* il percorso dello stesso tasto con BlocNum cambiato, o NULL */
{
    const char *t = tasti_di(p), *n = strrchr(t, '>'); n = n ? n + 1 : t; guint k = gdk_keyval_from_name(n), g = 0;
    for (guint i = 0; i < G_N_ELEMENTS(GEMELLI); i++) for (int j = 0; j < 2; j++) if (GEMELLI[i][j] == k) g = GEMELLI[i][!j];
    return g ? g_strdup_printf("%.*s%s", (int)(n - p), p, gdk_keyval_name(g)) : NULL;
}
static int chiedi_tasto(const char *nome, gboolean togli, Cattura *c)
{
    GtkWidget *d = c->d = gtk_dialog_new_with_buttons(nome, GTK_WINDOW(finestra), GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT, T("Annulla", "Cancel"), GTK_RESPONSE_CANCEL, NULL);
    GtkWidget *l = gtk_label_new(NULL); char *t = g_markup_printf_escaped(T("<b>%s</b>\n\nPremi la nuova combinazione, per esempio Ctrl + Alt + C.\n\nEsc annulla%s", "<b>%s</b>\n\nPress the new combination, for example Ctrl + Alt + C.\n\nEsc cancels%s"), nome, togli ? T(", Backspace toglie la scorciatoia.", ", Backspace removes the shortcut.") : ".");
    gtk_label_set_markup(GTK_LABEL(l), t); g_free(t); gtk_label_set_justify(GTK_LABEL(l), GTK_JUSTIFY_CENTER); g_object_set(l, "margin", 28, NULL);
    gtk_box_pack_start(GTK_BOX(gtk_dialog_get_content_area(GTK_DIALOG(d))), l, TRUE, TRUE, 0);
    g_signal_connect(d, "key-press-event", G_CALLBACK(preso), c); g_signal_connect_after(d, "map-event", G_CALLBACK(mappata), NULL);
    gtk_widget_show_all(d); int r = gtk_dialog_run(GTK_DIALOG(d));
    gdk_seat_ungrab(gdk_display_get_default_seat(gtk_widget_get_display(d))); gtk_widget_destroy(d); return r;
}
static GtkWidget *spiega(const char *t);
/* Una riga per azione, raccolte in schede per gruppo. a < 0: comando dell'utente, scritto in cmd */
typedef struct { int a; char *cmd, *cerca; GtkWidget *w, *posto; struct Gruppo *g; gboolean usata; } RigaT;
typedef struct Gruppo { GtkWidget *w, *flusso; char cat[12]; gboolean num; } Gruppo;
static GPtrArray *righe_t, *gruppi_t; static Gruppo *miei; static GtkWidget *cerca_t, *solo_t, *niente_t; static char cat_t[12] = "";
static void riga_t_via(gpointer p) { RigaT *r = p; g_free(r->cmd); g_free(r->cerca); g_free(r); }
static const char *nome_riga(RigaT *r) { return r->a < 0 ? r->cmd : TD(AZIONI[r->a].nome); }
static gboolean e_menu(RigaT *r) { return r->a >= 0 && !strcmp(AZIONI[r->a].val, "@vetro-pannello --menu"); }
static gboolean e_misura(RigaT *r) { return r->a >= 0 && (!strcmp(AZIONI[r->a].val, "@vetro-finestre allarga") || !strcmp(AZIONI[r->a].val, "@vetro-finestre stringi")); }
static char *id_menu(void);
static gboolean acceso(GKeyFile *k, const char *g, const char *v, gboolean def) { char *s = g_key_file_get_string(k, g, v, NULL); gboolean r = s ? !strcmp(s, "si") : def; g_free(s); return r; }
/* Il tasto che XFCE non conosce: Super da solo (lo sente il pannello), + e - del tastierino (vetro-finestre) */
static const char *tasto_interno(RigaT *r)
{
    if (e_menu(r)) { char *m = id_menu(); gboolean si = acceso(pan.kf, m, "tasto_super", TRUE); g_free(m); return si ? "Super" : NULL; }
    if (e_misura(r) && acceso(fin.kf, "finestre", "tasti_misura", FALSE)) return strstr(AZIONI[r->a].val, "allarga") ? "<Primary><Alt>KP_Add" : "<Primary><Alt>KP_Subtract";
    return NULL;
}
static void spegni_interno(RigaT *r)
{
    if (!tasto_interno(r)) return;
    if (e_menu(r)) { char *m = id_menu(); g_key_file_set_string(pan.kf, m, "tasto_super", "no"); g_free(m); } else g_key_file_set_string(fin.kf, "finestre", "tasti_misura", "no");
    salva();
}
static GList *tasti_riga(GVariant *g, RigaT *r)
{
    if (r->a >= 0) return tasti_azione(g, r->a);
    GVariantIter *it; const char *p; GVariant *v; GList *l = NULL; if (!g) return NULL; g_variant_get(g, "(a{sv})", &it);
    while (g_variant_iter_loop(it, "{&sv}", &p, &v)) if (g_str_has_prefix(p, "/commands/custom/") && g_variant_is_of_type(v, G_VARIANT_TYPE_STRING) && !strcmp(g_variant_get_string(v, NULL), r->cmd)) l = g_list_insert_sorted(l, g_strdup(p), (GCompareFunc)tastierino_dopo);
    g_variant_iter_free(it); return l;
}
static void togli_tasti(RigaT *r)
{
    GVariant *g = tutti_i_tasti(); GList *l = tasti_riga(g, r); for (GList *i = l; i; i = i->next) xf_togli(i->data);
    g_list_free_full(l, g_free); if (g) g_variant_unref(g); spegni_interno(r);
}
static void assegna(RigaT *r, const char *nuova, const char *vecchia)
{
    char *val = NULL, *altra = occupata(nuova, vecchia, &val); gboolean ok = TRUE; const char *sez = r->a < 0 ? "commands" : AZIONI[r->a].sez;
    char *p = g_strdup_printf("/%s/custom/%s", sez, nuova), *v = r->a < 0 ? g_strdup(r->cmd) : valore(AZIONI[r->a].val);
    if (altra && strcmp(val, v)) {
        char *n = nome_azione(val), *e = etichetta(nuova);
        GtkWidget *m = gtk_message_dialog_new(GTK_WINDOW(finestra), GTK_DIALOG_MODAL, GTK_MESSAGE_QUESTION, GTK_BUTTONS_NONE, T("%s è già usata per: %s", "%s is already used for: %s"), e, n);
        gtk_dialog_add_buttons(GTK_DIALOG(m), T("Annulla", "Cancel"), GTK_RESPONSE_CANCEL, T("Sostituisci", "Replace"), GTK_RESPONSE_OK, NULL);
        ok = gtk_dialog_run(GTK_DIALOG(m)) == GTK_RESPONSE_OK; gtk_widget_destroy(m); g_free(n); g_free(e);
    }
    if (ok) {
        char *ge = gemello(p), *ga = altra ? gemello(altra) : NULL;
        if (altra) xf_togli(altra);
        if (ga) xf_togli(ga);
        togli_tasti(r); g_usleep(150000);     /* xfwm4 deve prima lasciare il tasto */
        xf_metti(p, v); if (ge && !strcmp(sez, "commands")) xf_metti(ge, v);
        g_free(ge); g_free(ga);
    }
    g_free(p); g_free(v); g_free(altra); g_free(val);
}
static void cambia_tasto(GtkWidget *b, RigaT *r)
{
    char *vecchia = g_strdup(g_object_get_data(G_OBJECT(b), "prop")); Cattura c = { 0 }; int s = chiedi_tasto(nome_riga(r), vecchia != NULL, &c);
    if (s == GTK_RESPONSE_OK && c.togli && vecchia) togli_tasti(r); else if (s == GTK_RESPONSE_OK && c.nuova) assegna(r, c.nuova, vecchia);
    g_free(c.nuova); g_free(vecchia); riempi_tasti();
}
static void nuovo_comando(void)
{
    GtkWidget *d = gtk_dialog_new_with_buttons(T("Nuova scorciatoia", "New shortcut"), GTK_WINDOW(finestra), GTK_DIALOG_MODAL, T("Annulla", "Cancel"), GTK_RESPONSE_CANCEL, T("Scegli il tasto…", "Choose the key…"), GTK_RESPONSE_OK, NULL), *x = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10), *l = gtk_label_new(T("Quale comando o programma deve partire?", "Which command or program should start?")), *e = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(e), "firefox --new-window"); gtk_entry_set_width_chars(GTK_ENTRY(e), 40); gtk_entry_set_activates_default(GTK_ENTRY(e), TRUE); gtk_dialog_set_default_response(GTK_DIALOG(d), GTK_RESPONSE_OK); gtk_label_set_xalign(GTK_LABEL(l), 0); g_object_set(x, "margin", 18, NULL);
    gtk_box_pack_start(GTK_BOX(x), l, FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(x), e, FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(gtk_dialog_get_content_area(GTK_DIALOG(d))), x, TRUE, TRUE, 0); gtk_widget_show_all(d);
    char *cmd = gtk_dialog_run(GTK_DIALOG(d)) == GTK_RESPONSE_OK ? g_strstrip(g_strdup(gtk_entry_get_text(GTK_ENTRY(e)))) : NULL; gtk_widget_destroy(d); if (!cmd || !*cmd) { g_free(cmd); return; }
    RigaT r = { .a = -1, .cmd = cmd }; for (int i = 0; i < N_AZIONI; i++) if (AZIONI[i].val && !strcmp(AZIONI[i].sez, "commands") && stessa_azione(i, cmd)) { r.a = i; break; }
    Cattura c = { 0 }; if (chiedi_tasto(nome_riga(&r), FALSE, &c) == GTK_RESPONSE_OK && c.nuova) assegna(&r, c.nuova, NULL);
    g_free(c.nuova); g_free(cmd); riempi_tasti();
}
static void altre_scorciatoie(void) { vetro_lancia("xfce4-keyboard-settings"); }

static void filtra_tasti(void)
{
    char *q = g_utf8_casefold(gtk_entry_get_text(GTK_ENTRY(cerca_t)), -1), **v = g_strsplit_set(q, " +", -1); gboolean solo = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(solo_t)); int tot = 0; gboolean scritto = FALSE; g_free(q); for (int j = 0; v[j]; j++) if (*v[j]) scritto = TRUE;      /* v puo essere vuoto */
    for (guint k = 0; k < gruppi_t->len; k++) {
        Gruppo *g = gruppi_t->pdata[k]; int n = 0; gboolean qui = scritto || !*cat_t || !strcmp(cat_t, g->cat);      /* scrivendo si cerca dappertutto */
        for (guint i = 0; i < righe_t->len; i++) { RigaT *r = righe_t->pdata[i]; if (r->g != g) continue; gboolean si = qui && (!solo || r->usata); for (int j = 0; si && v[j]; j++) si = !*v[j] || strstr(r->cerca, v[j]); gtk_widget_set_visible(r->w, si); n += si; }
        gtk_widget_set_visible(g->w, n || (g == miei && qui && !scritto && !solo)); tot += n;
    }
    gtk_widget_set_visible(niente_t, !tot && strcmp(cat_t, "miei")); g_strfreev(v);
}
static void categoria(GtkToggleButton *b, gpointer c) { if (gtk_toggle_button_get_active(b)) { g_strlcpy(cat_t, c, sizeof cat_t); if (*gtk_entry_get_text(GTK_ENTRY(cerca_t))) gtk_entry_set_text(GTK_ENTRY(cerca_t), ""); filtra_tasti(); } }
static void aggiorna_riga(RigaT *r, GVariant *g)
{
    gtk_container_foreach(GTK_CONTAINER(r->posto), (GtkCallback)(void (*)(void))gtk_widget_destroy, NULL); GString *s = g_string_new(nome_riga(r)); GList *l = tasti_riga(g, r); int visti = 0; const char *in = tasto_interno(r);
    if (r->a >= 0) for (int i = r->a; i >= 0; i--) if (!AZIONI[i].val) { g_string_append_printf(s, " %s", TD(AZIONI[i].nome)); break; }
    if (in) l = g_list_prepend(l, g_strdup(in));
    for (GList *k = l; k; k = k->next) {
        gboolean e_in = in && k == l; const char *p = k->data, *t = e_in ? p : tasti_di(p); if (visti && di_scorta(t)) continue;      /* lo stesso tasto senza BlocNum */
        GtkWidget *b = gtk_button_new(); gtk_container_add(GTK_CONTAINER(b), combinazione(t)); gtk_style_context_add_class(gtk_widget_get_style_context(b), "combinazione"); char *e = !strcmp(t, "Super") ? g_strdup(t) : etichetta(t); g_string_append_printf(s, " %s", e); g_free(e);
        g_object_set_data_full(G_OBJECT(b), "prop", g_strdup(p), g_free); g_signal_connect(b, "clicked", G_CALLBACK(cambia_tasto), r); gtk_box_pack_start(GTK_BOX(r->posto), b, FALSE, FALSE, 0); visti++;
    }
    if (!visti) { GtkWidget *b = gtk_button_new_from_icon_name("list-add-symbolic", GTK_ICON_SIZE_MENU); gtk_style_context_add_class(gtk_widget_get_style_context(b), "combinazione"); gtk_style_context_add_class(gtk_widget_get_style_context(b), "vuota"); gtk_widget_set_tooltip_text(b, T("Scegli una combinazione", "Choose a combination")); g_signal_connect(b, "clicked", G_CALLBACK(cambia_tasto), r); gtk_box_pack_start(GTK_BOX(r->posto), b, FALSE, FALSE, 0); }
    g_list_free_full(l, g_free); r->usata = visti > 0; g_free(r->cerca); r->cerca = g_utf8_casefold(s->str, -1); g_string_free(s, TRUE); gtk_widget_show_all(r->posto);
}
static RigaT *nuova_riga(Gruppo *g, int a, const char *cmd)
{
    RigaT *r = g_new0(RigaT, 1); r->a = a; r->cmd = g_strdup(cmd); r->g = g; const char *n = nome_riga(r); GtkWidget *x = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8), *l = gtk_label_new(g->num ? strrchr(n, ' ') + 1 : n); r->posto = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    gtk_label_set_xalign(GTK_LABEL(l), 0); if (g->num) { gtk_style_context_add_class(gtk_widget_get_style_context(l), "numero"); gtk_label_set_width_chars(GTK_LABEL(l), 2); gtk_label_set_xalign(GTK_LABEL(l), .5); }
    else { gtk_label_set_line_wrap(GTK_LABEL(l), TRUE); gtk_label_set_width_chars(GTK_LABEL(l), 20); gtk_label_set_max_width_chars(GTK_LABEL(l), 26); }
    gtk_box_pack_start(GTK_BOX(x), l, !g->num, TRUE, 0); gtk_box_pack_end(GTK_BOX(x), r->posto, FALSE, FALSE, 0); gtk_style_context_add_class(gtk_widget_get_style_context(x), "riga-tasto"); gtk_widget_set_valign(r->posto, GTK_ALIGN_CENTER);
    r->w = gtk_flow_box_child_new(); gtk_widget_set_can_focus(r->w, FALSE); gtk_container_add(GTK_CONTAINER(r->w), x); gtk_widget_show_all(r->w); gtk_container_add(GTK_CONTAINER(g->flusso), r->w); g_ptr_array_add(righe_t, r); return r;
}
static Gruppo *nuovo_gruppo(GtkWidget *p, const char *nome, const char *cat)
{
    Gruppo *g = g_new0(Gruppo, 1); g_strlcpy(g->cat, cat, sizeof g->cat); char *c = strchr(g->cat, '#'); g->num = c != NULL; if (c) *c = 0; GtkWidget *t = titolo(nome); g->w = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6); g->flusso = gtk_flow_box_new(); GtkFlowBox *f = GTK_FLOW_BOX(g->flusso);
    gtk_flow_box_set_selection_mode(f, GTK_SELECTION_NONE); gtk_flow_box_set_homogeneous(f, TRUE); gtk_flow_box_set_min_children_per_line(f, g->num ? 2 : 1); gtk_flow_box_set_max_children_per_line(f, g->num ? 4 : 2); gtk_flow_box_set_column_spacing(f, 22); gtk_flow_box_set_row_spacing(f, 0);
    gtk_style_context_add_class(gtk_widget_get_style_context(g->w), "scheda"); gtk_box_pack_start(GTK_BOX(g->w), t, FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(g->w), g->flusso, FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(p), g->w, FALSE, FALSE, 0); gtk_widget_show_all(g->w); gtk_widget_set_no_show_all(g->w, TRUE); g_ptr_array_add(gruppi_t, g); return g;
}
static void riempi_tasti(void)      /* rilegge i tasti: le righe restano dove sono, cambiano solo le combinazioni */
{
    GVariant *g = tutti_i_tasti(), *v; GVariantIter *it; const char *p; GHashTable *visti = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
    for (guint i = righe_t->len; i-- > 0; ) { RigaT *r = righe_t->pdata[i]; if (r->a < 0) { gtk_widget_destroy(r->w); g_ptr_array_remove_index(righe_t, i); } }
    if (g) { g_variant_get(g, "(a{sv})", &it); while (g_variant_iter_loop(it, "{&sv}", &p, &v)) { if (!g_str_has_prefix(p, "/commands/custom/") || strchr(p + 17, '/') || !g_variant_is_of_type(v, G_VARIANT_TYPE_STRING)) continue; const char *c = g_variant_get_string(v, NULL); gboolean nota = !*c || g_hash_table_contains(visti, c); for (int i = 0; !nota && i < N_AZIONI; i++) nota = AZIONI[i].val && !strcmp(AZIONI[i].sez, "commands") && stessa_azione(i, c); if (!nota) { g_hash_table_add(visti, g_strdup(c)); nuova_riga(miei, -1, c); } } g_variant_iter_free(it); }
    for (guint i = 0; i < righe_t->len; i++) aggiorna_riga(righe_t->pdata[i], g);
    if (g) g_variant_unref(g); g_hash_table_unref(visti); filtra_tasti();
}
static void pagina_tasti(GtkWidget *p)
{
    static const struct { const char *c, *n; } CAT[] = { { "", D("Tutte", "All") }, { "finestre", D("Finestre", "Windows") }, { "affianca", D("Affiancare", "Tiling") }, { "spazi", D("Spazi", "Workspaces") }, { "vetro", "Vetro" }, { "sistema", D("Programmi", "Programs") }, { "miei", D("Personali", "Custom") } };
    if (righe_t) { g_ptr_array_unref(righe_t); g_ptr_array_unref(gruppi_t); } righe_t = g_ptr_array_new_with_free_func(riga_t_via); gruppi_t = g_ptr_array_new_with_free_func(g_free); *cat_t = 0;
    GtkWidget *x = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 14), *pl = gtk_flow_box_new(), *primo = NULL; cerca_t = gtk_search_entry_new(); gtk_entry_set_placeholder_text(GTK_ENTRY(cerca_t), T("Cerca un'azione o un tasto, per esempio «spazio 5» o «ctrl alt»", "Search an action or a key, for example “workspace 5” or “ctrl alt”")); solo_t = gtk_check_button_new_with_label(T("Solo quelle con un tasto", "Only those with a key"));
    gtk_box_pack_start(GTK_BOX(x), cerca_t, TRUE, TRUE, 0); gtk_box_pack_start(GTK_BOX(x), solo_t, FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(p), x, FALSE, FALSE, 0);
    gtk_flow_box_set_selection_mode(GTK_FLOW_BOX(pl), GTK_SELECTION_NONE); gtk_flow_box_set_max_children_per_line(GTK_FLOW_BOX(pl), 7); gtk_flow_box_set_column_spacing(GTK_FLOW_BOX(pl), 6); gtk_box_pack_start(GTK_BOX(p), pl, FALSE, FALSE, 0);
    niente_t = spiega(T("Nessuna azione corrisponde.", "No matching action.")); gtk_box_pack_start(GTK_BOX(p), niente_t, FALSE, FALSE, 0); gtk_widget_show(niente_t); gtk_widget_set_no_show_all(niente_t, TRUE);
    Gruppo *g = NULL; for (int i = 0; i < N_AZIONI; i++) if (!AZIONI[i].val) g = nuovo_gruppo(p, TD(AZIONI[i].nome), AZIONI[i].sez); else nuova_riga(g, i, NULL);
    miei = nuovo_gruppo(p, T("Personali", "Custom"), "miei"); GtkWidget *n = gtk_button_new_with_label(T("Aggiungi un comando…", "Add a command…")); gtk_widget_set_halign(n, GTK_ALIGN_START); g_signal_connect(n, "clicked", G_CALLBACK(nuovo_comando), NULL); gtk_box_pack_end(GTK_BOX(miei->w), n, FALSE, FALSE, 0); gtk_widget_show(n);
    for (guint i = 0; i < G_N_ELEMENTS(CAT); i++) { GtkWidget *b = primo ? gtk_radio_button_new_with_label_from_widget(GTK_RADIO_BUTTON(primo), TD(CAT[i].n)) : gtk_radio_button_new_with_label(NULL, TD(CAT[i].n)); if (!primo) primo = b; gtk_toggle_button_set_mode(GTK_TOGGLE_BUTTON(b), FALSE); gtk_style_context_add_class(gtk_widget_get_style_context(b), "pillola"); g_signal_connect(b, "toggled", G_CALLBACK(categoria), (gpointer)CAT[i].c); gtk_container_add(GTK_CONTAINER(pl), b); gtk_widget_set_can_focus(gtk_widget_get_parent(b), FALSE); }
    g_signal_connect(cerca_t, "search-changed", G_CALLBACK(filtra_tasti), NULL); g_signal_connect(solo_t, "toggled", G_CALLBACK(filtra_tasti), NULL); riempi_tasti();
}

/* ---------- margini di XFCE ---------- */
static const struct { const char *nome, *chiave, *prop; } LATI[4] = { { D("Sopra", "Top"), "bordo_sopra", "/general/margin_top" }, { D("Sotto", "Bottom"), "bordo_sotto", "/general/margin_bottom" }, { D("A sinistra", "Left"), "bordo_sinistra", "/general/margin_left" }, { D("A destra", "Right"), "bordo_destra", "/general/margin_right" } };
static GtkWidget *campo_lato[4]; static gboolean riempio;
static gboolean percento(void) { char *u = g_key_file_get_string(fin.kf, "finestre", "bordo_unita", NULL); gboolean r = !g_strcmp0(u, "percento"); g_free(u); return r; }
static int lato_schermo(int i) { GdkWindow *r = gdk_get_default_root_window(); return (i < 2 ? gdk_window_get_height(r) : gdk_window_get_width(r)) * gdk_window_get_scale_factor(r); }      /* i margini di XFCE sono in pixel veri */
static int margine_letto(int i)
{
    GVariant *r = xfconf("GetProperty", g_variant_new("(ss)", "xfwm4", LATI[i].prop), "(v)"), *v = NULL; int n = 0;
    if (r) { g_variant_get(r, "(v)", &v); if (g_variant_is_of_type(v, G_VARIANT_TYPE_INT32)) n = g_variant_get_int32(v); g_variant_unref(v); g_variant_unref(r); }
    return n;
}
static void margine_cambiato(GtkSpinButton *s, gpointer q)
{
    int i = GPOINTER_TO_INT(q); double v = gtk_spin_button_get_value(s); char t[32]; if (riempio) return;
    if (percento()) { g_ascii_formatd(t, sizeof t, "%.1f", v); g_key_file_set_string(fin.kf, "finestre", LATI[i].chiave, t); salva(); return; }      /* lo applica vetro-finestre */
    GVariant *r = xfconf("SetProperty", g_variant_new("(ssv)", "xfwm4", LATI[i].prop, g_variant_new_int32((int)(v + .5))), NULL); if (r) g_variant_unref(r);
}
static void riempi_margini(void)
{
    riempio = TRUE;
    for (int i = 0; i < 4; i++) {
        GtkSpinButton *s = GTK_SPIN_BUTTON(campo_lato[i]); gboolean pc = percento(); int px = margine_letto(i); double v = px;
        if (pc) { char *t = g_key_file_get_string(fin.kf, "finestre", LATI[i].chiave, NULL); v = t ? g_ascii_strtod(t, NULL) : 0; g_free(t); }
        gtk_spin_button_set_digits(s, pc ? 1 : 0); gtk_spin_button_set_increments(s, pc ? .5 : 1, pc ? 5 : 10); gtk_spin_button_set_range(s, 0, pc ? 45 : (int)(lato_schermo(i) * .45)); gtk_spin_button_set_value(s, v);
    }
    riempio = FALSE;
}
static void unita_cambiata(GtkComboBox *c, gpointer x)      /* si cambia unita, non misura */
{
    (void)x; gboolean pc = !g_strcmp0(gtk_combo_box_get_active_id(c), "percento"); if (pc == percento()) return;
    for (int i = 0; pc && i < 4; i++) { char t[32]; g_ascii_formatd(t, sizeof t, "%.1f", margine_letto(i) * 100. / lato_schermo(i)); g_key_file_set_string(fin.kf, "finestre", LATI[i].chiave, t); }
    g_key_file_set_string(fin.kf, "finestre", "bordo_unita", pc ? "percento" : "pixel"); salva(); riempi_margini();
}
static void margini(GtkWidget *p)
{
    GtkWidget *g = gtk_grid_new(), *u = gtk_combo_box_text_new(), *n = gtk_label_new(T("Lo spazio che le finestre lasciano libero lungo i bordi, anche quando le massimizzi. Dove c'è il pannello vale il più grande fra il margine e il pannello.", "The space windows leave free along the edges, even when maximized. Where the panel is, the larger of margin and panel applies.")), *l = gtk_label_new(T("Unità", "Unit"));
    gtk_label_set_xalign(GTK_LABEL(n), 0); gtk_label_set_line_wrap(GTK_LABEL(n), TRUE); gtk_label_set_max_width_chars(GTK_LABEL(n), 80); gtk_style_context_add_class(gtk_widget_get_style_context(n), "spiega"); gtk_grid_set_column_spacing(GTK_GRID(g), 18); gtk_grid_set_row_spacing(GTK_GRID(g), 8);
    gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(u), "pixel", "Pixel"); gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(u), "percento", T("Percentuale dello schermo", "Percentage of the screen")); gtk_combo_box_set_active(GTK_COMBO_BOX(u), percento()); g_signal_connect(u, "changed", G_CALLBACK(unita_cambiata), NULL);
    gtk_label_set_xalign(GTK_LABEL(l), 0); gtk_widget_set_hexpand(l, TRUE); gtk_widget_set_halign(u, GTK_ALIGN_END); gtk_grid_attach(GTK_GRID(g), l, 0, 0, 1, 1); gtk_grid_attach(GTK_GRID(g), u, 1, 0, 1, 1);
    for (int i = 0; i < 4; i++) { l = gtk_label_new(TD(LATI[i].nome)); gtk_label_set_xalign(GTK_LABEL(l), 0); campo_lato[i] = gtk_spin_button_new_with_range(0, 100, 1); gtk_widget_set_halign(campo_lato[i], GTK_ALIGN_END); g_signal_connect(campo_lato[i], "value-changed", G_CALLBACK(margine_cambiato), GINT_TO_POINTER(i)); gtk_grid_attach(GTK_GRID(g), l, 0, i + 1, 1, 1); gtk_grid_attach(GTK_GRID(g), campo_lato[i], 1, i + 1, 1, 1); }
    gtk_box_pack_start(GTK_BOX(p), titolo(T("Margini dello schermo (XFCE)", "Screen margins (XFCE)")), FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(p), n, FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(p), g, FALSE, FALSE, 0); riempi_margini();
}

/* ---------- sfondo: galleria ---------- */
static GList *carte;          /* una per scena, con "scena" come nome */
#define CARTA_L 208
#define CARTA_A 117
static GList *segni_rot;      /* i pulsanti di spunta sulle miniature */
static GtkWidget *conto_rot, *riga_scelti; static void aggiorna_rot(void);
static char *monitor_scelto;      /* con sfondi diversi: quello che si sta cambiando */
static gboolean diversi(void) { char *s = g_key_file_get_string(sfo.kf, "sfondo", "monitor", NULL); gboolean r = s && !strcmp(g_strstrip(s), "diversi"); g_free(s); return r && monitor_scelto; }
static char *chiave_stile(void) { return diversi() ? g_strconcat("stile@", monitor_scelto, NULL) : g_strdup("stile"); }
static void segna_scelta(void)
{
    char *k = chiave_stile(), *v = g_key_file_get_string(sfo.kf, "sfondo", k, NULL); g_free(k); if (!v) v = g_key_file_get_string(sfo.kf, "sfondo", "stile", NULL);
    for (GList *l = carte; l; l = l->next) { GtkStyleContext *c = gtk_widget_get_style_context(l->data); if (!g_strcmp0(g_strstrip(v ? v : (v = g_strdup("vivo"))), g_object_get_data(l->data, "scena"))) gtk_style_context_add_class(c, "scelta"); else gtk_style_context_remove_class(c, "scelta"); }
    g_free(v);
}
static void scegli_scena(GtkFlowBox *f, GtkFlowBoxChild *w, gpointer x) { (void)f; (void)x; char *k = chiave_stile(); g_key_file_set_string(sfo.kf, "sfondo", k, g_object_get_data(G_OBJECT(w), "scena")); g_free(k); segna_scelta(); salva(); }
static gboolean in_elenco(const char *nome)
{
    char *s = g_key_file_get_string(sfo.kf, "sfondo", "rotazione", NULL), **v = g_strsplit(s ? s : "", ",", -1); gboolean r = g_strv_contains((const char *const *)v, nome); g_strfreev(v); g_free(s);
    return r;
}
static void ruota(GtkToggleButton *b, gpointer x)
{
    (void)x; char *s = g_key_file_get_string(sfo.kf, "sfondo", "rotazione", NULL), **v = g_strsplit(s ? s : "", ",", -1); const char *n = g_object_get_data(G_OBJECT(b), "scena"); GString *t = g_string_new(NULL);
    for (int i = 0; v[i]; i++) if (*v[i] && strcmp(v[i], n)) g_string_append_printf(t, "%s%s", t->len ? "," : "", v[i]);
    if (gtk_toggle_button_get_active(b)) g_string_append_printf(t, "%s%s", t->len ? "," : "", n);
    g_key_file_set_string(sfo.kf, "sfondo", "rotazione", t->str); g_string_free(t, TRUE); g_strfreev(v); g_free(s); salva(); aggiorna_rot();
}
static GtkWidget *miniatura(const char *nome)
{
    char *f = g_strdup_printf("%s/vetro/anteprime/%s.ppm", g_get_user_data_dir(), nome); GdkPixbuf *p = gdk_pixbuf_new_from_file_at_scale(f, CARTA_L, CARTA_A, FALSE, NULL); g_free(f);
    cairo_surface_t *s = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, CARTA_L, CARTA_A); cairo_t *c = cairo_create(s); double r = 10;
    cairo_arc(c, CARTA_L - r, r, r, -G_PI / 2, 0); cairo_arc(c, CARTA_L - r, CARTA_A - r, r, 0, G_PI / 2); cairo_arc(c, r, CARTA_A - r, r, G_PI / 2, G_PI); cairo_arc(c, r, r, r, G_PI, G_PI * 1.5); cairo_close_path(c);
    if (p) { gdk_cairo_set_source_pixbuf(c, p, 0, 0); g_object_unref(p); } else cairo_set_source_rgba(c, .5, .5, .5, .2);
    cairo_fill(c); cairo_destroy(c); GtkWidget *w = gtk_image_new_from_surface(s); cairo_surface_destroy(s);
    return w;
}
static void galleria(GtkWidget *p)
{
    char *cmd = g_strdup_printf("%s/.local/bin/vetro-sfondo --elenco", g_get_home_dir()), *out = NULL, *gruppo = NULL; GtkWidget *f = NULL;
    g_list_free(carte); carte = NULL; g_list_free(segni_rot); segni_rot = NULL;
    if (!g_spawn_command_line_sync(cmd, &out, NULL, NULL, NULL)) out = g_strdup("");
    char **r = g_strsplit(out, "\n", -1); g_free(cmd); g_free(out);
    for (int i = 0; r[i]; i++) {
        char **v = g_strsplit(r[i], "|", 3);
        if (g_strv_length(v) == 3) {
            if (g_strcmp0(gruppo, v[2])) {
                g_free(gruppo); gruppo = g_strdup(v[2]); gtk_box_pack_start(GTK_BOX(p), titolo(gruppo), FALSE, FALSE, 0);
                f = gtk_flow_box_new(); gtk_flow_box_set_selection_mode(GTK_FLOW_BOX(f), GTK_SELECTION_NONE); gtk_flow_box_set_homogeneous(GTK_FLOW_BOX(f), TRUE); gtk_flow_box_set_max_children_per_line(GTK_FLOW_BOX(f), 8); gtk_flow_box_set_min_children_per_line(GTK_FLOW_BOX(f), 1);
                gtk_flow_box_set_column_spacing(GTK_FLOW_BOX(f), 8); gtk_flow_box_set_row_spacing(GTK_FLOW_BOX(f), 8); gtk_widget_set_halign(f, GTK_ALIGN_START); g_signal_connect(f, "child-activated", G_CALLBACK(scegli_scena), NULL); gtk_box_pack_start(GTK_BOX(p), f, FALSE, FALSE, 0);
            }
            GtkWidget *w = gtk_flow_box_child_new(), *b = gtk_box_new(GTK_ORIENTATION_VERTICAL, 5), *o = gtk_overlay_new(), *t = gtk_toggle_button_new(), *l = gtk_label_new(v[1]);
            gtk_container_add(GTK_CONTAINER(o), miniatura(v[0])); gtk_container_add(GTK_CONTAINER(t), gtk_image_new_from_icon_name("object-select-symbolic", GTK_ICON_SIZE_MENU));
            gtk_widget_set_halign(t, GTK_ALIGN_END); gtk_widget_set_valign(t, GTK_ALIGN_START); gtk_widget_set_tooltip_text(t, T("Usa nel cambio automatico", "Use in automatic rotation")); gtk_style_context_add_class(gtk_widget_get_style_context(t), "ruota");
            gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(t), in_elenco(v[0])); g_object_set_data_full(G_OBJECT(t), "scena", g_strdup(v[0]), g_free); g_signal_connect(t, "toggled", G_CALLBACK(ruota), NULL); gtk_overlay_add_overlay(GTK_OVERLAY(o), t); g_object_set_data_full(G_OBJECT(t), "gruppo", g_strdup(v[2]), g_free); segni_rot = g_list_append(segni_rot, t); gtk_widget_show_all(t); gtk_widget_set_no_show_all(t, TRUE);
            gtk_box_pack_start(GTK_BOX(b), o, FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(b), l, FALSE, FALSE, 0); gtk_container_add(GTK_CONTAINER(w), b);
            gtk_style_context_add_class(gtk_widget_get_style_context(w), "scena"); g_object_set_data_full(G_OBJECT(w), "scena", g_strdup(v[0]), g_free); gtk_container_add(GTK_CONTAINER(f), w); carte = g_list_prepend(carte, w);
        }
        g_strfreev(v);
    }
    g_strfreev(r); g_free(gruppo); segna_scelta();
}

/* ---------- sfondo: cambio automatico ---------- */
static gboolean sfo_e(const char *k, const char *v, gboolean se_manca) { char *s = g_key_file_get_string(sfo.kf, "sfondo", k, NULL); gboolean r = s && *g_strstrip(s) ? !strcmp(s, v) : se_manca; g_free(s); return r; }
static gboolean solo_scelti(void) { char *s = g_key_file_get_string(sfo.kf, "sfondo", "rotazione", NULL); gboolean pieno = s && *g_strstrip(s); g_free(s); return sfo_e("fra", "scelti", pieno); }
static int minuti(const char *k) { return g_key_file_get_integer(sfo.kf, "sfondo", k, NULL); }
static void aggiorna_rot(void)      /* spunte visibili solo quando servono, e il conto */
{
    int n = 0, tot = 0; gboolean mostra = minuti("alterna") > 0 && solo_scelti();
    for (GList *l = segni_rot; l; l = l->next) { tot++; n += gtk_toggle_button_get_active(l->data); gtk_widget_set_visible(l->data, mostra); }
    if (!conto_rot) return;
    char *t = n ? g_strdup_printf(n == 1 ? T("%d scelto su %d", "%d of %d chosen") : T("%d scelti su %d", "%d of %d chosen"), n, tot) : g_strdup(T("Nessuno scelto: per ora girano tutti", "None chosen: all of them rotate for now")); gtk_label_set_text(GTK_LABEL(conto_rot), t); g_free(t);
    gtk_widget_set_visible(riga_scelti, mostra);
}
static void rot_acceso(GtkSwitch *w, GParamSpec *x, GtkWidget *resto)
{
    (void)x; gboolean si = gtk_switch_get_active(w); int m = minuti("minuti"); g_key_file_set_integer(sfo.kf, "sfondo", "alterna", si ? m > 0 ? m : 10 : 0); gtk_widget_set_sensitive(resto, si); salva(); aggiorna_rot();
}
static void rot_minuti(GtkSpinButton *b, GtkSwitch *w) { int m = gtk_spin_button_get_value_as_int(b); g_key_file_set_integer(sfo.kf, "sfondo", "minuti", m); if (gtk_switch_get_active(w)) g_key_file_set_integer(sfo.kf, "sfondo", "alterna", m); salva(); }
static void rot_combo(GtkComboBox *c, const char *k) { g_key_file_set_string(sfo.kf, "sfondo", k, gtk_combo_box_get_active_id(c)); salva(); aggiorna_rot(); }
static void rot_gruppo(GtkWidget *b, gpointer x)      /* tutto un gruppo; se c'era gia tutto, lo toglie */
{
    (void)x; const char *g = g_object_get_data(G_OBJECT(b), "gruppo"); gboolean manca = FALSE;
    for (GList *l = segni_rot; l && g; l = l->next) manca |= !strcmp(g, g_object_get_data(l->data, "gruppo")) && !gtk_toggle_button_get_active(l->data);
    for (GList *l = segni_rot; l; l = l->next) if (!g || !strcmp(g, g_object_get_data(l->data, "gruppo"))) gtk_toggle_button_set_active(l->data, manca);
}
static void riga_rot(GtkWidget *g, int r, const char *t, GtkWidget *w) { GtkWidget *l = gtk_label_new(t); gtk_label_set_xalign(GTK_LABEL(l), 0); gtk_widget_set_hexpand(l, TRUE); gtk_widget_set_halign(w, GTK_ALIGN_END); gtk_grid_attach(GTK_GRID(g), l, 0, r, 1, 1); gtk_grid_attach(GTK_GRID(g), w, 1, r, 1, 1); }
static GtkWidget *scelta_rot(const char *k, const char *a, const char *ta, const char *b, const char *tb, gboolean seconda) { GtkWidget *c = gtk_combo_box_text_new(); gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(c), a, ta); gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(c), b, tb); gtk_combo_box_set_active(GTK_COMBO_BOX(c), seconda); g_signal_connect(c, "changed", G_CALLBACK(rot_combo), (gpointer)k); return c; }
static void cambio_automatico(GtkWidget *p)
{
    GtkWidget *s = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10), *o = gtk_grid_new(), *g = gtk_grid_new(), *sw = gtk_switch_new(), *m = gtk_spin_button_new_with_range(1, 1440, 1); int v = minuti("alterna"), u = minuti("minuti");
    gtk_style_context_add_class(gtk_widget_get_style_context(s), "zona"); gtk_style_context_add_class(gtk_widget_get_style_context(s), "riquadro"); gtk_grid_set_row_spacing(GTK_GRID(g), 8); gtk_box_pack_start(GTK_BOX(p), s, FALSE, FALSE, 0);
    gtk_switch_set_active(GTK_SWITCH(sw), v > 0); gtk_spin_button_set_value(GTK_SPIN_BUTTON(m), v > 0 ? v : u > 0 ? u : 10); gtk_widget_set_valign(sw, GTK_ALIGN_CENTER); riga_rot(o, 0, T("Cambia sfondo da solo", "Change wallpaper automatically"), sw);
    riga_rot(g, 0, T("Ogni quanti minuti", "Every how many minutes"), m); riga_rot(g, 1, T("Scegli fra", "Choose from"), scelta_rot("fra", "tutti", T("Tutti gli sfondi", "All wallpapers"), "scelti", T("Solo quelli che scelgo", "Only the ones I choose"), solo_scelti())); riga_rot(g, 2, T("Ordine", "Order"), scelta_rot("ordine", "elenco", T("Uno dopo l'altro", "One after the other"), "caso", T("A caso", "Random"), sfo_e("ordine", "caso", FALSE)));
    riga_scelti = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8); conto_rot = gtk_label_new(NULL); GtkWidget *f = gtk_flow_box_new(), *n = gtk_label_new(T("Spunta le miniature qui sotto, oppure aggiungi un gruppo intero:", "Tick the thumbnails below, or add a whole group:")); const char *pr = NULL;
    gtk_flow_box_set_selection_mode(GTK_FLOW_BOX(f), GTK_SELECTION_NONE); gtk_flow_box_set_max_children_per_line(GTK_FLOW_BOX(f), 12); gtk_label_set_xalign(GTK_LABEL(conto_rot), 0); gtk_label_set_xalign(GTK_LABEL(n), 0); gtk_style_context_add_class(gtk_widget_get_style_context(conto_rot), "titolo"); gtk_style_context_add_class(gtk_widget_get_style_context(n), "spiega");
    for (GList *l = segni_rot; ; l = l->next) { const char *gr = l ? g_object_get_data(l->data, "gruppo") : NULL; if (!l || g_strcmp0(pr, gr)) { GtkWidget *b = gtk_button_new_with_label(l ? gr : T("Togli tutti", "Remove all")); g_object_set_data_full(G_OBJECT(b), "gruppo", g_strdup(gr), g_free); g_signal_connect(b, "clicked", G_CALLBACK(rot_gruppo), NULL); gtk_container_add(GTK_CONTAINER(f), b); pr = gr; } if (!l) break; }
    gtk_box_pack_start(GTK_BOX(riga_scelti), conto_rot, FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(riga_scelti), n, FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(riga_scelti), f, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(s), o, FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(s), g, FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(s), riga_scelti, FALSE, FALSE, 0); gtk_widget_show_all(riga_scelti); gtk_widget_set_no_show_all(riga_scelti, TRUE);
    gtk_widget_set_sensitive(g, v > 0); g_signal_connect(sw, "notify::active", G_CALLBACK(rot_acceso), g); g_signal_connect(m, "value-changed", G_CALLBACK(rot_minuti), sw); aggiorna_rot();
}

/* ---------- sfondo: piu monitor ---------- */
static void quale_monitor(GtkComboBox *c, gpointer x) { (void)x; g_free(monitor_scelto); monitor_scelto = g_strdup(gtk_combo_box_get_active_id(c)); segna_scelta(); }
static void modo_monitor(GtkComboBox *c, GtkWidget *riga) { g_key_file_set_string(sfo.kf, "sfondo", "monitor", gtk_combo_box_get_active_id(c)); gtk_widget_set_visible(riga, diversi()); segna_scelta(); salva(); }
static void piu_monitor(GtkWidget *p)      /* si vede solo se i monitor sono almeno due */
{
    char *cmd = g_strdup_printf("%s/.local/bin/vetro-sfondo --schermi", g_get_home_dir()), *out = NULL; g_spawn_command_line_sync(cmd, &out, NULL, NULL, NULL); g_free(cmd);
    char **r = g_strsplit(out ? g_strstrip(out) : "", "\n", -1); g_free(out); int n = g_strv_length(r); gboolean trovato = FALSE;
    if (n < 2) { g_strfreev(r); g_free(monitor_scelto); monitor_scelto = NULL; segna_scelta(); return; }
    GtkWidget *s = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10), *g = gtk_grid_new(), *g2 = gtk_grid_new(), *m = gtk_combo_box_text_new(), *q = gtk_combo_box_text_new();
    gtk_style_context_add_class(gtk_widget_get_style_context(s), "zona"); gtk_style_context_add_class(gtk_widget_get_style_context(s), "riquadro"); gtk_box_pack_start(GTK_BOX(p), s, FALSE, FALSE, 0);
    gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(m), "uguali", T("Lo stesso su tutti", "The same on all")); gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(m), "diversi", T("Uno per ogni monitor", "One for each monitor")); gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(m), "unico", T("Un'immagine sola su tutti", "A single image across all"));
    for (int i = 0; i < n; i++) { char **v = g_strsplit(r[i], "|", 3); if (g_strv_length(v) == 3) { char *t = g_strdup_printf("%d · %s · %s×%s", i + 1, v[0], v[1], v[2]); gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(q), v[0], t); g_free(t); trovato |= !g_strcmp0(v[0], monitor_scelto); if (!i && !monitor_scelto) { monitor_scelto = g_strdup(v[0]); trovato = TRUE; } } g_strfreev(v); }
    if (!trovato) { char **v = g_strsplit(r[0], "|", 3); g_free(monitor_scelto); monitor_scelto = g_strdup(v[0]); g_strfreev(v); }
    char *a = g_key_file_get_string(sfo.kf, "sfondo", "monitor", NULL); if (!a || !gtk_combo_box_set_active_id(GTK_COMBO_BOX(m), g_strstrip(a))) gtk_combo_box_set_active(GTK_COMBO_BOX(m), 0); g_free(a);
    gtk_combo_box_set_active_id(GTK_COMBO_BOX(q), monitor_scelto); riga_rot(g, 0, T("Sfondo sui monitor", "Wallpaper on the monitors"), m); riga_rot(g2, 0, T("Monitor da cambiare", "Monitor to change"), q);
    gtk_box_pack_start(GTK_BOX(s), g, FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(s), g2, FALSE, FALSE, 0); gtk_widget_show_all(g2); gtk_widget_set_no_show_all(g2, TRUE); gtk_widget_set_visible(g2, diversi());
    g_signal_connect(m, "changed", G_CALLBACK(modo_monitor), g2); g_signal_connect(q, "changed", G_CALLBACK(quale_monitor), NULL); g_strfreev(r); segna_scelta();
}

/* ---------- sistema ---------- */
static const struct { const char *nome, *prog, *arg; } SERVIZI[] = { { D("Pannello e menu", "Panel and menu"), "vetro-pannello", "" }, { D("Sfondo animato", "Animated wallpaper"), "vetro-sfondo", "" }, { D("Finestre: angoli, aggancio, regole", "Windows: corners, snapping, rules"), "vetro-finestre", "angoli" }, { D("Custode delle scorciatoie", "Shortcut keeper"), "vetro-scorciatoie", "servizio" } };
static gboolean gira(int i)      /* il processo c'e, e non e questa finestra */
{
    char *c = g_strdup_printf("pgrep -u %u -f '^%s/.local/bin/%s( %s)?$'", (unsigned)getuid(), g_get_home_dir(), SERVIZI[i].prog, SERVIZI[i].arg); int st = 1; char *o = NULL; g_spawn_command_line_sync(c, &o, NULL, &st, NULL); g_free(o); g_free(c);
    return st == 0;
}
static gboolean aggiorna_stato(gpointer l) { gtk_label_set_text(GTK_LABEL(l), gira(GPOINTER_TO_INT(g_object_get_data(G_OBJECT(l), "i"))) ? T("attivo", "running") : T("fermo", "stopped")); g_object_unref(l); return G_SOURCE_REMOVE; }
static void riavvia(GtkWidget *b, GtkWidget *l)
{
    (void)b; int i = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(l), "i")); const char *h = g_get_home_dir();
    char *c = g_strdup_printf("pkill -u %u -f '^%s/.local/bin/%s( %s)?$'; sleep .5; exec '%s/.local/bin/%s' %s", (unsigned)getuid(), h, SERVIZI[i].prog, SERVIZI[i].arg, h, SERVIZI[i].prog, SERVIZI[i].arg);
    gtk_label_set_text(GTK_LABEL(l), T("riavvio…", "restarting…")); vetro_lancia(c); g_free(c); g_timeout_add(1600, aggiorna_stato, g_object_ref(l));
}
static void apri_app(GtkWidget *b, GAppInfo *a) { GdkAppLaunchContext *x = gdk_display_get_app_launch_context(gtk_widget_get_display(b)); g_app_info_launch(a, NULL, G_APP_LAUNCH_CONTEXT(x), NULL); g_object_unref(x); }
/* Le icone Vetro si accendono e si spengono; spente torna il tema che c'era prima di Vetro. */
static char *leggi_icone(void) { char *o = NULL; g_spawn_command_line_sync("xfconf-query -c xsettings -p /Net/IconThemeName", &o, NULL, NULL, NULL); return g_strstrip(o ? o : g_strdup("")); }
static void cambia_icone(GtkSwitch *w, GParamSpec *x, gpointer d)
{
    (void)x; (void)d; char *t = NULL;
    if (gtk_switch_get_active(w)) t = g_strdup("Vetro");
    else {
        char *f = g_build_filename(g_get_user_data_dir(), "vetro", "prima", "valori", NULL), *s = NULL; g_file_get_contents(f, &s, NULL, NULL); g_free(f); char **r = g_strsplit(s ? s : "", "\n", -1); g_free(s);
        for (int i = 0; r[i]; i++) if (g_str_has_prefix(r[i], "xsettings|/Net/IconThemeName|string|")) { g_free(t); t = g_strdup(strrchr(r[i], '|') + 1); }
        g_strfreev(r); if (!t || !*t || !strcmp(t, "Vetro")) { g_free(t); t = g_strdup("Adwaita"); }
    }
    char *v[] = { "xfconf-query", "-c", "xsettings", "-p", "/Net/IconThemeName", "-n", "-t", "string", "-s", t, NULL }; g_spawn_sync(NULL, v, NULL, G_SPAWN_SEARCH_PATH, NULL, NULL, NULL, NULL, NULL, NULL); g_free(t);
}
static void interruttore_icone(GtkWidget *p)
{
    char *tema = g_build_filename(g_get_user_data_dir(), "icons", "Vetro", "index.theme", NULL);
    if (g_file_test(tema, G_FILE_TEST_EXISTS)) {
        GtkWidget *q = gtk_grid_new(), *w = gtk_switch_new(); char *t = leggi_icone(); gtk_switch_set_active(GTK_SWITCH(w), !strcmp(t, "Vetro")); g_free(t); gtk_widget_set_valign(w, GTK_ALIGN_CENTER);
        riga_rot(q, 0, T("Icone Vetro", "Vetro icons"), w); gtk_box_pack_start(GTK_BOX(p), q, FALSE, FALSE, 0); g_signal_connect(w, "notify::active", G_CALLBACK(cambia_icone), NULL);
    }
    g_free(tema);
}
static void pagina_sistema(GtkWidget *p)
{
    gtk_box_pack_start(GTK_BOX(p), titolo(T("Componenti di Vetro", "Vetro components")), FALSE, FALSE, 0); GtkWidget *g = gtk_grid_new(); gtk_grid_set_column_spacing(GTK_GRID(g), 18); gtk_grid_set_row_spacing(GTK_GRID(g), 8); gtk_box_pack_start(GTK_BOX(p), g, FALSE, FALSE, 0);
    for (int i = 0; i < (int)G_N_ELEMENTS(SERVIZI); i++) {
        GtkWidget *n = gtk_label_new(TD(SERVIZI[i].nome)), *l = gtk_label_new(gira(i) ? T("attivo", "running") : T("fermo", "stopped")), *b = gtk_button_new_with_label(T("Riavvia", "Restart")); gtk_label_set_xalign(GTK_LABEL(n), 0); gtk_widget_set_hexpand(n, TRUE);
        g_object_set_data(G_OBJECT(l), "i", GINT_TO_POINTER(i)); g_signal_connect(b, "clicked", G_CALLBACK(riavvia), l); gtk_grid_attach(GTK_GRID(g), n, 0, i, 1, 1); gtk_grid_attach(GTK_GRID(g), l, 1, i, 1, 1); gtk_grid_attach(GTK_GRID(g), b, 2, i, 1, 1);
    }
    char *q5 = g_find_program_in_path("qt5ct"), *q6 = g_find_program_in_path("qt6ct");
    if (!q5 || !q6) { GtkWidget *l = gtk_label_new(T("I programmi Qt (per esempio VLC o KeePassXC) prendono i colori di Vetro se installi i pacchetti qt5ct e qt6ct, poi esci e rientra.", "Qt programs (for example VLC or KeePassXC) take the Vetro colors if you install the qt5ct and qt6ct packages, then log out and back in.")); gtk_label_set_xalign(GTK_LABEL(l), 0); gtk_label_set_line_wrap(GTK_LABEL(l), TRUE); gtk_label_set_max_width_chars(GTK_LABEL(l), 80); gtk_style_context_add_class(gtk_widget_get_style_context(l), "spiega"); gtk_box_pack_start(GTK_BOX(p), l, FALSE, FALSE, 0); } g_free(q5); g_free(q6);
    gtk_box_pack_start(GTK_BOX(p), titolo(T("Altre impostazioni del computer", "Other computer settings")), FALSE, FALSE, 0);
    static const char *id[] = { "xfce-display-settings", "pavucontrol", "xfce-keyboard-settings", "xfce-mouse-settings", "xfce4-power-manager-settings", "nm-connection-editor", "blueman-manager", "xfce-ui-settings", "xfce4-notifyd-config", "xfce-session-settings", "xfwm4-settings", "xfce-wm-settings", "xfce-workspaces-settings", "lightdm-settings", "mintupdate" };
    GtkWidget *f = gtk_flow_box_new(); gtk_flow_box_set_selection_mode(GTK_FLOW_BOX(f), GTK_SELECTION_NONE); gtk_flow_box_set_homogeneous(GTK_FLOW_BOX(f), TRUE); gtk_flow_box_set_max_children_per_line(GTK_FLOW_BOX(f), 3); gtk_flow_box_set_min_children_per_line(GTK_FLOW_BOX(f), 3); gtk_box_pack_start(GTK_BOX(p), f, FALSE, FALSE, 0);
    for (guint i = 0; i < G_N_ELEMENTS(id); i++) {
        char *n = g_strconcat(id[i], ".desktop", NULL); GDesktopAppInfo *a = g_desktop_app_info_new(n); g_free(n); if (!a) continue;
        GIcon *ic = g_app_info_get_icon(G_APP_INFO(a)); GtkWidget *b = gtk_button_new(), *x = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 9), *im = ic ? gtk_image_new_from_gicon(ic, GTK_ICON_SIZE_BUTTON) : gtk_image_new(), *l = gtk_label_new(g_app_info_get_display_name(G_APP_INFO(a)));
        gtk_image_set_pixel_size(GTK_IMAGE(im), 20); gtk_label_set_ellipsize(GTK_LABEL(l), PANGO_ELLIPSIZE_END); gtk_label_set_xalign(GTK_LABEL(l), 0); gtk_box_pack_start(GTK_BOX(x), im, FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(x), l, TRUE, TRUE, 0); gtk_container_add(GTK_CONTAINER(b), x);
        g_signal_connect_data(b, "clicked", G_CALLBACK(apri_app), a, (GClosureNotify)(void (*)(void))g_object_unref, 0); gtk_container_add(GTK_CONTAINER(f), b);
    }
}

/* ---------- copie delle scorciatoie ---------- */
static char *custode(const char *arg) { char *c = g_strdup_printf("%s/.local/bin/vetro-scorciatoie %s", g_get_home_dir(), arg), *o = NULL; g_spawn_command_line_sync(c, &o, NULL, NULL, NULL); g_free(c); return o ? o : g_strdup(""); }
static void copie(void)
{
    char *o = custode("copie"), **v = g_strsplit(g_strstrip(o), "\n", -1);
    GtkWidget *d = gtk_dialog_new_with_buttons(T("Copie delle scorciatoie", "Shortcut backups"), GTK_WINDOW(finestra), GTK_DIALOG_MODAL, T("Annulla", "Cancel"), GTK_RESPONSE_CANCEL, T("Ripristina", "Restore"), GTK_RESPONSE_OK, NULL), *b = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12), *c = gtk_combo_box_text_new(), *l = gtk_label_new(T("Scegli la copia da rimettere. Le scorciatoie di adesso verranno sostituite.", "Choose the backup to restore. The current shortcuts will be replaced."));
    for (int i = 0; v[i]; i++) if (*v[i]) gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(c), v[i]);
    gtk_combo_box_set_active(GTK_COMBO_BOX(c), 0); g_object_set(b, "margin", 20, NULL); gtk_box_pack_start(GTK_BOX(b), l, FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(b), c, FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(gtk_dialog_get_content_area(GTK_DIALOG(d))), b, TRUE, TRUE, 0); gtk_widget_show_all(d);
    char *s = NULL; if (gtk_dialog_run(GTK_DIALOG(d)) == GTK_RESPONSE_OK) s = gtk_combo_box_text_get_active_text(GTK_COMBO_BOX_TEXT(c));
    gtk_widget_destroy(d);
    if (s) { char *q = g_shell_quote(s), *a = g_strconcat("ripristina ", q, NULL); g_free(custode(a)); g_free(a); g_free(q); riempi_tasti(); }
    g_free(s); g_strfreev(v); g_free(o);
}

/* ---------- regole per applicazione ---------- */
static const char *const POSTI[] = { "", "ingrandita", "piena", "centro", "sinistra", "destra", "sopra", "sotto", "terzo-sinistra", "terzo-centro", "terzo-destra", "due-terzi-sinistra", "due-terzi-destra", "alto-sinistra", "alto-destra", "basso-sinistra", "basso-destra" };
static const char *const POSTI_N[] = { D("Dove vuole", "Wherever it likes"), D("Ingrandita", "Maximized"), D("Tutto lo spazio", "Full area"), D("Al centro", "Centered"), D("Metà sinistra", "Left half"), D("Metà destra", "Right half"), D("Metà superiore", "Top half"), D("Metà inferiore", "Bottom half"), D("Terzo sinistro", "Left third"), D("Terzo centrale", "Center third"), D("Terzo destro", "Right third"), D("Due terzi a sinistra", "Left two thirds"), D("Due terzi a destra", "Right two thirds"), D("In alto a sinistra", "Top left"), D("In alto a destra", "Top right"), D("In basso a sinistra", "Bottom left"), D("In basso a destra", "Bottom right") };
static GtkWidget *spiega(const char *t) { GtkWidget *l = gtk_label_new(t); gtk_label_set_xalign(GTK_LABEL(l), 0); gtk_label_set_line_wrap(GTK_LABEL(l), TRUE); gtk_label_set_max_width_chars(GTK_LABEL(l), 80); gtk_style_context_add_class(gtk_widget_get_style_context(l), "spiega"); return l; }
static void regola_cambiata(GtkWidget *w, GtkWidget *r)
{
    (void)w; const char *k = g_object_get_data(G_OBJECT(r), "classe"); GtkWidget *s = g_object_get_data(G_OBJECT(r), "spazio"), *z = g_object_get_data(G_OBJECT(r), "zona"); char *v = g_strdup_printf("%d|%s", gtk_combo_box_get_active(GTK_COMBO_BOX(s)), gtk_combo_box_get_active_id(GTK_COMBO_BOX(z))); g_key_file_set_string(reg.kf, "regole", k, v); g_free(v); salva();
}
static void regola_via(GtkWidget *w, GtkWidget *r) { (void)w; g_key_file_remove_key(reg.kf, "regole", g_object_get_data(G_OBJECT(r), "classe"), NULL); salva(); gtk_widget_destroy(r); }
static void riga_regola(GtkWidget *box, const char *classe)
{
    char *v = g_key_file_get_string(reg.kf, "regole", classe, NULL), *b = v ? strchr(v, '|') : NULL; int sp = v ? atoi(v) : 0; GtkWidget *r = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8), *l = gtk_label_new(classe), *s = gtk_combo_box_text_new(), *z = gtk_combo_box_text_new(), *x = gtk_button_new_from_icon_name("list-remove-symbolic", GTK_ICON_SIZE_BUTTON); if (b) g_strstrip(++b);
    gtk_label_set_xalign(GTK_LABEL(l), 0); gtk_label_set_ellipsize(GTK_LABEL(l), PANGO_ELLIPSIZE_END); gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(s), T("Spazio in uso", "Current workspace")); for (int i = 1; i <= 10; i++) { char t[24]; g_snprintf(t, sizeof t, T("Spazio %d", "Workspace %d"), i); gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(s), t); } gtk_combo_box_set_active(GTK_COMBO_BOX(s), CLAMP(sp, 0, 10));
    for (guint i = 0; i < G_N_ELEMENTS(POSTI); i++) gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(z), POSTI[i], TD(POSTI_N[i])); if (!gtk_combo_box_set_active_id(GTK_COMBO_BOX(z), b ? b : "")) gtk_combo_box_set_active(GTK_COMBO_BOX(z), 0);
    g_object_set_data_full(G_OBJECT(r), "classe", g_strdup(classe), g_free); g_object_set_data(G_OBJECT(r), "spazio", s); g_object_set_data(G_OBJECT(r), "zona", z); g_signal_connect(s, "changed", G_CALLBACK(regola_cambiata), r); g_signal_connect(z, "changed", G_CALLBACK(regola_cambiata), r); g_signal_connect(x, "clicked", G_CALLBACK(regola_via), r); gtk_widget_set_tooltip_text(x, T("Togli la regola", "Remove the rule"));
    gtk_box_pack_start(GTK_BOX(r), l, TRUE, TRUE, 0); gtk_box_pack_start(GTK_BOX(r), s, FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(r), z, FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(r), x, FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(box), r, FALSE, FALSE, 0); gtk_widget_show_all(r); g_free(v);
}
static void regola_nuova(GtkWidget *w, GtkWidget *box)
{
    GtkWidget *e = g_object_get_data(G_OBJECT(w), "campo"); char *t = gtk_combo_box_text_get_active_text(GTK_COMBO_BOX_TEXT(e)); if (t) { g_strstrip(t); g_strdelimit(t, "=[]#", ' '); g_strstrip(t); }
    if (t && *t && !g_key_file_has_key(reg.kf, "regole", t, NULL)) { g_key_file_set_string(reg.kf, "regole", t, "0|"); salva(); riga_regola(box, t); gtk_entry_set_text(GTK_ENTRY(gtk_bin_get_child(GTK_BIN(e))), ""); } g_free(t);
}
static void regole(GtkWidget *p)
{
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6), *x = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8), *e = gtk_combo_box_text_new_with_entry(), *b = gtk_button_new_with_label(T("Aggiungi una regola", "Add a rule")); gtk_box_pack_start(GTK_BOX(p), titolo(T("Regole per applicazione", "Application rules")), FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(p), spiega(T("Decidono spazio e posizione di un'applicazione quando si apre. Scegli fra quelle aperte adesso oppure scrivi il nome.", "They set the workspace and position of an application when it opens. Pick one that is open now, or type its name.")), FALSE, FALSE, 0);
    char **k = g_key_file_get_keys(reg.kf, "regole", NULL, NULL); for (int i = 0; k && k[i]; i++) riga_regola(box, k[i]); g_strfreev(k);
    WnckScreen *s = wnck_screen_get_default(); wnck_screen_force_update(s); GHashTable *h = g_hash_table_new(g_str_hash, g_str_equal); for (GList *l = wnck_screen_get_windows(s); l; l = l->next) { const char *c = wnck_window_get_class_group_name(l->data); if (c && *c && !wnck_window_is_skip_tasklist(l->data) && !g_str_has_prefix(c, "vetro") && !g_str_has_prefix(c, "Vetro") && g_hash_table_add(h, (gpointer)c)) gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(e), c); } g_hash_table_destroy(h);
    gtk_entry_set_placeholder_text(GTK_ENTRY(gtk_bin_get_child(GTK_BIN(e))), T("Per esempio: firefox", "For example: firefox")); g_object_set_data(G_OBJECT(b), "campo", e); g_signal_connect(b, "clicked", G_CALLBACK(regola_nuova), box); gtk_box_pack_start(GTK_BOX(x), e, TRUE, TRUE, 0); gtk_box_pack_start(GTK_BOX(x), b, FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(p), box, FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(p), x, FALSE, FALSE, 0);
}

/* ---------- ambienti ---------- */
static char *amb_scelto;
static char *chiedi_nome(const char *tit, const char *ora)
{
    GtkWidget *d = gtk_dialog_new_with_buttons(tit, GTK_WINDOW(finestra), GTK_DIALOG_MODAL, T("Annulla", "Cancel"), GTK_RESPONSE_CANCEL, T("Va bene", "OK"), GTK_RESPONSE_OK, NULL), *e = gtk_entry_new(), *l = gtk_label_new(T("Nome dell'ambiente", "Environment name")), *no = gtk_label_new(NULL), *b = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10); char *r = NULL;
    gtk_entry_set_text(GTK_ENTRY(e), ora ? ora : ""); gtk_entry_set_max_length(GTK_ENTRY(e), 40); gtk_entry_set_activates_default(GTK_ENTRY(e), TRUE); gtk_dialog_set_default_response(GTK_DIALOG(d), GTK_RESPONSE_OK); gtk_label_set_xalign(GTK_LABEL(l), 0); gtk_label_set_xalign(GTK_LABEL(no), 0); g_object_set(b, "margin", 20, NULL);
    gtk_box_pack_start(GTK_BOX(b), l, FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(b), e, FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(b), no, FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(gtk_dialog_get_content_area(GTK_DIALOG(d))), b, TRUE, TRUE, 0); gtk_widget_show_all(d);
    while (gtk_dialog_run(GTK_DIALOG(d)) == GTK_RESPONSE_OK) {
        r = g_strstrip(g_strdelimit(g_strdup(gtk_entry_get_text(GTK_ENTRY(e))), "[]", ' ')); if (*r && !g_key_file_has_group(amb.kf, r)) break;
        gboolean uguale = !g_strcmp0(r, ora); gtk_label_set_text(GTK_LABEL(no), *r ? T("C'è già un ambiente con questo nome.", "There is already an environment with this name.") : T("Scrivi un nome.", "Type a name.")); g_free(r); r = NULL; if (uguale) break;
    }
    gtk_widget_destroy(d); return r;
}
static void amb_scegli(GtkComboBox *c, gpointer x) { (void)x; g_free(amb_scelto); amb_scelto = g_strdup(gtk_combo_box_get_active_id(c)); rifai_ambienti_dopo(); }
static void amb_nuovo(void) { char *n = chiedi_nome(T("Nuovo ambiente", "New environment"), NULL); if (!n) return; g_key_file_set_string(amb.kf, n, "icona", "view-paged-symbolic"); salva(); g_free(amb_scelto); amb_scelto = n; rifai_ambienti_dopo(); }
static void amb_rinomina(void)      /* se e quello attivo, il pannello torna alla base finche non lo si riattiva */
{
    char *n = chiedi_nome(T("Rinomina l'ambiente", "Rename the environment"), amb_scelto); if (!n) return; char **k = g_key_file_get_keys(amb.kf, amb_scelto, NULL, NULL); for (int i = 0; k && k[i]; i++) { char *v = g_key_file_get_value(amb.kf, amb_scelto, k[i], NULL); g_key_file_set_value(amb.kf, n, k[i], v); g_free(v); } g_strfreev(k); g_key_file_remove_group(amb.kf, amb_scelto, NULL); salva(); g_free(amb_scelto); amb_scelto = n; rifai_ambienti_dopo();
}
static void amb_elimina(void)
{
    GtkWidget *m = gtk_message_dialog_new(GTK_WINDOW(finestra), GTK_DIALOG_MODAL, GTK_MESSAGE_QUESTION, GTK_BUTTONS_NONE, T("Eliminare l'ambiente «%s»?", "Delete the environment “%s”?"), amb_scelto); gtk_dialog_add_buttons(GTK_DIALOG(m), T("Annulla", "Cancel"), GTK_RESPONSE_CANCEL, T("Elimina", "Delete"), GTK_RESPONSE_OK, NULL); int r = gtk_dialog_run(GTK_DIALOG(m)); gtk_widget_destroy(m); if (r != GTK_RESPONSE_OK) return; g_key_file_remove_group(amb.kf, amb_scelto, NULL); g_free(amb_scelto); amb_scelto = NULL; salva(); rifai_ambienti_dopo();
}
static void amb_prova(void)
{
    if (salva_id) { g_source_remove(salva_id); salva_ora(NULL); } char **g = g_key_file_get_groups(amb.kf, NULL); int n = 0; for (int i = 0; g[i]; i++) if (!g_strcmp0(g[i], amb_scelto)) n = i + 1; g_strfreev(g); char *e = g_file_read_link("/proc/self/exe", NULL), *q = g_shell_quote(e ? e : "vetro-pannello"), *c = g_strdup_printf("sleep .4; exec %s --ambiente-%d", q, n); if (n) vetro_lancia(c); g_free(e); g_free(q); g_free(c);
}
static void amb_base(void) { char *e = g_file_read_link("/proc/self/exe", NULL), *q = g_shell_quote(e ? e : "vetro-pannello"), *c = g_strconcat("exec ", q, " --ambiente-base", NULL); vetro_lancia(c); g_free(e); g_free(q); g_free(c); }
static void amb_icona(GtkWidget *b, gpointer x) { (void)x; if (!gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(b))) return; g_key_file_set_string(amb.kf, amb_scelto, "icona", g_object_get_data(G_OBJECT(b), "icona")); salva(); }
static void amb_tasto_via(GtkWidget *b, gpointer x) { (void)x; g_key_file_remove_key(amb.kf, amb_scelto, g_object_get_data(G_OBJECT(b), "chiave"), NULL); salva(); rifai_ambienti_dopo(); }
static void amb_tasto_nuovo(GtkWidget *b, GtkWidget *c)
{
    (void)b; const char *id = gtk_combo_box_get_active_id(GTK_COMBO_BOX(c)); if (!id) return; int a = atoi(id); Cattura k = { 0 }; if (chiedi_tasto(TD(AZIONI[a].nome), FALSE, &k) == GTK_RESPONSE_OK && k.nuova) { char *ch = g_strconcat("tasto:", k.nuova, NULL), *v = g_strdup_printf("%s|%s", AZIONI[a].sez, AZIONI[a].val); g_key_file_set_string(amb.kf, amb_scelto, ch, v); g_free(ch); g_free(v); salva(); rifai_ambienti_dopo(); } g_free(k.nuova);
}
static GtkWidget *tasto(const char *t, GCallback f) { GtkWidget *b = gtk_button_new_with_label(t); g_signal_connect(b, "clicked", f, NULL); return b; }
static void pagina_ambienti(GtkWidget *p)
{
    char **g = g_key_file_get_groups(amb.kf, NULL); GtkWidget *x = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8), *c = gtk_combo_box_text_new(); if (!amb_scelto || !g_key_file_has_group(amb.kf, amb_scelto)) { g_free(amb_scelto); amb_scelto = g_strdup(g[0]); }
    for (int i = 0; g[i]; i++) gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(c), g[i], g[i]); g_strfreev(g); gtk_box_pack_start(GTK_BOX(p), x, FALSE, FALSE, 0);
    if (amb_scelto) { gtk_combo_box_set_active_id(GTK_COMBO_BOX(c), amb_scelto); g_signal_connect(c, "changed", G_CALLBACK(amb_scegli), NULL); gtk_box_pack_start(GTK_BOX(x), c, TRUE, TRUE, 0); } else g_object_ref_sink(c), gtk_widget_destroy(c), g_object_unref(c);
    gtk_box_pack_start(GTK_BOX(x), tasto(T("Nuovo ambiente", "New environment"), G_CALLBACK(amb_nuovo)), FALSE, FALSE, 0); if (!amb_scelto) return;
    gtk_box_pack_start(GTK_BOX(x), tasto(T("Rinomina", "Rename"), G_CALLBACK(amb_rinomina)), FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(x), tasto(T("Elimina", "Delete"), G_CALLBACK(amb_elimina)), FALSE, FALSE, 0);
    x = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8); GtkWidget *at = tasto(T("Attiva questo ambiente", "Switch to this environment"), G_CALLBACK(amb_prova)); gtk_style_context_add_class(gtk_widget_get_style_context(at), "suggested-action"); gtk_box_pack_start(GTK_BOX(x), at, FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(x), tasto(T("Torna a quello di base", "Back to the base one"), G_CALLBACK(amb_base)), FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(p), x, FALSE, FALSE, 0);
    static const char *const IC[] = { "view-paged-symbolic", "x-office-document-symbolic", "applications-graphics-symbolic", "applications-games-symbolic", "applications-multimedia-symbolic", "web-browser-symbolic", "applications-science-symbolic", "video-display-symbolic", "weather-clear-night-symbolic", "starred-symbolic" }; GtkWidget *ri = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0), *primo = NULL; char *ora = g_key_file_get_string(amb.kf, amb_scelto, "icona", NULL); gtk_style_context_add_class(gtk_widget_get_style_context(ri), "linked"); gtk_widget_set_halign(ri, GTK_ALIGN_START);
    for (guint i = 0; i < G_N_ELEMENTS(IC); i++) { GtkWidget *b = gtk_radio_button_new_from_widget(GTK_RADIO_BUTTON(primo)); if (!primo) primo = b; gtk_toggle_button_set_mode(GTK_TOGGLE_BUTTON(b), FALSE); gtk_container_add(GTK_CONTAINER(b), gtk_image_new_from_icon_name(IC[i], GTK_ICON_SIZE_BUTTON)); g_object_set_data(G_OBJECT(b), "icona", (gpointer)IC[i]); if (!g_strcmp0(ora, IC[i])) gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(b), TRUE); g_signal_connect(b, "toggled", G_CALLBACK(amb_icona), NULL); gtk_box_pack_start(GTK_BOX(ri), b, FALSE, FALSE, 0); } g_free(ora); gtk_box_pack_start(GTK_BOX(p), ri, FALSE, FALSE, 0);
    char *e = g_file_read_link("/proc/self/exe", NULL), *di = g_path_get_dirname(e ? e : "."), *cmd = g_strdup_printf("'%s/vetro-sfondo' --elenco", di), *o = NULL; g_spawn_command_line_sync(cmd, &o, NULL, NULL, NULL); GString *sc = g_string_new(NC); char **v = g_strsplit(o ? o : "", "\n", -1); for (int i = 0; v[i]; i++) if (*v[i]) { char **c3 = g_strsplit(v[i], "|", 3); g_string_append_printf(sc, "/%s", c3[0]); if (c3[1]) { if (!titoli_scene) titoli_scene = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free); g_hash_table_insert(titoli_scene, g_strdup(c3[0]), g_strdup(c3[1])); } g_strfreev(c3); } char *op = g_strdup_printf(OP_AMBIENTE, sc->str);
    gtk_box_pack_start(GTK_BOX(p), titolo(T("Che cosa cambia", "What it changes")), FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(p), modulo(&amb, amb_scelto, op), FALSE, FALSE, 0); g_free(op); g_string_free(sc, TRUE); g_strfreev(v); g_free(o); g_free(cmd); g_free(di); g_free(e);
    gtk_box_pack_start(GTK_BOX(p), titolo(T("Scorciatoie solo in questo ambiente", "Shortcuts only in this environment")), FALSE, FALSE, 0); char **k = g_key_file_get_keys(amb.kf, amb_scelto, NULL, NULL);
    for (int i = 0; k && k[i]; i++) if (g_str_has_prefix(k[i], "tasto:")) { char *q = g_key_file_get_string(amb.kf, amb_scelto, k[i], NULL), *b = q ? strchr(q, '|') : NULL; const char *n = b ? b + 1 : "?"; for (int a = 0; b && a < N_AZIONI; a++) if (AZIONI[a].val && !strcmp(AZIONI[a].val, b + 1)) n = TD(AZIONI[a].nome); char *et = etichetta(k[i] + 6); GtkWidget *r = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8), *l = gtk_label_new(n), *t = gtk_label_new(et), *z = gtk_button_new_from_icon_name("list-remove-symbolic", GTK_ICON_SIZE_BUTTON); gtk_label_set_xalign(GTK_LABEL(l), 0); gtk_style_context_add_class(gtk_widget_get_style_context(t), "gettone"); g_object_set_data_full(G_OBJECT(z), "chiave", g_strdup(k[i]), g_free); g_signal_connect(z, "clicked", G_CALLBACK(amb_tasto_via), NULL); gtk_box_pack_start(GTK_BOX(r), l, TRUE, TRUE, 0); gtk_box_pack_start(GTK_BOX(r), t, FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(r), z, FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(p), r, FALSE, FALSE, 0); g_free(et); g_free(q); } g_strfreev(k);
    x = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8); c = gtk_combo_box_text_new(); for (int a = 0; a < N_AZIONI; a++) if (AZIONI[a].val) { char id[8]; g_snprintf(id, sizeof id, "%d", a); gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(c), id, TD(AZIONI[a].nome)); } gtk_combo_box_set_active(GTK_COMBO_BOX(c), 0); GtkWidget *b = gtk_button_new_with_label(T("Scegli il tasto…", "Choose the key…")); g_signal_connect(b, "clicked", G_CALLBACK(amb_tasto_nuovo), c); gtk_box_pack_start(GTK_BOX(x), c, TRUE, TRUE, 0); gtk_box_pack_start(GTK_BOX(x), b, FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(p), x, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(p), spiega(T("Tornando all'ambiente di base le scorciatoie riprendono il significato di prima.", "Back in the base environment, shortcuts return to their previous meaning.")), FALSE, FALSE, 0);
}

/* ---------- pagine ---------- */
static GtkWidget *lato;
static GtkWidget *aggiungi_pagina(const char *id, const char *nome, const char *icona, const char *spiega)
{
    GtkWidget *p = pagina(), *sw = gtk_scrolled_window_new(NULL, NULL), *t = gtk_label_new(nome), *s = gtk_label_new(spiega); gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sw), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_label_set_xalign(GTK_LABEL(t), 0); gtk_label_set_xalign(GTK_LABEL(s), 0); gtk_label_set_line_wrap(GTK_LABEL(s), TRUE); gtk_style_context_add_class(gtk_widget_get_style_context(t), "grande"); gtk_style_context_add_class(gtk_widget_get_style_context(s), "spiega");
    gtk_box_pack_start(GTK_BOX(p), t, FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(p), s, FALSE, FALSE, 0); gtk_container_add(GTK_CONTAINER(sw), p); gtk_stack_add_named(GTK_STACK(schede), sw, id);
    GtkWidget *r = gtk_list_box_row_new(), *x = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 11), *n = gtk_label_new(nome); gtk_label_set_xalign(GTK_LABEL(n), 0);
    gtk_box_pack_start(GTK_BOX(x), gtk_image_new_from_icon_name(icona, GTK_ICON_SIZE_MENU), FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(x), n, TRUE, TRUE, 0); gtk_container_add(GTK_CONTAINER(r), x); g_object_set_data_full(G_OBJECT(r), "pagina", g_strdup(id), g_free); gtk_container_add(GTK_CONTAINER(lato), r);
    return p;
}
static void vai(GtkListBox *l, GtkListBoxRow *r, gpointer x) { (void)l; (void)x; if (r) gtk_stack_set_visible_child_name(GTK_STACK(schede), g_object_get_data(G_OBJECT(r), "pagina")); }
static void mostra_pagina(const char *id)
{
    for (int i = 0; ; i++) { GtkListBoxRow *r = gtk_list_box_get_row_at_index(GTK_LIST_BOX(lato), i); if (!r) return; if (!g_strcmp0(id, g_object_get_data(G_OBJECT(r), "pagina"))) { gtk_list_box_select_row(GTK_LIST_BOX(lato), r); return; } }
}
static void prova_menu(void) { vetro_lancia("sleep .2; exec \"$HOME/.local/bin/vetro-pannello\" --menu"); }
static void su_opzioni(GtkWidget *b, gpointer x) { (void)x; opzioni_plugin(g_object_get_data(G_OBJECT(b), "id")); }
static void riempi_pannello(GtkWidget *p, const char *g, int nb)
{
    static const char *zn[] = { "inizio", "centro", "fine" }, *zt[] = { D("Inizio", "Start"), D("Centro", "Center"), D("Fine", "End") };
    gtk_box_pack_start(GTK_BOX(p), titolo(T("Contenuto", "Contents")), FALSE, FALSE, 0);
    for (int i = 0; i < 3; i++) gtk_box_pack_start(GTK_BOX(p), riga_zona(g, zn[i], TD(zt[i])), FALSE, FALSE, 0);
    GtkWidget *f = gtk_flow_box_new(); gtk_flow_box_set_selection_mode(GTK_FLOW_BOX(f), GTK_SELECTION_NONE); gtk_flow_box_set_max_children_per_line(GTK_FLOW_BOX(f), 6);
    for (int i = 0; i < 3; i++) {
        char *s = g_key_file_get_string(pan.kf, g, zn[i], NULL), **v = g_strsplit_set(s ? s : "", ",;|", -1);
        for (int j = 0; v[j]; j++) {
            if (!*g_strstrip(v[j])) continue;
            char *t = tipo_di(v[j]), *op = simbolo(t, "vetro_opzioni"), *n = simbolo(t, "vetro_nome");
            if (op && *op) { GtkWidget *b = gtk_button_new_with_label(n ? n : v[j]); g_object_set_data_full(G_OBJECT(b), "id", g_strdup(v[j]), g_free); g_signal_connect(b, "clicked", G_CALLBACK(su_opzioni), NULL); gtk_container_add(GTK_CONTAINER(f), b); }
            g_free(t); g_free(op); g_free(n);
        }
        g_strfreev(v); g_free(s);
    }
    gtk_box_pack_start(GTK_BOX(p), titolo(T("Opzioni dei plugin", "Plugin options")), FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(p), f, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(p), titolo(T("Forma", "Shape")), FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(p), modulo(&pan, g, OP_BARRA), FALSE, FALSE, 0);
    GtkWidget *az = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8), *n = gtk_button_new_with_label(T("Aggiungi una barra", "Add a bar")), *e = gtk_button_new_with_label(T("Elimina questa barra", "Delete this bar"));
    g_signal_connect(n, "clicked", G_CALLBACK(nuova_barra), NULL); g_signal_connect_data(e, "clicked", G_CALLBACK(elimina_barra), g_strdup(g), (GClosureNotify)(void (*)(void))g_free, 0);
    gtk_widget_set_sensitive(e, nb > 1); gtk_box_pack_end(GTK_BOX(az), n, FALSE, FALSE, 0); gtk_box_pack_end(GTK_BOX(az), e, FALSE, FALSE, 0); gtk_box_pack_end(GTK_BOX(p), az, FALSE, FALSE, 0);
}
static char *id_menu(void)      /* il primo plugin di tipo menu, anche se ha un altro nome */
{
    char **gr = g_key_file_get_groups(pan.kf, NULL), *r = NULL;
    for (int i = 0; gr[i] && !r; i++) { char *t = g_key_file_get_string(pan.kf, gr[i], "tipo", NULL); if (!g_strcmp0(t, "menu")) r = g_strdup(gr[i]); g_free(t); }
    g_strfreev(gr);
    return r ? r : g_strdup("menu");
}
static void ricostruisci(void)
{
    char *ora = g_strdup(gtk_stack_get_visible_child_name(GTK_STACK(schede))); GtkWidget *p;
    gtk_container_foreach(GTK_CONTAINER(schede), (GtkCallback)(void (*)(void))gtk_widget_destroy, NULL); gtk_container_foreach(GTK_CONTAINER(lato), (GtkCallback)(void (*)(void))gtk_widget_destroy, NULL);
    for (GList *l = zone; l; l = l->next) { Zona *z = l->data; g_free(z->barra); g_free(z->chiave); g_free(z); }
    g_list_free(zone); zone = NULL;

    p = aggiungi_pagina("sfondo", T("Sfondo", "Wallpaper"), "preferences-desktop-wallpaper-symbolic", T("Scegli un'immagine viva: cambia subito.", "Choose a living picture: it changes at once."));
    GtkWidget *cima = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0); gtk_box_pack_start(GTK_BOX(p), cima, FALSE, FALSE, 0); conto_rot = NULL; galleria(p); piu_monitor(cima); cambio_automatico(cima); gtk_box_set_spacing(GTK_BOX(cima), 12); gtk_box_pack_start(GTK_BOX(p), titolo(T("Movimento", "Motion")), FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(p), modulo(&sfo, "sfondo", OP_MOTO), FALSE, FALSE, 0);
    GtkWidget *ex = gtk_expander_new(T("Colori degli stili Vetro", "Colors of the Vetro styles")); GtkWidget *mc = modulo(&sfo, "sfondo", OP_COLORI); gtk_widget_set_margin_top(mc, 10); gtk_container_add(GTK_CONTAINER(ex), mc); gtk_box_pack_start(GTK_BOX(p), ex, FALSE, FALSE, 0);

    p = aggiungi_pagina("pannello", T("Pannello", "Panel"), "view-app-grid-symbolic", T("Trascina gli elementi per spostarli; ┊ divide il pannello in pezzi staccati.", "Drag the items to move them; ┊ splits the panel into separate pieces."));
    char **gr = g_key_file_get_groups(pan.kf, NULL); int nb = 0, k = 0; GtkWidget *nbk = NULL;
    for (int i = 0; gr[i]; i++) nb += g_str_has_prefix(gr[i], "barra:");
    if (nb > 1) { nbk = gtk_notebook_new(); gtk_box_pack_start(GTK_BOX(p), nbk, TRUE, TRUE, 0); }
    for (int i = 0; gr[i]; i++) if (g_str_has_prefix(gr[i], "barra:")) {
        GtkWidget *q = nbk ? pagina() : p; char *t = g_strdup_printf(T("Barra %d", "Bar %d"), ++k); if (nbk) gtk_notebook_append_page(GTK_NOTEBOOK(nbk), q, gtk_label_new(t)); g_free(t); riempi_pannello(q, gr[i], nb); }
    g_strfreev(gr);

    p = aggiungi_pagina("menu", "Menu", "open-menu-symbolic", T("Si apre con il tasto Super. La stella accanto a un'applicazione la mette fra le preferite.", "Opens with the Super key. The star next to an application adds it to the favorites."));
    char *im = id_menu(), *op = simbolo("menu", "vetro_opzioni"); if (op) gtk_box_pack_start(GTK_BOX(p), modulo(&pan, im, op), FALSE, FALSE, 0);
    g_free(im); g_free(op);
    GtkWidget *b = gtk_button_new_with_label(T("Apri il menu", "Open the menu")); gtk_widget_set_halign(b, GTK_ALIGN_START); g_signal_connect(b, "clicked", G_CALLBACK(prova_menu), NULL); gtk_box_pack_start(GTK_BOX(p), b, FALSE, FALSE, 0);

    p = aggiungi_pagina("finestre", T("Finestre", "Windows"), "view-restore-symbolic", T("Spazi e angoli delle finestre affiancate. I tasti si scelgono in Scorciatoie.", "Gaps and corners of tiled windows. Keys are set in Shortcuts.")); gtk_box_pack_start(GTK_BOX(p), modulo(&fin, "finestre", OP_FINESTRE), FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(p), spiega(T("Trascina con Alt premuto: ai lati la metà, negli angoli il quarto, in alto tutto lo spazio, in basso i terzi (e fra un terzo e l'altro i due terzi).", "Drag while holding Alt: sides give halves, corners give quarters, the top gives the full area, the bottom gives thirds (and two thirds between one third and the next).")), FALSE, FALSE, 0); regole(p); margini(p);
    p = aggiungi_pagina("angoli", T("Angoli e gesti", "Corners and gestures"), "input-touchpad-symbolic", T("Porta il cursore in un angolo dello schermo, o scorri con più dita sul touchpad.", "Move the pointer to a corner of the screen, or swipe with several fingers on the touchpad.")); gtk_box_pack_start(GTK_BOX(p), titolo(T("Angoli attivi", "Hot corners")), FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(p), modulo(&fin, "finestre", OP_ANGOLI), FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(p), titolo("Touchpad"), FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(p), modulo(&fin, "finestre", OP_GESTI), FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(p), spiega(T("Verso sinistra e destra si cambia spazio di lavoro. Servono X.Org 21.1 o successivo e il driver libinput.", "Left and right switch workspace. Requires X.Org 21.1 or later and the libinput driver.")), FALSE, FALSE, 0);
    p = aggiungi_pagina("ambienti", T("Ambienti", "Environments"), "view-paged-symbolic", T("Configurazioni tue, da richiamare al volo. Ognuna cambia solo ciò che scegli; il resto rimane com'è.", "Your own setups, ready to recall. Each one changes only what you choose; the rest stays as it is.")); pag_amb = pagina(); g_object_set(pag_amb, "margin", 0, NULL); gtk_box_pack_start(GTK_BOX(p), pag_amb, FALSE, FALSE, 0); pagina_ambienti(pag_amb);

    p = aggiungi_pagina("scorciatoie", T("Scorciatoie", "Shortcuts"), "input-keyboard-symbolic", T("Clic su una combinazione per cambiarla o toglierla, su + per sceglierla. Ogni azione ne ha una sola: con due, XFCE ne ascolta una a caso.", "Click a combination to change or remove it, + to choose one. Each action has just one: with two, XFCE listens to either of them at random."));
    pagina_tasti(p); GtkWidget *fo = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8), *alt = gtk_button_new_with_label(T("Finestra delle scorciatoie di XFCE…", "XFCE shortcut window…")); b = gtk_button_new_with_label(T("Torna a una copia precedente…", "Go back to an earlier backup…"));
    g_signal_connect(b, "clicked", G_CALLBACK(copie), NULL); g_signal_connect(alt, "clicked", G_CALLBACK(altre_scorciatoie), NULL); gtk_box_pack_start(GTK_BOX(fo), b, FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(fo), alt, FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(p), fo, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(p), spiega(T("Il custode tiene una copia di tutto e rimette da solo ciò che XFCE perde.", "The keeper holds a copy of everything and puts back by itself what XFCE loses.")), FALSE, FALSE, 0);

    p = aggiungi_pagina("aspetto", T("Aspetto", "Appearance"), "preferences-desktop-theme-symbolic", T("Colori, icone e vetro del pannello e del menu.", "Colors, icons and glass of the panel and menu.")); gtk_box_pack_start(GTK_BOX(p), modulo(&pan, "aspetto", OP_COLORE), FALSE, FALSE, 0); interruttore_icone(p); gtk_box_pack_start(GTK_BOX(p), titolo(T("Vetro del pannello", "Panel glass")), FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(p), modulo(&pan, "aspetto", OP_ASPETTO), FALSE, FALSE, 0);
    pagina_sistema(aggiungi_pagina("sistema", T("Sistema", "System"), "emblem-system-symbolic", T("Stato dei programmi di Vetro e collegamenti alle altre impostazioni.", "Status of the Vetro programs and links to other settings.")));
    gtk_widget_show_all(schede); gtk_widget_show_all(lato); mostra_pagina(ora ? ora : "sfondo"); g_free(ora);
}

#define CLASSE "vetro-impostazioni"
static gboolean gia_aperta(void)      /* due finestre si sovrascriverebbero i file a vicenda */
{
    WnckScreen *s = wnck_screen_get_default(); wnck_screen_force_update(s);
    for (GList *l = wnck_screen_get_windows(s); l; l = l->next) if (!g_strcmp0(wnck_window_get_class_instance_name(l->data), CLASSE)) { wnck_window_activate(l->data, gdk_x11_get_server_time(gdk_get_default_root_window())); gdk_display_flush(gdk_display_get_default()); return TRUE; }
    return FALSE;
}
int vetro_preferenze(int argc, char **argv, const char *cartella_plugin)
{
    g_set_prgname(CLASSE); gdk_set_allowed_backends("x11"); gtk_init(&argc, &argv); gdk_set_program_class(CLASSE);
    if (gia_aperta()) return 0;
    cart_plugin = cartella_plugin;
    carica(&pan, "pannello.ini"); carica(&sfo, "sfondo.ini"); carica(&fin, "finestre.ini"); carica(&reg, "regole.ini"); carica(&amb, "ambienti.ini");
    GtkCssProvider *p = gtk_css_provider_new();
    gtk_css_provider_load_from_data(p,
        ".gettone { background: alpha(currentColor,.13); border-radius: 99px; padding: 6px 12px; }"
        ".gettone:hover { background: alpha(currentColor,.22); }"
        ".divisione { padding: 6px 8px; font-weight: 700; }"
        ".zona { background: alpha(currentColor,.05); border-radius: 14px; padding: 6px; }"
        ".titolo { font-weight: 600; } .grande { font-weight: 700; font-size: 150%; } .spiega { opacity: .7; }"
        ".lato { padding: 12px 8px; } .lato row { padding: 9px 12px; margin: 1px 0; border-radius: 10px; }"
        ".scena { border-radius: 14px; padding: 5px; border: 2px solid transparent; } .scena:hover { background: alpha(currentColor,.08); }"
        ".scena.scelta { border-color: currentColor; background: alpha(currentColor,.10); }"
        ".riquadro { padding: 14px 16px; } .ruota { margin: 6px; padding: 3px; min-width: 20px; min-height: 20px; border-radius: 99px; background: rgba(0,0,0,.45); color: rgba(255,255,255,.75); border: none; }"
        ".scheda { background: alpha(currentColor,.045); border-radius: 16px; padding: 14px 16px; } .riga-tasto { padding: 4px 0; } .numero { font-weight: 600; background: alpha(currentColor,.10); border-radius: 8px; padding: 3px 5px; }"
        ".combinazione { padding: 4px 6px; min-height: 0; min-width: 0; background: transparent; border: none; box-shadow: none; } .combinazione:hover { background: alpha(currentColor,.12); } .combinazione.vuota { opacity: .45; } .combinazione.vuota:hover { opacity: 1; }"
        ".combinazione .tasto { background: alpha(currentColor,.12); border-radius: 6px; padding: 2px 8px; font-size: 92%; box-shadow: inset 0 -2px rgba(0,0,0,.25); } .pillola { padding: 6px 14px; border-radius: 99px; }"
        ".ruota:checked { background: rgba(255,255,255,.92); color: #17181c; }", -1, NULL);
    gtk_style_context_add_provider_for_screen(gdk_screen_get_default(), GTK_STYLE_PROVIDER(p), GTK_STYLE_PROVIDER_PRIORITY_USER);
    double te, fa = vetro_ingrandimento(pan.kf, &te);
    if (te != 1) { GtkCssProvider *q = gtk_css_provider_new(); char *c = g_strdup_printf("window { font-size: %d%%; }", (int)(te * 100 + .5)); gtk_css_provider_load_from_data(q, c, -1, NULL); g_free(c); gtk_style_context_add_provider_for_screen(gdk_screen_get_default(), GTK_STYLE_PROVIDER(q), GTK_STYLE_PROVIDER_PRIORITY_USER); }
    finestra = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(finestra), T("Impostazioni Vetro", "Vetro settings"));
    gtk_window_set_icon_name(GTK_WINDOW(finestra), gtk_icon_theme_has_icon(gtk_icon_theme_get_default(), "vetro-impostazioni") ? "vetro-impostazioni" : "preferences-desktop-theme");
    GdkRectangle sc = { 0, 0, 1920, 1080 }; GdkMonitor *mo = gdk_display_get_primary_monitor(gdk_display_get_default()); if (!mo) mo = gdk_display_get_monitor(gdk_display_get_default(), 0); if (mo) gdk_monitor_get_workarea(mo, &sc);
    gtk_window_set_default_size(GTK_WINDOW(finestra), MIN((int)(1182 * fa), sc.width - 40), MIN((int)(700 * fa), sc.height - 40));
    gtk_window_set_position(GTK_WINDOW(finestra), GTK_WIN_POS_CENTER);
    GtkWidget *x = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0); schede = gtk_stack_new(); lato = gtk_list_box_new(); gtk_widget_set_size_request(lato, (int)(190 * fa), -1);
    gtk_stack_set_transition_type(GTK_STACK(schede), GTK_STACK_TRANSITION_TYPE_CROSSFADE); applica_ritardo(); gtk_style_context_add_class(gtk_widget_get_style_context(lato), "lato"); g_signal_connect(lato, "row-selected", G_CALLBACK(vai), NULL);
    gtk_box_pack_start(GTK_BOX(x), lato, FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(x), gtk_separator_new(GTK_ORIENTATION_VERTICAL), FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(x), schede, TRUE, TRUE, 0); gtk_container_add(GTK_CONTAINER(finestra), x);
    ricostruisci();
    if (argc > 2) mostra_pagina(argv[2]);
    g_signal_connect(finestra, "destroy", G_CALLBACK(gtk_main_quit), NULL);
    gtk_widget_show_all(finestra);
    gtk_main();
    if (salva_id) { g_source_remove(salva_id); salva_ora(NULL); }
    return 0;
}
