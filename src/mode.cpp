/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Rik Snel */
#include <Arduino.h>
#include "config.h"
#include "log.h"
#include "state.h"
#include "scan.h"
#include "beep.h"
#include "mode.h"
#include "debug.h"

#define TABLE_MAX	64
#define TABLE_MAGIC	0x54424c31	/* "TBL1" */

/* omvormertabel: oplopende codes, niet-dalend vermogen */
struct table {
	uint32_t magic;
	uint8_t n;
	uint8_t code[TABLE_MAX];
	float watt[TABLE_MAX];
};

static struct table tab, scanned;
static Preferences *pr;
static void (*pot)(uint8_t, bool);
static enum mode mode = MODE_FREE;
static float setpoint = CV_SETPOINT;
static float p_target, e_prev = NAN;
static const char *complaint;
static enum beep_pattern held;
static int hold;
static char status_line[24];

static bool table_ok(const struct table *t)
{
	return t->magic == TABLE_MAGIC && t->n >= 2 && t->n <= TABLE_MAX &&
			t->watt[t->n - 1] > t->watt[0];
}

/* sorteren op code (dubbele codes: de laatste telt) en het vermogen
 * niet-dalend maken: meetruis en hysterese mogen de omkering niet breken */
static void table_fix(struct table *t)
{
	int i, j;

	for (i = 1; i < t->n; i++)
		for (j = i; j > 0 && t->code[j - 1] > t->code[j]; j--) {
			uint8_t c = t->code[j];
			float w = t->watt[j];

			t->code[j] = t->code[j - 1];
			t->watt[j] = t->watt[j - 1];
			t->code[j - 1] = c;
			t->watt[j - 1] = w;
		}
	for (i = j = 0; i < t->n; i++) {
		if (j && t->code[j - 1] == t->code[i]) j--;
		t->code[j] = t->code[i];
		t->watt[j] = t->watt[i];
		if (j && t->watt[j] < t->watt[j - 1]) t->watt[j] = t->watt[j - 1];
		j++;
	}
	t->n = j;
	t->magic = TABLE_MAGIC;
}

static float table_pmax()
{
	return tab.watt[tab.n - 1];
}

/* kleinste code die volgens de tabel minstens p levert (lineair
 * tussen de punten) */
static uint8_t table_code(float p)
{
	int i;

	if (p <= 0 || p <= tab.watt[0]) return tab.code[0];
	for (i = 1; i < tab.n; i++)
		if (p <= tab.watt[i]) {
			float f = (p - tab.watt[i - 1])/
				(tab.watt[i] - tab.watt[i - 1]);

			return tab.code[i - 1] + (int)(f*(tab.code[i] -
						tab.code[i - 1]) + .999f);
		}
	return tab.code[tab.n - 1];
}

static void table_save()
{
	if (tab.n) pr->putBytes("tabel", &tab, sizeof(tab));
	else pr->remove("tabel");
}

static void table_show()
{
	int i;

	if (!tab.n) {
		logln("tabel: leeg");
		return;
	}
	logf("tabel: %d punten%s\n", tab.n, table_ok(&tab) ? "" :
			" (onbruikbaar: minstens 2 punten met oplopend vermogen)");
	for (i = 0; i < tab.n; i++)
		logf("tabel,%u,%.1f\n", tab.code[i], tab.watt[i]);
}

void table_scan_clear()
{
	scanned.n = 0;
}

void table_scan_add(uint8_t code, float watt)
{
	if (isnan(watt) || scanned.n >= TABLE_MAX) return;
	scanned.code[scanned.n] = code;
	scanned.watt[scanned.n++] = watt;
}

static void set_mode(enum mode m)
{
	mode = m;
	p_target = 0;
	e_prev = NAN;
	pr->putUChar("modus", m);
	pr->putFloat("cv_set", setpoint);
	if (m == MODE_CV) {
		logf("modus cv: instelpunt %.1f V\n", setpoint);
		pot(0, true);		/* van onderaf beginnen */
	} else {
		logln("modus vrij");
	}
}

void mode_begin(Preferences *prefs, void (*set_pot)(uint8_t, bool))
{
	pr = prefs;
	pot = set_pot;
	if (pr->getBytes("tabel", &tab, sizeof(tab)) != sizeof(tab) ||
			tab.magic != TABLE_MAGIC || tab.n > TABLE_MAX)
		memset(&tab, 0, sizeof(tab));
	setpoint = pr->getFloat("cv_set", CV_SETPOINT);
	mode = (enum mode)pr->getUChar("modus", MODE_FREE);
	if (mode == MODE_CV && !table_ok(&tab)) {
		logln("modus: cv bewaard maar geen bruikbare tabel, dus vrij");
		mode = MODE_FREE;
	}
	logf("modus %s, tabel %d punten\n", mode == MODE_CV ? "cv" : "vrij",
			tab.n);
	if (mode == MODE_CV) logf("modus cv: instelpunt %.1f V\n", setpoint);
}

bool mode_cmd(const char *c)
{
	if (!strcmp(c, "modus")) {
		logf("modus %s, instelpunt cv %.1f V, tabel %d punten\n",
				mode == MODE_CV ? "cv" : "vrij", setpoint, tab.n);
	} else if (!strcmp(c, "modus vrij")) {
		set_mode(MODE_FREE);
	} else if (!strncmp(c, "modus cv", 8) && (c[8] == 0 || c[8] == ' ')) {
		if (c[8]) {
			char *end;
			float v = strtof(c + 9, &end);

			if (end == c + 9 || *end || v < CAP_ZERO_V + 1 ||
					v > CAP_FULL_V - 0.5f) {
				logf("modus cv: instelpunt tussen %.1f en %.1f V\n",
						CAP_ZERO_V + 1, CAP_FULL_V - 0.5f);
				return true;
			}
			setpoint = v;
		}
		if (!table_ok(&tab)) {
			logln("modus cv: eerst een omvormertabel ('scan', dan "
					"'tabel neem', of 'tabel zet')");
			return true;
		}
		if (scan_active()) scan_stop("modus cv");
		set_mode(MODE_CV);
	} else if (!strcmp(c, "tabel") || !strcmp(c, "tabel toon")) {
		table_show();
	} else if (!strcmp(c, "tabel wis")) {
		if (mode == MODE_CV) set_mode(MODE_FREE);
		memset(&tab, 0, sizeof(tab));
		table_save();
		logln("tabel gewist");
	} else if (!strcmp(c, "tabel neem")) {
		if (scan_active()) {
			logln("tabel neem: de scan loopt nog");
			return true;
		}
		struct table t = scanned;

		table_fix(&t);
		if (!table_ok(&t)) {
			logf("tabel neem: de laatste scan heeft geen bruikbare "
					"punten (%d)\n", scanned.n);
			return true;
		}
		tab = t;
		table_save();
		table_show();
	} else if (!strncmp(c, "tabel zet ", 10)) {
		/* tabel zet <code> <W>: één punt toevoegen of vervangen */
		char *end;
		long code = strtol(c + 10, &end, 10);
		float w = strtof(end, &end);

		if (code < 0 || code > 255 || *end || isnan(w) || w < 0) {
			logln("gebruik: tabel zet <code 0-255> <W>");
			return true;
		}
		if (tab.n >= TABLE_MAX) {
			logln("tabel zet: tabel vol");
			return true;
		}
		tab.code[tab.n] = code;
		tab.watt[tab.n++] = w;
		table_fix(&tab);
		table_save();
		table_show();
	} else {
		return false;
	}
	return true;
}

void mode_tick()
{
	enum beep_pattern b = BEEP_NONE;

	complaint = NULL;
	/* altijd: boven CAP_FULL_V moet de fietser rustiger aan doen */
	if (!isnan(st.sysv) && st.sysv > CAP_FULL_V) b = BEEP_HIGH;

	if (mode == MODE_CV && !scan_active()) {
		if (!st.relay_on || isnan(st.sysv)) {
			/* omvormer uit: opnieuw van onderaf beginnen */
			p_target = 0;
			e_prev = NAN;
			if (st.pot) pot(0, false);
		} else {
			/* PI in snelheidsvorm, dt = 1 s: geen windup, het
			 * vermogen blijft binnen de tabel */
			float e = st.sysv - setpoint;
			float vc = st.sysv*(isnan(st.cap_farad) ||
					st.cap_farad <= 0 ? CV_C_DEFAULT :
					st.cap_farad);

			if (isnan(e_prev)) e_prev = e;
			p_target += vc*(CV_KP_REL*(e - e_prev) + CV_KI_REL*e);
			e_prev = e;
			if (p_target < 0) p_target = 0;
			if (p_target > table_pmax()) p_target = table_pmax();
			uint8_t code = table_code(p_target);

			if (code != st.pot) pot(code, false);
			if (DBG(DBG_CV))
				logf("cv: U %.2f V, fout %+.2f V, C %.2f F, doel "
						"%.1f W, pot %u\n", st.sysv, e,
						vc/st.sysv, p_target, code);
			if (e > CV_BEEP_DV && p_target >= table_pmax())
				b = BEEP_HIGH;
			else if (e < -CV_BEEP_DV && p_target <= 0)
				b = BEEP_LOW;
		}
	}
	/* een klacht blijft minstens CV_BEEP_HOLD_S staan, zodat de pieper
	 * niet aan en uit flakkert rond de grens */
	if (b != BEEP_NONE) {
		held = b;
		hold = CV_BEEP_HOLD_S;
	} else if (hold > 0) {
		hold--;
		b = held;
	}
	if (b == BEEP_HIGH) complaint = "trap zachter!";
	else if (b == BEEP_LOW) complaint = "trap harder!";
	beep_set(b);
}

enum mode mode_get()
{
	return mode;
}

bool mode_owns_pot()
{
	return mode == MODE_CV;
}

const char *mode_status()
{
	if (mode != MODE_CV) return NULL;
	snprintf(status_line, sizeof(status_line), "cv %.1fV %3.0fW", setpoint,
			p_target);
	return status_line;
}

const char *mode_complaint()
{
	return complaint;
}
