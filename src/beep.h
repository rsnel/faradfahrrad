/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Rik Snel */
#pragma once
/*
 * Pieper om de fietser te waarschuwen.  Een passieve piëzo rechtstreeks op
 * PIN_BEEP (LEDC-toon); met PIN_BEEP < 0 alleen een regel in de log en een
 * melding op het display.
 */
enum beep_pattern {
	BEEP_NONE,
	BEEP_HIGH,	/* spanning te hoog: snel, hoog (rustiger trappen) */
	BEEP_LOW,	/* spanning te laag: langzaam, laag (harder trappen) */
};

void beep_begin();
void beep_set(enum beep_pattern p);
void beep_poll();		/* elke loop() aanroepen */
