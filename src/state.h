/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Rik Snel */
#pragma once
#include "pzem.h"

/* alles wat op het display en naar Home Assistant gaat */
struct state {
	float sysv;		/* V, systeemspanning (CS5460A 'cap'), NAN zonder meting */
	float rpm;
	uint32_t pulses;	/* totaal aantal pulsen */
	int wifi_rssi;		/* dBm, 0 = niet verbonden */
	const char *warning;	/* hardwarewaarschuwing voor het display, of NULL */
	bool wifi_ok;
	bool mqtt_ok;

	int seconds;		/* trip-timer: loopt alleen als de on-grid
				 * omvormer draait */
	bool timer_active;	/* eens >= 28.7 V geweest: relaisregeling aan */
	bool relay_on;

	bool start_energy_init;
	float start_energy;	/* kWh, stand van de on-grid PZEM bij start (of
				 * bij 'trip wis') */
	float grid_kwh;		/* laatste bekende stand van de on-grid PZEM */
	bool start_off_init;
	float start_off;	/* kWh, idem voor de off-grid PZEM */
	float off_kwh;

	struct pzem_values ongrid;	/* PZEM adres 1, was "FF" */
	struct pzem_values offgrid;	/* PZEM adres 2 */

	/* DC-kant, CS5460A's */
	bool gen_ok, cap_ok;
	float gen_v, gen_i, gen_p;	/* na de bruggelijkrichter */
	float cap_v, cap_i, cap_p;	/* bij de condensator */
	double gen_wh, cap_wh;		/* energie sinds de start, uit P x t */
	bool vdiff_bad;			/* gen en cap verschillen te veel */
	float cap_farad;		/* geschatte capaciteit, NAN = onbekend */
	float cap_e_wh;			/* energie t.o.v. CAP_ZERO_V, NAN = onbekend */
	float p_gen, p_stored, p_used;	/* W: opgewekt, naar de condensator
					 * (negatief = ontladen), verbruikt */

	uint8_t pot;		/* TPL0501 code 0..255 */
};

extern struct state st;
