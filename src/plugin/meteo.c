/* SPDX-License-Identifier: GPL-3.0-only */
/* Meteo da Open-Meteo (gratuito, senza chiavi). Il luogo lo sceglie l'utente dal
 * foglio: finche non c'e non parte nessuna richiesta. Al servizio arrivano solo
 * coordinate arrotondate al chilometro. */
#include "vetro-lingua.h"
#include "vetro-utili.h"
#include <math.h>
#include <stdlib.h>
#include <sys/stat.h>
G_MODULE_EXPORT const char vetro_nome[] = D("Meteo", "Weather");
G_MODULE_EXPORT const char vetro_opzioni[] =
    D("temperatura|si-no|si|Temperatura accanto all'icona\n"
    "gradi|celsius/fahrenheit|celsius|Gradi\n"
    "aggiorna|numero|30|Minuti fra un aggiornamento e l'altro", "temperatura|si-no|si|Temperature next to the icon\ngradi|celsius/fahrenheit|celsius|Degrees\naggiorna|numero|30|Minutes between updates");
typedef struct { GtkWidget *b, *img, *gradi, *pop, *corpo, *cerca, *campo, *esiti, *nota; char *luogo, *dati, *f_dati; double lat, lon; gboolean temp, fahr, cambia; int ogni; guint t; gint64 quando; GCancellable *stop;  int falliti; } Met;

/* ---------- JSON quanto basta: si cammina nel testo, senza costruire niente ---------- */
static const char *bianchi(const char *s) { while (s && *s && strchr(" \t\r\n,:", *s)) s++; return s; }
static const char *salta(const char *s)      /* dopo il valore che comincia in s */
{
    int liv = 0; do { s = bianchi(s); if (!*s) return s; if (*s == '"') { for (s++; *s && *s != '"'; s++) if (*s == '\\' && s[1]) s++; if (*s) s++; } else if (*s == '{' || *s == '[') { liv++; s++; } else if (*s == '}' || *s == ']') { liv--; s++; } else while (*s && !strchr(",:{}[]\" \t\r\n", *s)) s++; } while (liv > 0 && *s); return s;
}
static const char *campo(const char *o, const char *k)
{
    gsize n = strlen(k); o = o ? bianchi(o) : NULL; if (!o || *o != '{') return NULL;
    for (o = bianchi(o + 1); *o == '"';) { gboolean e = !strncmp(o + 1, k, n) && o[n+1] == '"'; o = bianchi(salta(o)); if (e) return *o ? o : NULL; o = bianchi(salta(o)); } return NULL;
}
static const char *voce(const char *a, int i) { a = a ? bianchi(a) : NULL; if (!a || *a != '[') return NULL; for (a = bianchi(a + 1); *a && *a != ']'; a = bianchi(salta(a))) if (!i--) return a; return NULL; }
static double num(const char *s) { return s && (g_ascii_isdigit(*s) || *s == '-') ? g_ascii_strtod(s, NULL) : NAN; }
static char *str(const char *s)
{
    if (!s || *s != '"') return g_strdup(""); GString *g = g_string_new(NULL); for (s++; *s && *s != '"'; s++) { if (*s != '\\') { g_string_append_c(g, *s); continue; } if (!*++s) break; if (*s == 'u' && strlen(s) > 4) { char h[5] = { s[1], s[2], s[3], s[4], 0 }; gunichar u = strtoul(h, NULL, 16); if (u && g_unichar_validate(u)) g_string_append_unichar(g, u); s += 4; } else g_string_append_c(g, *s == 'n' || *s == 't' ? ' ' : *s); }
    char *r = g_utf8_make_valid(g->str, -1); g_string_free(g, TRUE); return r;
}

/* ---------- tempo che fa ---------- */
static int cod(double d) { return isnan(d) ? -1 : (int)d; }
static const char *che_tempo(int c, gboolean giorno, const char **ic)
{
    *ic = giorno ? "weather-clear-symbolic" : "weather-clear-night-symbolic"; if (c < 0) { *ic = "weather-few-clouds-symbolic"; return T("Dato mancante", "No data"); } if (!c) return T("Sereno", "Clear"); *ic = giorno ? "weather-few-clouds-symbolic" : "weather-few-clouds-night-symbolic"; if (c == 1) return T("Quasi sereno", "Mostly clear"); if (c == 2) return T("Poco nuvoloso", "Partly cloudy");
    *ic = "weather-overcast-symbolic"; if (c == 3) return T("Coperto", "Overcast"); *ic = "weather-fog-symbolic"; if (c <= 48) return T("Nebbia", "Fog"); *ic = "weather-showers-scattered-symbolic"; if (c <= 57) return T("Pioviggine", "Drizzle"); *ic = "weather-showers-symbolic"; if (c == 61) return T("Pioggia leggera", "Light rain"); if (c == 63) return T("Pioggia", "Rain"); if (c == 65) return T("Pioggia forte", "Heavy rain"); if (c <= 67) return T("Pioggia gelata", "Freezing rain");
    *ic = "weather-snow-symbolic"; if (c == 71) return T("Neve leggera", "Light snow"); if (c == 75) return T("Neve forte", "Heavy snow"); if (c <= 77) return T("Neve", "Snow"); if (c == 85 || c == 86) return T("Rovesci di neve", "Snow showers"); *ic = "weather-showers-scattered-symbolic"; if (c <= 82) return c == 82 ? T("Rovesci forti", "Heavy showers") : T("Rovesci", "Showers"); *ic = "weather-storm-symbolic"; return c > 95 ? T("Temporale con grandine", "Thunderstorm with hail") : T("Temporale", "Thunderstorm");
}
static char *gradi(Met *m, double t) { return isnan(t) ? g_strdup("–") : g_strdup_printf("%.0f°", round(m->fahr ? t * 1.8 + 32 : t) + 0.); }
static char *ora_la(Met *m)      /* adesso nel luogo scelto, come le ore dei dati: 2026-01-31T14:00 */
{
    double s = num(campo(m->dati, "utc_offset_seconds")); GDateTime *u = g_date_time_new_now_utc(), *d = g_date_time_add_seconds(u, isnan(s) ? 0 : s); char *t = g_date_time_format(d, "%Y-%m-%dT%H:00"); g_date_time_unref(u); g_date_time_unref(d); return t;
}
static int ora_i(Met *m) { char *o = ora_la(m); const char *v = campo(campo(m->dati, "hourly"), "time"); int r = -1; for (int i = 0; r < 0; i++) { const char *q = voce(v, i); if (!q) break; if (*q == '"' && !strncmp(q + 1, o, 13)) r = i; } g_free(o); return r; }
static double alle(Met *m, const char *g, const char *k, int i) { return num(voce(campo(campo(m->dati, g), k), i)); }
static void sul_pannello(Met *m)
{
    int i = m->dati ? ora_i(m) : -1; const char *ic = "weather-few-clouds-symbolic"; classe_se(m->b, "tenue", i < 0); gtk_widget_set_visible(m->gradi, m->temp && i >= 0);
    if (i < 0) { gtk_widget_set_tooltip_text(m->b, m->luogo ? T("Meteo: dati non ancora arrivati", "Weather: no data yet") : T("Meteo: scegli il luogo", "Weather: choose a place")); gtk_image_set_from_icon_name(GTK_IMAGE(m->img), ic, GTK_ICON_SIZE_MENU); return; }
    gboolean fresco = g_get_real_time() / G_USEC_PER_SEC - m->quando < 3600; double t = fresco ? num(campo(campo(m->dati, "current"), "temperature_2m")) : NAN; if (isnan(t)) t = alle(m, "hourly", "temperature_2m", i); double c = fresco ? num(campo(campo(m->dati, "current"), "weather_code")) : NAN; if (isnan(c)) c = alle(m, "hourly", "weather_code", i);
    const char *d = che_tempo(cod(c), alle(m, "hourly", "is_day", i) != 0, &ic); char *g = gradi(m, t), *s = g_strdup_printf("%s: %s, %s", m->luogo, d, g); gtk_image_set_from_icon_name(GTK_IMAGE(m->img), ic, GTK_ICON_SIZE_MENU); gtk_label_set_text(GTK_LABEL(m->gradi), g); gtk_widget_set_tooltip_text(m->b, s); g_free(g); g_free(s);
}

/* ---------- rete ---------- */
static char *conf_file(void) { return g_build_filename(g_get_user_config_dir(), "vetro", "meteo.ini", NULL); }
static const char *base(const char *def) { const char *e = g_getenv("VETRO_METEO_URL"); return e ? e : def; }
static gboolean chiedi(Met *m, const char *url, GAsyncReadyCallback f)      /* FALSE se manca curl */
{
    GSubprocess *s = g_subprocess_new(G_SUBPROCESS_FLAGS_STDOUT_PIPE | G_SUBPROCESS_FLAGS_STDERR_SILENCE, NULL, "curl", "-sf", "--compressed", "--max-time", "15", "--max-filesize", "400000", url, NULL); if (!s) return FALSE; g_subprocess_communicate_utf8_async(s, NULL, m->stop, f, g_object_ref(m->b)); g_object_unref(s); return TRUE;
}
static Met *risposta(GObject *s, GAsyncResult *r, gpointer b, char **t)      /* NULL se nel frattempo il plugin e stato tolto */
{
    GError *e = NULL; *t = NULL; g_subprocess_communicate_utf8_finish(G_SUBPROCESS(s), r, t, NULL, &e); Met *m = g_object_get_data(b, "met"); if (*t && (!**t || !g_subprocess_get_successful(G_SUBPROCESS(s)))) { g_free(*t); *t = NULL; } gboolean ann = g_error_matches(e, G_IO_ERROR, G_IO_ERROR_CANCELLED); g_clear_error(&e); if (ann) m = NULL; if (!m) { g_free(*t); *t = NULL; } return m;
}
static gboolean giro(gpointer p);
static void fra(Met *m, int s) { if (m->t) g_source_remove(m->t); m->t = g_timeout_add_seconds(s, giro, m); }
static void riempi(Met *m);
static void arrivati(GObject *s, GAsyncResult *r, gpointer b)
{
    char *t; Met *m = risposta(s, r, b, &t); if (m) { if (t && voce(campo(campo(t, "hourly"), "time"), 0)) { g_free(m->dati); m->dati = t; t = NULL; m->quando = g_get_real_time() / G_USEC_PER_SEC; char *d = g_path_get_dirname(m->f_dati); g_mkdir_with_parents(d, 0700); g_free(d); g_file_set_contents(m->f_dati, m->dati, -1, NULL); m->falliti = 0; fra(m, m->ogni * 60); } else fra(m, MIN(1800, 60 << MIN(m->falliti++, 5))); sul_pannello(m); if (m->pop && !m->cambia) riempi(m); } g_free(t); g_object_unref(b);
}
static void aggiorna(Met *m)
{
    if (!m->luogo) return; char la[24], lo[24]; g_ascii_formatd(la, sizeof la, "%.2f", m->lat); g_ascii_formatd(lo, sizeof lo, "%.2f", m->lon);
    char *u = g_strdup_printf("%s/v1/forecast?latitude=%s&longitude=%s&current=temperature_2m,apparent_temperature,relative_humidity_2m,wind_speed_10m,weather_code&hourly=temperature_2m,weather_code,precipitation_probability,is_day&daily=weather_code,temperature_2m_max,temperature_2m_min,precipitation_probability_max,sunrise,sunset&timezone=auto&forecast_days=7", base("https://api.open-meteo.com"), la, lo); chiedi(m, u, arrivati); g_free(u); fra(m, 180);
}
static gboolean giro(gpointer p) { Met *m = p; m->t = 0; aggiorna(m); return G_SOURCE_REMOVE; }
static void leggi_luogo(Met *m)
{
    char *f = conf_file(); GKeyFile *k = g_key_file_new(); if (g_key_file_load_from_file(k, f, 0, NULL)) { m->luogo = g_key_file_get_string(k, "meteo", "luogo", NULL); m->lat = g_key_file_get_double(k, "meteo", "latitudine", NULL); m->lon = g_key_file_get_double(k, "meteo", "longitudine", NULL); if (m->luogo && !*m->luogo) { g_free(m->luogo); m->luogo = NULL; } } g_key_file_unref(k); g_free(f);
}

/* ---------- foglio ---------- */
static void pagina(Met *m, gboolean cerca) { m->cambia = cerca; gtk_widget_set_visible(m->cerca, cerca); gtk_widget_set_visible(m->corpo, !cerca); if (cerca) { svuota_cassa(m->esiti); gtk_label_set_text(GTK_LABEL(m->nota), T("Il nome e le coordinate approssimate vanno a Open-Meteo.com", "The name and approximate coordinates are sent to Open-Meteo.com")); gtk_widget_grab_focus(m->campo); } }
static void su_luogo(GtkWidget *b, Met *m)
{
    g_free(m->luogo); m->luogo = g_strdup(g_object_get_data(G_OBJECT(b), "nome")); m->lat = round(*(double *)g_object_get_data(G_OBJECT(b), "lat") * 100) / 100; m->lon = round(*(double *)g_object_get_data(G_OBJECT(b), "lon") * 100) / 100; char *f = conf_file(), *d = g_path_get_dirname(f); GKeyFile *k = g_key_file_new(); g_key_file_set_string(k, "meteo", "luogo", m->luogo); g_key_file_set_double(k, "meteo", "latitudine", m->lat); g_key_file_set_double(k, "meteo", "longitudine", m->lon); g_mkdir_with_parents(d, 0700); g_key_file_save_to_file(k, f, NULL); g_key_file_unref(k); g_free(f); g_free(d);
    g_free(m->dati); m->dati = NULL; m->quando = 0; g_cancellable_cancel(m->stop); g_object_unref(m->stop); m->stop = g_cancellable_new(); gtk_entry_set_text(GTK_ENTRY(m->campo), ""); pagina(m, FALSE); riempi(m); sul_pannello(m); aggiorna(m);
}
static void trovati(GObject *s, GAsyncResult *r, gpointer b)
{
    char *t; Met *m = risposta(s, r, b, &t); if (m && m->pop) {
        const char *v = campo(t, "results"), *q; svuota_cassa(m->esiti); int n = 0;
        for (; (q = voce(v, n)); n++) {
            char *a = str(campo(q, "name")), *p = str(campo(q, "admin2")), *g = str(campo(q, "admin1")), *c = str(campo(q, "country")); double *la = g_new(double, 1), *lo = g_new(double, 1); *la = num(campo(q, "latitude")); *lo = num(campo(q, "longitude")); GString *d = g_string_new(NULL); const char *z[] = { p, g, c }; for (int i = 0; i < 3; i++) if (*z[i]) g_string_append_printf(d, "%s%s", d->len ? ", " : "", z[i]);
            GtkWidget *w = gtk_button_new(), *x = cassa(TRUE, 0); classe(w, "tasto-piano"); metti_in(x, scritta(a, "forte"), FALSE); metti_in(x, scritta(d->str, "nota"), FALSE); gtk_container_add(GTK_CONTAINER(w), x); g_object_set_data_full(G_OBJECT(w), "nome", a, g_free); g_object_set_data_full(G_OBJECT(w), "lat", la, g_free); g_object_set_data_full(G_OBJECT(w), "lon", lo, g_free); g_signal_connect(w, "clicked", G_CALLBACK(su_luogo), m); if (!isnan(*la) && !isnan(*lo)) metti_in(m->esiti, w, FALSE); else butta(w); g_free(p); g_free(g); g_free(c); g_string_free(d, TRUE); }
        gtk_label_set_text(GTK_LABEL(m->nota), n ? T("Scegli il luogo giusto", "Choose the right place") : t ? T("Nessun luogo con questo nome", "No place with this name") : T("Open-Meteo non risponde: controlla la connessione", "Open-Meteo is not responding: check your connection")); gtk_widget_show_all(m->esiti); } g_free(t); g_object_unref(b);
}
static void su_cerca(GtkWidget *w, Met *m) { (void)w; char *n = g_strstrip(g_strdup(gtk_entry_get_text(GTK_ENTRY(m->campo)))); if (g_utf8_strlen(n, -1) > 1) { char *e = g_uri_escape_string(n, NULL, FALSE), *u = g_strdup_printf("%s/v1/search?name=%s&count=6&language=%s&format=json", base("https://geocoding-api.open-meteo.com"), e, T("it", "en")); gtk_label_set_text(GTK_LABEL(m->nota), T("Cerco…", "Searching…")); if (!chiedi(m, u, trovati)) gtk_label_set_text(GTK_LABEL(m->nota), T("Per il meteo serve il programma curl", "The weather needs the curl program")); g_free(e); g_free(u); } g_free(n); }
static void su_cambia(GtkWidget *b, Met *m) { (void)b; pagina(m, TRUE); }
static void su_sito(GtkWidget *b, Met *m) { (void)b; vetro_popup_chiudi(m->pop); vetro_lancia("exec xdg-open https://open-meteo.com/"); }
static void riempi(Met *m)
{
    svuota_cassa(m->corpo); GtkWidget *x = cassa(FALSE, 6), *q = tasto_piano("find-location-symbolic", NULL, T("Cambia luogo", "Change place")), *v; metti_in(x, scritta(m->luogo, "titolo"), TRUE); metti_in(x, q, FALSE); g_signal_connect(q, "clicked", G_CALLBACK(su_cambia), m); metti_in(m->corpo, x, FALSE); int i = m->dati ? ora_i(m) : -1; const char *ic;
    if (i < 0) metti_in(m->corpo, scritta(T("Aspetto i dati di Open-Meteo…", "Waiting for data from Open-Meteo…"), "nota"), FALSE);
    else {
        gboolean fresco = g_get_real_time() / G_USEC_PER_SEC - m->quando < 3600; const char *cu = fresco ? campo(m->dati, "current") : NULL; double t = num(campo(cu, "temperature_2m")), c = num(campo(cu, "weather_code")); if (isnan(t)) t = alle(m, "hourly", "temperature_2m", i); if (isnan(c)) c = alle(m, "hourly", "weather_code", i); const char *d = che_tempo(cod(c), alle(m, "hourly", "is_day", i) != 0, &ic); char *g = gradi(m, t);
        x = cassa(FALSE, 14); metti_in(x, figura(ic, vetro_px(46)), FALSE); metti_in(x, scritta(g, "grande"), FALSE); g_free(g); v = cassa(TRUE, 1); gtk_widget_set_valign(v, GTK_ALIGN_CENTER); metti_in(v, scritta(d, "forte"), FALSE); if (cu) { g = gradi(m, num(campo(cu, "apparent_temperature"))); char *s = isnan(num(campo(cu, "relative_humidity_2m"))) ? g_strdup_printf(T("Percepita %s", "Feels like %s"), g) : g_strdup_printf(T("Percepita %s · umidità %.0f%%", "Feels like %s · humidity %.0f%%"), g, num(campo(cu, "relative_humidity_2m"))), *w = isnan(num(campo(cu, "wind_speed_10m"))) ? g_strdup("") : g_strdup_printf(T("Vento %.0f km/h", "Wind %.0f km/h"), num(campo(cu, "wind_speed_10m"))); metti_in(v, scritta(s, "nota"), FALSE); metti_in(v, scritta(w, "nota"), FALSE); g_free(s); g_free(w); g_free(g); } metti_in(x, v, TRUE); metti_in(m->corpo, x, FALSE);
        x = cassa(FALSE, 0); gtk_box_set_homogeneous(GTK_BOX(x), TRUE); const char *ore = campo(campo(m->dati, "hourly"), "time");
        for (int k = 0; k < 8; k++) { int j = i + 1 + k * 2; const char *o = voce(ore, j); if (!o) break; char h[6] = ""; if (strlen(o) > 16) g_strlcpy(h, o + 12, 6); che_tempo(cod(alle(m, "hourly", "weather_code", j)), alle(m, "hourly", "is_day", j) != 0, &ic); g = gradi(m, alle(m, "hourly", "temperature_2m", j)); double pr = alle(m, "hourly", "precipitation_probability", j); char *s = pr >= 10 ? g_strdup_printf("%.0f%%", pr) : g_strdup(""); v = cassa(TRUE, 4); GtkWidget *a[] = { scritta(h, "nota"), figura(ic, vetro_px(20)), scritta(g, "forte"), scritta(s, "nota") }; for (int z = 0; z < 4; z++) { gtk_widget_set_halign(a[z], GTK_ALIGN_CENTER); metti_in(v, a[z], FALSE); } metti_in(x, v, TRUE); g_free(g); g_free(s); } metti_in(m->corpo, x, FALSE);
        char *oggi = ora_la(m); GtkWidget *tb = gtk_grid_new(); gtk_grid_set_row_spacing(GTK_GRID(tb), 5); gtk_grid_set_column_spacing(GTK_GRID(tb), 14); const char *gi = campo(campo(m->dati, "daily"), "time"), *o; int r = 0;
        for (int k = 0; (o = voce(gi, k)) && r < 6; k++) { int A, M, G; if (sscanf(o + 1, "%d-%d-%d", &A, &M, &G) != 3 || strncmp(o + 1, oggi, 10) < 0) continue; GDateTime *z = g_date_time_new_utc(A, M, G, 12, 0, 0); if (!z) continue; char *n = r ? g_date_time_format(z, "%A %-d") : g_strdup(T("Oggi", "Today")); *n = g_ascii_toupper(*n); g_date_time_unref(z); d = che_tempo(cod(alle(m, "daily", "weather_code", k)), TRUE, &ic); double pr = alle(m, "daily", "precipitation_probability_max", k); char *s = pr >= 10 ? g_strdup_printf("%.0f%%", pr) : g_strdup(""), *mn = gradi(m, alle(m, "daily", "temperature_2m_min", k)), *mx = gradi(m, alle(m, "daily", "temperature_2m_max", k)); GtkWidget *a[] = { scritta(n, NULL), figura(ic, vetro_px(18)), scritta(s, "nota"), scritta(mn, "tenue"), scritta(mx, "forte") }; gtk_widget_set_hexpand(a[0], TRUE); gtk_widget_set_tooltip_text(a[1], d); for (int w = 0; w < 5; w++) { if (w > 1) gtk_label_set_xalign(GTK_LABEL(a[w]), 1); gtk_grid_attach(GTK_GRID(tb), a[w], w, r, 1, 1); } g_free(n); g_free(s); g_free(mn); g_free(mx); r++; } metti_in(m->corpo, tb, FALSE); g_free(oggi);
    }
    char *s; if (m->quando) { GDateTime *u = g_date_time_new_from_unix_local(m->quando); char *h = g_date_time_format(u, "%H:%M"); s = g_strdup_printf(T("Dati di Open-Meteo.com · %s", "Data from Open-Meteo.com · %s"), h); g_free(h); g_date_time_unref(u); } else s = g_strdup(T("Dati di Open-Meteo.com", "Data from Open-Meteo.com")); q = gtk_button_new(); classe(q, "tasto-piano"); gtk_widget_set_can_focus(q, FALSE); gtk_container_add(GTK_CONTAINER(q), scritta(s, "nota")); g_signal_connect(q, "clicked", G_CALLBACK(su_sito), m); gtk_widget_set_halign(q, GTK_ALIGN_START); metti_in(m->corpo, q, FALSE); g_free(s); gtk_container_foreach(GTK_CONTAINER(m->corpo), (GtkCallback)(void (*)(void))gtk_widget_show_all, NULL);
}
static void apri(GtkWidget *b)
{
    Met *m = g_object_get_data(G_OBJECT(b), "met");
    if (!m->pop) {
        m->pop = vetro_popup(contesto_di(b), b); GtkWidget *v = cassa(TRUE, 0), *x = cassa(FALSE, 6), *q = tasto_piano("edit-find-symbolic", NULL, T("Cerca", "Search")); gtk_widget_set_size_request(v, vetro_px(350), -1); m->corpo = cassa(TRUE, 12); m->cerca = cassa(TRUE, 8); m->esiti = cassa(TRUE, 1); m->campo = gtk_entry_new(); gtk_entry_set_placeholder_text(GTK_ENTRY(m->campo), T("Città o paese", "City or town")); m->nota = scritta("", "nota"); classe(q, "pieno");
        metti_in(x, m->campo, TRUE); metti_in(x, q, FALSE); metti_in(m->cerca, scritta(T("Dove?", "Where?"), "titolo"), FALSE); metti_in(m->cerca, x, FALSE); metti_in(m->cerca, m->esiti, FALSE); metti_in(m->cerca, m->nota, FALSE); metti_in(v, m->corpo, FALSE); metti_in(v, m->cerca, FALSE); gtk_container_add(GTK_CONTAINER(m->pop), v); gtk_widget_show_all(m->cerca); gtk_widget_set_no_show_all(m->cerca, TRUE); gtk_widget_set_no_show_all(m->corpo, TRUE); g_signal_connect(m->campo, "activate", G_CALLBACK(su_cerca), m); g_signal_connect(q, "clicked", G_CALLBACK(su_cerca), m); }
    gboolean apre = !gtk_widget_get_visible(m->pop); if (apre) { pagina(m, !m->luogo); if (m->luogo) { riempi(m); if (g_get_real_time() / G_USEC_PER_SEC - m->quando > 600) aggiorna(m); } } vetro_popup_alterna(m->pop); if (apre && m->cambia) gtk_widget_grab_focus(m->campo);
}
static void via(GtkWidget *w, Met *m) { g_object_set_data(G_OBJECT(w), "met", NULL); if (m->t) g_source_remove(m->t); g_cancellable_cancel(m->stop); g_object_unref(m->stop); g_free(m->luogo); g_free(m->dati); g_free(m->f_dati); g_free(m); }
GtkWidget *vetro_crea(VetroContesto *c)
{
    Met *m = g_new0(Met, 1); char *g = vetro_testo(c, "gradi", "celsius"); m->fahr = *g == 'f'; g_free(g); m->temp = vetro_si(c, "temperatura", TRUE); m->ogni = CLAMP(vetro_numero(c, "aggiorna", 30), 10, 720); m->stop = g_cancellable_new(); m->f_dati = g_build_filename(g_get_user_cache_dir(), "vetro", "meteo.json", NULL);
    m->b = vetro_pulsante(NULL, 0, NULL); GtkWidget *x = cassa(c->verticale, c->verticale ? 2 : 6); m->img = figura("weather-few-clouds-symbolic", c->icona); m->gradi = gtk_label_new(NULL); gtk_widget_set_no_show_all(m->gradi, TRUE); metti_in(x, m->img, TRUE); metti_in(x, m->gradi, FALSE); gtk_container_add(GTK_CONTAINER(m->b), x); g_object_set_data(G_OBJECT(m->b), "met", m); leggi_luogo(m);
    struct stat s; gint64 ora = g_get_real_time() / G_USEC_PER_SEC, eta = -1; if (m->luogo && !stat(m->f_dati, &s) && (eta = ora - s.st_mtime) < 6 * 3600 && g_file_get_contents(m->f_dati, &m->dati, NULL, NULL)) m->quando = s.st_mtime; sul_pannello(m); if (m->luogo) { if (m->dati && eta >= 0 && eta < m->ogni * 60) fra(m, m->ogni * 60 - eta); else fra(m, 2); }
    g_signal_connect(m->b, "clicked", G_CALLBACK(apri), NULL); g_signal_connect(m->b, "destroy", G_CALLBACK(via), m); vetro_azione("meteo", m->b, apri); return m->b;
}
