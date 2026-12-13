/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Rik Snel */
#pragma once
/*
 * TI TPL0501: 256 standen, alleen schrijven.  8 bits MSB-eerst, ingeklokt
 * op de opgaande flank van SCLK (mode 0), wiper neemt de waarde over bij
 * de opgaande flank van CS.  VIH min is 1.8 V, dus 3.3 V-logica werkt ook
 * als de chip op 5 V staat.
 */
#include <Arduino.h>
#include <SPI.h>
#include "config.h"

/* Weerstand tussen L en W bij code c, in ohm, volgens de datasheet:
 * R_WL = c/256 x R_TOTAL (ideaal; stap 1 = 0.39 k bij 100 k), plus in
 * serie de wiperweerstand (25..100 ohm, typ 25) en de terminalweerstand
 * (50..150 ohm): samen POT_R_ZERO.  R_TOTAL zelf is 80..120 k (+-20 %),
 * dus absoluut is dit een schatting; de verhouding tussen de codes klopt
 * wel nauwkeurig.  rpar > 0: een weerstand parallel aan L-W. */
static inline float tpl0501_ohms(uint8_t c, float rpar)
{
	float r = POT_R_ZERO + c*POT_OHMS/256;

	return rpar > 0 ? r*rpar/(r + rpar) : r;
}

class TPL0501 {
public:
	TPL0501(SPIClass &spi, int cs) : code(0x80), spi(spi), cs(cs) { }

	/* CS staat tijdens reset laag (interne pull-down); de wiper verandert
	 * pas bij een opgaande flank.  Dus: CS laag houden, de beginwaarde
	 * inschuiven en dan pas CS hoog.  Zo neemt de chip direct de juiste
	 * waarde over, en niet wat er tijdens het booten op SCK binnenkwam. */
	void begin(uint8_t initial)
	{
		digitalWrite(cs, LOW);
		pinMode(cs, OUTPUT);
		digitalWrite(cs, LOW);
		spi.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0));
		spi.transfer(initial);
		spi.endTransaction();
		digitalWrite(cs, HIGH);
		code = initial;
	}

	void set(uint8_t c)
	{
		spi.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0));
		digitalWrite(cs, LOW);
		spi.transfer(c);
		digitalWrite(cs, HIGH);
		spi.endTransaction();
		code = c;
	}

	uint8_t code;	/* laatst geschreven (de chip zelf kan niet gelezen worden) */

private:
	SPIClass &spi;
	int cs;
};
