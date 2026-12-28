/* SPDX-License-Identifier: GPL-3.0-only */
/* Lingua dei testi: italiano se il sistema e in italiano, altrimenti inglese.
 * Le due versioni stanno una accanto all'altra nel codice, senza cataloghi da
 * installare:   T("Ciao", "Hello")   dentro una funzione;
 *               D("Ciao", "Hello")   nelle tabelle costanti, da leggere con TD().
 * VETRO_LINGUA=it oppure en prevale sulla lingua del sistema. */
#ifndef VETRO_LINGUA_H
#define VETRO_LINGUA_H
#include <stdlib.h>
#include <string.h>

static inline int vetro_en(void)
{
    static int en = -1; if (en >= 0) return en;
    static const char *const V[] = { "VETRO_LINGUA", "LC_ALL", "LC_MESSAGES", "LANG" }; const char *s = "";
    for (int i = 0; i < 4; i++) { const char *v = getenv(V[i]); if (v && *v) { s = v; break; } }
    const char *l = getenv("LANGUAGE"), *f = getenv("VETRO_LINGUA"); if (l && *l && !(f && *f) && strcmp(s, "C") && strcmp(s, "POSIX") && *s) s = l;      /* come gettext */
    return en = !(!strncmp(s, "it", 2) && (!s[2] || strchr("_.@:-", s[2])));
}
#define T(it, en) (vetro_en() ? (en) : (it))
#define D(it, en) "\1" it "\0" en
static inline const char *TD(const char *s) { return !s || *s != 1 ? s : vetro_en() ? s + strlen(s) + 1 : s + 1; }
#endif
