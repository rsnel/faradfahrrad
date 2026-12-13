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
static float setpoint = CV_SETPOINT;	/* V, mode cv */
static float cl_set = CL_SETPOINT;	/* W, mode load */
static const char *const mode_name[] = { "free", "cv", "load" };
static float p_target, e_prev = NAN;
static const char *complaint, *warning, *warning_prev;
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
		logln("table: empty");
		return;
	}
	logf("table: %d points%s\n", tab.n, table_ok(&tab) ? "" :
			" (unusable: needs at least 2 points with rising power)");
	for (i = 0; i < tab.n; i++)
		logf("table,%u,%.1f\n", tab.code[i], tab.watt[i]);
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

static void show_mode()
{
	if (mode == MODE_CV)
		logf("mode cv: setpoint %.1f V\n", setpoint);
	else if (mode == MODE_CL)
		logf("mode load: setpoint %.0f W\n", cl_set);
	else
		logln("mode free");
}

static void set_mode(enum mode m)
{
	mode = m;
	p_target = 0;
	e_prev = NAN;
	pr->putUChar("modus", m);
	pr->putFloat("cv_set", setpoint);
	pr->putFloat("cl_set", cl_set);
	show_mode();
	if (m != MODE_FREE) pot(0, true);	/* van onderaf beginnen */
}

void mode_begin(Preferences *prefs, void (*set_pot)(uint8_t, bool))
{
	pr = prefs;
	pot = set_pot;
	if (pr->getBytes("tabel", &tab, sizeof(tab)) != sizeof(tab) ||
			tab.magic != TABLE_MAGIC || tab.n > TABLE_MAX)
		memset(&tab, 0, sizeof(tab));
	setpoint = pr->getFloat("cv_set", CV_SETPOINT);
	cl_set = pr->getFloat("cl_set", CL_SETPOINT);
	mode = (enum mode)pr->getUChar("modus", MODE_FREE);
	if (mode > MODE_CL) mode = MODE_FREE;
	if (mode != MODE_FREE && !table_ok(&tab)) {
		logf("mode: %s saved but no usable table, so free\n",
				mode_name[mode]);
		mode = MODE_FREE;
	}
	logf("table %d points\n", tab.n);
	show_mode();
}

/* getal na "mode cv"/"mode load" (optioneel); false = fout gemeld */
static bool parse_set(const char *a, float lo, float hi, float *out,
		const char *what, const char *unit)
{
	char *end;
	float v;

	if (!*a) return true;
	v = strtof(a, &end);
	if (end == a || *end || !(v >= lo && v <= hi)) {
		logf("mode %s: setpoint between %.1f and %.1f %s\n", what, lo,
				hi, unit);
		return false;
	}
	*out = v;
	return true;
}

static void start_mode(enum mode m)
{
	if (!table_ok(&tab)) {
		logf("mode %s: first an inverter table ('scan', then 'table "
				"take', or 'table set')\n", mode_name[m]);
		return;
	}
	if (scan_active()) scan_stop(m == MODE_CV ? "mode cv" : "mode load");
	if (m == mode) {
		/* alleen een nieuw instelpunt: de regelaar loopt door */
		pr->putFloat("cv_set", setpoint);
		pr->putFloat("cl_set", cl_set);
		show_mode();
		return;
	}
	set_mode(m);
}

bool mode_cmd(const char *c)
{
	if (!strcmp(c, "mode")) {
		logf("mode %s, setpoint cv %.1f V, load %.0f W, table %d "
				"points\n", mode_name[mode], setpoint, cl_set,
				tab.n);
	} else if (!strcmp(c, "mode free")) {
		set_mode(MODE_FREE);
	} else if (!strncmp(c, "mode cv", 7) && (c[7] == 0 || c[7] == ' ')) {
		if (parse_set(c + 7 + (c[7] != 0), CAP_ZERO_V + 1,
					CAP_FULL_V - 0.5f, &setpoint, "cv", "V"))
			start_mode(MODE_CV);
	} else if (!strncmp(c, "mode load", 9) &&
			(c[9] == 0 || c[9] == ' ')) {
		if (parse_set(c + 9 + (c[9] != 0), 0, CL_MAX_W, &cl_set,
					"load", "W"))
			start_mode(MODE_CL);
	} else if (!strcmp(c, "table") || !strcmp(c, "table show")) {
		table_show();
	} else if (!strcmp(c, "table clear")) {
		if (mode != MODE_FREE) set_mode(MODE_FREE);
		memset(&tab, 0, sizeof(tab));
		table_save();
		logln("table cleared");
	} else if (!strcmp(c, "table take")) {
		if (scan_active()) {
			logln("table take: the scan is still running");
			return true;
		}
		struct table t = scanned;

		table_fix(&t);
		if (!table_ok(&t)) {
			logf("table take: the last scan has no usable "
					"points (%d)\n", scanned.n);
			return true;
		}
		/* de scan stopt bij SCAN_PMAX of met 'scan stop': alle hogere
		 * codes geven minstens zoveel als de laatste (te veel), dus een
		 * punt op 255 met hetzelfde vermogen; zo blijft de regelaar op
		 * of onder de laatste gemeten code */
		if (t.code[t.n - 1] < 255 && t.n < TABLE_MAX) {
			t.code[t.n] = 255;
			t.watt[t.n] = t.watt[t.n - 1];
			logf("table take: codes %u..255 assumed %.1f W (as the "
					"last)\n", t.code[t.n - 1] + 1, t.watt[t.n]);
			t.n++;
		}
		tab = t;
		table_save();
		table_show();
	} else if (!strncmp(c, "table set ", 10)) {
		/* table set <code> <W>: één punt toevoegen of vervangen */
		char *end;
		long code = strtol(c + 10, &end, 10);
		float w = strtof(end, &end);

		if (code < 0 || code > 255 || *end || isnan(w) || w < 0) {
			logln("usage: table set <code 0-255> <W>");
			return true;
		}
		if (tab.n >= TABLE_MAX) {
			logln("table set: table full");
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

/* mode cv: PI op de spanning */
static void cv_step(enum beep_pattern *b)
{
	/* PI in snelheidsvorm, dt = 1 s: geen windup, het vermogen blijft
	 * binnen de tabel */
	float e = st.sysv - setpoint;
	float vc = st.sysv*(isnan(st.cap_farad) || st.cap_farad <= 0 ?
			CV_C_DEFAULT : st.cap_farad);

	if (isnan(e_prev)) e_prev = e;
	p_target += vc*(CV_KP_REL*(e - e_prev) + CV_KI_REL*e);
	e_prev = e;
	if (p_target < 0) p_target = 0;
	if (p_target > table_pmax()) p_target = table_pmax();
	uint8_t code = table_code(p_target);

	if (code != st.pot) pot(code, false);
	if (DBG(DBG_CV))
		logf("cv: U %.2f V, error %+.2f V, C %.2f F, target "
				"%.1f W, pot %u\n", st.sysv, e,
				vc/st.sysv, p_target, code);
	if (e > CV_BEEP_DV && p_target >= table_pmax())
		*b = BEEP_HIGH;
	else if (e < -CV_BEEP_DV && p_target <= 0)
		*b = BEEP_LOW;
}

/* mode load: I-regelaar op het verbruik, dt = 1 s.  Het on-grid vermogen
 * zit zelf in het verbruik, dus de regelaar schuift het vermogen bij met
 * een deel van de fout. */
static void cl_step(enum beep_pattern *b)
{
	float e;
	uint8_t code;

	if (st.sysv < CL_V_LOW) *b = BEEP_LOW;	/* fietser levert te weinig */
	if (isnan(st.p_used)) return;		/* geen meting: vasthouden */
	e = cl_set - st.p_used;
	p_target += CL_KI*e;
	if (p_target < 0) p_target = 0;
	if (p_target > table_pmax()) p_target = table_pmax();
	code = table_code(p_target);
	if (code != st.pot) pot(code, false);
	if (DBG(DBG_CV))
		logf("load: used %.1f W, error %+.1f W, target %.1f W, pot "
				"%u\n", st.p_used, e, p_target, code);
	if (e < -CL_WARN_W && p_target <= 0) warning = "min too high!";
	else if (e > CL_WARN_W && p_target >= table_pmax())
		warning = "max reached!";
}

void mode_tick()
{
	enum beep_pattern b = BEEP_NONE;

	complaint = NULL;
	/* altijd: boven CAP_FULL_V moet de fietser rustiger aan doen */
	if (!isnan(st.sysv) && st.sysv > CAP_FULL_V) b = BEEP_HIGH;

	warning = NULL;
	if (mode != MODE_FREE && !scan_active()) {
		if (!st.relay_on || isnan(st.sysv)) {
			/* omvormer uit: opnieuw van onderaf beginnen */
			p_target = 0;
			e_prev = NAN;
			if (st.pot) pot(0, false);
		} else if (mode == MODE_CV) {
			cv_step(&b);
		} else {
			cl_step(&b);
		}
	}
	if (warning != warning_prev) {
		if (warning) logf("mode %s: %s\n", mode_name[mode], warning);
		warning_prev = warning;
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
	if (b == BEEP_HIGH) complaint = "pedal softer!";
	else if (b == BEEP_LOW) complaint = "pedal harder!";
	beep_set(b);
}

enum mode mode_get()
{
	return mode;
}

/* vermogen volgens de tabel bij code c (lineair tussen de punten) */
static float table_watt(uint8_t c)
{
	int i;

	if (c <= tab.code[0]) return tab.watt[0];
	for (i = 1; i < tab.n; i++)
		if (c <= tab.code[i])
			return tab.watt[i - 1] + (tab.watt[i] - tab.watt[i - 1])*
				(c - tab.code[i - 1])/(tab.code[i] - tab.code[i - 1]);
	return tab.watt[tab.n - 1];
}

float mode_inverter_request()
{
	if (!table_ok(&tab)) return NAN;
	if (mode == MODE_FREE) {
		float w = table_watt(st.pot);

		return w < 0 ? 0 : w;
	}
	return p_target;
}

void mode_step(int dir)
{
	char c[32];
	float v;

	if (mode == MODE_CV) {
		v = setpoint + .5f*dir;
		if (v < CAP_ZERO_V + 1) v = CAP_ZERO_V + 1;
		if (v > CAP_FULL_V - .5f) v = CAP_FULL_V - .5f;
		if (v == setpoint) return;
		snprintf(c, sizeof(c), "mode cv %.1f", v);
		mode_cmd(c);
	} else if (mode == MODE_CL) {
		v = cl_set + 10*dir;
		if (v < 0) v = 0;
		if (v > CL_MAX_W) v = CL_MAX_W;
		if (v == cl_set) return;
		snprintf(c, sizeof(c), "mode load %.0f", v);
		mode_cmd(c);
	} else if (scan_active()) {
		logln("free: a scan is running ('scan stop')");
	} else if (table_ok(&tab)) {
		/* 10 W verder; de tabel kan vlakke stukken hebben, dus
		 * desnoods verder tot de code echt verandert */
		float w = mode_inverter_request();
		int code = st.pot;

		for (v = 10; v <= table_pmax() + 10 && code == st.pot; v += 10)
			code = table_code(w + v*dir < 0 ? 0 : w + v*dir);
		if (dir < 0 && code == st.pot && st.pot > 0) code = 0;
		if (code != st.pot) {
			pot(code, false);
			logf("free: on-grid %.0f W (pot %u)\n",
					mode_inverter_request(), st.pot);
		}
	} else {
		int code = st.pot + 8*dir;

		if (code < 0) code = 0;
		if (code > 255) code = 255;
		if (code != st.pot) pot(code, true);
	}
}

float mode_cv_setpoint()
{
	return setpoint;
}

float mode_cl_setpoint()
{
	return cl_set;
}

bool mode_table_ok()
{
	return table_ok(&tab);
}

bool mode_owns_pot()
{
	return mode != MODE_FREE;
}

const char *mode_status()
{
	float w = mode_inverter_request();

	if (mode == MODE_CV)
		snprintf(status_line, sizeof(status_line), "cv %.1fV", setpoint);
	else if (mode == MODE_CL)
		snprintf(status_line, sizeof(status_line), "load %.0fW", cl_set);
	else if (!isnan(w))
		snprintf(status_line, sizeof(status_line), "free %.0fW", w);
	else
		snprintf(status_line, sizeof(status_line), "free pot %u", st.pot);
	return status_line;
}

const char *mode_warning()
{
	return warning;
}

const char *mode_complaint()
{
	return complaint;
}
