/* SPDX-License-Identifier: GPL-3.0-only */
/* Uso di processore e memoria, letto da /proc. Si ridisegna solo se cambia. */
#include "vetro-lingua.h"
#include "vetro-plugin.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
G_MODULE_EXPORT const char vetro_nome[] = D("Processore e memoria", "CPU and memory");
G_MODULE_EXPORT const char vetro_opzioni[] =
    D("stile|testo/barre/anelli/grafico|testo|Stile\n"
    "valori|si-no|si|Mostra anche i numeri\n"
    "mostra|entrambi/processore/memoria|entrambi|Mostra\n"
    "ogni|numero|3|Aggiorna ogni (secondi)\n"
    "colore_cpu|colore|#a99fe6|Colore del processore\n"
    "colore_ram|colore|#7fc0d0|Colore della memoria", "stile|testo/barre/anelli/grafico|testo|Style\n"
        "valori|si-no|si|Show the numbers too\n"
        "mostra|entrambi/processore/memoria|entrambi|Show\n"
        "ogni|numero|3|Update every (seconds)\n"
        "colore_cpu|colore|#a99fe6|CPU color\n"
        "colore_ram|colore|#7fc0d0|Memory color");
#define STORIA 24
enum { TESTO, BARRE, ANELLI, GRAFICO };
typedef struct { GtkWidget *area, *lab; GdkRGBA col; float st[STORIA]; int stile; } Ind;    /* st: 0..1, l'ultimo e il piu recente */
typedef struct { GtkWidget *b; guint t; unsigned long long tot, fermo; gboolean cpu, mem; Ind i[2]; } Sis;

static gboolean disegna(GtkWidget *w, cairo_t *c, Ind *n)
{
    double L = gtk_widget_get_allocated_width(w), H = gtk_widget_get_allocated_height(w), k0 = vetro_px(100) / 100., h = MIN(H, 18 * k0), y = (H - h) / 2, v = n->st[STORIA - 1]; GdkRGBA t, k = n->col;
    gtk_style_context_get_color(gtk_widget_get_style_context(w), gtk_widget_get_state_flags(w), &t);
    if (v > .88) gdk_rgba_parse(&k, "#ff7b72");           /* quasi pieno */
#define TINTA(q, a) cairo_set_source_rgba(c, (q).red, (q).green, (q).blue, a)
    if (n->stile == BARRE) {
        double x = L / 2, g = 6 * k0; cairo_set_line_cap(c, CAIRO_LINE_CAP_ROUND); cairo_set_line_width(c, g);
        TINTA(t, .18); cairo_move_to(c, x, y + g / 2); cairo_line_to(c, x, y + h - g / 2); cairo_stroke(c);
        TINTA(k, 1); cairo_move_to(c, x, y + h - g / 2 - (h - g) * v); cairo_line_to(c, x, y + h - g / 2); cairo_stroke(c);
    } else if (n->stile == ANELLI) {
        double r = MIN(L, h) / 2 - 1.75 * k0; cairo_set_line_width(c, 3.2 * k0); cairo_set_line_cap(c, CAIRO_LINE_CAP_ROUND);
        TINTA(t, .18); cairo_arc(c, L / 2, H / 2, r, 0, 2 * G_PI); cairo_stroke(c);
        TINTA(k, 1); cairo_arc(c, L / 2, H / 2, r, -G_PI / 2, -G_PI / 2 + 2 * G_PI * MAX(v, .01)); cairo_stroke(c);
    } else {
        double p = (L - 2) / (STORIA - 1), q = h - 2;
        for (int giro = 0; giro < 2; giro++) {
            for (int i = 0; i < STORIA; i++) {
                double x = 1 + i * p, z = y + h - 1 - q * n->st[i], x0 = x - p, z0 = i ? y + h - 1 - q * n->st[i-1] : z;
                if (i) cairo_curve_to(c, x0 + p / 2, z0, x - p / 2, z, x, z); else cairo_move_to(c, x, z);
            }
            if (giro) { TINTA(k, 1); cairo_set_line_width(c, 1.5 * k0); cairo_stroke(c); }
            else { cairo_line_to(c, L - 1, y + h); cairo_line_to(c, 1, y + h); cairo_close_path(c); TINTA(k, .24); cairo_fill(c); }
        }
    }
    return FALSE;
}
static void valore(Ind *n, double v, const char *s)
{
    gboolean cambia = FALSE; v = CLAMP(v, 0, 1);
    if (n->stile == GRAFICO) { for (int i = 1; i < STORIA; i++) { cambia |= fabsf(n->st[i-1] - n->st[i]) > .004f; n->st[i-1] = n->st[i]; } }
    cambia |= fabs(n->st[STORIA-1] - v) > .004; n->st[STORIA-1] = v;
    if (n->area && cambia) gtk_widget_queue_draw(n->area);
    if (n->lab && strcmp(s, gtk_label_get_text(GTK_LABEL(n->lab)))) gtk_label_set_text(GTK_LABEL(n->lab), s);
}
static gboolean leggi(gpointer p)
{
    Sis *s = p; char r[256], a[24]; unsigned long long v[8] = { 0 }, tot = 0; FILE *f; GString *g = g_string_new(NULL);
    if (s->cpu && (f = fopen("/proc/stat", "r"))) {
        if (fgets(r, sizeof r, f) && sscanf(r, "cpu %llu %llu %llu %llu %llu %llu %llu %llu", v, v+1, v+2, v+3, v+4, v+5, v+6, v+7) >= 4) {
            for (int i = 0; i < 8; i++) tot += v[i];
            unsigned long long id = v[3] + v[4], dt = tot - s->tot, di = id - s->fermo; double q = s->tot && dt ? (double)(dt - MIN(di, dt)) / dt : 0;
            snprintf(a, sizeof a, "%d%%", (int)(100 * q)); valore(&s->i[0], q, a); s->tot = tot; s->fermo = id; g_string_append_printf(g, T("Processore: %s", "CPU: %s"), a);
        }
        fclose(f);
    }
    if (s->mem && (f = fopen("/proc/meminfo", "r"))) {
        unsigned long t = 0, d = 0;
        while (fgets(r, sizeof r, f)) { sscanf(r, "MemTotal: %lu", &t); if (sscanf(r, "MemAvailable: %lu", &d) == 1) break; }
        fclose(f); snprintf(a, sizeof a, "%.1f GB", (t - d) / 1048576.); valore(&s->i[1], t ? (double)(t - d) / t : 0, a);
        g_string_append_printf(g, T("%sMemoria: %s su %.1f", "%sMemory: %s of %.1f"), g->len ? "\n" : "", a, t / 1048576.);
    }
    char *x = gtk_widget_get_tooltip_text(s->b); if (g_strcmp0(x, g->str)) gtk_widget_set_tooltip_text(s->b, g->str);
    g_free(x); g_string_free(g, TRUE);
    return TRUE;
}
static void apri(void) { vetro_lancia("xfce4-taskmanager"); }
static void via(GtkWidget *w, Sis *s) { (void)w; g_source_remove(s->t); g_free(s); }
GtkWidget *vetro_crea(VetroContesto *c)
{
    Sis *s = g_new0(Sis, 1); char *m = vetro_testo(c, "mostra", "entrambi"), *st = vetro_testo(c, "stile", "testo"); s->b = vetro_pulsante(NULL, 0, NULL);
    s->cpu = strcmp(m, "memoria"); s->mem = strcmp(m, "processore"); g_free(m);
    int stile = !strcmp(st, "barre") ? BARRE : !strcmp(st, "anelli") ? ANELLI : !strcmp(st, "grafico") ? GRAFICO : TESTO; g_free(st);
    gboolean num = stile == TESTO || vetro_si(c, "valori", TRUE); GtkOrientation o = c->verticale ? GTK_ORIENTATION_VERTICAL : GTK_ORIENTATION_HORIZONTAL;
    GtkWidget *x = gtk_box_new(o, num ? 9 : 6); gtk_container_add(GTK_CONTAINER(s->b), x);
    for (int i = 0; i < 2; i++) {
        if (!(i ? s->mem : s->cpu)) continue;
        Ind *n = &s->i[i]; GtkWidget *q = gtk_box_new(o, 5); char *k = vetro_testo(c, i ? "colore_ram" : "colore_cpu", ""); n->stile = stile;
        if (!gdk_rgba_parse(&n->col, k)) gdk_rgba_parse(&n->col, i ? "#7fc0d0" : "#a99fe6");
        g_free(k);
        if (stile != TESTO) {
            n->area = gtk_drawing_area_new(); gtk_widget_set_size_request(n->area, stile == BARRE ? vetro_px(7) : stile == ANELLI ? vetro_px(18) : c->verticale ? c->spessore - vetro_px(12) : vetro_px(46), c->verticale ? vetro_px(20) : -1);
            g_signal_connect(n->area, "draw", G_CALLBACK(disegna), n); gtk_box_pack_start(GTK_BOX(q), n->area, FALSE, FALSE, 0);
        }
        if (num) { n->lab = gtk_label_new(NULL); if (!c->verticale && stile != TESTO && !i) { gtk_label_set_width_chars(GTK_LABEL(n->lab), 3); gtk_label_set_xalign(GTK_LABEL(n->lab), 0); } gtk_box_pack_start(GTK_BOX(q), n->lab, FALSE, FALSE, 0); }
        gtk_box_pack_start(GTK_BOX(x), q, FALSE, FALSE, 0);
    }
    leggi(s); s->t = g_timeout_add_seconds(MAX(1, vetro_numero(c, "ogni", 3)), leggi, s);
    g_signal_connect(s->b, "clicked", G_CALLBACK(apri), NULL); g_signal_connect(s->b, "destroy", G_CALLBACK(via), s);
    return s->b;
}
