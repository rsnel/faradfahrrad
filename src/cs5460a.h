/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Rik Snel */
#pragma once
/*
 * Minimale driver voor de Cirrus CS5460A op een gedeelde SPI-bus,
 * ingesteld voor DC: hoogdoorlaatfilters uit.
 *
 * Commando's zijn 1 byte; register lezen = (reg << 1), schrijven =
 * 0x40 | (reg << 1), gevolgd door 3 databytes MSB-eerst.  Tijdens het
 * uitlezen sturen we SYNC0 (0xFE) als vulbyte.  SPI mode 0, max 2 MHz.
 */
#include <Arduino.h>
#include <SPI.h>

class CS5460A {
public:
	CS5460A(SPIClass &spi, int cs, float vgain, float igain, bool gain50);

	/* true als de chip antwoordt; start = false: ingesteld maar stil,
	 * starten met start() of start_together() */
	bool begin(bool start = true);
	void halt();		/* metingen stoppen (Power-Up/Halt) */
	void start();		/* continu meten vanaf nu */
	/* twee chips vlak na elkaar starten (enkele us), zodat hun
	 * meetcycli over dezelfde periode gaan; eerst allebei stil */
	static void start_together(CS5460A &a, CS5460A &b);
	bool restart_pending;	/* poll() heeft hem opnieuw ingesteld maar
				 * niet gestart: de aanroeper start beide */

	/* Ah-teller-proef (docs/CS5460A_Ah_counter.md): spanningsingang op
	 * 0 V, vaste spanning via het DC-offsetregister, als fractie van de
	 * volle schaal (-1..1).  Aanroepen vóór begin(); begin() schrijft hem
	 * na elke reset opnieuw.  NAN = uit. */
	void force_voltage(float frac) { vforce = frac; }
	float vforce = NAN;

	/* DC-offsetregisters (24 bit, 2-complement); begin() schrijft ze na
	 * elke reset.  Bepalen met calibrate_offset() terwijl de ingang op
	 * 0 staat (spanning: deler-ingang aan GND; stroom: geen stroom). */
	uint32_t voff = 0, ioff = 0;
	bool calibrate_offset(bool v, bool i);	/* laat de chip stil achter */
	static float off_frac(uint32_t r) { return sext24(r)/8388608.f; }

	/* schaal (deler, shunt): ingangsspanning per V en per A */
	void set_gain(float vg, float ig);
	float vgain, igain;
	bool poll();		/* true als er een nieuwe meetcyclus binnen is */
	static const char *flags(uint32_t status);	/* "[DRDY CRDY ...]" */

	bool ok;		/* chip gevonden en geïnitialiseerd */
	bool valid;		/* er is minstens één meting */
	float vrms;		/* V */
	float irms;		/* A, altijd >= 0 */
	float power;		/* W, gemiddeld over de cyclus, met teken */
	float current;		/* A, irms met het teken van power */
	uint32_t status;	/* laatst gelezen statusregister */
	uint32_t cycles;	/* aantal ontvangen meetcycli */
	uint32_t restarts;	/* herstarts omdat de meetcycli uitbleven */

	void report();		/* status en config leesbaar op de console */
	bool spitest(int n);	/* n keer schrijven/teruglezen, zie .cpp */

private:
	uint32_t read(uint8_t reg);
	void write(uint8_t reg, uint32_t val);
	void cmd(uint8_t c);
	static int32_t sext24(uint32_t v);

	SPIClass &spi;
	int cs;
	bool gain50;
	float vmul, imul, pmul;
	uint32_t t_cycle;	/* millis() van de laatste meetcyclus of start */
};
