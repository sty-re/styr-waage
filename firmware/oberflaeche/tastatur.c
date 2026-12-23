#include "tastatur.h"

#include <string.h>

#define UMSCHALT LV_SYMBOL_UP
#define LOESCHEN LV_SYMBOL_BACKSPACE
#define FERTIG LV_SYMBOL_OK
#define ZEICHEN "#+="
#define BUCHSTABEN "abc"
#define ABBRECHEN LV_SYMBOL_CLOSE

enum { KLEIN, GROSS, SONDER };

static const char *const KENNWORT[3][52] = {
	{"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "\n",
	 "q", "w", "e", "r", "t", "z", "u", "i", "o", "p", "\xC3\xBC", "\n",
	 "a", "s", "d", "f", "g", "h", "j", "k", "l", "\xC3\xB6", "\xC3\xA4", "\n",
	 UMSCHALT, "y", "x", "c", "v", "b", "n", "m", "\xC3\x9F", LOESCHEN, "\n",
	 ABBRECHEN, ZEICHEN, " ", FERTIG, ""},
	{"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "\n",
	 "Q", "W", "E", "R", "T", "Z", "U", "I", "O", "P", "\xC3\x9C", "\n",
	 "A", "S", "D", "F", "G", "H", "J", "K", "L", "\xC3\x96", "\xC3\x84", "\n",
	 UMSCHALT, "Y", "X", "C", "V", "B", "N", "M", "\xC3\x9F", LOESCHEN, "\n",
	 ABBRECHEN, ZEICHEN, " ", FERTIG, ""},
	{"!", "\"", "\xC2\xA7", "$", "%", "&", "/", "(", ")", "=", "\n",
	 "?", "@", "#", "+", "*", "~", "'", "<", ">", "|", "\\", "\n",
	 "-", "_", ".", ",", ";", ":", "{", "}", "[", "]", "^", "\n",
	 "`", "\xC2\xB0", "\xE2\x82\xAC", "\xC2\xB4", LOESCHEN, "\n",
	 ABBRECHEN, BUCHSTABEN, " ", FERTIG, ""},
};
static const lv_buttonmatrix_ctrl_t KENNWORT_BREITEN[3][47] = {
	{1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
	 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
	 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
	 2, 1, 1, 1, 1, 1, 1, 1, 1, 2,
	 2, 2, 7, 3},
	{1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
	 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
	 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
	 2, 1, 1, 1, 1, 1, 1, 1, 1, 2,
	 2, 2, 7, 3},
	{1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
	 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
	 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
	 1, 1, 1, 1, 2,
	 2, 2, 7, 3},
};

static const char *const ADRESSE[] = {
	"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "\n",
	"q", "w", "e", "r", "t", "z", "u", "i", "o", "p", "\n",
	"a", "s", "d", "f", "g", "h", "j", "k", "l", "\n",
	"y", "x", "c", "v", "b", "n", "m", "-", LOESCHEN, "\n",
	ABBRECHEN, ":", "/", ".", FERTIG, ""};
static const lv_buttonmatrix_ctrl_t ADRESSE_BREITEN[] = {
	1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
	1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
	1, 1, 1, 1, 1, 1, 1, 1, 1,
	1, 1, 1, 1, 1, 1, 1, 1, 2,
	2, 2, 2, 2, 3};

static const char *const CODE[] = {
	"2", "3", "4", "5", "6", "7", "8", "9", "\n",
	"A", "B", "C", "D", "E", "F", "G", "H", "J", "K", "\n",
	"L", "M", "N", "P", "Q", "R", "S", "T", "U", "V", "\n",
	ABBRECHEN, "W", "X", LOESCHEN, FERTIG, ""};
static const lv_buttonmatrix_ctrl_t CODE_BREITEN[] = {
	1, 1, 1, 1, 1, 1, 1, 1,
	1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
	1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
	2, 1, 1, 2, 3};

typedef struct {
	lv_obj_t *feld;
	lv_obj_t *tasten;
	tastatur_art_t art;
	int ebene;
	int anzahl_tasten;
	int fokus_id;       /* Taste mit sichtbarem Fokus, -1: keine */
	int platz;          /* wo der Drehknopf steht: Tasten, dahinter anderes */
	int rasten;         /* so weit hat der Ablauf schon gezählt */
	bool gedreht;
	bool erledigt;      /* abgebrochen oder verbunden: nichts aufheben */
} tastatur_t;

/* Was dastand, als eine andere Seite dazwischenkam */
static struct {
	bool da;
	tastatur_art_t art;
	char text[ABLAUF_EINGABE_MAX];
} entwurf;

static bool mit_ebenen(const tastatur_t *t)
{
	return t->art == TASTATUR_KENNWORT || t->art == TASTATUR_NAME;
}

static const char *const *aktuelle_karte(const tastatur_t *t)
{
	return mit_ebenen(t) ? KENNWORT[t->ebene]
	       : t->art == TASTATUR_ADRESSE ? ADRESSE
	                                    : CODE;
}

static int tasten_zaehlen(const char *const *karte)
{
	int i = 0;
	for (int k = 0; karte[k][0]; k++)
		if (strcmp(karte[k], "\n") != 0) i++;
	return i;
}

static int tasten_index(const char *const *karte, const char *taste)
{
	int i = 0;
	for (int k = 0; karte[k][0]; k++) {
		if (strcmp(karte[k], "\n") == 0) continue;
		if (strcmp(karte[k], taste) == 0) return i;
		i++;
	}
	return -1;
}

static void karte_setzen(tastatur_t *t)
{
	const char *const *karte = aktuelle_karte(t);
	const lv_buttonmatrix_ctrl_t *breiten = mit_ebenen(t) ? KENNWORT_BREITEN[t->ebene]
	                                        : t->art == TASTATUR_ADRESSE ? ADRESSE_BREITEN
	                                                                     : CODE_BREITEN;
	lv_buttonmatrix_set_map(t->tasten, karte);
	lv_buttonmatrix_set_ctrl_map(t->tasten, breiten);
	t->anzahl_tasten = tasten_zaehlen(karte);
	int f = tasten_index(karte, FERTIG);
	if (f >= 0) lv_buttonmatrix_set_button_ctrl(t->tasten, (uint32_t)f, LV_BUTTONMATRIX_CTRL_CHECKED);
	int u = tasten_index(karte, UMSCHALT);
	if (u >= 0 && t->ebene == GROSS) lv_buttonmatrix_set_button_ctrl(t->tasten, (uint32_t)u, LV_BUTTONMATRIX_CTRL_CHECKED);
}

static void taste_verarbeiten(tastatur_t *t, uint32_t id)
{
	if (id == LV_BUTTONMATRIX_BUTTON_NONE) return;
	const char *txt = lv_buttonmatrix_get_button_text(t->tasten, id);
	if (!txt) return;
	stil_ereignis(EINGABE_BERUEHRT, 0, NULL);

	t->erledigt = strcmp(txt, ABBRECHEN) == 0;
	if (t->erledigt) {
		stil_ereignis(EINGABE_SCHLIESSEN, 0, NULL);
		return;
	}
	if (strcmp(txt, FERTIG) == 0) {
		if (lv_buttonmatrix_has_button_ctrl(t->tasten, id, LV_BUTTONMATRIX_CTRL_DISABLED)) return;
		/* Adresse, Code und Name können abgelehnt werden und bleiben stehen. */
		t->erledigt = t->art == TASTATUR_KENNWORT;
		stil_ereignis(EINGABE_TEXT, 0, lv_textarea_get_text(t->feld));
		return;
	}
	if (strcmp(txt, LOESCHEN) == 0) {
		lv_textarea_delete_char(t->feld);
		const char *s = lv_textarea_get_text(t->feld);
		size_t n = strlen(s);
		if (t->art == TASTATUR_CODE && n == 6 && s[5] == '-') lv_textarea_delete_char(t->feld);
		return;
	}
	if (strcmp(txt, UMSCHALT) == 0) {
		t->ebene = t->ebene == GROSS ? KLEIN : GROSS;
		karte_setzen(t);
		return;
	}
	if (strcmp(txt, ZEICHEN) == 0 || strcmp(txt, BUCHSTABEN) == 0) {
		t->ebene = t->ebene == SONDER ? KLEIN : SONDER;
		karte_setzen(t);
		/* Der Fokus bleibt auf der Umschalttaste, damit sie auch zurückführt. */
		if (t->fokus_id >= 0) t->platz = tasten_index(aktuelle_karte(t), t->ebene == SONDER ? BUCHSTABEN : ZEICHEN);
		return;
	}
	lv_textarea_add_text(t->feld, txt);
	if (t->art == TASTATUR_CODE && strlen(lv_textarea_get_text(t->feld)) == 5) lv_textarea_add_char(t->feld, '-');
	if (mit_ebenen(t) && t->ebene == GROSS) {
		t->ebene = KLEIN;
		karte_setzen(t);
	}
}

static void taste(lv_event_t *ev)
{
	tastatur_t *t = lv_event_get_user_data(ev);
	taste_verarbeiten(t, lv_buttonmatrix_get_selected_button(t->tasten));
}

static void entwurf_vergessen(void)
{
	/* Es kann ein Kennwort sein: überschreiben, nicht nur vergessen. */
	memset(&entwurf, 0, sizeof(entwurf));
}

static void weg(lv_event_t *ev)
{
	tastatur_t *t = lv_event_get_user_data(ev);
	entwurf_vergessen();
	if (!t->erledigt) {
		entwurf.da = true;
		entwurf.art = t->art;
		lv_snprintf(entwurf.text, sizeof(entwurf.text), "%s", lv_textarea_get_text(t->feld));
	}
	lv_free(t);
}

void tastatur_seite(seite_t seite)
{
	if (seite != SEITE_TIMER_ALARM && seite != SEITE_ZU_SCHWER) entwurf_vergessen();
}

lv_obj_t *tastatur_neu(lv_obj_t *seite, tastatur_art_t art, const char *vorbelegung)
{
	tastatur_t *t = lv_malloc(sizeof(tastatur_t));
	memset(t, 0, sizeof(*t));
	if (entwurf.da && entwurf.art == art) vorbelegung = entwurf.text;
	t->art = art;
	t->ebene = art == TASTATUR_NAME && !(vorbelegung && vorbelegung[0]) ? GROSS : KLEIN;
	t->fokus_id = -1;

	lv_obj_t *f = lv_textarea_create(seite);
	lv_obj_remove_style_all(f);
	lv_obj_set_pos(f, Z_RAND, Z_FELD_Y);
	lv_obj_set_size(f, Z_INHALT_B, Z_FELD_H - 8);
	lv_textarea_set_one_line(f, true);
	lv_obj_set_style_text_font(f, &styr_zeile_44, 0);
	lv_obj_set_style_pad_top(f, 4, 0);
	lv_obj_set_style_text_color(f, lv_color_hex(FARBE_TEXT), 0);
	lv_obj_set_style_border_side(f, LV_BORDER_SIDE_BOTTOM, 0);
	lv_obj_set_style_border_width(f, 2, 0);
	lv_obj_set_style_border_color(f, lv_color_hex(FARBE_AKZENT), 0);
	lv_obj_set_style_pad_bottom(f, 4, 0);
	lv_obj_set_style_bg_opa(f, LV_OPA_TRANSP, LV_PART_CURSOR);
	lv_obj_set_style_border_side(f, LV_BORDER_SIDE_LEFT, LV_PART_CURSOR);
	lv_obj_set_style_border_width(f, 3, LV_PART_CURSOR);
	lv_obj_set_style_border_color(f, lv_color_hex(FARBE_AKZENT), LV_PART_CURSOR);
	lv_obj_set_style_text_color(f, lv_color_hex(FARBE_DRITT), LV_PART_TEXTAREA_PLACEHOLDER);
	lv_obj_add_state(f, LV_STATE_FOCUSED);
	if (art == TASTATUR_KENNWORT) lv_textarea_set_password_mode(f, true);
	if (art == TASTATUR_NAME) lv_textarea_set_max_length(f, AUFNAHME_EINGABE_ZEICHEN);
	if (art == TASTATUR_CODE) {
		lv_textarea_set_max_length(f, 11);
		lv_textarea_set_placeholder_text(f, "ABCDE-FGH23");
	}
	if (art == TASTATUR_ADRESSE) lv_textarea_set_placeholder_text(f, "http://192.168.1.20:8080");
	lv_textarea_set_text(f, vorbelegung ? vorbelegung : "");
	t->feld = f;

	lv_obj_t *k = lv_buttonmatrix_create(seite);
	lv_obj_remove_style_all(k);
	lv_obj_set_size(k, Z_INHALT_B, Z_TASTATUR_H);
	lv_obj_set_pos(k, Z_RAND, Z_TASTATUR_Y);
	lv_obj_set_style_pad_hor(k, 0, 0);
	lv_obj_set_style_pad_ver(k, 8, 0);
	lv_obj_set_style_pad_row(k, 6, 0);
	lv_obj_set_style_pad_column(k, 6, 0);
	lv_obj_set_style_bg_opa(k, LV_OPA_COVER, LV_PART_ITEMS);
	lv_obj_set_style_bg_color(k, lv_color_hex(FARBE_FLAECHE), LV_PART_ITEMS);
	lv_obj_set_style_bg_color(k, lv_color_hex(FARBE_GEDRUECKT), (lv_style_selector_t)LV_PART_ITEMS | (lv_style_selector_t)LV_STATE_PRESSED);
	lv_obj_set_style_bg_color(k, lv_color_hex(FARBE_AKZENT), (lv_style_selector_t)LV_PART_ITEMS | (lv_style_selector_t)LV_STATE_CHECKED);
	lv_obj_set_style_text_color(k, lv_color_hex(FARBE_AUF_AKZENT), (lv_style_selector_t)LV_PART_ITEMS | (lv_style_selector_t)LV_STATE_CHECKED);
	lv_obj_set_style_bg_color(k, lv_color_hex(FARBE_RUHEND), (lv_style_selector_t)LV_PART_ITEMS | (lv_style_selector_t)LV_STATE_DISABLED);
	lv_obj_set_style_text_color(k, lv_color_hex(FARBE_RUHEND_INHALT), (lv_style_selector_t)LV_PART_ITEMS | (lv_style_selector_t)LV_STATE_DISABLED);
	lv_obj_set_style_radius(k, 10, LV_PART_ITEMS);
	lv_obj_set_style_text_color(k, lv_color_hex(FARBE_TEXT), LV_PART_ITEMS);
	lv_obj_set_style_text_font(k, &styr_aktion_34, LV_PART_ITEMS);
	/* Sichtbarer Drehknopf-Fokus auf der gewählten Taste. */
	lv_obj_set_style_outline_color(k, lv_color_hex(FARBE_AKZENT), (lv_style_selector_t)LV_PART_ITEMS | (lv_style_selector_t)LV_STATE_FOCUS_KEY);
	lv_obj_set_style_outline_width(k, 2, (lv_style_selector_t)LV_PART_ITEMS | (lv_style_selector_t)LV_STATE_FOCUS_KEY);
	t->tasten = k;
	karte_setzen(t);
	lv_obj_add_event_cb(k, taste, LV_EVENT_VALUE_CHANGED, t);
	/* An der Seite: Sie erfährt es, solange es das Feld noch gibt. */
	lv_obj_add_event_cb(seite, weg, LV_EVENT_DELETE, t);
	lv_obj_set_user_data(f, t);
	return f;
}

void tastatur_bereit(lv_obj_t *feld, bool bereit)
{
	tastatur_t *t = lv_obj_get_user_data(feld);
	if (!t) return;
	int f = tasten_index(aktuelle_karte(t), FERTIG);
	if (f < 0) return;
	bool gesperrt = lv_buttonmatrix_has_button_ctrl(t->tasten, (uint32_t)f, LV_BUTTONMATRIX_CTRL_DISABLED);
	if (bereit && gesperrt) lv_buttonmatrix_clear_button_ctrl(t->tasten, (uint32_t)f, LV_BUTTONMATRIX_CTRL_DISABLED);
	if (!bereit && !gesperrt) lv_buttonmatrix_set_button_ctrl(t->tasten, (uint32_t)f, LV_BUTTONMATRIX_CTRL_DISABLED);
}

int tastatur_drehen(lv_obj_t *feld, int rasten, int n)
{
	tastatur_t *t = lv_obj_get_user_data(feld);
	if (!t || t->anzahl_tasten <= 0) return -1;
	int m = t->anzahl_tasten + n, schritte = rasten - t->rasten;
	t->rasten = rasten;
	if (schritte != 0) t->gedreht = true;
	if (!t->gedreht) return -1;
	if (t->platz >= m) t->platz = m - 1;
	t->platz = ((t->platz + schritte) % m + m) % m;
	if (t->platz < t->anzahl_tasten) {
		t->fokus_id = t->platz;
		lv_buttonmatrix_set_selected_button(t->tasten, (uint32_t)t->platz);
		lv_obj_add_state(t->tasten, LV_STATE_FOCUS_KEY);
		return -1;
	}
	if (t->fokus_id >= 0) {
		t->fokus_id = -1;
		lv_buttonmatrix_set_selected_button(t->tasten, LV_BUTTONMATRIX_BUTTON_NONE);
		lv_obj_remove_state(t->tasten, LV_STATE_FOCUS_KEY);
	}
	return t->platz - t->anzahl_tasten;
}

void tastatur_dahinter(lv_obj_t *feld, int element)
{
	tastatur_t *t = lv_obj_get_user_data(feld);
	if (t) t->platz = t->anzahl_tasten + element;
}

void tastatur_ausloesen(lv_obj_t *feld)
{
	tastatur_t *t = lv_obj_get_user_data(feld);
	if (!t || t->fokus_id < 0) return;
	taste_verarbeiten(t, (uint32_t)t->fokus_id);
}
