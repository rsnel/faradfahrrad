/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Rik Snel */
#pragma once
/*
 * PZEM-004T v3 via Modbus-RTU (9600 8N1), meerdere meters op één bus met
 * elk een eigen adres.  Leest input-registers 0x0000..0x0009 in één keer.
 */
#include <Arduino.h>

struct pzem_values {
	bool valid;
	float voltage;		/* V */
	float current;		/* A */
	float power;		/* W */
	float energy;		/* kWh (voor Home Assistant) */
	uint32_t energy_wh;	/* meterstand: de PZEM telt in hele Wh */
	bool energy_ok;		/* energy_wh is een geldige stand */
	float frequency;	/* Hz */
	float pf;
};

/* tellers per adres (1..PZEM_MAX_ADDR), voor de status en debug */
#define PZEM_MAX_ADDR 2
struct pzem_stats {
	uint32_t ok, timeout, short_rx, bad_hdr, bad_crc;
};
extern struct pzem_stats pzem_stats[PZEM_MAX_ADDR + 1];

void pzem_begin(HardwareSerial &port, int rx, int tx);
/* true bij een geldig antwoord; filters zoals in de oude yaml */
bool pzem_read(uint8_t addr, struct pzem_values *v);
