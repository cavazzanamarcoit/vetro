/* SPDX-License-Identifier: GPL-3.0-only */
/* vetro-eventi DA A: gli eventi dei calendari accesi (gli stessi di GNOME Calendar)
 * fra due istanti Unix, uno per riga:
 *   inizio \t fine \t 1 se dura tutto il giorno \t colore \t titolo \t luogo
 * Processo a parte: il pannello non si porta dietro queste librerie. Mint non
 * installa i file di sviluppo, quindi le poche funzioni usate si dichiarano qui. */
#include "vetro-lingua.h"
#include <gio/gio.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
typedef struct Reg Reg; typedef struct Sorg Sorg; typedef struct Cli Cli; typedef struct Comp Comp; typedef struct Tempo Tempo; typedef struct Fuso Fuso;
Reg *e_source_registry_new_sync(GCancellable *, GError **);
GList *e_source_registry_list_enabled(Reg *, const char *);
gpointer e_source_get_extension(Sorg *, const char *);
gboolean e_source_selectable_get_selected(gpointer);
char *e_source_selectable_dup_color(gpointer);
Cli *e_cal_client_connect_sync(Sorg *, int tipo, guint32 attesa, GCancellable *, GError **);
void e_cal_client_generate_instances_sync(Cli *, time_t, time_t, GCancellable *, gboolean (*)(Comp *, Tempo *, Tempo *, gpointer, GCancellable *, GError **), gpointer);
const char *i_cal_component_get_summary(Comp *);
const char *i_cal_component_get_location(Comp *);
gboolean i_cal_time_is_date(const Tempo *);
gboolean i_cal_time_is_utc(const Tempo *);
void i_cal_time_get_date(const Tempo *, int *, int *, int *);
void i_cal_time_get_time(const Tempo *, int *, int *, int *);
Fuso *i_cal_time_get_timezone(const Tempo *);
Fuso *i_cal_timezone_get_utc_timezone(void);
Fuso *e_cal_util_get_system_timezone(void);
void e_cal_client_set_default_timezone(Cli *, Fuso *);
time_t i_cal_time_as_timet_with_zone(const Tempo *, const Fuso *);

static time_t istante(Tempo *t)
{
    Fuso *f = i_cal_time_is_utc(t) ? i_cal_timezone_get_utc_timezone() : i_cal_time_get_timezone(t); if (f && !i_cal_time_is_date(t)) return i_cal_time_as_timet_with_zone(t, f);
    struct tm m = { .tm_isdst = -1 }; int a, me, g; i_cal_time_get_date(t, &a, &me, &g); m.tm_year = a - 1900; m.tm_mon = me - 1; m.tm_mday = g; if (!i_cal_time_is_date(t)) i_cal_time_get_time(t, &m.tm_hour, &m.tm_min, &m.tm_sec); return mktime(&m);      /* senza fuso: ora di qui */
}
static char *pulito(const char *s) { char *r = g_utf8_make_valid(s ? s : "", -1); g_strdelimit(r, "\t\n\r", ' '); return r; }
static gboolean uno(Comp *c, Tempo *da, Tempo *a, gpointer colore, GCancellable *x, GError **e)
{
    (void)x; (void)e; char *t = pulito(i_cal_component_get_summary(c)), *l = pulito(i_cal_component_get_location(c)); printf("%lld\t%lld\t%d\t%s\t%s\t%s\n", (long long)istante(da), (long long)istante(a), i_cal_time_is_date(da), (char *)colore, t, l); g_free(t); g_free(l); return TRUE;
}
int main(int n, char **v)
{
    if (n < 3) { g_printerr(T("Uso: vetro-eventi DA A   (secondi Unix)\n", "Usage: vetro-eventi FROM TO   (Unix seconds)\n")); return 2; }
    GError *e = NULL; Reg *r = e_source_registry_new_sync(NULL, &e); if (!r) { g_printerr("%s\n", e->message); return 1; }
    for (GList *l = e_source_registry_list_enabled(r, "Calendar"); l; l = l->next) {
        gpointer x = e_source_get_extension(l->data, "Calendar"); if (!e_source_selectable_get_selected(x)) continue;
        Cli *c = e_cal_client_connect_sync(l->data, 0, (guint32)-1, NULL, &e); if (!c) { g_printerr("%s\n", e->message); g_clear_error(&e); continue; }
        Fuso *qui = e_cal_util_get_system_timezone(); if (qui) e_cal_client_set_default_timezone(c, qui);      /* per gli eventi senza fuso */
        char *k = e_source_selectable_dup_color(x); e_cal_client_generate_instances_sync(c, atoll(v[1]), atoll(v[2]), NULL, uno, k && *k ? k : "#62a0ea"); g_free(k); g_object_unref(c);
    }
    return 0;
}
