#include "tastatur.h"

#include <string.h>

#define UMSCHALT LV_SYMBOL_UP
#define LOESCHEN LV_SYMBOL_BACKSPACE
#define FERTIG LV_SYMBOL_OK
#define ZEICHEN "#+="
#define BUCHSTABEN "abc"

enum { KLEIN, GROSS, SONDER };

static const char *const KENNWORT[3][52] = {
	{"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "\n",
	 "q", "w", "e", "r", "t", "z", "u", "i", "o", "p", "\xC3\xBC", "\n",
	 "a", "s", "d", "f", "g", "h", "j", "k", "l", "\xC3\xB6", "\xC3\xA4", "\n",
	 UMSCHALT, "y", "x", "c", "v", "b", "n", "m", "\xC3\x9F", LOESCHEN, "\n",
	 ZEICHEN, " ", FERTIG, ""},
	{"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "\n",
	 "Q", "W", "E", "R", "T", "Z", "U", "I", "O", "P", "\xC3\x9C", "\n",
	 "A", "S", "D", "F", "G", "H", "J", "K", "L", "\xC3\x96", "\xC3\x84", "\n",
	 UMSCHALT, "Y", "X", "C", "V", "B", "N", "M", "\xC3\x9F", LOESCHEN, "\n",
	 ZEICHEN, " ", FERTIG, ""},
	{"!", "\"", "\xC2\xA7", "$", "%", "&", "/", "(", ")", "=", "\n",
	 "?", "@", "#", "+", "*", "~", "'", "<", ">", "|", "\\", "\n",
	 "-", "_", ".", ",", ";", ":", "{", "}", "[", "]", "^", "\n",
	 "`", "\xC2\xB0", "\xE2\x82\xAC", "\xC2\xB4", LOESCHEN, "\n",
	 BUCHSTABEN, " ", FERTIG, ""},
};
static const lv_buttonmatrix_ctrl_t KENNWORT_BREITEN[3][46] = {
	{1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
	 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
	 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
	 2, 1, 1, 1, 1, 1, 1, 1, 1, 2,
	 3, 8, 3},
	{1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
	 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
	 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
	 2, 1, 1, 1, 1, 1, 1, 1, 1, 2,
	 3, 8, 3},
	{1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
	 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
	 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
	 1, 1, 1, 1, 2,
	 3, 8, 3},
};

static const char *const ADRESSE[] = {
	"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "\n",
	"q", "w", "e", "r", "t", "z", "u", "i", "o", "p", "\n",
	"a", "s", "d", "f", "g", "h", "j", "k", "l", "\n",
	"y", "x", "c", "v", "b", "n", "m", "-", LOESCHEN, "\n",
	":", "/", ".", FERTIG, ""};
static const lv_buttonmatrix_ctrl_t ADRESSE_BREITEN[] = {
	1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
	1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
	1, 1, 1, 1, 1, 1, 1, 1, 1,
	1, 1, 1, 1, 1, 1, 1, 1, 2,
	2, 2, 2, 4};

static const char *const CODE[] = {
	"2", "3", "4", "5", "6", "7", "8", "9", "\n",
	"A", "B", "C", "D", "E", "F", "G", "H", "J", "K", "\n",
	"L", "M", "N", "P", "Q", "R", "S", "T", "U", "V", "\n",
	"W", "X", LOESCHEN, FERTIG, ""};
static const lv_buttonmatrix_ctrl_t CODE_BREITEN[] = {
	1, 1, 1, 1, 1, 1, 1, 1,
	1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
	1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
	1, 1, 2, 3};

typedef struct {
	lv_obj_t *feld;
	lv_obj_t *tasten;
	tastatur_art_t art;
	int ebene;
} tastatur_t;

/* Index einer Taste in der Karte, ohne die Zeilenumbrüche. */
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
	const char *const *karte;
	const lv_buttonmatrix_ctrl_t *breiten;
	if (t->art == TASTATUR_KENNWORT) {
		karte = KENNWORT[t->ebene];
		breiten = KENNWORT_BREITEN[t->ebene];
	} else if (t->art == TASTATUR_ADRESSE) {
		karte = ADRESSE;
		breiten = ADRESSE_BREITEN;
	} else {
		karte = CODE;
		breiten = CODE_BREITEN;
	}
	lv_buttonmatrix_set_map(t->tasten, karte);
	lv_buttonmatrix_set_ctrl_map(t->tasten, breiten);
	int f = tasten_index(karte, FERTIG);
	if (f >= 0) lv_buttonmatrix_set_button_ctrl(t->tasten, (uint32_t)f, LV_BUTTONMATRIX_CTRL_CHECKED);
	/* Umschalten zeigt, dass Großbuchstaben an sind. */
	int u = tasten_index(karte, UMSCHALT);
	if (u >= 0 && t->ebene == GROSS) lv_buttonmatrix_set_button_ctrl(t->tasten, (uint32_t)u, LV_BUTTONMATRIX_CTRL_CHECKED);
}

static void taste(lv_event_t *ev)
{
	tastatur_t *t = lv_event_get_user_data(ev);
	uint32_t id = lv_buttonmatrix_get_selected_button(t->tasten);
	if (id == LV_BUTTONMATRIX_BUTTON_NONE) return;
	const char *txt = lv_buttonmatrix_get_button_text(t->tasten, id);
	if (!txt) return;
	stil_ereignis(EINGABE_BERUEHRT, 0, NULL);

	if (strcmp(txt, FERTIG) == 0) {
		if (lv_buttonmatrix_has_button_ctrl(t->tasten, id, LV_BUTTONMATRIX_CTRL_DISABLED)) return;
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
		return;
	}
	lv_textarea_add_text(t->feld, txt);
	if (t->art == TASTATUR_CODE && strlen(lv_textarea_get_text(t->feld)) == 5) lv_textarea_add_char(t->feld, '-');
	/* Großbuchstabe getippt: zurück zu klein, wie am Telefon. */
	if (t->art == TASTATUR_KENNWORT && t->ebene == GROSS) {
		t->ebene = KLEIN;
		karte_setzen(t);
	}
}

static void weg(lv_event_t *ev)
{
	lv_free(lv_event_get_user_data(ev));
}

lv_obj_t *tastatur_neu(lv_obj_t *seite, tastatur_art_t art, const char *vorbelegung, int32_t y_feld)
{
	tastatur_t *t = lv_malloc(sizeof(tastatur_t));
	t->art = art;
	t->ebene = KLEIN;

	lv_obj_t *f = lv_textarea_create(seite);
	lv_obj_remove_style_all(f);
	lv_obj_set_pos(f, RAND, y_feld);
	lv_obj_set_size(f, BREITE - 2 * RAND, 64);
	lv_textarea_set_one_line(f, true);
	lv_obj_set_style_text_font(f, &styr_text_44, 0);
	lv_obj_set_style_text_color(f, lv_color_hex(FARBE_TEXT), 0);
	lv_obj_set_style_border_side(f, LV_BORDER_SIDE_BOTTOM, 0);
	lv_obj_set_style_border_width(f, 2, 0);
	lv_obj_set_style_border_color(f, lv_color_hex(FARBE_AKZENT), 0);
	lv_obj_set_style_pad_bottom(f, 6, 0);
	/* Schreibmarke als schmaler Strich vor dem nächsten Zeichen. */
	lv_obj_set_style_bg_opa(f, LV_OPA_TRANSP, LV_PART_CURSOR);
	lv_obj_set_style_border_side(f, LV_BORDER_SIDE_LEFT, LV_PART_CURSOR);
	lv_obj_set_style_border_width(f, 3, LV_PART_CURSOR);
	lv_obj_set_style_border_color(f, lv_color_hex(FARBE_AKZENT), LV_PART_CURSOR);
	lv_obj_set_style_text_color(f, lv_color_hex(FARBE_DRITT), LV_PART_TEXTAREA_PLACEHOLDER);
	lv_obj_add_state(f, LV_STATE_FOCUSED);
	if (art == TASTATUR_KENNWORT) lv_textarea_set_password_mode(f, true);
	if (art == TASTATUR_CODE) {
		lv_textarea_set_max_length(f, 11);
		lv_textarea_set_placeholder_text(f, "ABCDE-FGH23");
	}
	if (art == TASTATUR_ADRESSE) lv_textarea_set_placeholder_text(f, "http://192.168.1.20:8080");
	lv_textarea_set_text(f, vorbelegung ? vorbelegung : "");
	t->feld = f;

	lv_obj_t *k = lv_buttonmatrix_create(seite);
	lv_obj_remove_style_all(k);
	lv_obj_set_size(k, BREITE, TASTATUR_HOEHE);
	lv_obj_set_pos(k, 0, HOEHE - TASTATUR_HOEHE);
	lv_obj_set_style_pad_all(k, 8, 0);
	lv_obj_set_style_pad_row(k, 8, 0);
	lv_obj_set_style_pad_column(k, 8, 0);
	lv_obj_set_style_bg_opa(k, LV_OPA_COVER, LV_PART_ITEMS);
	lv_obj_set_style_bg_color(k, lv_color_hex(FARBE_SPUR), LV_PART_ITEMS);
	lv_obj_set_style_bg_color(k, lv_color_hex(FARBE_GEDRUECKT), (lv_style_selector_t)LV_PART_ITEMS | (lv_style_selector_t)LV_STATE_PRESSED);
	lv_obj_set_style_bg_color(k, lv_color_hex(FARBE_AKZENT), (lv_style_selector_t)LV_PART_ITEMS | (lv_style_selector_t)LV_STATE_CHECKED);
	lv_obj_set_style_text_color(k, lv_color_hex(FARBE_AUF_AKZENT), (lv_style_selector_t)LV_PART_ITEMS | (lv_style_selector_t)LV_STATE_CHECKED);
	lv_obj_set_style_bg_color(k, lv_color_hex(FARBE_RUHEND), (lv_style_selector_t)LV_PART_ITEMS | (lv_style_selector_t)LV_STATE_DISABLED);
	lv_obj_set_style_text_color(k, lv_color_hex(FARBE_RUHEND_INHALT), (lv_style_selector_t)LV_PART_ITEMS | (lv_style_selector_t)LV_STATE_DISABLED);
	lv_obj_set_style_radius(k, 12, LV_PART_ITEMS);
	lv_obj_set_style_text_color(k, lv_color_hex(FARBE_TEXT), LV_PART_ITEMS);
	lv_obj_set_style_text_font(k, &styr_knopf_40, LV_PART_ITEMS);
	t->tasten = k;
	karte_setzen(t);
	lv_obj_add_event_cb(k, taste, LV_EVENT_VALUE_CHANGED, t);
	lv_obj_add_event_cb(k, weg, LV_EVENT_DELETE, t);
	lv_obj_set_user_data(f, t);
	return f;
}

void tastatur_bereit(lv_obj_t *feld, bool bereit)
{
	tastatur_t *t = lv_obj_get_user_data(feld);
	if (!t) return;
	const char *const *karte = t->art == TASTATUR_KENNWORT ? KENNWORT[t->ebene] : t->art == TASTATUR_ADRESSE ? ADRESSE : CODE;
	int f = tasten_index(karte, FERTIG);
	if (f < 0) return;
	bool gesperrt = lv_buttonmatrix_has_button_ctrl(t->tasten, (uint32_t)f, LV_BUTTONMATRIX_CTRL_DISABLED);
	if (bereit && gesperrt) lv_buttonmatrix_clear_button_ctrl(t->tasten, (uint32_t)f, LV_BUTTONMATRIX_CTRL_DISABLED);
	if (!bereit && !gesperrt) lv_buttonmatrix_set_button_ctrl(t->tasten, (uint32_t)f, LV_BUTTONMATRIX_CTRL_DISABLED);
}
