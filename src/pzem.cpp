/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Rik Snel */
#include "pzem.h"

static HardwareSerial *pz_port;

static uint16_t crc16(const uint8_t *p, int len)
{
	uint16_t crc = 0xFFFF;
	int i;

	while (len--) {
		crc ^= *p++;
		for (i = 0; i < 8; i++)
			crc = (crc & 1) ? (crc >> 1) ^ 0xA001 : crc >> 1;
	}
	return crc;
}

void pzem_begin(HardwareSerial &port, int rx, int tx)
{
	pz_port = &port;
	pz_port->begin(9600, SERIAL_8N1, rx, tx);
}

bool pzem_read(uint8_t addr, struct pzem_values *v)
{
	uint8_t req[8] = { addr, 0x04, 0x00, 0x00, 0x00, 0x0A, 0, 0 };
	uint8_t buf[25];
	uint16_t crc, r[10];
	uint32_t start;
	float power;
	uint32_t energy;
	int n = 0, i;

	crc = crc16(req, 6);
	req[6] = crc & 0xFF;
	req[7] = crc >> 8;

	while (pz_port->available()) pz_port->read();	/* restanten weg */
	pz_port->write(req, sizeof(req));
	pz_port->flush();

	/* 25 bytes bij 9600 baud is ~26 ms; de PZEM reageert binnen ~50 ms */
	start = millis();
	while (n < (int)sizeof(buf) && millis() - start < 200) {
		if (pz_port->available()) buf[n++] = pz_port->read();
		else delay(1);
	}

	if (n < (int)sizeof(buf) || buf[0] != addr || buf[1] != 0x04 ||
			buf[2] != 20) {
		v->valid = false;
		return false;
	}
	crc = crc16(buf, 23);
	if (buf[23] != (crc & 0xFF) || buf[24] != (crc >> 8)) {
		v->valid = false;
		return false;
	}

	for (i = 0; i < 10; i++) r[i] = (buf[3 + 2*i] << 8) | buf[4 + 2*i];

	/* 32-bit waarden: eerst het lage woord */
	power = (r[3] | ((uint32_t)r[4] << 16))*0.1f;
	energy = r[5] | ((uint32_t)r[6] << 16);		/* hele Wh */

	v->voltage = r[0]*0.1f;
	v->current = (r[1] | ((uint32_t)r[2] << 16))*0.001f;
	v->frequency = r[7]*0.1f;
	v->pf = r[8]*0.01f;
	/* zelfde uitschieterfilters als de oude config: oude waarde houden */
	if (power <= 1000.f) v->power = power;
	if (energy <= 1000000) {
		v->energy_wh = energy;
		v->energy_ok = true;
		v->energy = energy*0.001f;
	}
	v->valid = true;
	return true;
}
