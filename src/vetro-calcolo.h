/* SPDX-License-Identifier: GPL-3.0-only */
/* Calcoli scritti nella ricerca del menu: + - * / ^ %, parentesi, funzioni,
 * virgola o punto, "15% di 200", "80 + 22%". Gli angoli sono in gradi. */
#pragma once
#include <glib.h>
#include <math.h>
#include <string.h>
typedef struct { const char *p; int op, prof; gboolean male, perc, gradi; } Calc;
static double c_somma(Calc *c);
static void c_spazi(Calc *c) { while (*c->p == ' ') c->p++; }
static double c_base(Calc *c)
{
    static const struct { const char *n; double (*f)(double); int g; } F[] = { { "sqrt", sqrt, 0 }, { "radice", sqrt, 0 }, { "asin", asin, 2 }, { "acos", acos, 2 }, { "atan", atan, 2 }, { "sin", sin, 1 }, { "sen", sin, 1 }, { "cos", cos, 1 }, { "tan", tan, 1 }, { "ln", log, 0 }, { "log", log10, 0 }, { "exp", exp, 0 }, { "abs", fabs, 0 }, { "round", round, 0 } };
    c_spazi(c); if (c->male || ++c->prof > 60) { c->male = TRUE; return 0; }
    double v = 0; if (*c->p == '(') { c->p++; v = c_somma(c); c_spazi(c); if (*c->p == ')') c->p++; else if (*c->p) c->male = TRUE; c->perc = FALSE; }      /* l'ultima parentesi si puo dimenticare */
    else if (g_ascii_isdigit(*c->p) || *c->p == '.') { char *e; if (*c->p == '0' && (c->p[1] == 'x' || c->p[1] == 'X') && g_ascii_isxdigit(c->p[2])) { v = (double)g_ascii_strtoull(c->p, &e, 16); c->op++; } else { const char *q = c->p; GString *n = g_string_new(NULL); while (g_ascii_isdigit(*q) || *q == '.') g_string_append_c(n, *q++); char *f; v = g_ascii_strtod(n->str, &f); if (*f) c->male = TRUE; g_string_free(n, TRUE); e = (char *)q; } c->p = e; }
    else if (g_ascii_isalpha(*c->p)) {
        if (g_str_has_prefix(c->p, "pi") && !g_ascii_isalpha(c->p[2])) { c->p += 2; v = G_PI; c->op++; } else if (*c->p == 'e' && !g_ascii_isalpha(c->p[1])) { c->p++; v = G_E; }
        else { guint i = 0; for (; i < G_N_ELEMENTS(F); i++) if (g_str_has_prefix(c->p, F[i].n) && !g_ascii_isalpha(c->p[strlen(F[i].n)])) break; if (i == G_N_ELEMENTS(F)) { c->male = TRUE; return 0; } c->p += strlen(F[i].n); c->op++; double a = c_base(c); c->gradi |= F[i].g > 0; v = F[i].f(F[i].g == 1 ? a * G_PI / 180 : a); if (F[i].g == 2) v *= 180 / G_PI; if (F[i].g == 1 && fabs(v) < 1e-15) v = 0; }
    } else c->male = TRUE;
    c->prof--; return v;
}
static double c_segno(Calc *c);
static double c_potenza(Calc *c) { double v = c_base(c); c_spazi(c); while (*c->p == '!') { c->p++; c->op++; if (v < 0 || v > 170 || v != floor(v)) c->male = TRUE; else v = round(tgamma(v + 1)); c_spazi(c); } if (*c->p == '^' || (c->p[0] == '*' && c->p[1] == '*')) { c->p += *c->p == '^' ? 1 : 2; c->op++; v = pow(v, c_segno(c)); } return v; }
static double c_segno(Calc *c) { c_spazi(c); if (++c->prof > 60) { c->male = TRUE; return 0; } double v; if (*c->p == '-') { c->p++; v = -c_segno(c); } else if (*c->p == '+') { c->p++; v = c_segno(c); } else v = c_potenza(c); c->prof--; return v; }
static double c_fattore(Calc *c) { double v = c_segno(c); c_spazi(c); c->perc = FALSE; if (*c->p == '%') { c->p++; c->op++; c->perc = TRUE; v /= 100; c_spazi(c); } return v; }
static double c_prodotto(Calc *c)
{
    double v = c_fattore(c); for (;;) {
        gboolean p = c->perc; c_spazi(c); if (*c->p == '*' && c->p[1] != '*') { c->p++; c->op++; v *= c_fattore(c); c->perc = FALSE; } else if (*c->p == '/' || *c->p == ':') { c->p++; c->op++; v /= c_fattore(c); c->perc = FALSE; }
        else if (g_ascii_tolower(*c->p) == 'x' && !g_ascii_isalpha(c->p[1])) { c->p++; c->op++; v *= c_fattore(c); c->perc = FALSE; }
        else if (g_str_has_prefix(c->p, "di ") || g_str_has_prefix(c->p, "of ")) { c->p += 3; c->op++; v *= c_fattore(c); c->perc = FALSE; }
        else if (*c->p == '(' || (g_ascii_isalpha(*c->p) && strncmp(c->p, "mod", 3))) { c->op++; v *= c_segno(c); c->perc = FALSE; }      /* 2(3+4), 2pi */
        else if (g_str_has_prefix(c->p, "mod")) { c->p += 3; c->op++; v = fmod(v, c_fattore(c)); c->perc = FALSE; } else { c->perc = p; return v; }
        if (c->male) return 0; }
}
static double c_somma(Calc *c)
{
    double v = c_prodotto(c); for (;;) { c_spazi(c); char s = *c->p; if (c->male || (s != '+' && s != '-')) return v; c->p++; c->op++; double b = c_prodotto(c); if (c->perc) b *= v; double w = s == '+' ? v + b : v - b; v = fabs(w) < 1e-13 * fabs(b) ? 0 : w; /* 0,3 - 0,1 - 0,2 */ c->perc = FALSE; }      /* 80 + 22% */
}
/* Il risultato come testo, o NULL se non è un calcolo */
static char *calcola(const char *t, gboolean *gradi)
{
    if (strlen(t) > 200) return NULL; GString *s = g_string_new(NULL); gboolean punto = strchr(t, '.') != NULL, virg = strchr(t, ',') != NULL;
    for (const char *p = t; *p; p = g_utf8_next_char(p)) { gunichar u = g_utf8_get_char(p); if (u == 0xd7) g_string_append_c(s, '*'); else if (u == 0xf7) g_string_append_c(s, '/'); else if (u == 0x2212) g_string_append_c(s, '-'); else if (u == 0xb2) g_string_append(s, "^2"); else if (u == 0x20ac) continue; else if (u == 0x221a) g_string_append(s, "sqrt "); else if (u == 0x3c0) g_string_append(s, "pi "); else if (u == (vetro_en() ? ',' : '.') && punto && virg) continue; else if (u == ',' && vetro_en() && p > t && g_ascii_isdigit(p[-1]) && strspn(p + 1, "0123456789") == 3) continue; /* 1,000 */ else if (u == ',') g_string_append_c(s, '.'); else if (u > 126) { g_string_free(s, TRUE); return NULL; } else g_string_append_c(s, g_ascii_tolower((char)u)); }
    char *q = g_strstrip(s->str); if (*q == '=') q++; int n = strlen(q); if (n && q[n-1] == '=') q[n-1] = 0; Calc c = { .p = q }; double v = c_somma(&c); c_spazi(&c); gboolean ok = !c.male && !*c.p && c.op && isfinite(v); g_string_free(s, TRUE); if (!ok) return NULL; if (gradi) *gradi = c.gradi;
    char b[64]; if (fabs(v) >= 1e15 || (v && fabs(v) < 1e-4)) g_ascii_formatd(b, sizeof b, "%.10g", v); else { g_ascii_formatd(b, sizeof b, "%.12g", v); if (strchr(b, 'e')) g_ascii_formatd(b, sizeof b, "%.0f", v); } if (!vetro_en()) for (char *p = b; *p; p++) if (*p == '.') *p = ','; return g_strdup(b);
}
