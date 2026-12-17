/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Rik Snel */
#pragma once
/*
 * Dumplast vanuit de firmware: eerder dan de hardware (die bij ~31 V zelf
 * ingrijpt, ook als de ESP32 hangt).  PIN_DUMP hoog zet de dumplast aan
 * via een diode naast de comparator; PIN_DUMP_SENSE meldt of de hardware
 * zelf ingrijpt.  Zie docs/dumpload.svg.
 *
 *   auto: aan vanaf dump_on_v, uit onder dump_off_v (beide in NVS)
 *   off:  de firmware dumpt nooit (de hardware nog wel)
 *   on:   handmatig aan voor een paar seconden, voor een proef
 */
#include <Preferences.h>

void dump_pins_early();		/* setup: PIN_DUMP meteen laag */
void dump_begin(Preferences *prefs);
void dump_poll(float v);	/* elke 250 ms met de systeemspanning */
bool dump_cmd(const char *c);	/* "dump ...": true = herkend */
const char *dump_status();	/* regel voor het display, of NULL */
