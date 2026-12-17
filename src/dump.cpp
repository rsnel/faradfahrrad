/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Rik Snel */
#include <Arduino.h>
#include "config.h"
#include "log.h"
#include "state.h"
#include "debug.h"
#include "dump.h"

enum dump_mode { DUMP_AUTO, DUMP_OFF, DUMP_FORCED };

static Preferences *pr;
static enum dump_mode mode = DUMP_AUTO;
static uint32_t force_until;	/* millis(), alleen bij DUMP_FORCED */

static const char *mode_name()
{
	return mode == DUMP_AUTO ? "auto" : mode == DUMP_OFF ? "off" : "on";
}

static void out(bool on)
{
	if (on == st.dump_fw) return;
	st.dump_fw = on;
	if (PIN_DUMP >= 0) digitalWrite(PIN_DUMP, on ? HIGH : LOW);
	logf("dump: %s (%s, %.2f V)\n", on ? "ON" : "off", mode_name(),
			st.sysv);
}

void dump_pins_early()
{
	if (PIN_DUMP >= 0) {
		digitalWrite(PIN_DUMP, LOW);
		pinMode(PIN_DUMP, OUTPUT);
	}
	/* de deler 100k/33k houdt de ingang zelf laag */
	if (PIN_DUMP_SENSE >= 0) pinMode(PIN_DUMP_SENSE, INPUT);
}

void dump_begin(Preferences *prefs)
{
	pr = prefs;
	st.dump_on_v = pr->getFloat("dump_on", DUMP_ON_V);
	st.dump_off_v = pr->getFloat("dump_off", DUMP_OFF_V);
	mode = pr->getUChar("dump_mode", DUMP_AUTO) == DUMP_OFF ?
		DUMP_OFF : DUMP_AUTO;
	if (PIN_DUMP < 0)
		logln("dump: no PIN_DUMP on this board, hardware only");
	else
		logf("dump: %s, on %.2f V, off %.2f V\n", mode_name(),
				st.dump_on_v, st.dump_off_v);
}

void dump_poll(float v)
{
	bool on = st.dump_fw;

	if (PIN_DUMP_SENSE >= 0) {
		bool hw = digitalRead(PIN_DUMP_SENSE) == HIGH;

		if (hw != st.dump_hw)
			logf("dump: hardware %s (%.2f V)\n",
					hw ? "TRIGGERED" : "released", v);
		st.dump_hw = hw;
	}
	if (PIN_DUMP < 0) return;

	switch (mode) {
	case DUMP_FORCED:
		if ((int32_t)(millis() - force_until) >= 0 ||
				(!isnan(v) && v < DUMP_FORCE_MIN_V)) {
			mode = DUMP_AUTO;
			logln("dump: forced period over, back to auto");
			on = false;
		} else {
			on = true;
		}
		break;
	case DUMP_OFF:
		on = false;
		break;
	case DUMP_AUTO:
		/* geen meting: niets doen, de hardware past op */
		if (isnan(v)) on = false;
		else if (v >= st.dump_on_v) on = true;
		else if (v <= st.dump_off_v) on = false;
		break;
	}
	out(on);
}

static void show()
{
	logf("dump: %s, on %.2f V, off %.2f V; firmware %s, hardware %s",
			mode_name(), st.dump_on_v, st.dump_off_v,
			st.dump_fw ? "ON" : "off",
			PIN_DUMP_SENSE < 0 ? "not connected" :
			st.dump_hw ? "TRIGGERED" : "off");
	if (mode == DUMP_FORCED)
		logf(" (%lu s left)",
				(unsigned long)(force_until - millis() + 999)/1000);
	logf("\n");
}

bool dump_cmd(const char *c)
{
	float a, b;
	int s;

	if (strncmp(c, "dump", 4) || (c[4] && c[4] != ' ')) return false;
	c += 4;
	while (*c == ' ') c++;

	if (!*c) {
		show();
	} else if (PIN_DUMP < 0) {
		logln("dump: no PIN_DUMP on this board");
	} else if (!strcmp(c, "auto") || !strcmp(c, "off")) {
		mode = c[0] == 'a' ? DUMP_AUTO : DUMP_OFF;
		pr->putUChar("dump_mode", mode);
		dump_poll(st.sysv);
		show();
	} else if (!strncmp(c, "on", 2) && (!c[2] || c[2] == ' ')) {
		s = c[2] ? atoi(c + 3) : DUMP_FORCE_S;
		if (s < 1 || s > 600) {
			logln("dump on [s]: 1..600 s");
			return true;
		}
		mode = DUMP_FORCED;
		force_until = millis() + s*1000UL;
		dump_poll(st.sysv);
		show();
	} else if (sscanf(c, "at %f %f", &a, &b) == 2) {
		if (!(b < a) || a > 32.0f || b < 20.0f) {
			logln("dump at <on> <off>: 20 <= off < on <= 32 V");
			return true;
		}
		st.dump_on_v = a;
		st.dump_off_v = b;
		pr->putFloat("dump_on", a);
		pr->putFloat("dump_off", b);
		show();
	} else {
		logln("dump [auto|off|on [s]|at <on V> <off V>]");
	}
	return true;
}

const char *dump_status()
{
	if (st.dump_hw) return "DUMP: hardware!";
	if (st.dump_fw) return mode == DUMP_FORCED ? "dump (manual)" : "dump";
	return NULL;
}
