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

	int seconds;		/* trip-timer: loopt zolang het relais aan staat */
	bool timer_active;	/* eens >= 28.7 V geweest: relaisregeling aan */
	bool relay_on;

	/* energietellers per omvormer, uit de meterstand van zijn PZEM (die
	 * telt zelf door, ook over een herstart van de ESP heen) */
	struct grid_meter {
		bool init;	/* al een meterstand gezien */
		int64_t wh;	/* laatste bekende meterstand, hele Wh */
		int64_t trip0;	/* stand bij de start of 'trip wis'; niet bewaard */
		int64_t tot0;	/* stand bij 'tot wis'/'tot zet'; in NVS */
	} on, off;

	struct pzem_values ongrid;	/* PZEM adres 1, was "FF" */
	struct pzem_values offgrid;	/* PZEM adres 2 */

	/* DC-kant, CS5460A's */
	bool gen_ok, cap_ok;
	float gen_v, gen_i, gen_p;	/* na de bruggelijkrichter */
	float cap_v, cap_i, cap_p;	/* bij de condensator */
	double gen_wh, cap_wh;		/* energie sinds de start, uit P x t */
	bool vdiff_bad;			/* gen en cap verschillen te veel */
	bool gen_neg;			/* gen meet (meer dan ruis) negatieve
					 * stroom; gen_i/gen_p staan dan op 0 */
	float cap_farad;		/* geschatte capaciteit, NAN = onbekend */
	float cap_e_wh;			/* energie t.o.v. CAP_ZERO_V, NAN = onbekend */
	float p_gen, p_stored, p_used;	/* W: opgewekt, naar de condensator
					 * (negatief = ontladen), verbruikt */

	uint8_t pot;		/* TPL0501 code 0..255 */
	uint8_t brightness;	/* display 0..255 */
	float pot_rpar;		/* ohm parallel aan L-W, 0 = geen */

	/* dumplast, zie dump.h */
	bool dump_fw;		/* de firmware zet de dumplast aan */
	bool dump_hw;		/* de comparator grijpt zelf in */
	float dump_on_v, dump_off_v;
};

extern struct state st;
