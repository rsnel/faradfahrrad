/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Rik Snel */
#pragma once
/*
 * Potmeter-scan: de karakteristiek van de on-grid omvormer meten, met zijn
 * hysterese en niet-lineariteit.  Per stap: eerst NUL seconden op code 0
 * (zodat elke stap van onderaf benaderd wordt), dan de code, WACHT seconden
 * laten inregelen, en MEET seconden lang elke seconde de waarden middelen.
 * Per code één CSV-regel op de console (en via MQTT).  Stopt bij de
 * laatste code of zodra de on-grid omvormer SCAN_PMAX levert; daarna
 * staat de potmeter weer op 0.
 */
#include <stdint.h>

#define SCAN_PMAX	250.f	/* W on-grid: hier stoppen */

void scan_begin(void (*set_pot)(uint8_t));
void scan_start(int from, int to, int step, int zero_s, int settle_s,
		int meas_s);
void scan_stop(const char *why);
void scan_poll();		/* elke loop() aanroepen */
bool scan_active();
const char *scan_status();	/* korte regel voor het display, of NULL */
