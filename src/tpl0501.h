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

class TPL0501 {
public:
	TPL0501(SPIClass &spi, int cs) : code(0x80), spi(spi), cs(cs) { }

	void begin(uint8_t initial)
	{
		pinMode(cs, OUTPUT);
		digitalWrite(cs, HIGH);
		set(initial);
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
