/* SPDX-License-Identifier: GPL-3.0-only */
/* Alba e tramonto senza rete: servono a luce notturna e tema automatico */
#pragma once
#include <glib.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
/* Alba e tramonto dal fuso orario: zone.tab dice dove si trova la sua citta. Nessuna richiesta in rete. */
static gboolean coordinate(double *la, double *lo)
{
    static double A, O; static int fatto; if (fatto) { *la = A; *lo = O; return fatto > 0; }
    fatto = -1; char *z = NULL, *t = NULL, *l = g_file_read_link("/etc/localtime", NULL); const char *p = l ? strstr(l, "zoneinfo/") : NULL; if (p) z = g_strdup(p + 9); else if (g_file_get_contents("/etc/timezone", &z, NULL, NULL)) g_strstrip(z);
    if (z && g_file_get_contents("/usr/share/zoneinfo/zone.tab", &t, NULL, NULL)) {
        char **r = g_strsplit(t, "\n", -1);
        for (int i = 0; r[i] && fatto < 0; i++) {
            char **v = g_strsplit(r[i], "\t", 4); if (*r[i] != '#' && g_strv_length(v) >= 3 && !strcmp(v[2], z)) {
                const char *q = v[1] + 1; while (g_ascii_isdigit(*q)) q++; int n = q - v[1] - 1, m = strlen(q) - 1, a = abs(atoi(v[1])), o = abs(atoi(q));
                A = n > 4 ? a / 10000 + a / 100 % 100 / 60. : a / 100 + a % 100 / 60.; O = m > 5 ? o / 10000 + o / 100 % 100 / 60. : o / 100 + o % 100 / 60.; if (*v[1] == '-') A = -A; if (*q == '-') O = -O; fatto = 1; }
            g_strfreev(v);
        }
        g_strfreev(r);
    }
    g_free(z); g_free(t); g_free(l); *la = A; *lo = O; return fatto > 0;
}
static void sole(time_t ora, int *sorge, int *tramonta)      /* minuti dalla mezzanotte locale; notte o giorno polari: tutto o niente */
{
    double la, lo; *sorge = 7 * 60; *tramonta = 20 * 60; if (!coordinate(&la, &lo)) return;
    struct tm t; localtime_r(&ora, &t); double g = 2 * G_PI / 365 * (t.tm_yday + .5), dec = .006918 - .399912 * cos(g) + .070257 * sin(g) - .006758 * cos(2 * g) + .000907 * sin(2 * g), eq = 229.18 * (.000075 + .001868 * cos(g) - .032077 * sin(g) - .014615 * cos(2 * g) - .040849 * sin(2 * g));
    double r = la * G_PI / 180, h = (cos(90.833 * G_PI / 180) - sin(r) * sin(dec)) / (cos(r) * cos(dec)); if (h >= 1) { *sorge = 720; *tramonta = 720; return; } if (h <= -1) { *sorge = 0; *tramonta = 1440; return; }
    double a = acos(h) * 180 / G_PI, m = 720 - 4 * lo - eq + t.tm_gmtoff / 60.; *sorge = ((int)(m - 4 * a) + 1440) % 1440; *tramonta = ((int)(m + 4 * a) + 1440) % 1440;
}
