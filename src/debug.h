/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Rik Snel */
#pragma once
/*
 * Debugmeldingen per subsysteem aan/uit: console 'debug <naam> aan|uit'
 * en een schakelaar per subsysteem in Home Assistant.  De stand staat in
 * NVS, zodat ook het opstarten te volgen is.  Zonder bewaarde stand staan
 * alleen de status- en condensatorregel aan (DEBUG_DEFAULT).
 */
#include <stdint.h>
#include <Preferences.h>

enum debug_sys {
	DBG_PZEM,	/* Modbus-verkeer met de twee PZEM-004T's */
	DBG_CS,		/* elke meetcyclus van de CS5460A's (snel, 1/s) */
	DBG_CV,		/* regelaar van mode cv */
	DBG_MQTT,	/* binnenkomende MQTT-berichten (uitgaande gaan zelf via de log) */
	DBG_WIFI,	/* wifi-status elke 10 s */
	DBG_STATUS,	/* statusregel elke 10 s */
	DBG_COND,	/* condensatorregel elke 10 s */
	DBG_CSREG,	/* registerregel per CS5460A elke 10 s (traag) */
	DBG_TOUCH,	/* aanrakingen met ruwe coördinaten */
	DBG_RPM,	/* toerentalpin: flanken, gefilterd, periode */
	DBG_N
};

extern uint32_t debug_mask;
#define DBG(s)	(debug_mask & (1u << (s)))

void debug_begin(Preferences *prefs);
const char *debug_name(int s);
const char *debug_label(int s);	/* voor Home Assistant */
void debug_set(int s, bool on);	/* bewaart en meldt aan HA */
bool debug_cmd(const char *c);	/* "debug ...": true = herkend */
