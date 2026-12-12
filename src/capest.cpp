/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Rik Snel */
#include <Arduino.h>
#include "log.h"
#include "capest.h"

static double s1, sq, sv, sqq, sqv;	/* gewogen sommen */
static float i_prev = NAN, v_prev = NAN;
static float farad = NAN;
static int sign = 1;			/* -1 als de stroom andersom staat */

void capest_begin(float farad_init)
{
	farad = farad_init > 0 ? farad_init : NAN;
	s1 = sq = sv = sqq = sqv = 0;
	i_prev = v_prev = NAN;
	sign = 1;
}

float capest_farad()
{
	return farad;
}

int capest_samples()
{
	return (int)(s1 + .5);
}

void capest_update(float i, float v, float t)
{
	const double lambda = 1. - 1./CAPEST_MEMORY;
	double q, dv, det, a, b;

	if (isnan(i) || isnan(v)) {
		i_prev = v_prev = NAN;		/* gat: opnieuw beginnen */
		return;
	}
	if (isnan(i_prev)) {
		i_prev = i;
		v_prev = v;
		return;
	}
	q = sign*(i_prev + i)/2.*t;
	dv = v - v_prev;
	i_prev = i;
	v_prev = v;
	if (fabs(dv) < CAPEST_DV_MIN) return;	/* staat stil: geen informatie */

	s1 = lambda*s1 + 1;
	sq = lambda*sq + q;
	sv = lambda*sv + dv;
	sqq = lambda*sqq + q*q;
	sqv = lambda*sqv + q*dv;
	if (s1 < CAPEST_N_MIN) return;

	det = s1*sqq - sq*sq;
	if (det <= 1e-12*s1*s1) return;		/* geen spreiding in dQ */
	a = (s1*sqv - sq*sv)/det;		/* dV per coulomb = 1/C */
	b = (sv - a*sq)/s1;			/* lek in V per cyclus */
	if (a < 0) {
		/* lading en spanning lopen tegengesteld: stroom andersom */
		sign = -sign;
		sq = -sq;
		sqv = -sqv;
		logln("capest: stroom in de condensator staat andersom; teken "
				"omgedraaid");
		return;
	}
	if (a < 1e-6) return;			/* > 1 MF: onzin */
	farad = 1./a;
	(void)b;
}

void capest_get(struct capest_state *s)
{
	s->magic = CAPEST_MAGIC;
	s->sign = sign;
	s->farad = farad;
	s->s1 = s1;
	s->sq = sq;
	s->sv = sv;
	s->sqq = sqq;
	s->sqv = sqv;
}

bool capest_set(const struct capest_state *s)
{
	if (s->magic != CAPEST_MAGIC || (s->sign != 1 && s->sign != -1) ||
			isnan(s->s1) || s->s1 < 0)
		return false;
	sign = s->sign;
	farad = s->farad;
	s1 = s->s1;
	sq = s->sq;
	sv = s->sv;
	sqq = s->sqq;
	sqv = s->sqv;
	i_prev = v_prev = NAN;		/* de spanning kan intussen veranderd zijn */
	return true;
}
