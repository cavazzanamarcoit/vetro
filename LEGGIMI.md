# Vetro per XFCE

**Una scrivania leggera, veloce e in stile vetro per XFCE su X11.** Pannello, menu, notifiche, sfondi animati, finestre affiancate,
catture dello schermo, icone, schermata di accesso e un custode che impedisce a XFCE di dimenticare le scorciatoie.
Scritta in C, con una regola sola: tutto risponde subito e da fermo non consuma nulla. [English](README.md)

![Tre finestre affiancate](docs/img/desktop.jpg)

| Programma | Cosa fa |
|---|---|
| `vetro-scorciatoie` | Custodisce le scorciatoie e le ripristina se XFCE le perde |
| `vetro-finestre` | Metà, angoli e terzi con gap. Con `angoli` resta attivo e arrotonda le finestre |
| `vetro-sfondo` | Sfondo animato al posto di `xfdesktop`; si ferma quando è coperto |
| `vetro-pannello` | Pannello divisibile in pezzi, con plugin |
| `vetro-cattura` | Cattura un'area, una finestra o lo schermo, ci disegna sopra, preleva colori |
| `vetro-eventi` | Legge gli eventi del calendario per l'orologio (solo dove c'è evolution-data-server) |

## Installare

Serve XFCE 4.16 o successivo, su X11. Dentro la sessione XFCE, senza `sudo`: scarica `vetro-1.1.0-x86_64.tar.xz` dalla
[pagina Releases](../../releases), estrailo, apri un terminale nella cartella ed esegui:

    ./install.sh

I programmi sono già compilati. L'installatore controlla la versione di XFCE, installa da solo ciò che manca con il gestore dei
pacchetti (chiede la password una volta), salva le impostazioni attuali e avvia Vetro nella sessione in uso. Rieseguirlo aggiorna
Vetro e conserva la tua configurazione. Dai sorgenti è uguale: `git clone`, poi `./install.sh`, che in più installa il compilatore.

    ./install.sh --login             # prepara anche la schermata di accesso (solo LightDM)
    ./install.sh --shortcuts-only    # solo il custode delle scorciatoie
    ./install.sh --no-deps           # non installa pacchetti, scrive il comando per farlo
    ./install.sh --build             # compila anche se ci sono i programmi pronti
    ./uninstall.sh                   # XFCE torna com'era

L'interfaccia è in italiano se il sistema è in italiano, altrimenti in inglese (`VETRO_LINGUA=it` o `en` per forzarla).

### Distribuzioni provate

Conta la versione di XFCE, non la distribuzione. Su ognuna: sessione XFCE vera, installazione, uso, seconda installazione,
disinstallazione e confronto con la sessione di prima.

| Distribuzione | XFCE | Esito |
|---|---|---|
| Linux Mint 22.3 | 4.18 | Sviluppato e usato qui, schermata di accesso compresa |
| Debian 11, 12, 13 | 4.16, 4.18, 4.20 | Funziona |
| Fedora 45, Arch Linux, openSUSE Tumbleweed | 4.20 | Funziona |

Tranne Mint, le prove sono state fatte in contenitori con uno schermo annidato, non su macchine installate. Su Debian 12, Fedora, Arch e
openSUSE la schermata di accesso è stata installata e tolta senza problemi, ma mai mostrata da un avvio vero. Ubuntu, Xubuntu, MX Linux,
EndeavourOS e simili dovrebbero funzionare: previsto, non verificato.
**Non funziona** su Wayland né con cartelle personali che contengono spazi nel percorso. **Mai provati su hardware vero:** gesti del touchpad, luminosità, batteria.
Ciò che il sistema non offre (NetworkManager, Bluetooth, luminosità...) semplicemente non compare.

## Tasti

Super apre il menu e basta. **Ctrl + Alt comanda la scrivania**: frecce per spostarsi, tastierino per disporre la finestra,
iniziale della parola per aprire qualcosa. Maiusc in più dà la variante. Ctrl+Alt+H mostra tutto l'elenco.

| Tasti | Azione |
|---|---|
| Super | Menu |
| Alt + Tab | Passa da una finestra all'altra, con miniature |
| Ctrl + Alt + ← / → | Spazio precedente / successivo (con Maiusc porta con sé la finestra) |
| Ctrl + Alt + ↑ / ↓ | Tutte le finestre insieme / la scrivania |
| Ctrl + 1…4 | Vai a quello spazio |
| Alt + − | Chiudi la finestra |
| Alt + F9 / F10 / F11 | Riduci a icona / ingrandisci / schermo intero |

Il tastierino è la mappa dello schermo, con BlocNum acceso o spento:

| Ctrl + Alt + | | |
|---|---|---|
| 7 angolo | 8 metà sopra | 9 angolo |
| 4 metà sinistra; di nuovo un terzo, poi due terzi | 5 al centro; di nuovo il terzo centrale | 6 come 4, a destra |
| 1 angolo | 2 metà sotto | 3 angolo |
| 0 com'era prima | Invio tutto lo spazio | + / − allarga e stringe, con le vicine |

| Ctrl + Alt + | Azione |
|---|---|
| T, F, I | Terminale, File, Impostazioni Vetro |
| V, P | Appunti, Preleva un colore |
| C, N, A | Controlli rapidi, Notifiche, Ambienti (Maiusc + N: non disturbare) |
| L, H | Blocca lo schermo, legenda dei tasti |
| 1…4 / 0 sopra le lettere | Ambiente / ambiente di base (Maiusc + 1…4: disposizioni salvate) |

**Ogni azione ha un solo tasto**: con due, il gestore delle finestre di XFCE ne ascolta uno a caso. Perciò l'installazione toglie tutte le
scorciatoie di prima (anche le tue personali) e mette queste; ne resta una copia. Dei tasti di prima si tengono i comandi di terminale, file e
blocco e i tasti speciali non usati da Vetro (posta, calcolatrice...).

Sui portatili le metà stanno su Alt + Maiusc + frecce e + / − sono quelli della tastiera normale; `VETRO_TASTIERINO=si vetro-tasti applica`
(o `no`) forza la scelta. Stamp, Alt + Stamp e Maiusc + Stamp catturano un'area, la finestra, lo schermo.
Alt + trascina sposta una finestra (ai bordi si aggancia); col tasto destro la ridimensiona.

`vetro-tasti annulla` rimette le scorciatoie che c'erano prima di questo schema, `vetro-tasti applica` lo riattiva.
In una macchina virtuale + e − sono quelli della tastiera normale, perché il computer ospite può trattenere quelli del tastierino.
Ctrl + 1…4 in alcuni browser cambia scheda: qui vince lo spazio di lavoro (nei browser resta Ctrl + Tab).
Lo schema spegne anche Ctrl+Alt+Backspace, che chiuderebbe di colpo la sessione.
Alcuni editor (JetBrains, VS Code) usano combinazioni con Ctrl+Alt: quelle dello schema hanno la precedenza.

Per cambiarli: tasto destro sul pannello, "Personalizza il pannello", scheda "Scorciatoie": ci sono
tutte le azioni di XFCE e di Vetro (spazi da 1 a 12 compresi), divise in gruppi, con la ricerca e i tuoi comandi personali
(oppure `vetro-pannello --preferenze scorciatoie`). In alternativa, Impostazioni > Tastiera >
Scorciatoie applicazioni, con comandi come `~/.local/bin/vetro-finestre centro`.
`vetro-finestre` senza argomenti elenca tutte le posizioni.

## Impostazioni Vetro

Un'applicazione sola per sfondo, pannello, menu, finestre, scorciatoie, aspetto e stato dei
programmi. Si apre dal menu, dal tasto destro sul pannello o con `vetro-pannello --preferenze`.

- **Sfondo:** 35 scene in 11 gruppi. `vetro-sfondo --elenco` le elenca, `--misura [SCENA]` dice
  quanto pesano. Le più pesanti sono onda, seta e mongolfiere.
- **Cambio automatico:** in cima alla pagina Sfondo. Ogni quanti minuti, fra tutti gli sfondi o solo
  fra quelli spuntati (anche a gruppi interi), in ordine o a caso.
- **Margini dello schermo:** nella pagina Finestre, in pixel o in percentuale. Sono quelli di XFCE: valgono
  anche per le finestre massimizzate e non si sommano al pannello, vince il più grande.
- **Più monitor:** ogni schermo ha il suo sfondo, disegnato alla sua misura e in pausa quando è coperto.
  In cima alla pagina Sfondo (solo con almeno due monitor) si sceglie: lo stesso su tutti, uno per ogni
  monitor, o un'immagine sola. `vetro-sfondo --schermi` elenca i nomi. Il pannello sta sul principale.
- **Schermi diversi:** sfondi, pannello, menu e finestre si adattano a 4:3, 5:4, 16:10, 16:9, ultrawide
  e verticale. Se il pannello non ci sta tutto, nasconde da solo prima i grafici, poi gli spazi, poi i lanciatori.
- **Legenda dei tasti:** il plugin `legenda` mostra le scorciatoie in uso; si apre anche con Ctrl+Alt+H.
- **Appunti:** il plugin `appunti` ricorda le ultime 50 cose copiate (testo, immagini, file). Ctrl+Alt+V apre l'elenco:
  si scrive per cercare, Invio incolla nella finestra di prima, Maiusc+Invio senza formato, Ctrl+P fissa in cima,
  Canc toglie. Resta tutto in memoria e all'uscita si dimentica; un'opzione conserva su disco i testi fissati.
  Salta le password marcate come tali da chi le copia (KeePassXC, Firefox...); le altre vengono ricordate.
  `prove/appunti.sh` lo prova in uno schermo isolato.
- **Notifiche:** il plugin `notifiche` prende il posto di quelle di XFCE; la campanella tiene le ultime perse. Con "Non disturbare"
  passano solo le urgenti. Togliendo il plugin tornano da sole quelle di XFCE.
- **Controlli rapidi:** Wi-Fi, Bluetooth, volume, uscita audio, luminosità, luce notturna (a mano, al tramonto o a orario). Compare solo ciò che il computer ha.
- **Musica:** compare solo quando un programma suona. Tasto centrale pausa, rotella cambia brano.
- **Cattura:** l'immagine è già copiata appena si rilascia il mouse. Poi, se si vuole: penna, freccia, rettangolo, evidenziatore, sfoca, testo
  (tasti 1-6), C cambia colore, Ctrl+Z annulla, Invio ricopia, Ctrl+S salva in Immagini/Schermate.
- **Disposizioni:** si sistemano le finestre, si dà un nome, e un clic le rimette al loro posto aprendo i programmi che mancano.
  Ricorda programma, posto e spazio di lavoro; non i documenti che erano aperti. Stanno in `~/.config/vetro/disposizioni.ini`.
- **Finestra attiva:** un filo del colore di accento la contorna, con un breve alone quando si cambia; con Alt+Tab segna già quella che si sta per scegliere.
  In Impostazioni Vetro > Finestre si sceglie `sempre`, `lampo` (solo al cambio) o `mai`, e lo spessore. A schermo intero non compare; sulle massimizzate solo al cambio.
- **Miniature:** al passaggio sulle finestre del pannello (opzione `anteprime`). Ctrl+Alt+↑ le mostra tutte: si scrive per filtrare, frecce, Invio, Canc chiude.
- **Meteo:** il luogo si sceglie dal foglio; prima di allora non parte nessuna richiesta. I dati vengono da Open-Meteo.com, che riceve
  il nome cercato e le coordinate arrotondate al chilometro.
- **Orologio:** nel foglio ci sono gli eventi di GNOME Calendar (solo compilando con `--build`, dove c'è Evolution Data Server) e un timer (`25`, `1:30`, `1h 20m`).
- **Calcoli ed emoji:** nella ricerca del menu. `15% di 200`, `sqrt(2)`; `:cuore` per le emoji. Invio copia.
- **Aggancio:** trascinando una finestra ai lati prende la metà, negli angoli il quarto, in alto tutto lo spazio, in basso i terzi (fra un terzo e
  l'altro, due terzi). Esc annulla; staccandola riprende la misura di prima. Ridimensionandone una affiancata, le vicine si adattano.
- **Regole per applicazione:** nella pagina Finestre: in quale spazio e in che posizione si apre un programma.
- **Angoli e gesti:** ogni angolo dello schermo può fare qualcosa (di base solo quello in alto a sinistra: tutte le finestre). Sul touchpad tre dita di lato
  cambiano spazio, in su tutte le finestre, in giù la scrivania (X.Org 21.1 o successivo).
- **Colori:** l'accento viene dallo sfondo e cambia con lui, anche nei programmi GTK aperti. Versione scura, chiara o automatica. I programmi GNOME recenti lo
  prendono quando si riaprono; quelli Qt con `qt5ct` e `qt6ct` installati; quelli Flatpak ricevono il permesso di leggere temi e icone.
- **Ambienti:** configurazioni tue da richiamare al volo (posizione del pannello, numero di spazi, sfondo, elementi nascosti, scorciatoie...). Ognuno cambia solo le voci
  scelte e `pannello.ini` non viene toccato: tornando a quello di base torna tutto com'era. Le regole sulle finestre non cambiano mai. Stanno in `~/.config/vetro/ambienti.ini`.
- **Profili:** batteria, gioco, presentazione. Si sommano all'ambiente; gioco e presentazione finiscono con la sessione.
- **Emergenza:** se il pannello cade tre volte in un minuto riparte senza il plugin responsabile o, se non si capisce quale sia, con uno essenziale. Il triangolo rosso spiega e
  permette di riprovare. La configurazione non viene toccata.
- **Prove:** `prove/isola.sh NOME` prova un plugin in uno schermo a parte (notifiche, controlli, musica, cattura, disposizioni, finestre, orologio, meteo, calcoli, vive, alttab, modi, colori, emergenza, preferenze, tasti, schema, unico, temperatura, grandezza, stress).
  `stress` prova tutto con sequenze casuali ripetibili: vedi [docs/development.md](docs/development.md).
- **Tempo di risposta:** nella pagina Aspetto. Con 0, il valore di base, clic e cursore hanno effetto subito: le
  evidenziazioni non sfumano, i sottomenu del pannello si aprono senza attesa e i suoi pulsanti agiscono alla pressione. Negli altri programmi
  i sottomenu aspettano comunque 225 ms al passaggio del cursore: è un valore fisso di GTK 3 (con un clic si aprono subito).
  Le animazioni (spazi, finestre, sfondo) non cambiano. I programmi già aperti lo prendono quando si riaprono.
  `prove/prontezza.py` misura i tempi.
- **Menu:** categorie, preferite, ricerca che tollera gli errori, file. Tab cambia categoria,
  Ctrl+Invio mostra un file nella sua cartella. L'elenco dei file si legge solo quando si cerca.
- **Processore e memoria:** testo, barre, anelli o grafico, nelle opzioni del plugin.

## Icone

Il tema `Vetro` ha un contorno acceso su vetro scuro e copre circa 11.000 nomi fra programmi, cartelle, tipi di file e dispositivi. Si accende e si spegne in Impostazioni Vetro › Aspetto.
I simboli piccoli dei menu vengono da Papirus-Dark se c'è (`papirus-icon-theme`), altrimenti da Mint-Y o Adwaita.

- `icone/genera.py` ricava le icone da Papirus, `icone/disegni.py` contiene quelle rifatte a mano.
- `make icone` rifà il pacchetto `icone/Vetro.tar.xz` (serve `papirus-icon-theme`); `python3 icone/genera.py --foglio prova.png firefox places/folder` ne disegna un campione.
- È un'opera derivata da Papirus: licenza GPL-3, autori nel file `AUTORI` del tema.

## Schermata di accesso

    make accesso                        # compila, senza sudo (non serve con il pacchetto già pronto)
    sudo ./accesso/install.sh           # installa, con lo sfondo in uso
    sudo ./accesso/install.sh --togli   # torna a quella di prima

Serve LightDM. Vale anche per lo sblocco dello schermo. Lo sfondo segue da solo quello di ogni utente: `vetro-sfondo` lo scrive in `/var/lib/lightdm-data/UTENTE/vetro-sfondo.ini`, la cartella che LightDM riserva allo scambio con la schermata. Le opzioni sono in `/etc/vetro/accesso.ini` (`formato_ora`, `scala`, `cursore`, sfondo per chi non ne ha ancora uno).
Quella di prima resta installata: se `vetro-accesso` si chiude con un errore si apre da sola. Non c'è il lettore di schermo.
`build/vetro-accesso --prova 3` la mostra in una finestra (parola: vetro); `prove/accesso.sh foto.png [errore|rotto|tastiera]` la prova con un LightDM isolato.

## Configurare

Tasto destro sul pannello, "Personalizza il pannello". Oppure i file in `~/.config/vetro/`:
`pannello.ini`, `sfondo.ini`, `finestre.ini`, `regole.ini`, `ambienti.ini` e, facoltativo, `stile.css` (classi `.pezzo`, `.voce`, `.vetro-foglio`).

## Scorciatoie

    vetro-scorciatoie copie                 # copie datate
    vetro-scorciatoie ripristina NOME.ini   # torna a una copia
    vetro-scorciatoie doppioni              # voci registrate due volte

Chi modifica le scorciatoie da uno script (quattro o più insieme) deve poi eseguire
`vetro-scorciatoie salva`, altrimenti il guardiano le considera una perdita.

## Scrivere un plugin

Il modo rapido è il plugin **Script**: mostra ciò che stampa un comando qualsiasi.
In C bastano poche righe, vedi `src/vetro-plugin.h`:

    #include "vetro-plugin.h"
    G_MODULE_EXPORT const char vetro_nome[] = "Saluto";
    G_MODULE_EXPORT const char vetro_opzioni[] = "testo|testo|Ciao|Testo da mostrare";
    GtkWidget *vetro_crea(VetroContesto *c) {
        char *t = vetro_testo(c, "testo", "Ciao");
        GtkWidget *l = gtk_label_new(t); g_free(t);
        return l;
    }

Si salva in `src/plugin/saluto.c` e si riesegue `./install.sh --build`: compare da solo nelle preferenze.
I plugin girano dentro il pannello: se uno lo fa cadere, il pannello si riavvia da solo e, se insiste, lo mette da parte.

Guide complete, in inglese: [configurazione](docs/configuration.md), [plugin](docs/plugins.md), [sviluppo](docs/development.md).

## Licenza

[GPL-3.0](LICENSE). Il tema di icone deriva da [Papirus](https://github.com/PapirusDevelopmentTeam/papirus-icon-theme) (GPL-3.0).
Dati meteo di [Open-Meteo.com](https://open-meteo.com) (CC BY 4.0). Sviluppato con [Claude Code](https://claude.com/claude-code).
