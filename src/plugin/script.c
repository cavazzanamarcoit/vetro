/* SPDX-License-Identifier: GPL-3.0-only */
/* Script: mostra la prima riga stampata da un comando qualsiasi.
 * È il modo più semplice per scrivere un plugin, in qualunque linguaggio.
 * Riga 1: testo. Riga 2 (facoltativa): suggerimento. */
#include "vetro-lingua.h"
#include "vetro-utili.h"
#include <signal.h>
#include <stdlib.h>
#include <unistd.h>
G_MODULE_EXPORT const char vetro_nome[] = "Script";
G_MODULE_EXPORT const char vetro_opzioni[] =
    D("comando|testo|uptime -p|Comando da eseguire\n"
    "ogni|numero|60|Ripeti ogni (secondi, 0 = una volta)\n"
    "icona|testo||Icona (nome o percorso)\n"
    "clic|testo||Comando al clic", "comando|testo|uptime -p|Command to run\nogni|numero|60|Repeat every (seconds, 0 = once)\nicona|testo||Icon (name or path)\nclic|testo||Command on click");
typedef struct { GtkWidget *l, *b; char *cmd, *clic; guint t; GCancellable *c; GSubprocess *p; gint64 da; } Scr;      /* p: quello in corso */
#define TROPPO 60      /* secondi: oltre, se dovrebbe gia ripartire, si ferma */
static void ferma(Scr *s) { const char *n = s->p ? g_subprocess_get_identifier(s->p) : NULL; int k = n ? atoi(n) : 0; if (k > 1) kill(-k, SIGTERM); }
static void a_parte(gpointer x) { (void)x; setsid(); }      /* un gruppo suo, cosi si ferma con i figli */
static void letto(GObject *o, GAsyncResult *r, gpointer p)
{
    char *out = NULL; GError *e = NULL; gboolean ok = g_subprocess_communicate_utf8_finish(G_SUBPROCESS(o), r, &out, NULL, &e);
    if (g_error_matches(e, G_IO_ERROR, G_IO_ERROR_CANCELLED)) { g_error_free(e); return; }   /* p non esiste piu */
    Scr *s = p; g_clear_object(&s->p);
    if (ok && out) {
        char **v = g_strsplit(out, "\n", 3);
        gtk_label_set_text(GTK_LABEL(s->l), v[0] ? v[0] : ""); gtk_widget_set_visible(s->l, v[0] && *v[0]);
        gtk_widget_set_tooltip_text(s->b, v[0] && v[1] && *v[1] ? v[1] : NULL); g_strfreev(v);
    }
    g_clear_error(&e); g_free(out);
}
static gboolean esegui(gpointer p)
{
    Scr *s = p; if (s->p) { if (g_get_monotonic_time() - s->da > TROPPO * G_USEC_PER_SEC) ferma(s); return TRUE; }
    GSubprocessLauncher *l = g_subprocess_launcher_new(G_SUBPROCESS_FLAGS_STDOUT_PIPE); g_subprocess_launcher_set_child_setup(l, a_parte, NULL, NULL); s->p = g_subprocess_launcher_spawn(l, NULL, "/bin/sh", "-c", s->cmd, NULL); g_object_unref(l);
    if (s->p) { s->da = g_get_monotonic_time(); g_subprocess_communicate_utf8_async(s->p, NULL, s->c, letto, s); }
    return TRUE;
}
static void clic(GtkWidget *b, Scr *s) { (void)b; if (*s->clic) vetro_lancia(s->clic); esegui(s); }
static void via(GtkWidget *w, Scr *s) { (void)w; if (s->t) g_source_remove(s->t); g_cancellable_cancel(s->c); ferma(s); g_clear_object(&s->p); g_object_unref(s->c); g_free(s->cmd); g_free(s->clic); g_free(s); }
GtkWidget *vetro_crea(VetroContesto *c)
{
    Scr *s = g_new0(Scr, 1); char *ic = vetro_testo(c, "icona", ""); GtkWidget *x = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    s->cmd = vetro_testo(c, "comando", "uptime -p"); s->clic = vetro_testo(c, "clic", ""); s->c = g_cancellable_new();
    s->b = vetro_pulsante(NULL, 0, NULL); s->l = gtk_label_new("…");
    if (*ic) { GtkWidget *i = figura_o_file(ic, c->icona); gtk_box_pack_start(GTK_BOX(x), i, FALSE, FALSE, 0); }
    gtk_box_pack_start(GTK_BOX(x), s->l, FALSE, FALSE, 0); gtk_container_add(GTK_CONTAINER(s->b), x);
    int n = vetro_numero(c, "ogni", 60); esegui(s); if (n > 0) s->t = g_timeout_add_seconds(n, esegui, s);
    g_signal_connect(s->b, "clicked", G_CALLBACK(clic), s); g_signal_connect(s->b, "destroy", G_CALLBACK(via), s); g_free(ic);
    return s->b;
}
