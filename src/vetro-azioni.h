/* SPDX-License-Identifier: GPL-3.0-only */
/* Le azioni che hanno una scorciatoia: elenco unico per "Impostazioni Vetro" e
 * per la legenda del pannello. Le combinazioni stanno in xfconf, le stesse di
 * Impostazioni > Tastiera. */
#pragma once
#include "vetro-lingua.h"
#include <gtk/gtk.h>
#include <string.h>

#define CANALE "xfce4-keyboard-shortcuts"
/* val NULL: titolo di un gruppo, e sez e la sua categoria ("#": voci numerate, mostrate in piccolo); val che inizia con @: programma di Vetro.
 * Ci sono tutte le azioni di xfwm4 (4.16-4.20), tranne i tasti interni di spostamento, e tutte quelle di Vetro. */
static const struct { const char *nome, *sez, *val; } AZIONI[] = {
    { D("Finestra", "Window"), "finestre", NULL },
    { D("Chiudi", "Close"), "xfwm4", "close_window_key" },
    { D("Ingrandisci o ripristina", "Maximize or restore"), "xfwm4", "maximize_window_key" },
    { D("Riduci a icona", "Minimize"), "xfwm4", "hide_window_key" },
    { D("Schermo intero", "Full screen"), "xfwm4", "fullscreen_key" },
    { D("Ingrandisci in altezza", "Maximize vertically"), "xfwm4", "maximize_vert_key" },
    { D("Ingrandisci in larghezza", "Maximize horizontally"), "xfwm4", "maximize_horiz_key" },
    { D("Tieni in primo piano", "Keep on top"), "xfwm4", "above_key" },
    { D("Mostra su tutti gli spazi", "Show on all workspaces"), "xfwm4", "stick_window_key" },
    { D("Arrotola nella barra del titolo", "Roll up into the title bar"), "xfwm4", "shade_window_key" },
    { D("Porta davanti", "Bring to front"), "xfwm4", "raise_window_key" },
    { D("Manda dietro", "Send to back"), "xfwm4", "lower_window_key" },
    { D("Porta davanti o dietro", "Bring to front or send to back"), "xfwm4", "raiselower_window_key" },
    { D("Sposta con le frecce", "Move with the arrow keys"), "xfwm4", "move_window_key" },
    { D("Ridimensiona con le frecce", "Resize with the arrow keys"), "xfwm4", "resize_window_key" },
    { D("Menu della finestra", "Window menu"), "xfwm4", "popup_menu_key" },
    { D("Chiudi un programma bloccato", "Kill a frozen program"), "commands", "xkill" },
    { D("Passare da una all'altra", "Switching windows"), "finestre", NULL },
    { D("Finestra successiva", "Next window"), "commands", "@vetro-pannello --finestra-dopo" },
    { D("Finestra precedente", "Previous window"), "commands", "@vetro-pannello --finestra-prima" },
    { D("Tutte le finestre insieme", "All windows at once"), "commands", "@vetro-pannello --panoramica" },
    { D("Mostra la scrivania", "Show the desktop"), "xfwm4", "show_desktop_key" },
    { D("Torna alla finestra di prima", "Back to the previous window"), "commands", "@vetro-finestre altra" },
    { D("Finestre della stessa applicazione", "Windows of the same application"), "xfwm4", "switch_window_key" },
    { D("Applicazione successiva", "Next application"), "xfwm4", "switch_application_key" },
    { D("Finestra successiva (quella di XFCE)", "Next window (the XFCE one)"), "xfwm4", "cycle_windows_key" },
    { D("Finestra precedente (quella di XFCE)", "Previous window (the XFCE one)"), "xfwm4", "cycle_reverse_windows_key" },
    { D("Metà", "Halves"), "affianca", NULL },
    { D("A sinistra: metà, un terzo, due terzi", "Left: half, one third, two thirds"), "commands", "@vetro-finestre gira-sinistra" },
    { D("A destra: metà, un terzo, due terzi", "Right: half, one third, two thirds"), "commands", "@vetro-finestre gira-destra" },
    { D("Metà sinistra", "Left half"), "commands", "@vetro-finestre sinistra" },
    { D("Metà destra", "Right half"), "commands", "@vetro-finestre destra" },
    { D("Metà superiore", "Top half"), "commands", "@vetro-finestre sopra" },
    { D("Metà inferiore", "Bottom half"), "commands", "@vetro-finestre sotto" },
    { D("Angoli", "Corners"), "affianca", NULL },
    { D("In alto a sinistra", "Top left"), "commands", "@vetro-finestre alto-sinistra" },
    { D("In alto a destra", "Top right"), "commands", "@vetro-finestre alto-destra" },
    { D("In basso a sinistra", "Bottom left"), "commands", "@vetro-finestre basso-sinistra" },
    { D("In basso a destra", "Bottom right"), "commands", "@vetro-finestre basso-destra" },
    { D("Tre colonne", "Three columns"), "affianca", NULL },
    { D("Terzo sinistro", "Left third"), "commands", "@vetro-finestre terzo-sinistra" },
    { D("Terzo centrale", "Center third"), "commands", "@vetro-finestre terzo-centro" },
    { D("Terzo destro", "Right third"), "commands", "@vetro-finestre terzo-destra" },
    { D("Due terzi a sinistra", "Left two thirds"), "commands", "@vetro-finestre due-terzi-sinistra" },
    { D("Due terzi a destra", "Right two thirds"), "commands", "@vetro-finestre due-terzi-destra" },
    { D("Ultime tre finestre in colonna", "Last three windows in columns"), "commands", "@vetro-finestre in-tre" },
    { D("Centro e dimensione", "Center and size"), "affianca", NULL },
    { D("Al centro, poi terzo centrale", "Center, then center third"), "commands", "@vetro-finestre gira-centro" },
    { D("Al centro, sospesa", "Center, floating"), "commands", "@vetro-finestre centro" },
    { D("Allarga, con le vicine", "Widen, with its neighbors"), "commands", "@vetro-finestre allarga" },
    { D("Stringi, con le vicine", "Narrow, with its neighbors"), "commands", "@vetro-finestre stringi" },
    { D("Tutto lo spazio", "Full area"), "commands", "@vetro-finestre piena" },
    { D("Com'era prima", "As it was before"), "commands", "@vetro-finestre libera" },
    { D("Riempi lo spazio libero intorno", "Fill the free space around"), "xfwm4", "fill_window_key" },
    { D("Riempi in altezza", "Fill vertically"), "xfwm4", "fill_vert_key" },
    { D("Riempi in larghezza", "Fill horizontally"), "xfwm4", "fill_horiz_key" },
    { D("Porta la finestra su un altro schermo", "Move the window to another display"), "affianca", NULL },
    { D("Sullo schermo a sinistra", "To the display on the left"), "xfwm4", "move_window_to_monitor_left_key" },
    { D("Sullo schermo a destra", "To the display on the right"), "xfwm4", "move_window_to_monitor_right_key" },
    { D("Sullo schermo sopra", "To the display above"), "xfwm4", "move_window_to_monitor_up_key" },
    { D("Sullo schermo sotto", "To the display below"), "xfwm4", "move_window_to_monitor_down_key" },
    { D("Affiancamento di XFCE (senza spazi intorno)", "XFCE tiling (without gaps)"), "affianca", NULL },
    { D("Metà sinistra", "Left half"), "xfwm4", "tile_left_key" },
    { D("Metà destra", "Right half"), "xfwm4", "tile_right_key" },
    { D("Metà superiore", "Top half"), "xfwm4", "tile_up_key" },
    { D("Metà inferiore", "Bottom half"), "xfwm4", "tile_down_key" },
    { D("In alto a sinistra", "Top left"), "xfwm4", "tile_up_left_key" },
    { D("In alto a destra", "Top right"), "xfwm4", "tile_up_right_key" },
    { D("In basso a sinistra", "Bottom left"), "xfwm4", "tile_down_left_key" },
    { D("In basso a destra", "Bottom right"), "xfwm4", "tile_down_right_key" },
    { D("Spostarsi fra gli spazi", "Moving between workspaces"), "spazi", NULL },
    { D("Spazio a sinistra", "Workspace to the left"), "xfwm4", "left_workspace_key" },
    { D("Spazio a destra", "Workspace to the right"), "xfwm4", "right_workspace_key" },
    { D("Spazio sopra", "Workspace above"), "xfwm4", "up_workspace_key" },
    { D("Spazio sotto", "Workspace below"), "xfwm4", "down_workspace_key" },
    { D("Spazio dopo", "Next workspace"), "xfwm4", "next_workspace_key" },
    { D("Spazio prima", "Previous workspace"), "xfwm4", "prev_workspace_key" },
    { D("Vai allo spazio", "Go to workspace"), "spazi#", NULL },
    { D("Vai allo spazio 1", "Go to workspace 1"), "xfwm4", "workspace_1_key" },
    { D("Vai allo spazio 2", "Go to workspace 2"), "xfwm4", "workspace_2_key" },
    { D("Vai allo spazio 3", "Go to workspace 3"), "xfwm4", "workspace_3_key" },
    { D("Vai allo spazio 4", "Go to workspace 4"), "xfwm4", "workspace_4_key" },
    { D("Vai allo spazio 5", "Go to workspace 5"), "xfwm4", "workspace_5_key" },
    { D("Vai allo spazio 6", "Go to workspace 6"), "xfwm4", "workspace_6_key" },
    { D("Vai allo spazio 7", "Go to workspace 7"), "xfwm4", "workspace_7_key" },
    { D("Vai allo spazio 8", "Go to workspace 8"), "xfwm4", "workspace_8_key" },
    { D("Vai allo spazio 9", "Go to workspace 9"), "xfwm4", "workspace_9_key" },
    { D("Vai allo spazio 10", "Go to workspace 10"), "xfwm4", "workspace_10_key" },
    { D("Vai allo spazio 11", "Go to workspace 11"), "xfwm4", "workspace_11_key" },
    { D("Vai allo spazio 12", "Go to workspace 12"), "xfwm4", "workspace_12_key" },
    { D("Portare con sé la finestra", "Bringing the window along"), "spazi", NULL },
    { D("Porta la finestra a sinistra", "Move the window left"), "xfwm4", "move_window_left_workspace_key" },
    { D("Porta la finestra a destra", "Move the window right"), "xfwm4", "move_window_right_workspace_key" },
    { D("Porta la finestra allo spazio sopra", "Move the window to the workspace above"), "xfwm4", "move_window_up_workspace_key" },
    { D("Porta la finestra allo spazio sotto", "Move the window to the workspace below"), "xfwm4", "move_window_down_workspace_key" },
    { D("Porta la finestra allo spazio dopo", "Move the window to the next workspace"), "xfwm4", "move_window_next_workspace_key" },
    { D("Porta la finestra allo spazio prima", "Move the window to the previous workspace"), "xfwm4", "move_window_prev_workspace_key" },
    { D("Porta la finestra allo spazio", "Move the window to workspace"), "spazi#", NULL },
    { D("Porta la finestra allo spazio 1", "Move the window to workspace 1"), "xfwm4", "move_window_workspace_1_key" },
    { D("Porta la finestra allo spazio 2", "Move the window to workspace 2"), "xfwm4", "move_window_workspace_2_key" },
    { D("Porta la finestra allo spazio 3", "Move the window to workspace 3"), "xfwm4", "move_window_workspace_3_key" },
    { D("Porta la finestra allo spazio 4", "Move the window to workspace 4"), "xfwm4", "move_window_workspace_4_key" },
    { D("Porta la finestra allo spazio 5", "Move the window to workspace 5"), "xfwm4", "move_window_workspace_5_key" },
    { D("Porta la finestra allo spazio 6", "Move the window to workspace 6"), "xfwm4", "move_window_workspace_6_key" },
    { D("Porta la finestra allo spazio 7", "Move the window to workspace 7"), "xfwm4", "move_window_workspace_7_key" },
    { D("Porta la finestra allo spazio 8", "Move the window to workspace 8"), "xfwm4", "move_window_workspace_8_key" },
    { D("Porta la finestra allo spazio 9", "Move the window to workspace 9"), "xfwm4", "move_window_workspace_9_key" },
    { D("Porta la finestra allo spazio 10", "Move the window to workspace 10"), "xfwm4", "move_window_workspace_10_key" },
    { D("Porta la finestra allo spazio 11", "Move the window to workspace 11"), "xfwm4", "move_window_workspace_11_key" },
    { D("Porta la finestra allo spazio 12", "Move the window to workspace 12"), "xfwm4", "move_window_workspace_12_key" },
    { D("Aggiungere e togliere spazi", "Adding and removing workspaces"), "spazi", NULL },
    { D("Aggiungi uno spazio", "Add a workspace"), "xfwm4", "add_workspace_key" },
    { D("Aggiungi uno spazio accanto a questo", "Add a workspace next to this one"), "xfwm4", "add_adjacent_workspace_key" },
    { D("Togli l'ultimo spazio", "Remove the last workspace"), "xfwm4", "del_workspace_key" },
    { D("Togli questo spazio", "Remove this workspace"), "xfwm4", "del_active_workspace_key" },
    { D("Riquadri di Vetro", "Vetro popups"), "vetro", NULL },
    { D("Apri il menu", "Open the menu"), "commands", "@vetro-pannello --menu" },
    { D("Cronologia degli appunti", "Clipboard history"), "commands", "@vetro-pannello --appunti" },
    { D("Controlli rapidi", "Quick settings"), "commands", "@vetro-pannello --controlli" },
    { D("Notifiche", "Notifications"), "commands", "@vetro-pannello --notifiche" },
    { D("Calendario e timer", "Calendar and timer"), "commands", "@vetro-pannello --calendario" },
    { D("Meteo", "Weather"), "commands", "@vetro-pannello --meteo" },
    { D("Musica: apri il riquadro", "Music: open the panel"), "commands", "@vetro-pannello --musica" },
    { D("Legenda dei tasti", "Keyboard guide"), "commands", "@vetro-pannello --legenda" },
    { D("Impostazioni Vetro", "Vetro settings"), "commands", "@vetro-pannello --preferenze" },
    { D("Ambiente", "Environment"), "vetro#", NULL },
    { D("Ambiente 1", "Environment 1"), "commands", "@vetro-pannello --ambiente-1" },
    { D("Ambiente 2", "Environment 2"), "commands", "@vetro-pannello --ambiente-2" },
    { D("Ambiente 3", "Environment 3"), "commands", "@vetro-pannello --ambiente-3" },
    { D("Ambiente 4", "Environment 4"), "commands", "@vetro-pannello --ambiente-4" },
    { D("Ambiente 5", "Environment 5"), "commands", "@vetro-pannello --ambiente-5" },
    { D("Ambiente 6", "Environment 6"), "commands", "@vetro-pannello --ambiente-6" },
    { D("Ambiente 7", "Environment 7"), "commands", "@vetro-pannello --ambiente-7" },
    { D("Ambiente 8", "Environment 8"), "commands", "@vetro-pannello --ambiente-8" },
    { D("Ambiente 9", "Environment 9"), "commands", "@vetro-pannello --ambiente-9" },
    { D("Ambienti e profili", "Environments and profiles"), "vetro", NULL },
    { D("Elenco di ambienti e profili", "List of environments and profiles"), "commands", "@vetro-pannello --ambienti" },
    { D("Ambiente dopo", "Next environment"), "commands", "@vetro-pannello --ambiente-dopo" },
    { D("Ambiente di base", "Base environment"), "commands", "@vetro-pannello --ambiente-base" },
    { D("Profilo normale", "Normal profile"), "commands", "@vetro-pannello --profilo-normale" },
    { D("Profilo batteria", "Battery profile"), "commands", "@vetro-pannello --profilo-batteria" },
    { D("Profilo gioco", "Gaming profile"), "commands", "@vetro-pannello --profilo-gioco" },
    { D("Profilo presentazione", "Presentation profile"), "commands", "@vetro-pannello --profilo-presentazione" },
    { D("Apri la disposizione salvata", "Open the saved layout"), "vetro#", NULL },
    { D("Apri la disposizione 1", "Open layout 1"), "commands", "@vetro-pannello --disposizione-1" },
    { D("Apri la disposizione 2", "Open layout 2"), "commands", "@vetro-pannello --disposizione-2" },
    { D("Apri la disposizione 3", "Open layout 3"), "commands", "@vetro-pannello --disposizione-3" },
    { D("Apri la disposizione 4", "Open layout 4"), "commands", "@vetro-pannello --disposizione-4" },
    { D("Disposizioni", "Layouts"), "vetro", NULL },
    { D("Elenco delle disposizioni", "List of layouts"), "commands", "@vetro-pannello --disposizioni" },
    { D("Programmi", "Programs"), "sistema", NULL },
    { D("Terminale", "Terminal"), "commands", "exo-open --launch TerminalEmulator" },
    { "File", "commands", "thunar" },
    { "Browser", "commands", "exo-open --launch WebBrowser" },
    { D("Posta", "Mail"), "commands", "exo-open --launch MailReader" },
    { D("Esegui un comando", "Run a command"), "commands", "xfce4-appfinder --collapsed" },
    { D("Cerca un programma", "Find a program"), "commands", "xfce4-appfinder" },
    { D("Attività in corso", "Task manager"), "commands", "xfce4-taskmanager" },
    { D("Impostazioni di XFCE", "XFCE settings"), "commands", "xfce4-settings-manager" },
    { D("Lettore dello schermo", "Screen reader"), "commands", "orca" },
    { D("Cattura dello schermo", "Screen capture"), "sistema", NULL },
    { D("Cattura un'area e disegnaci", "Capture an area and draw on it"), "commands", "@vetro-cattura" },
    { D("Cattura la finestra", "Capture the window"), "commands", "@vetro-cattura finestra" },
    { D("Cattura tutto lo schermo", "Capture the whole screen"), "commands", "@vetro-cattura schermo" },
    { D("Preleva un colore", "Pick a color"), "commands", "@vetro-cattura colore" },
    { D("Cattura con XFCE", "Capture with XFCE"), "commands", "xfce4-screenshooter" },
    { D("Cattura la finestra con XFCE", "Capture the window with XFCE"), "commands", "xfce4-screenshooter -w" },
    { D("Cattura un'area con XFCE", "Capture an area with XFCE"), "commands", "xfce4-screenshooter -r" },
    { D("Volume, luminosità e musica", "Volume, brightness and music"), "sistema", NULL },
    { D("Alza il volume", "Volume up"), "commands", "@vetro-pannello --volume-su" },
    { D("Abbassa il volume", "Volume down"), "commands", "@vetro-pannello --volume-giu" },
    { D("Muto", "Mute"), "commands", "@vetro-pannello --volume-muto" },
    { D("Alza la luminosità", "Brightness up"), "commands", "@vetro-pannello --luminosita-su" },
    { D("Abbassa la luminosità", "Brightness down"), "commands", "@vetro-pannello --luminosita-giu" },
    { D("Musica: pausa o riprendi", "Music: pause or resume"), "commands", "@vetro-pannello --musica-pausa" },
    { D("Musica: brano dopo", "Music: next track"), "commands", "@vetro-pannello --musica-avanti" },
    { D("Musica: brano prima", "Music: previous track"), "commands", "@vetro-pannello --musica-indietro" },
    { D("Luce notturna", "Night light"), "commands", "@vetro-pannello --luce-notturna" },
    { D("Non disturbare", "Do not disturb"), "commands", "@vetro-pannello --non-disturbare" },
    { D("Schermo e sessione", "Screen and session"), "sistema", NULL },
    { D("Blocca lo schermo", "Lock the screen"), "commands", "xflock4" },
    { D("Esci, riavvia o spegni…", "Log out, restart or shut down…"), "commands", "xfce4-session-logout" },
    { D("Sospendi", "Suspend"), "commands", "xfce4-session-logout --suspend" },
    { D("Esci subito", "Log out now"), "commands", "xfce4-session-logout --logout" },
    { D("Riavvia subito", "Restart now"), "commands", "xfce4-session-logout --reboot" },
    { D("Spegni subito", "Shut down now"), "commands", "xfce4-session-logout --halt" },
    { D("Scegli gli schermi", "Choose displays"), "commands", "xfce4-display-settings --minimal" },
};
#define N_AZIONI ((int)G_N_ELEMENTS(AZIONI))

G_GNUC_UNUSED static GVariant *xfconf(const char *m, GVariant *a, const char *tipo)
{
    GError *e = NULL; GDBusConnection *b = g_bus_get_sync(G_BUS_TYPE_SESSION, NULL, NULL);
    GVariant *r = b ? g_dbus_connection_call_sync(b, "org.xfce.Xfconf", "/org/xfce/Xfconf", "org.xfce.Xfconf", m, a, tipo ? G_VARIANT_TYPE(tipo) : NULL, 0, 5000, NULL, &e) : NULL;
    if (e) { g_warning("xfconf: %s", e->message); g_error_free(e); }
    if (b) g_object_unref(b);
    return r;
}
G_GNUC_UNUSED static GVariant *tutti_i_tasti(void) { return xfconf("GetAllProperties", g_variant_new("(ss)", CANALE, "/"), "(a{sv})"); }
G_GNUC_UNUSED static char *valore(const char *v) { return *v == '@' ? g_strconcat(g_get_home_dir(), "/.local/bin/", v + 1, NULL) : g_strdup(v); }
G_GNUC_UNUSED static gboolean stessa_azione(int i, const char *cmd)      /* il terminale si chiama in piu modi, secondo la distribuzione */
{
    char *v = valore(AZIONI[i].val); gboolean r = !strcmp(v, cmd) || (g_str_has_suffix(v, " TerminalEmulator") && (g_str_has_suffix(cmd, "x-terminal-emulator") || !strcmp(cmd, "xfce4-terminal"))); g_free(v); return r;
}
G_GNUC_UNUSED static const char *tasti_di(const char *p) { return strrchr(p, '/') + 1; }
G_GNUC_UNUSED static gboolean leggibile(const char *t, guint *k, GdkModifierType *m) { gtk_accelerator_parse(t, k, m); return *k != 0; }
/* Il tasto come sta scritto sulla tastiera: "1" e non "!", "Num 4" per il tastierino */
G_GNUC_UNUSED static char *nome_tasto(guint k, GdkModifierType m)
{
    if (k >= GDK_KEY_KP_0 && k <= GDK_KEY_KP_9) return g_strdup_printf("Num %u", k - GDK_KEY_KP_0);
    if (k == GDK_KEY_KP_Add) return g_strdup("Num +"); if (k == GDK_KEY_KP_Subtract) return g_strdup("Num −"); if (k == GDK_KEY_KP_Enter) return g_strdup(T("Num Invio", "Num Enter"));
    GdkKeymapKey *q; int n; if (m & GDK_SHIFT_MASK && gdk_keymap_get_entries_for_keyval(gdk_keymap_get_for_display(gdk_display_get_default()), k, &q, &n)) { gboolean base = FALSE; guint b = 0; for (int i = 0; i < n; i++) { if (q[i].level == 0) base = TRUE; else if (q[i].level == 1 && !b) { GdkKeymapKey z = q[i]; z.level = 0; b = gdk_keymap_lookup_key(gdk_keymap_get_for_display(gdk_display_get_default()), &z); } } g_free(q); if (!base && b) k = b; }
    return gtk_accelerator_get_label(k, 0);
}
G_GNUC_UNUSED static char *etichetta(const char *t) { guint k; GdkModifierType m; if (!leggibile(t, &k, &m)) return g_strdup(t); char *b = nome_tasto(k, m), *a = m ? gtk_accelerator_get_label(0, m) : g_strdup(""), *r = g_strconcat(a, *a && !g_str_has_suffix(a, "+") ? "+" : "", b, NULL); g_free(a); g_free(b); return r; }
/* La stessa voce registrata due volte: il tastierino senza BlocNum */
G_GNUC_UNUSED static gboolean di_scorta(const char *t) { guint k; GdkModifierType m; return leggibile(t, &k, &m) && (k >= GDK_KEY_KP_Home && k <= GDK_KEY_KP_Delete); }
G_GNUC_UNUSED static int tastierino_dopo(const char *a, const char *b)
{
    int x = strstr(a, "KP_") != NULL, y = strstr(b, "KP_") != NULL; if (x == y) { x = strstr(a, "XF86") != NULL; y = strstr(b, "XF86") != NULL; }
    return x != y ? x - y : strcmp(a, b);
}
/* Le combinazioni assegnate a un'azione, come percorsi xfconf: prima quelle comode */
G_GNUC_UNUSED static GList *tasti_azione(GVariant *g, int i)
{
    if (!g) return NULL;
    char *pre = g_strdup_printf("/%s/custom/", AZIONI[i].sez); GVariantIter *it; const char *p; GVariant *x; GList *l = NULL;
    g_variant_get(g, "(a{sv})", &it);
    while (g_variant_iter_loop(it, "{&sv}", &p, &x)) if (g_str_has_prefix(p, pre) && g_variant_is_of_type(x, G_VARIANT_TYPE_STRING) && stessa_azione(i, g_variant_get_string(x, NULL))) l = g_list_insert_sorted(l, g_strdup(p), (GCompareFunc)tastierino_dopo);
    g_variant_iter_free(it); g_free(pre);
    return l;
}
G_GNUC_UNUSED static GtkWidget *combinazione(const char *acc)      /* Super+C diventa due tasti disegnati */
{
    GtkWidget *b = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 3); guint k; GdkModifierType m; char *base, *mod;
    if (!leggibile(acc, &k, &m)) { base = g_strdup(acc); mod = g_strdup(""); } else { base = nome_tasto(k, m); mod = m ? gtk_accelerator_get_label(0, m) : g_strdup(""); }
    char **v = g_strsplit(mod, "+", -1);
    for (int i = 0; v[i]; i++) if (*v[i]) { GtkWidget *l = gtk_label_new(v[i]); gtk_style_context_add_class(gtk_widget_get_style_context(l), "tasto"); gtk_box_pack_start(GTK_BOX(b), l, FALSE, FALSE, 0); }
    GtkWidget *l = gtk_label_new(base); gtk_style_context_add_class(gtk_widget_get_style_context(l), "tasto"); gtk_box_pack_start(GTK_BOX(b), l, FALSE, FALSE, 0);
    g_strfreev(v); g_free(base); g_free(mod); gtk_widget_set_valign(b, GTK_ALIGN_CENTER);
    return b;
}
