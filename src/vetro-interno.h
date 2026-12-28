/* SPDX-License-Identifier: GPL-3.0-only */
/* Cio che i pezzi del pannello si passano fra loro (non per i plugin) */
#pragma once
#include "vetro-plugin.h"
#include <gio/gio.h>

/* vetro-colori.c */
typedef struct { gboolean chiaro; char accento[8], su[8]; } Tinte;
const Tinte *vetro_tinte(void);
gboolean vetro_colori(GKeyFile *conf, gboolean forza);              /* ricalcola e scrive i temi; TRUE se e cambiato qualcosa */
void vetro_colori_segui(void (*cambiati)(void));    /* da chiamare una volta: avvisa quando cambia lo sfondo o l'ora */

/* vetro-modi.c: profili (batteria, gioco...) e ambienti dell'utente */
void vetro_modi_avvia(void (*ricarica)(void), gboolean (*azione)(const char *));
void vetro_modi_sovrapponi(GKeyFile *conf);         /* le voci dell'ambiente attivo sopra pannello.ini, senza scriverci */
void vetro_modi_riletti(void);                      /* ambienti.ini e cambiato */
gboolean vetro_modi_azione(const char *nome);

/* vetro-pannello.c: quanto ingrandire le misure (1 = 100 %) e, a parte, il testo */
double vetro_ingrandimento(GKeyFile *conf, double *testo);

/* xfconf, in silenzio: se manca il canale o la voce non e un errore */
GVariant *xf_leggi(const char *canale, const char *voce);
void xf_scrivi(const char *canale, const char *voce, GVariant *v);      /* v NULL: toglie la voce */
