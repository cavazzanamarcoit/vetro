/* SPDX-License-Identifier: GPL-3.0-only */
/* Interfaccia dei plugin di vetro-pannello.
 *
 * Un plugin e una libreria .so in ~/.local/lib/vetro/plugin che esporta:
 *
 *   GtkWidget  *vetro_crea(VetroContesto *c);   obbligatoria
 *   const char  vetro_nome[];                   nome mostrato nelle preferenze
 *   const char  vetro_opzioni[];                una opzione per riga:
 *                                               chiave|tipo|predefinito|descrizione
 *       tipo: testo, numero, si-no, colore, "scala MIN MAX PASSO", oppure
 *       scelte separate da "/" (alto/basso)
 *
 * Il contesto vive quanto il widget. Timer e segnali esterni vanno chiusi nel
 * segnale "destroy" del widget: il pannello lo distrugge a ogni ricarica.
 */
#pragma once
#include <gmodule.h>
#include <gtk/gtk.h>

typedef struct {
    GKeyFile   *conf;       /* pannello.ini, in sola lettura */
    char       *id;         /* sezione del plugin, es. "script:meteo" */
    gboolean    verticale;  /* barra a sinistra o a destra */
    int         spessore;   /* pixel della barra */
    int         icona;      /* lato consigliato per le icone */
    const char *lato;       /* "alto", "basso", "sinistra", "destra" */
} VetroContesto;

G_MODULE_EXPORT GtkWidget *vetro_crea(VetroContesto *c);

/* Lettura delle opzioni (la stringa va liberata con g_free) */
char    *vetro_testo(VetroContesto *c, const char *chiave, const char *predefinito);
int      vetro_numero(VetroContesto *c, const char *chiave, int predefinito);
gboolean vetro_si(VetroContesto *c, const char *chiave, gboolean predefinito);

/* Una misura in pixel, ingrandita come il resto del pannello (Aspetto > Grandezza).
 * spessore e icona del contesto lo sono gia. */
int vetro_px(int n);

/* Pulsante piatto nello stile del pannello */
GtkWidget *vetro_pulsante(const char *icona, int lato, const char *suggerimento);

/* Finestrella ancorata a un widget: ci si aggiunge un figlio, si apre e chiude
 * con vetro_popup_alterna. Viene distrutta insieme all'ancora. */
GtkWidget *vetro_popup(VetroContesto *c, GtkWidget *ancora);
void       vetro_popup_alterna(GtkWidget *popup);
void       vetro_popup_chiudi(GtkWidget *popup);

/* Azione richiamabile da fuori: "vetro-pannello --NOME" */
void vetro_azione(const char *nome, GtkWidget *w, void (*f)(GtkWidget *w));

/* Interruttori comuni a piu plugin ("silenzio", "luce"): restano anche dopo l'uscita.
 * vetro_su_stato chiama f a ogni cambiamento, finche il widget esiste. */
int  vetro_stato(const char *nome, int predefinito);
void vetro_stato_scrivi(const char *nome, int valore);
void vetro_su_stato(GtkWidget *w, void (*f)(GtkWidget *w));

/* Indicatore a schermo che sparisce da solo. valore 0-100, oppure -1 per il solo testo */
void vetro_indicatore(const char *icona, int valore, const char *testo);

/* Ambienti dell'utente (nomi da liberare con g_strfreev; NULL = nessuno) e profili:
 * 0 normale, 1 batteria, 2 gioco, 3 presentazione. Il cambio avviene subito dopo, non durante la chiamata. */
char      **vetro_ambienti(void);
const char *vetro_ambiente(void);
char       *vetro_ambiente_icona(const char *nome);
void        vetro_ambiente_attiva(const char *nome);
int         vetro_profilo(void);
void        vetro_profilo_imposta(int p);

/* Avvia un'applicazione (uris: file da aprire, o NULL) e avvisa chi si e
 * registrato con vetro_su_avvio, che cosi puo mostrarla prima della finestra */
void vetro_avvia_app(GtkWidget *da, GAppInfo *a, GList *uris);
void vetro_su_avvio(GtkWidget *w, void (*f)(GtkWidget *w, GAppInfo *a));

/* Avvia un comando senza attendere */
void vetro_lancia(const char *comando);
