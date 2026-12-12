/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Rik Snel */
#include <Arduino.h>
#include "config.h"
#include "log.h"
#include "beep.h"

#define BEEP_CH	0		/* LEDC-kanaal */

static enum beep_pattern cur = BEEP_NONE;
static uint32_t t0;
static bool sounding;

/* per patroon: toonhoogte, aan- en uit-tijd */
static const struct {
	uint16_t hz, on_ms, off_ms;
} pat[] = {
	{ 0, 0, 1000 },		/* BEEP_NONE */
	{ 3000, 100, 100 },	/* BEEP_HIGH */
	{ 1000, 300, 700 },	/* BEEP_LOW */
};

static void tone(uint16_t hz)
{
#if PIN_BEEP >= 0
	ledcWriteTone(BEEP_CH, hz);
#else
	(void)hz;
#endif
	sounding = hz != 0;
}

void beep_begin()
{
#if PIN_BEEP >= 0
	ledcSetup(BEEP_CH, 2000, 8);
	ledcAttachPin(PIN_BEEP, BEEP_CH);
	ledcWriteTone(BEEP_CH, 0);
#endif
}

void beep_set(enum beep_pattern p)
{
	if (p == cur) return;
	logf("pieper: %s\n", p == BEEP_HIGH ? "te hoog (rustiger trappen)" :
			p == BEEP_LOW ? "te laag (harder trappen)" : "stil");
	cur = p;
	t0 = millis();
	tone(pat[p].hz);
}

void beep_poll()
{
	uint32_t t = millis() - t0;

	if (cur == BEEP_NONE) return;
	if (sounding && t >= pat[cur].on_ms) {
		tone(0);
	} else if (!sounding && t >= (uint32_t)pat[cur].on_ms + pat[cur].off_ms) {
		t0 += pat[cur].on_ms + pat[cur].off_ms;
		tone(pat[cur].hz);
	}
}
