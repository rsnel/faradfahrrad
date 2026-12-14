/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Rik Snel */
#include <Arduino.h>
#include "log.h"
#include "ha_mqtt.h"
#include "debug.h"

#define DEBUG_DEFAULT	((1u << DBG_STATUS) | (1u << DBG_COND))

uint32_t debug_mask = DEBUG_DEFAULT;
static Preferences *pr;

static const struct {
	const char *name, *label;
} sys[DBG_N] = {
	{ "pzem", "Debug PZEM (Modbus)" },
	{ "cs", "Debug CS5460A per cycle" },
	{ "cv", "Debug mode regulator" },
	{ "mqtt", "Debug MQTT (incoming)" },
	{ "wifi", "Debug wifi" },
	{ "status", "Debug status line" },
	{ "capacitor", "Debug capacitor line" },
	{ "csreg", "Debug CS5460A-registers (10 s)" },
	{ "touch", "Debug touchscreen" },
	{ "rpm", "Debug RPM pin" },
};

const char *debug_name(int s)
{
	return sys[s].name;
}

const char *debug_label(int s)
{
	return sys[s].label;
}

void debug_begin(Preferences *prefs)
{
	pr = prefs;
	debug_mask = pr->getUInt("debug", DEBUG_DEFAULT) & ((1u << DBG_N) - 1);
	if (debug_mask) {
		int s;

		logf("debug on:");
		for (s = 0; s < DBG_N; s++)
			if (DBG(s)) logf(" %s", sys[s].name);
		logf("\n");
	}
}

void debug_set(int s, bool on)
{
	uint32_t m = on ? debug_mask | (1u << s) : debug_mask & ~(1u << s);

	if (m != debug_mask) {
		debug_mask = m;
		pr->putUInt("debug", m);
	}
	logf("debug %s %s\n", sys[s].name, on ? "on" : "off");
	ha_publish_debug(s);
}

static void show()
{
	int s;

	for (s = 0; s < DBG_N; s++)
		logf("debug %-11s %s\n", sys[s].name, DBG(s) ? "on" : "off");
}

/* debug | debug <name>|all on|off */
bool debug_cmd(const char *c)
{
	char name[16], val[8];		/* namen hoogstens 15 tekens */
	int s, n;

	if (strncmp(c, "debug", 5) || (c[5] && c[5] != ' ')) return false;
	if (!c[5]) {
		show();
		return true;
	}
	n = sscanf(c + 6, "%15s %7s", name, val);
	if (n != 2 || (strcmp(val, "on") && strcmp(val, "off"))) {
		logf("usage: debug [<name>|all on|off]; names:");
		for (s = 0; s < DBG_N; s++) logf(" %s", sys[s].name);
		logf("\n");
		return true;
	}
	for (s = 0; s < DBG_N; s++)
		if (!strcmp(name, "all") || !strcmp(name, sys[s].name))
			debug_set(s, val[1] == 'n');
	if (strcmp(name, "all")) {
		for (s = 0; s < DBG_N && strcmp(name, sys[s].name); s++);
		if (s == DBG_N) logf("debug: unknown subsystem '%s'\n", name);
	}
	return true;
}
