/* SPDX-License-Identifier: GPL-3.0-only */
/* vetro-accesso: schermata di accesso per LightDM, con lo sfondo vivo di Vetro.
 *
 * Gira come utente "lightdm", senza privilegi: la password passa a LightDM, che la
 * fa controllare a PAM. Serve anche per lo sblocco (light-locker usa LightDM).
 * --prova [N] la apre in una finestra con N utenti finti (parola: vetro).
 * Se esce con errore, vetro-accesso-avvio apre quella di Mint.
 */
#define main sfondo_main
#include "vetro-lingua.h"
#include "vetro-sfondo.c"      /* stesso motore dello sfondo: qui consegna a GTK i pezzi cambiati */
#undef main
#include <cairo-xlib.h>
#include <gdk/gdkx.h>
#include <gtk/gtk.h>
#include <fcntl.h>
#include <locale.h>
#include <pwd.h>

/* Di liblightdm-gobject serve poco: dichiararlo qui evita il pacchetto -dev */
typedef struct _LG LG; typedef struct _LU LU; typedef struct _LS LS;
extern LG *lightdm_greeter_new(void);
extern gboolean lightdm_greeter_connect_to_daemon_sync(LG *, GError **), lightdm_greeter_authenticate(LG *, const char *, GError **), lightdm_greeter_respond(LG *, const char *, GError **), lightdm_greeter_cancel_authentication(LG *, GError **), lightdm_greeter_start_session_sync(LG *, const char *, GError **);
extern gboolean lightdm_greeter_get_in_authentication(LG *), lightdm_greeter_get_is_authenticated(LG *), lightdm_greeter_get_lock_hint(LG *), lightdm_greeter_get_hide_users_hint(LG *), lightdm_greeter_get_show_manual_login_hint(LG *);
extern const char *lightdm_greeter_get_default_session_hint(LG *), *lightdm_greeter_get_select_user_hint(LG *);
extern void *lightdm_user_list_get_instance(void); extern GList *lightdm_user_list_get_users(void *), *lightdm_get_sessions(void);
extern const char *lightdm_user_get_name(LU *), *lightdm_user_get_display_name(LU *), *lightdm_user_get_image(LU *), *lightdm_user_get_session(LU *); extern gboolean lightdm_user_get_logged_in(LU *);
extern const char *lightdm_session_get_key(LS *), *lightdm_session_get_name(LS *), *lightdm_get_hostname(void);
extern gboolean lightdm_get_can_suspend(void), lightdm_get_can_restart(void), lightdm_get_can_shutdown(void), lightdm_suspend(GError **), lightdm_restart(GError **), lightdm_shutdown(GError **);

#define CONF "/etc/vetro/accesso.ini"
#define DATI "/var/lib/lightdm-data"      /* qui vetro-sfondo lascia lo sfondo di ogni utente */
typedef struct { char *nome, *mostra, *foto, *sess; gboolean dentro; } Utente;
static LG *lg; static int finta;                       /* finta: --prova */
static Utente *ute; static int n_ute, scelto_u; static char *sess_scelta, *uscita;
static GtkWidget *finestra, *piano, *colonna, *l_ora, *l_data, *l_nome, *l_msg, *casella, *campo_nome, *foto, *riga_ute, *vai_b, *zoccolo, *tasti;
static int attende, risposto, libero, chiuso, scala = 1; static char *f_ora;      /* attende: LightDM vuole una risposta; libero: si entra senza password */

static const char STILE[] =
"* { font-family: 'Ubuntu', 'Cantarell', sans-serif; color: #f5f4f2; text-shadow: none; -gtk-icon-shadow: none; outline: none; box-shadow: none; }"
"window { background: #0f1013; }"
".ora { font-size: 104px; font-weight: 200; letter-spacing: -2px; text-shadow: 0 1px 4px rgba(0,0,0,.45), 0 2px 22px rgba(0,0,0,.45); } .data { font-size: 19px; color: rgba(245,244,242,.86); text-shadow: 0 1px 3px rgba(0,0,0,.6), 0 0 12px rgba(0,0,0,.45); }"
".carta { background: rgba(30,31,36,.72); border: 1px solid rgba(255,255,255,.13); border-radius: 26px; padding: 26px 30px 24px 30px; }"
".nome { font-size: 21px; font-weight: 500; } .msg { font-size: 13px; color: rgba(245,244,242,.66); } .msg.male { color: #f58f86; }"
"entry { font-size: 15px; min-height: 42px; padding: 0 16px; border-radius: 22px; border: 1px solid rgba(255,255,255,.14); background: rgba(255,255,255,.07); caret-color: #f5f4f2; }"
"entry:focus { border-color: rgba(245,244,242,.75); background: rgba(255,255,255,.10); } entry:disabled { color: rgba(245,244,242,.45); } entry selection { background: rgba(255,255,255,.28); }"
"entry image { color: rgba(245,244,242,.7); }"
"button { border: 1px solid transparent; border-radius: 19px; background: transparent; padding: 6px 12px; min-height: 24px; min-width: 20px; transition: background .15s; }"
"button:hover, button:checked { background: rgba(255,255,255,.12); } button:focus { border-color: rgba(255,255,255,.45); }"
"button.vai { background: #f5f4f2; border-radius: 22px; min-width: 20px; min-height: 30px; padding: 6px 12px; } button.vai * { color: #121317; } button.vai:hover { background: #fff; } button.vai:disabled { background: rgba(255,255,255,.16); } button.vai:disabled * { color: rgba(245,244,242,.5); }"
".tastiera { background: rgba(28,29,34,.78); border: 1px solid rgba(255,255,255,.12); border-radius: 20px; padding: 12px; } button.tasto { background: rgba(255,255,255,.08); border-radius: 11px; padding: 0; } button.tasto label { font-size: 16px; } button.tasto:hover { background: rgba(255,255,255,.15); } button.tasto:active { background: rgba(255,255,255,.30); }"
".pillola { background: rgba(36,37,43,.62); border: 1px solid rgba(255,255,255,.13); border-radius: 20px; padding: 2px; } flowbox.pillola { padding: 3px; border-radius: 23px; } flowboxchild { padding: 0; } .pillola label { font-size: 13px; }"
"button.utente { border-radius: 18px; padding: 8px 14px; } button.utente:checked { background: rgba(255,255,255,.14); }"
"popover { background: rgba(36,37,43,.96); border: 1px solid rgba(255,255,255,.13); border-radius: 16px; padding: 6px; } popover button { padding: 7px 14px; border-radius: 11px; } popover button.certo { background: rgba(245,143,134,.22); }";

static void classe(GtkWidget *w, const char *c, gboolean si) { GtkStyleContext *s = gtk_widget_get_style_context(w); if (si) gtk_style_context_add_class(s, c); else gtk_style_context_remove_class(s, c); }
static void messaggio(const char *t, gboolean male) { gtk_label_set_text(GTK_LABEL(l_msg), t ? t : ""); classe(l_msg, "male", male); }
static void lamenta(GError **e) { if (*e) { g_warning("%s", (*e)->message); g_clear_error(e); } }

/* ---------- sfondo ---------- */
static void pezzo(int x, int y, int w, int h) { if (piano) gtk_widget_queue_draw_area(piano, x / scala, y / scala, (x + w - 1) / scala - x / scala + 1, (y + h - 1) / scala - y / scala + 1); }
static gboolean dipingi_tela(GtkWidget *w, cairo_t *c, gpointer altra)
{
    if (!vista) return FALSE;
    cairo_surface_t *s = cairo_image_surface_create_for_data((unsigned char *)vista, CAIRO_FORMAT_RGB24, larg, alt, larg * 4); double k = 1. / scala;
    if (altra) { int W = gtk_widget_get_allocated_width(w), H = gtk_widget_get_allocated_height(w); k = MAX((double)W / larg, (double)H / alt); cairo_translate(c, (W - larg * k) / 2, (H - alt * k) / 2); }      /* altri monitor: un fermo immagine */
    cairo_scale(c, k, k); cairo_set_source_surface(c, s, 0, 0); if (!altra) cairo_pattern_set_filter(cairo_get_source(c), CAIRO_FILTER_NEAREST); cairo_paint(c); cairo_surface_destroy(s); return FALSE;
}
static int tutta; static guint tick;      /* tutta: da ridisegnare per intero; tick: 0 se non si anima */
static gboolean anima(GtkWidget *w, GdkFrameClock *fc, gpointer x)
{
    (void)w; (void)fc; (void)x; static double prima, t = 40, visto; static int spento; double o = ora(), dt = o - prima;
    if (sfuma > 0 && cfg.ferma) sfuma = .001f;
    if (o - visto > 2) { spento = !finta && schermo_spento(); visto = o; }
    if (spento || (cfg.ferma && !tutta)) { tick = 0; return G_SOURCE_REMOVE; }      /* fermo o a schermo spento: niente fotogrammi, riparte orologio() */
    if (dt < 1. / cfg.fps - .004 || !vista) return G_SOURCE_CONTINUE;
    if (dt > .1) dt = .1;
    prima = o; t += dt * cfg.velocita; int tutto = tutta; tutta = 0;
    for (int i = 0; i < N_STRATI; i++) dose[i] = cfg.ferma ? SCENE[cfg.stile].dosi[i] : dose[i] + (SCENE[cfg.stile].dosi[i] - dose[i]) * (float)(1 - exp(-dt * 1.6));
    if (sfuma > 0 && (sfuma -= (float)dt / .9f) <= 0) { sfuma = 0; free(vecchio); vecchio = NULL; tutto = 1; }
    disegna(t, dt * cfg.velocita, tutto); return G_SOURCE_CONTINUE;
}
static void muovi(void) { if (piano && !tick) tick = gtk_widget_add_tick_callback(piano, anima, NULL, NULL); }
/* Lo sfondo che l'utente ha adesso. Il file e suo: si accetta solo se e piccolo e normale, e se ne leggono solo nomi di scene, numeri e colori */
static void sfondo_di(const char *u)
{
    const char *r = finta ? getenv("VETRO_DATI") : NULL; int fps = cfg.fps, da = cfg.stile, fd = -1; struct stat s; if (!u || !*u || strchr(u, '/') || *u == '.') return;
    char *p = g_strdup_printf("%s/%s/vetro-sfondo.ini", r ? r : DATI, u); fd = open(p, O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC); g_free(p);
    if (fd >= 0 && (fstat(fd, &s) || !S_ISREG(s.st_mode) || s.st_size > 4096)) { close(fd); fd = -1; }
    if (fd >= 0) conf_aperta = fdopen(fd, "r");
    leggi_conf(); cfg.fps = fps; if (larg) { cambia_scena(da); tutta = 1; muovi(); }
}
static void prepara_sfondo(int l, int a)
{
    static uint32_t *mia; if (l == larg && a == alt) return;
    free(mia); a_vuoto(l, a); mia = vista; memcpy(dose, SCENE[cfg.stile].dosi, sizeof dose); dipingi(); disegna(40, .016, 1);
}
/* L'ultimo fotogramma resta sullo schermo finche non parte lo sfondo della sessione */
static void lascia_immagine(void)
{
    if (finta || !vista) return;
    gdk_x11_display_error_trap_push(gdk_display_get_default()); GdkWindow *r = gdk_get_default_root_window(); Display *x = GDK_WINDOW_XDISPLAY(r); GdkRectangle g; int W = DisplayWidth(x, DefaultScreen(x)), H = DisplayHeight(x, DefaultScreen(x));
    Pixmap p = XCreatePixmap(x, GDK_WINDOW_XID(r), W, H, DefaultDepth(x, DefaultScreen(x))); cairo_surface_t *s = cairo_xlib_surface_create(x, p, DefaultVisual(x, DefaultScreen(x)), W, H), *v = cairo_image_surface_create_for_data((unsigned char *)vista, CAIRO_FORMAT_RGB24, larg, alt, larg * 4); cairo_t *c = cairo_create(s);
    for (int i = 0; i < gdk_display_get_n_monitors(gdk_display_get_default()); i++) {
        gdk_monitor_get_geometry(gdk_display_get_monitor(gdk_display_get_default(), i), &g); double k = MAX((double)g.width * scala / larg, (double)g.height * scala / alt);
        cairo_save(c); cairo_translate(c, g.x * scala, g.y * scala); cairo_rectangle(c, 0, 0, g.width * scala, g.height * scala); cairo_clip(c); cairo_scale(c, k, k); cairo_set_source_surface(c, v, 0, 0); cairo_paint(c); cairo_restore(c);
    }
    cairo_destroy(c); cairo_surface_destroy(s); cairo_surface_destroy(v); XSetWindowBackgroundPixmap(x, GDK_WINDOW_XID(r), p); XClearWindow(x, GDK_WINDOW_XID(r)); XFreePixmap(x, p); XSync(x, False); gdk_x11_display_error_trap_pop_ignored(gdk_display_get_default());
}

/* ---------- accesso ---------- */
static void inizia(void);
static int rotto, falliti;      /* rotto: LightDM non risponde piu, si esce con errore e parte la schermata di riserva */
static void rinuncia(void) { rotto = 1; if (gtk_main_level()) gtk_main_quit(); }
static double t_scossa;
static gboolean scuoti(GtkWidget *w, GdkFrameClock *fc, gpointer x)
{
    (void)fc; (void)x; double q = (ora() - t_scossa) / .42; int s = q >= 1 ? 0 : (int)(16 * sin(q * 18) * (1 - q));
    gtk_widget_set_margin_start(w, 20 + s); gtk_widget_set_margin_end(w, 20 - s); return q < 1;
}
static void pronto(gboolean si)      /* la casella si puo usare */
{
    gtk_widget_set_sensitive(casella, si); gtk_widget_set_sensitive(vai_b, si || libero); gtk_widget_set_visible(casella, !libero); if (si) gtk_widget_grab_focus(casella); else if (libero) gtk_widget_grab_focus(vai_b);
}
static void chiedi(LG *g, const char *testo, int segreta, gpointer x)
{
    (void)g; (void)x; attende = 1; char *t = g_strdup(testo ? testo : ""); g_strstrip(t); if (g_str_has_suffix(t, ":")) t[strlen(t) - 1] = 0;
    gtk_entry_set_visibility(GTK_ENTRY(casella), !segreta); gtk_entry_set_input_purpose(GTK_ENTRY(casella), segreta ? GTK_INPUT_PURPOSE_PASSWORD : GTK_INPUT_PURPOSE_FREE_FORM);
    gtk_entry_set_placeholder_text(GTK_ENTRY(casella), segreta && !g_ascii_strncasecmp(t, "password", 8) ? "Password" : t); gtk_entry_set_text(GTK_ENTRY(casella), ""); g_free(t); pronto(TRUE);
}
static void avviso(LG *g, const char *t, int tipo, gpointer x) { (void)g; (void)x; messaggio(t, tipo == 1); }
static gboolean entra(gpointer x)
{
    (void)x; GError *e = NULL; lascia_immagine();
    if (finta) { puts("ENTRATO"); uscita = "ok"; gtk_main_quit(); return FALSE; }
    if (lightdm_greeter_start_session_sync(lg, sess_scelta, &e)) { uscita = "ok"; gtk_main_quit(); return FALSE; }
    lamenta(&e); if (++falliti > 1) { rinuncia(); return FALSE; }
    chiuso = 0; gtk_widget_set_opacity(colonna, 1); gtk_widget_set_opacity(zoccolo, 1); messaggio(T("La sessione non si è avviata", "The session did not start"), TRUE); inizia(); return FALSE;
}
static gboolean svanisci(GtkWidget *w, GdkFrameClock *fc, gpointer x)
{
    (void)fc; (void)x; double o = gtk_widget_get_opacity(w) - .09; if (o > 0) { gtk_widget_set_opacity(w, o); gtk_widget_set_opacity(zoccolo, o); return TRUE; }
    gtk_widget_set_opacity(w, 0); gtk_widget_set_opacity(zoccolo, 0); g_idle_add(entra, NULL); return FALSE;
}
static void accetta(void) { if (chiuso) return; chiuso = 1; gtk_widget_set_sensitive(casella, FALSE); gtk_widget_set_sensitive(vai_b, FALSE); messaggio("", FALSE); gtk_widget_add_tick_callback(colonna, svanisci, NULL, NULL); }
static void esito(gboolean ok)
{
    attende = 0;
    if (ok && risposto) accetta();
    else if (ok) { libero = 1; messaggio(T("Premi Invio per entrare", "Press Enter to log in"), FALSE); pronto(FALSE); }      /* utente senza password: entra solo se lo chiede */
    else {
        const char *t = gtk_label_get_text(GTK_LABEL(l_msg)); if (!*t || !gtk_style_context_has_class(gtk_widget_get_style_context(l_msg), "male")) messaggio(risposto ? T("Password sbagliata", "Wrong password") : T("Accesso non riuscito", "Login failed"), TRUE);
        t_scossa = ora(); gtk_widget_add_tick_callback(gtk_widget_get_parent(gtk_widget_get_parent(casella)), scuoti, NULL, NULL);
        if (risposto) inizia(); else { gtk_widget_set_sensitive(vai_b, TRUE); gtk_widget_grab_focus(vai_b); }
    }
}
static void finito_controllo(LG *g, gpointer x) { (void)x; esito(lightdm_greeter_get_is_authenticated(g)); }
static gboolean controllo_finto(gpointer p) { esito(!strcmp(p, "vetro")); g_free(p); return FALSE; }
static const char *chi(void) { return scelto_u < n_ute ? ute[scelto_u].nome : gtk_entry_get_text(GTK_ENTRY(campo_nome)); }
static void inizia(void)
{
    GError *e = NULL; attende = risposto = libero = 0; gtk_entry_set_text(GTK_ENTRY(casella), ""); gtk_widget_show(casella); pronto(FALSE); if (!*chi()) return;
    if (finta) { chiedi(NULL, "Password: ", 1, NULL); return; }
    if (lightdm_greeter_get_in_authentication(lg)) lightdm_greeter_cancel_authentication(lg, &e);
    lamenta(&e); if (!lightdm_greeter_authenticate(lg, chi(), &e)) { messaggio(T("LightDM non risponde", "LightDM is not responding"), TRUE); rinuncia(); }
    lamenta(&e);
}
static void invia(void)
{
    GError *e = NULL; if (chiuso) return;
    if (libero) { accetta(); return; }
    if (!attende) { messaggio("", FALSE); inizia(); return; }
    attende = 0; risposto = 1; messaggio("", FALSE); gtk_widget_set_sensitive(casella, FALSE); gtk_widget_set_sensitive(vai_b, FALSE);
    if (finta) g_timeout_add(350, controllo_finto, g_strdup(gtk_entry_get_text(GTK_ENTRY(casella)))); else if (!lightdm_greeter_respond(lg, gtk_entry_get_text(GTK_ENTRY(casella)), &e)) { messaggio(T("LightDM non risponde", "LightDM is not responding"), TRUE); rinuncia(); }
    lamenta(&e); gtk_entry_set_text(GTK_ENTRY(casella), "");
}

/* ---------- utenti ---------- */
static gboolean tondo_foto(GtkWidget *w, cairo_t *c, gpointer x)
{
    (void)x; double n = gtk_widget_get_allocated_width(w), r = n / 2 - 1.5; const Utente *u = scelto_u < n_ute ? &ute[scelto_u] : NULL; int k = (int)n * gtk_widget_get_scale_factor(w);
    static GdkPixbuf *p; static const Utente *di; static int lato; if (di != u || lato != k) { g_clear_object(&p); if (u && u->foto && *u->foto) p = gdk_pixbuf_new_from_file_at_scale(u->foto, k, k, FALSE, NULL); di = u; lato = k; }
    cairo_arc(c, n / 2, n / 2, r, 0, 2 * G_PI);
    if (p) { cairo_save(c); cairo_clip(c); cairo_scale(c, n / k, n / k); gdk_cairo_set_source_pixbuf(c, p, 0, 0); cairo_paint(c); cairo_restore(c); cairo_new_path(c); cairo_arc(c, n / 2, n / 2, r, 0, 2 * G_PI); }
    else {
        cairo_pattern_t *g = cairo_pattern_create_linear(0, 0, 0, n); cairo_pattern_add_color_stop_rgb(g, 0, .33, .31, .46); cairo_pattern_add_color_stop_rgb(g, 1, .16, .16, .23); cairo_set_source(c, g); cairo_fill_preserve(c); cairo_pattern_destroy(g);
        char s[8] = "?"; if (u && *u->mostra) s[g_unichar_to_utf8(g_unichar_toupper(g_utf8_get_char(u->mostra)), s)] = 0;
        cairo_save(c); PangoLayout *l = gtk_widget_create_pango_layout(w, s); PangoFontDescription *f = pango_font_description_from_string("Ubuntu 300"); pango_font_description_set_absolute_size(f, n * .46 * PANGO_SCALE); pango_layout_set_font_description(l, f); int W, H; pango_layout_get_pixel_size(l, &W, &H);
        cairo_new_path(c); cairo_set_source_rgb(c, .96, .957, .95); cairo_move_to(c, (n - W) / 2, (n - H) / 2); pango_cairo_show_layout(c, l); cairo_restore(c); g_object_unref(l); pango_font_description_free(f); cairo_new_path(c); cairo_arc(c, n / 2, n / 2, r, 0, 2 * G_PI);
    }
    cairo_set_source_rgba(c, .66, .635, .92, .9); cairo_set_line_width(c, 2); cairo_stroke(c); return FALSE;
}
static GtkWidget *sess_b;
static const char *sess_nome(const char *k) { for (GList *s = finta || !k || !*k ? NULL : lightdm_get_sessions(); s; s = s->next) if (!g_strcmp0(lightdm_session_get_key(s->data), k)) return lightdm_session_get_name(s->data); return NULL; }
/* La sessione dell'utente, se esiste ancora; altrimenti quella predefinita o la prima che c'e */
static void scegli_sess(const char *sua)
{
    if (finta) { if (!sess_scelta) sess_scelta = g_strdup("xfce"); return; }
    const char *k = sua; GList *s = lightdm_get_sessions(); if (!sess_nome(k)) k = lightdm_greeter_get_default_session_hint(lg); if (!sess_nome(k) && s) k = lightdm_session_get_key(s->data);
    char *n = g_strdup(k); g_free(sess_scelta); sess_scelta = n; if (sess_b) gtk_button_set_label(GTK_BUTTON(sess_b), sess_nome(n) ? sess_nome(n) : T("Sessione", "Session"));
}
static int sess_a_mano;
static void scegli(int i)
{
    scelto_u = i; gboolean altro = i >= n_ute; gtk_widget_set_visible(campo_nome, altro); gtk_label_set_text(GTK_LABEL(l_nome), altro ? T("Altro utente", "Other user") : ute[i].mostra); gtk_widget_queue_draw(foto);
    if (!sess_a_mano) scegli_sess(altro ? NULL : ute[i].sess);
    if (!altro) sfondo_di(ute[i].nome);
    messaggio(!altro && ute[i].dentro ? T("Sessione aperta", "Session open") : "", FALSE); inizia(); if (altro) gtk_widget_grab_focus(campo_nome);
}
static void premuto_utente(GtkToggleButton *b, gpointer i) { if (gtk_toggle_button_get_active(b) && !chiuso) scegli(GPOINTER_TO_INT(i)); }
static void nome_scritto(GtkEntry *e, gpointer x) { (void)x; if (*gtk_entry_get_text(e)) { messaggio("", FALSE); inizia(); } }
static gboolean nome_lasciato(GtkWidget *w, GdkEvent *e, gpointer x) { (void)e; (void)x; static char *prima; if (!attende || g_strcmp0(prima, gtk_entry_get_text(GTK_ENTRY(w)))) { g_free(prima); prima = g_strdup(gtk_entry_get_text(GTK_ENTRY(w))); if (*prima && scelto_u >= n_ute) inizia(); } return FALSE; }
static void leggi_utenti(void)
{
    if (finta) {
        struct passwd *p = getpwuid(getuid()); n_ute = finta; ute = g_new0(Utente, n_ute + 1); static const char *altri[] = { "", "Anna", "Luca", "Studio", "Ospiti" };
        for (int i = 0; i < n_ute; i++) { ute[i].nome = g_strdup(i ? altri[i % 5] : p->pw_name); ute[i].mostra = g_strdup(ute[i].nome); ute[i].foto = i ? NULL : g_strdup_printf("%s/.face", p->pw_dir); ute[i].sess = g_strdup(""); }
        return;
    }
    GList *l = lightdm_greeter_get_hide_users_hint(lg) ? NULL : lightdm_user_list_get_users(lightdm_user_list_get_instance()); ute = g_new0(Utente, g_list_length(l) + 1); const char *vuole = lightdm_greeter_get_select_user_hint(lg);
    for (; l; l = l->next) { LU *u = l->data; Utente *q = &ute[n_ute]; q->nome = g_strdup(lightdm_user_get_name(u)); q->mostra = g_strdup(lightdm_user_get_display_name(u)); q->foto = g_strdup(lightdm_user_get_image(u)); q->sess = g_strdup(lightdm_user_get_session(u)); q->dentro = lightdm_user_get_logged_in(u); if (!q->mostra || !*q->mostra) q->mostra = g_strdup(q->nome); if (!g_strcmp0(q->nome, vuole)) scelto_u = n_ute; n_ute++; }
}

/* ---------- barra in basso ---------- */
static GtkWidget *simbolo(const char *n) { GtkWidget *i = gtk_image_new_from_icon_name(n, GTK_ICON_SIZE_MENU); gtk_image_set_pixel_size(GTK_IMAGE(i), 17); return i; }
static GtkWidget *voce(const char *ic, const char *t)
{
    GtkWidget *b = gtk_button_new(), *x = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10), *l = gtk_label_new(t); if (ic) gtk_box_pack_start(GTK_BOX(x), simbolo(ic), FALSE, FALSE, 0);
    gtk_label_set_xalign(GTK_LABEL(l), 0); gtk_box_pack_start(GTK_BOX(x), l, TRUE, TRUE, 0); gtk_container_add(GTK_CONTAINER(b), x); g_object_set_data(G_OBJECT(b), "testo", l); return b;
}
static void energia(GtkWidget *b, gpointer f)      /* il secondo clic conferma */
{
    if (!g_object_get_data(G_OBJECT(b), "certo")) { gboolean aperte = FALSE; for (int i = 0; i < n_ute; i++) aperte |= ute[i].dentro; g_object_set_data(G_OBJECT(b), "certo", b); classe(b, "certo", TRUE); gtk_label_set_text(GTK_LABEL(g_object_get_data(G_OBJECT(b), "testo")), aperte ? T("Sessioni aperte: conferma", "Open sessions: confirm") : T("Premi di nuovo", "Press again")); return; }
    GError *e = NULL; if (finta) puts("ENERGIA"); else ((gboolean (*)(GError **))f)(&e);
    lamenta(&e);
}
static void sospendi(GtkWidget *b, GtkWidget *p) { (void)b; GError *e = NULL; gtk_popover_popdown(GTK_POPOVER(p)); if (!finta) lightdm_suspend(&e); lamenta(&e); }
static void dimentica(GtkWidget *p, GtkWidget *b) { (void)p; g_object_set_data(G_OBJECT(b), "certo", NULL); classe(b, "certo", FALSE); gtk_label_set_text(GTK_LABEL(g_object_get_data(G_OBJECT(b), "testo")), g_object_get_data(G_OBJECT(b), "nome")); }
static void voce_energia(GtkWidget *p, GtkWidget *x, const char *ic, char *t, gboolean (*f)(GError **)) { GtkWidget *b = voce(ic, t); g_object_set_data(G_OBJECT(b), "nome", t); g_signal_connect(b, "clicked", G_CALLBACK(energia), f); g_signal_connect(p, "closed", G_CALLBACK(dimentica), b); gtk_box_pack_start(GTK_BOX(x), b, FALSE, FALSE, 0); }
static GtkWidget *menu(GtkWidget *b, GtkWidget **dentro) { GtkWidget *p = gtk_popover_new(b), *x = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2); gtk_popover_set_position(GTK_POPOVER(p), GTK_POS_TOP); gtk_container_add(GTK_CONTAINER(p), x); gtk_menu_button_set_popover(GTK_MENU_BUTTON(b), p); *dentro = x; return p; }
static void scelta_sess(GtkWidget *b, GtkWidget *mb) { g_free(sess_scelta); sess_scelta = g_strdup(g_object_get_data(G_OBJECT(b), "chiave")); gtk_button_set_label(GTK_BUTTON(mb), gtk_label_get_text(GTK_LABEL(g_object_get_data(G_OBJECT(b), "testo")))); sess_a_mano = 1; gtk_popover_popdown(gtk_menu_button_get_popover(GTK_MENU_BUTTON(mb))); }
/* Tastiera su schermo: scrive nel campo, senza programmi esterni. Pagine: minuscole, maiuscole, simboli */
static GtkWidget *pagine;
static GtkEditable *dove(void) { return GTK_EDITABLE(gtk_widget_get_visible(campo_nome) && !gtk_widget_is_focus(casella) ? campo_nome : casella); }
static void batti(GtkWidget *b, gpointer x)
{
    GtkEditable *e = dove(); const char *t = g_object_get_data(G_OBJECT(b), "t"); (void)x; if (chiuso || !gtk_widget_get_sensitive(GTK_WIDGET(e))) return;
    if (!strcmp(t, "INVIO")) { if (GTK_WIDGET(e) == campo_nome) { gtk_widget_activate(campo_nome); } else invia(); return; }
    gtk_editable_delete_selection(e); int i = gtk_editable_get_position(e);
    if (!strcmp(t, "CANC")) { if (i > 0) gtk_editable_delete_text(e, i - 1, i); }
    else { gtk_editable_insert_text(e, t, -1, &i); gtk_editable_set_position(e, i); if (!strcmp(gtk_stack_get_visible_child_name(GTK_STACK(pagine)), "A")) gtk_stack_set_visible_child_name(GTK_STACK(pagine), "a"); }
}
static void pagina_tasti(GtkWidget *b, gpointer n) { (void)b; gtk_stack_set_visible_child_name(GTK_STACK(pagine), !strcmp(gtk_stack_get_visible_child_name(GTK_STACK(pagine)), n) ? "a" : n); }
static GtkWidget *tasto_su(const char *segno, const char *t, int largo) { GtkWidget *b = gtk_button_new_with_label(segno); gtk_widget_set_can_focus(b, FALSE); gtk_widget_set_size_request(b, largo, 40); classe(b, "tasto", TRUE); if (t) { g_object_set_data(G_OBJECT(b), "t", (gpointer)t); g_signal_connect(b, "clicked", G_CALLBACK(batti), NULL); } return b; }
static void fai_tastiera(void)
{
    static const char *R[3][4] = { { "1234567890", "qwertyuiop", "asdfghjkl", "zxcvbnm.-" }, { "1234567890", "QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM,_" }, { "!\"£$%&/()=", "?^'`+*-_@#", "[]{}<>|\\~", ".,;:€àèéìòù" } }; static const char *N[] = { "a", "A", "#" };
    pagine = gtk_stack_new(); classe(tasti, "tastiera", TRUE); gtk_orientable_set_orientation(GTK_ORIENTABLE(tasti), GTK_ORIENTATION_VERTICAL); gtk_box_set_spacing(GTK_BOX(tasti), 5); gtk_box_pack_start(GTK_BOX(tasti), pagine, FALSE, FALSE, 0);
    for (int p = 0; p < 3; p++) {
        GtkWidget *v = gtk_box_new(GTK_ORIENTATION_VERTICAL, 5); for (int r = 0; r < 4; r++) { GtkWidget *x = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 5); gtk_widget_set_halign(x, GTK_ALIGN_CENTER); for (const char *q = R[p][r]; *q; q = g_utf8_next_char(q)) { char *t = g_strndup(q, g_utf8_next_char(q) - q); gtk_box_pack_start(GTK_BOX(x), tasto_su(t, t, 46), FALSE, FALSE, 0); } gtk_box_pack_start(GTK_BOX(v), x, FALSE, FALSE, 0); }
        gtk_stack_add_named(GTK_STACK(pagine), v, N[p]);
    }
    GtkWidget *x = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 5), *m = tasto_su("⇧", NULL, 62), *s = tasto_su("#+=", NULL, 62); gtk_widget_set_halign(x, GTK_ALIGN_CENTER); g_signal_connect(m, "clicked", G_CALLBACK(pagina_tasti), "A"); g_signal_connect(s, "clicked", G_CALLBACK(pagina_tasti), "#");
    gtk_box_pack_start(GTK_BOX(x), m, FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(x), s, FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(x), tasto_su("", " ", 196), FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(x), tasto_su("⌫", "CANC", 62), FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(x), tasto_su(T("Invio", "Enter"), "INVIO", 92), FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(tasti), x, FALSE, FALSE, 0);
}
static void fai_posto(void)      /* la tastiera non deve coprire la password: la carta sale, l'orologio lascia il posto se non ci sta */
{
    int h = alt / scala; gboolean su = gtk_widget_get_visible(tasti), poco = su && h < 900;
    gtk_widget_set_margin_bottom(colonna, su ? 316 : h < 560 ? 40 : 60); gtk_widget_set_visible(l_ora, !poco && h >= 440); gtk_widget_set_visible(l_data, !poco && h >= 560); gtk_widget_set_visible(foto, !su || h >= 640);
}
static void tastiera(GtkToggleButton *b, gpointer x) { (void)x; gtk_widget_set_visible(tasti, gtk_toggle_button_get_active(b)); fai_posto(); }
static GtkWidget *pillola(GtkWidget *w) { GtkWidget *x = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0); classe(x, "pillola", TRUE); gtk_box_pack_start(GTK_BOX(x), w, FALSE, FALSE, 0); return x; }
static GtkWidget *barra(void)
{
    GtkWidget *x = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8), *b, *p, *v; char nome[65] = ""; gethostname(nome, 64);
    b = gtk_label_new(nome); g_object_set(b, "margin-start", 14, "margin-end", 14, "margin-top", 8, "margin-bottom", 8, NULL); gtk_box_pack_start(GTK_BOX(x), pillola(b), FALSE, FALSE, 0);
    b = gtk_menu_button_new(); gtk_button_set_image(GTK_BUTTON(b), simbolo("system-shutdown-symbolic")); gtk_widget_set_tooltip_text(b, T("Spegni", "Shut down")); p = menu(b, &v);
    if (finta || lightdm_get_can_suspend()) { GtkWidget *q = voce("weather-clear-night-symbolic", T("Sospendi", "Suspend")); g_signal_connect(q, "clicked", G_CALLBACK(sospendi), p); gtk_box_pack_start(GTK_BOX(v), q, FALSE, FALSE, 0); }
    if (finta || lightdm_get_can_restart()) voce_energia(p, v, "system-reboot-symbolic", T("Riavvia", "Restart"), lightdm_restart);
    if (finta || lightdm_get_can_shutdown()) voce_energia(p, v, "system-shutdown-symbolic", T("Spegni", "Shut down"), lightdm_shutdown);
    gtk_widget_show_all(v); gtk_box_pack_end(GTK_BOX(x), pillola(b), FALSE, FALSE, 0);
    b = gtk_toggle_button_new(); gtk_widget_set_can_focus(b, FALSE); gtk_button_set_image(GTK_BUTTON(b), simbolo("input-keyboard-symbolic")); gtk_widget_set_tooltip_text(b, T("Tastiera sullo schermo", "On-screen keyboard")); g_signal_connect(b, "toggled", G_CALLBACK(tastiera), NULL); gtk_box_pack_end(GTK_BOX(x), pillola(b), FALSE, FALSE, 0);
    GList *s = finta ? NULL : lightdm_get_sessions();
    if (g_list_length(s) > 1) {
        sess_b = b = gtk_menu_button_new(); gtk_button_set_label(GTK_BUTTON(b), T("Sessione", "Session")); menu(b, &v);
        for (; s; s = s->next) { GtkWidget *q = voce(NULL, lightdm_session_get_name(s->data)); g_object_set_data_full(G_OBJECT(q), "chiave", g_strdup(lightdm_session_get_key(s->data)), g_free); g_signal_connect(q, "clicked", G_CALLBACK(scelta_sess), b); gtk_box_pack_start(GTK_BOX(v), q, FALSE, FALSE, 0); }
        gtk_widget_show_all(v); gtk_box_pack_end(GTK_BOX(x), pillola(b), FALSE, FALSE, 0);
    }
    return x;
}

/* ---------- finestra ---------- */
static gboolean orologio(gpointer x)
{
    (void)x; if (!tick && (tutta || !cfg.ferma) && (finta || !schermo_spento())) muovi();
    GDateTime *t = g_date_time_new_now_local(); char *a = g_date_time_format(t, f_ora), *b = g_date_time_format(t, "%A %-d %B");
    if (a && strcmp(a, gtk_label_get_text(GTK_LABEL(l_ora)))) { gtk_label_set_text(GTK_LABEL(l_ora), a); if (b) { gunichar c = g_unichar_toupper(g_utf8_get_char(b)); char s[8]; s[g_unichar_to_utf8(c, s)] = 0; char *z = g_strconcat(s, g_utf8_next_char(b), NULL); gtk_label_set_text(GTK_LABEL(l_data), z); g_free(z); } }
    g_free(a); g_free(b); g_date_time_unref(t); return TRUE;
}
static gboolean tasto(GtkWidget *w, GdkEventKey *e, gpointer x) { (void)w; (void)x; if (e->keyval == GDK_KEY_Escape && !chiuso) { gtk_entry_set_text(GTK_ENTRY(casella), ""); messaggio("", FALSE); return TRUE; } return FALSE; }
static gboolean metti_fuoco(gpointer x) { (void)x; GdkWindow *w = gtk_widget_get_window(finestra); if (w && !finta) { gdk_x11_display_error_trap_push(gdk_display_get_default()); XSetInputFocus(GDK_WINDOW_XDISPLAY(w), GDK_WINDOW_XID(w), RevertToPointerRoot, CurrentTime); gdk_x11_display_error_trap_pop_ignored(gdk_display_get_default()); } return FALSE; }
static gboolean apparsa(GtkWidget *w, GdkEvent *e, gpointer x) { (void)w; (void)e; (void)x; metti_fuoco(NULL); g_timeout_add(250, metti_fuoco, NULL); return FALSE; }
static GtkWidget *altre[16];
static void disponi(void)      /* finestre sui monitor; si rifa se cambiano */
{
    GdkDisplay *g = gdk_display_get_default(); GdkMonitor *p = gdk_display_get_primary_monitor(g); GdkRectangle r; if (!p) p = gdk_display_get_monitor(g, 0); if (!p) return;
    gdk_monitor_get_geometry(p, &r); if (finta) { r.width = MIN(1280, r.width); r.height = MIN(720, r.height); const char *m = getenv("VETRO_MISURA"); if (m) sscanf(m, "%dx%d", &r.width, &r.height); }
    prepara_sfondo(r.width * scala, r.height * scala); gtk_widget_set_size_request(finestra, r.width, r.height); if (!finta) { gtk_window_move(GTK_WINDOW(finestra), r.x, r.y); } gtk_window_resize(GTK_WINDOW(finestra), r.width, r.height);
    fai_posto();
    for (int i = 0; i < 16; i++) if (altre[i]) { gtk_widget_destroy(altre[i]); altre[i] = NULL; }
    for (int i = 0; !finta && i < gdk_display_get_n_monitors(g) && i < 16; i++) {
        GdkMonitor *m = gdk_display_get_monitor(g, i); GdkRectangle q; if (m == p) continue;
        gdk_monitor_get_geometry(m, &q); if (gdk_rectangle_intersect(&q, &r, NULL)) continue;      /* schermi specchiati */
        GtkWidget *w = altre[i] = gtk_window_new(GTK_WINDOW_POPUP), *a = gtk_drawing_area_new(); g_signal_connect(a, "draw", G_CALLBACK(dipingi_tela), a); gtk_container_add(GTK_CONTAINER(w), a); gtk_window_move(GTK_WINDOW(w), q.x, q.y); gtk_widget_set_size_request(w, q.width, q.height); gtk_widget_show_all(w);
    }
}
static void cambiati(GdkScreen *s, gpointer x) { (void)s; (void)x; disponi(); gtk_widget_queue_draw(finestra); }
static GtkWidget *etichetta(const char *c) { GtkWidget *l = gtk_label_new(""); classe(l, c, TRUE); return l; }
static void costruisci(gboolean altro)
{
    GtkWidget *o = gtk_overlay_new(), *carta = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12), *r = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8), *piede = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    finestra = gtk_window_new(GTK_WINDOW_TOPLEVEL); gtk_window_set_decorated(GTK_WINDOW(finestra), FALSE); gtk_window_set_title(GTK_WINDOW(finestra), T("Accesso Vetro", "Vetro login")); if (finta) gtk_window_set_position(GTK_WINDOW(finestra), GTK_WIN_POS_CENTER);
    piano = gtk_drawing_area_new(); g_signal_connect(piano, "draw", G_CALLBACK(dipingi_tela), NULL); gtk_container_add(GTK_CONTAINER(o), piano); gtk_container_add(GTK_CONTAINER(finestra), o);
    colonna = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0); gtk_widget_set_halign(colonna, GTK_ALIGN_CENTER); gtk_widget_set_valign(colonna, GTK_ALIGN_CENTER); gtk_widget_set_margin_bottom(colonna, 60); gtk_overlay_add_overlay(GTK_OVERLAY(o), colonna);
    gtk_box_pack_start(GTK_BOX(colonna), l_ora = etichetta("ora"), FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(colonna), l_data = etichetta("data"), FALSE, FALSE, 0);
    classe(carta, "carta", TRUE); gtk_widget_set_margin_top(carta, 34); gtk_widget_set_margin_start(carta, 20); gtk_widget_set_margin_end(carta, 20); gtk_widget_set_size_request(carta, 380, -1); gtk_widget_set_halign(carta, GTK_ALIGN_CENTER); gtk_box_pack_start(GTK_BOX(colonna), carta, FALSE, FALSE, 0);
    foto = gtk_drawing_area_new(); gtk_widget_set_size_request(foto, 92, 92); gtk_widget_set_halign(foto, GTK_ALIGN_CENTER); g_signal_connect(foto, "draw", G_CALLBACK(tondo_foto), NULL); gtk_box_pack_start(GTK_BOX(carta), foto, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(carta), l_nome = etichetta("nome"), FALSE, FALSE, 0);
    campo_nome = gtk_entry_new(); gtk_entry_set_placeholder_text(GTK_ENTRY(campo_nome), T("Nome utente", "User name")); g_signal_connect(campo_nome, "activate", G_CALLBACK(nome_scritto), NULL); g_signal_connect(campo_nome, "focus-out-event", G_CALLBACK(nome_lasciato), NULL); gtk_box_pack_start(GTK_BOX(carta), campo_nome, FALSE, FALSE, 0);
    casella = gtk_entry_new(); gtk_entry_set_visibility(GTK_ENTRY(casella), FALSE); g_signal_connect(casella, "activate", G_CALLBACK(invia), NULL); gtk_box_pack_start(GTK_BOX(r), casella, TRUE, TRUE, 0);
    vai_b = gtk_button_new(); gtk_button_set_image(GTK_BUTTON(vai_b), simbolo("go-next-symbolic")); classe(vai_b, "vai", TRUE); g_signal_connect(vai_b, "clicked", G_CALLBACK(invia), NULL); gtk_box_pack_end(GTK_BOX(r), vai_b, FALSE, FALSE, 0); gtk_box_pack_start(GTK_BOX(carta), r, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(carta), l_msg = etichetta("msg"), FALSE, FALSE, 0); gtk_label_set_line_wrap(GTK_LABEL(l_msg), TRUE); gtk_label_set_max_width_chars(GTK_LABEL(l_msg), 38); gtk_label_set_justify(GTK_LABEL(l_msg), GTK_JUSTIFY_CENTER);
    riga_ute = gtk_flow_box_new(); gtk_flow_box_set_selection_mode(GTK_FLOW_BOX(riga_ute), GTK_SELECTION_NONE); gtk_flow_box_set_max_children_per_line(GTK_FLOW_BOX(riga_ute), 6); gtk_flow_box_set_min_children_per_line(GTK_FLOW_BOX(riga_ute), MIN(6, n_ute + altro)); gtk_widget_set_halign(riga_ute, GTK_ALIGN_CENTER); gtk_widget_set_margin_top(riga_ute, 18); classe(riga_ute, "pillola", TRUE);
    GSList *gr = NULL; for (int i = 0; i < n_ute + altro; i++) { GtkWidget *b = gtk_radio_button_new_with_label(gr, i < n_ute ? ute[i].mostra : T("Altro…", "More…")); gr = gtk_radio_button_get_group(GTK_RADIO_BUTTON(b)); gtk_toggle_button_set_mode(GTK_TOGGLE_BUTTON(b), FALSE); classe(b, "utente", TRUE); if (i == scelto_u) gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(b), TRUE); gtk_container_add(GTK_CONTAINER(riga_ute), b); g_signal_connect(b, "toggled", G_CALLBACK(premuto_utente), GINT_TO_POINTER(i)); }
    gtk_box_pack_start(GTK_BOX(colonna), riga_ute, FALSE, FALSE, 0);
    tasti = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0); gtk_widget_set_halign(tasti, GTK_ALIGN_CENTER); fai_tastiera(); zoccolo = piede; gtk_box_pack_start(GTK_BOX(piede), tasti, FALSE, FALSE, 0); gtk_box_pack_end(GTK_BOX(piede), barra(), FALSE, FALSE, 0);
    gtk_widget_set_valign(piede, GTK_ALIGN_END); g_object_set(piede, "margin", 8, NULL); gtk_overlay_add_overlay(GTK_OVERLAY(o), piede);
    g_signal_connect(finestra, "key-press-event", G_CALLBACK(tasto), NULL); g_signal_connect(finestra, "map-event", G_CALLBACK(apparsa), NULL); g_signal_connect(finestra, "delete-event", G_CALLBACK(gtk_main_quit), NULL);
    gtk_widget_show_all(o); gtk_widget_hide(tasti); gtk_widget_set_visible(riga_ute, n_ute + altro > 1);
}

int main(int argc, char **argv)
{
    if (argc > 1 && !strcmp(argv[1], "--prova")) finta = argc > 2 ? CLAMP(atoi(argv[2]), 1, 5) : 1;
    const char *cf = getenv("VETRO_ACCESSO_CONF"); snprintf(file_conf, sizeof file_conf, "%s", finta && cf ? cf : CONF); leggi_conf(); if (!g_file_test(file_conf, G_FILE_TEST_EXISTS)) cfg.fps = 30;
    GKeyFile *k = g_key_file_new(); g_key_file_load_from_file(k, file_conf, 0, NULL); f_ora = g_key_file_get_string(k, "accesso", "formato_ora", NULL); if (!f_ora || !*g_strstrip(f_ora)) f_ora = g_strdup("%H:%M");
    char *cur = g_key_file_get_string(k, "accesso", "cursore", NULL), *sc = g_key_file_get_string(k, "accesso", "scala", NULL);
    if (!finta) unsetenv("GDK_SCALE");
    if ((d = XOpenDisplay(NULL))) { scala = sc && atoi(sc) > 0 ? CLAMP(atoi(sc), 1, 3) : 1; if (!sc || atoi(sc) <= 0) { sch = DefaultScreen(d); radice = RootWindow(d, sch); Schermo s[MAX_SCHERMI]; int n = schermi(s, 0); if (n > 0 && s[0].a >= 2000 && s[0].l >= 2800) scala = 2; } } else { fputs(T("Schermo X non disponibile\n", "X display not available\n"), stderr); return 1; }
    if (scala > 1) { setenv("GDK_SCALE", scala == 3 ? "3" : "2", 1); }
    setenv("GTK_THEME", "Adwaita:dark", 1); g_set_prgname("vetro-accesso"); gtk_init(&argc, &argv);
    consegna = pezzo; GtkSettings *gs = gtk_settings_get_default(); g_object_set(gs, "gtk-icon-theme-name", "Adwaita", "gtk-enable-animations", TRUE, "gtk-xft-antialias", 1, "gtk-xft-hinting", 1, "gtk-xft-hintstyle", "hintslight", "gtk-xft-rgba", "none", NULL); if (cur && *cur) g_object_set(gs, "gtk-cursor-theme-name", cur, "gtk-cursor-theme-size", 24, NULL);
    GtkCssProvider *cs = gtk_css_provider_new(); GError *e = NULL; gtk_css_provider_load_from_data(cs, STILE, -1, &e); lamenta(&e); gtk_css_provider_load_from_data(cs, STILE, -1, NULL); gtk_style_context_add_provider_for_screen(gdk_screen_get_default(), GTK_STYLE_PROVIDER(cs), GTK_STYLE_PROVIDER_PRIORITY_USER + 1);

    gboolean altro = finta > 1; int t0 = 0, iv = 0, bl = 0, ex = 0;
    if (!finta) {
        lg = lightdm_greeter_new(); g_signal_connect(lg, "show-prompt", G_CALLBACK(chiedi), NULL); g_signal_connect(lg, "show-message", G_CALLBACK(avviso), NULL); g_signal_connect(lg, "authentication-complete", G_CALLBACK(finito_controllo), NULL);
        if (!lightdm_greeter_connect_to_daemon_sync(lg, &e)) { lamenta(&e); return 1; }
        altro = lightdm_greeter_get_show_manual_login_hint(lg) || lightdm_greeter_get_hide_users_hint(lg);
        GdkCursor *c = gdk_cursor_new_from_name(gdk_display_get_default(), "default"); gdk_window_set_cursor(gdk_get_default_root_window(), c);
        XGetScreenSaver(d, &t0, &iv, &bl, &ex); XSetScreenSaver(d, lightdm_greeter_get_lock_hint(lg) ? 60 : 600, 0, PreferBlanking, ex); XSync(d, False);      /* lo schermo si spegne se nessuno entra */
    }
    leggi_utenti(); if (!n_ute) altro = TRUE;
    if (scelto_u < n_ute) sfondo_di(ute[scelto_u].nome);      /* prima di dipingere, cosi si dipinge una volta sola */
    costruisci(altro); disponi(); orologio(NULL); g_timeout_add(1000, orologio, NULL); scegli(scelto_u);
    gtk_widget_show(finestra); muovi(); g_signal_connect(gdk_screen_get_default(), "monitors-changed", G_CALLBACK(cambiati), NULL); g_signal_connect(gdk_screen_get_default(), "size-changed", G_CALLBACK(cambiati), NULL);
    if (!rotto) gtk_main();
    if (!finta) { XSetScreenSaver(d, t0, iv, bl, ex); XSync(d, False); }
    return uscita || finta ? 0 : 1;
}
