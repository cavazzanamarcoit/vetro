/* SPDX-License-Identifier: GPL-3.0-only */
/* Volume tramite pactl (PulseAudio o PipeWire); vol -1: non ancora noto. "pactl subscribe" avvisa dei
 * cambiamenti: nessun controllo periodico. Rotella regola, centrale muta. */
#include "vetro-lingua.h"
#include "vetro-utili.h"
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <sys/prctl.h>
G_MODULE_EXPORT const char vetro_nome[] = "Volume";
G_MODULE_EXPORT const char vetro_opzioni[] = D("passo|numero|5|Passo della rotella (%)\nmixer|testo|pavucontrol|Comando del mixer", "passo|numero|5|Scroll wheel step (%)\nmixer|testo|pavucontrol|Mixer command");
typedef struct { GtkWidget *b, *i, *pop, *sc; GSubprocess *sub; GDataInputStream *in; GCancellable *c; guint t, rit, inv; int vol, passo, attesa, vuole; gboolean muto, interno, avvisa; char *mixer; } Vol;
static void insieme(gpointer x) { (void)x; prctl(PR_SET_PDEATHSIG, SIGTERM); }   /* non sopravvive al pannello */
static GSubprocess *pactl(GSubprocessFlags f, const char *cmd)
{
    GSubprocessLauncher *l = g_subprocess_launcher_new(f | G_SUBPROCESS_FLAGS_STDERR_SILENCE); g_subprocess_launcher_setenv(l, "LC_ALL", "C", TRUE); g_subprocess_launcher_set_child_setup(l, insieme, NULL, NULL);
    GSubprocess *s = g_subprocess_launcher_spawn(l, NULL, "/bin/sh", "-c", cmd, NULL); g_object_unref(l); return s;
}
static const char *segno(Vol *v) { return v->muto || v->vol <= 0 ? "audio-volume-muted-symbolic" : v->vol < 34 ? "audio-volume-low-symbolic" : v->vol < 67 ? "audio-volume-medium-symbolic" : "audio-volume-high-symbolic"; }
static void mostra(Vol *v)
{
    const char *n = segno(v);
    char *t = v->vol < 0 ? g_strdup(T("Volume: l'audio non risponde", "Volume: audio is not responding")) : g_strdup_printf(v->muto ? T("Volume: %d%% (muto)", "Volume: %d%% (muted)") : "Volume: %d%%", v->vol);
    gtk_image_set_from_icon_name(GTK_IMAGE(v->i), n, GTK_ICON_SIZE_MENU); gtk_widget_set_tooltip_text(v->b, t); g_free(t);
    if (v->sc && !(gtk_widget_get_state_flags(v->sc) & GTK_STATE_FLAG_ACTIVE)) { v->interno = TRUE; gtk_range_set_value(GTK_RANGE(v->sc), v->vol); v->interno = FALSE; }
}
static void letto(GObject *o, GAsyncResult *r, gpointer p)
{
    char *s = NULL; GError *e = NULL; g_subprocess_communicate_utf8_finish(G_SUBPROCESS(o), r, &s, NULL, &e);
    if (g_error_matches(e, G_IO_ERROR, G_IO_ERROR_CANCELLED)) { g_error_free(e); return; }
    g_clear_error(&e); Vol *v = p; char *q = s ? strchr(s, '%') : NULL;
    if (q && !v->inv) { while (q > s && g_ascii_isdigit(q[-1])) q--; v->vol = atoi(q); v->muto = strstr(s, "Mute: yes") != NULL; mostra(v); if (v->avvisa) { v->avvisa = FALSE; vetro_indicatore(segno(v), v->muto ? 0 : MIN(v->vol, 100), v->muto ? T("Muto", "Mute") : NULL); } }
    g_free(s);
}
static gboolean chiedi(gpointer p)
{
    Vol *v = p; v->t = 0; GSubprocess *s = pactl(G_SUBPROCESS_FLAGS_STDOUT_PIPE, "pactl get-sink-volume @DEFAULT_SINK@ && pactl get-sink-mute @DEFAULT_SINK@ || { s=$(pactl info | sed -n 's/^Default Sink: //p'); pactl list sinks | awk -v s=\"$s\" '/^\tName: /{on=($2==s)} on && /^\t(Mute|Volume): /'; }");
    if (s) { g_subprocess_communicate_utf8_async(s, NULL, v->c, letto, v); g_object_unref(s); }
    return G_SOURCE_REMOVE;
}
static void riprova(Vol *v);
static void riga(GObject *o, GAsyncResult *r, gpointer p)
{
    GError *e = NULL; char *s = g_data_input_stream_read_line_finish(G_DATA_INPUT_STREAM(o), r, NULL, &e);
    if (g_error_matches(e, G_IO_ERROR, G_IO_ERROR_CANCELLED)) { g_error_free(e); return; }
    Vol *v = p; if (e || !s) { g_clear_error(&e); riprova(v); return; }      /* il servizio audio e ripartito */
    v->attesa = 0; if ((strstr(s, "on sink #") || strstr(s, "on server")) && !v->t) v->t = g_timeout_add(60, chiedi, v);
    g_free(s); g_data_input_stream_read_line_async(v->in, G_PRIORITY_DEFAULT, v->c, riga, v);
}
static gboolean ascolta(gpointer p)
{
    Vol *v = p; v->rit = 0; g_clear_object(&v->in); if (v->sub) g_subprocess_force_exit(v->sub); g_clear_object(&v->sub); char *q = g_find_program_in_path("pactl"); if (!q) return G_SOURCE_REMOVE; g_free(q);
    v->sub = pactl(G_SUBPROCESS_FLAGS_STDOUT_PIPE, "exec pactl subscribe"); if (!v->sub) { riprova(v); return G_SOURCE_REMOVE; }
    v->in = g_data_input_stream_new(g_subprocess_get_stdout_pipe(v->sub)); g_data_input_stream_read_line_async(v->in, G_PRIORITY_DEFAULT, v->c, riga, v); if (!v->t) v->t = g_timeout_add(60, chiedi, v); return G_SOURCE_REMOVE;
}
static void riprova(Vol *v) { v->attesa = v->attesa ? MIN(v->attesa * 2, 60) : 1; if (!v->rit) v->rit = g_timeout_add_seconds(v->attesa, ascolta, v); }
static void esegui(const char *c) { GSubprocess *s = pactl(G_SUBPROCESS_FLAGS_STDOUT_SILENCE, c); if (s) g_object_unref(s); }
/* Trascinando il cursore arrivano decine di valori: al massimo uno ogni 40 ms, e l'ultimo sempre */
static gboolean manda(gpointer p)
{
    Vol *v = p; v->inv = 0; if (v->vuole < 0) { if (!v->t) v->t = g_timeout_add(60, chiedi, v); return G_SOURCE_REMOVE; }
    char *c = g_strdup_printf("exec pactl set-sink-volume @DEFAULT_SINK@ %d%%", v->vuole); esegui(c); g_free(c); v->vuole = -1; v->inv = g_timeout_add(40, manda, v); return G_SOURCE_REMOVE;
}
static void imposta(Vol *v, int n)
{
    v->vol = CLAMP(n, 0, MAX(100, v->vol)); v->vuole = v->vol; if (!v->inv) manda(v); mostra(v);
}
static void cambia(Vol *v, int d) { if (v->vol >= 0) { imposta(v, v->vol + d); return; } char *c = g_strdup_printf("pactl set-sink-volume @DEFAULT_SINK@ %+d%%", d); esegui(c); g_free(c); if (!v->t) v->t = g_timeout_add(60, chiedi, v); }
static void cursore(GtkRange *r, Vol *v) { if (!v->interno) imposta(v, (int)gtk_range_get_value(r)); }
static void mixer(GtkWidget *b, Vol *v) { (void)b; vetro_popup_chiudi(v->pop); lancia_se(v->mixer); }
static void clic(GtkWidget *b, Vol *v)
{
    if (!v->pop) {
        v->pop = vetro_popup(g_object_get_data(G_OBJECT(b), "contesto"), b); GtkWidget *x = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8), *m = vetro_pulsante("preferences-system-symbolic", 16, "Mixer");
        v->sc = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0, 100, 1); gtk_scale_set_value_pos(GTK_SCALE(v->sc), GTK_POS_RIGHT); gtk_widget_set_size_request(v->sc, vetro_px(240), -1);
        g_signal_connect(v->sc, "value-changed", G_CALLBACK(cursore), v); g_signal_connect(m, "clicked", G_CALLBACK(mixer), v);
        gtk_box_pack_start(GTK_BOX(x), v->sc, TRUE, TRUE, 0); gtk_box_pack_start(GTK_BOX(x), m, FALSE, FALSE, 0); gtk_container_add(GTK_CONTAINER(v->pop), x); mostra(v);
    }
    vetro_popup_alterna(v->pop);
}
static gboolean rot(GtkWidget *w, GdkEventScroll *e, Vol *v) { (void)w; if (e->direction == GDK_SCROLL_UP) cambia(v, v->passo); else if (e->direction == GDK_SCROLL_DOWN) cambia(v, -v->passo); return TRUE; }
static gboolean pre(GtkWidget *w, GdkEventButton *e, Vol *v) { (void)w; (void)v; if (e->button != 2) return FALSE; esegui("pactl set-sink-mute @DEFAULT_SINK@ toggle"); return TRUE; }
/* tasti multimediali: prima li gestiva il pannello di XFCE */
static Vol *vol(GtkWidget *b) { return g_object_get_data(G_OBJECT(b), "vol"); }
static void coi_tasti(Vol *v, int d) { gboolean m = v->muto; if (m && d > 0) { v->muto = FALSE; esegui("pactl set-sink-mute @DEFAULT_SINK@ 0"); } gboolean noto = v->vol >= 0; cambia(v, d); if (noto) vetro_indicatore(segno(v), MIN(v->vol, 100), v->muto ? T("Muto", "Mute") : NULL); else v->avvisa = TRUE; }
static void piu(GtkWidget *b) { coi_tasti(vol(b), vol(b)->passo); }
static void meno(GtkWidget *b) { coi_tasti(vol(b), -vol(b)->passo); }
static void muto(GtkWidget *b) { vol(b)->avvisa = TRUE; esegui("pactl set-sink-mute @DEFAULT_SINK@ toggle"); }
static void via(GtkWidget *w, Vol *v)
{
    (void)w; g_cancellable_cancel(v->c); if (v->t) g_source_remove(v->t); if (v->rit) g_source_remove(v->rit); if (v->inv) g_source_remove(v->inv);
    if (v->sub) { g_subprocess_force_exit(v->sub); g_object_unref(v->sub); }
    g_clear_object(&v->in); g_object_unref(v->c); g_free(v->mixer); g_free(v);
}
GtkWidget *vetro_crea(VetroContesto *c)
{
    Vol *v = g_new0(Vol, 1); v->passo = CLAMP(vetro_numero(c, "passo", 5), 1, 50); v->mixer = vetro_testo(c, "mixer", "pavucontrol"); v->c = g_cancellable_new(); v->vol = v->vuole = -1;
    v->b = vetro_pulsante("audio-volume-muted-symbolic", c->icona, "Volume"); v->i = gtk_bin_get_child(GTK_BIN(v->b)); gtk_widget_add_events(v->b, GDK_SCROLL_MASK);
    g_signal_connect(v->b, "clicked", G_CALLBACK(clic), v); g_signal_connect(v->b, "scroll-event", G_CALLBACK(rot), v); g_signal_connect(v->b, "button-press-event", G_CALLBACK(pre), v); g_signal_connect(v->b, "destroy", G_CALLBACK(via), v);
    ascolta(v); if (v->t) g_source_remove(v->t);
    chiedi(v); g_object_set_data(G_OBJECT(v->b), "vol", v); vetro_azione("volume-su", v->b, piu); vetro_azione("volume-giu", v->b, meno); vetro_azione("volume-muto", v->b, muto);
    return v->b;
}
