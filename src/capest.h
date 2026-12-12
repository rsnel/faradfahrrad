/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Rik Snel */
#pragma once
/*
 * Capaciteit van de grote condensator schatten uit de lading die erin en
 * eruit gaat en de spanningsverandering die dat geeft: dV = dQ/C (+ een
 * vaste lekterm).  Per meetcyclus van de CS5460A:
 *
 *   dQ = (I(k-1) + I(k))/2 * T     gemiddelde stroom in de condensator
 *   dV = V(k) - V(k-1)             gemiddelde spanning per cyclus
 *
 * Lineaire regressie dV = a dQ + b met exponentieel vergeten (laatste
 * ~CAPEST_MEMORY cycli); C = 1/a.  Alleen cycli waarin de spanning echt
 * beweegt tellen mee.  Een negatieve a betekent dat de stroom andersom
 * gemeten wordt; dan wordt het teken omgedraaid, met een melding.
 */

#include <stdint.h>

#define CAPEST_MEMORY	600	/* cycli (~10 min) */
#define CAPEST_DV_MIN	0.03f	/* V per cyclus: kleiner telt niet mee */
#define CAPEST_N_MIN	30	/* zoveel bruikbare cycli voor een schatting */

void capest_begin(float farad_init);

/* volledige toestand, om in NVS te bewaren en na een herstart verder te
 * gaan in plaats van opnieuw te leren */
#define CAPEST_MAGIC	0x43415031	/* "CAP1" */
struct capest_state {
	uint32_t magic;
	int32_t sign;
	float farad;
	double s1, sq, sv, sqq, sqv;
};
void capest_get(struct capest_state *s);
bool capest_set(const struct capest_state *s);	/* false: ongeldig */
/* één meetcyclus: gemiddelde stroom IN de condensator (A), gemiddelde
 * spanning (V), cyclusduur (s) */
void capest_update(float i, float v, float t);
float capest_farad();		/* NAN zolang er geen schatting is */
int capest_samples();		/* bruikbare cycli (gewogen, afgerond) */
