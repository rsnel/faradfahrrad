/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Rik Snel */
#include <Arduino.h>
#include "log.h"
#include "state.h"
#include "config.h"
#include "scan.h"
#include "tpl0501.h"
#include "mode.h"

enum phase { IDLE, ZERO, SETTLE, MEASURE };

static void (*pot)(uint8_t);
static enum phase ph = IDLE;
static int code, last, step, zero_ms, settle_ms, meas_ms;
static uint32_t t_phase, t_sample;
static char status_line[24];

/* sommen over het meetvenster; NAN-waarden tellen niet mee */
static struct sum {
	double s;
	int n;
} p_on, v_on, gv, gi, gp, cv, ci, cp, rpm;

static void add(struct sum *a, float v)
{
	if (isnan(v)) return;
	a->s += v;
	a->n++;
}

static float avg(const struct sum *a)
{
	return a->n ? a->s/a->n : NAN;
}

void scan_begin(void (*set_pot)(uint8_t))
{
	pot = set_pot;
}

bool scan_active()
{
	return ph != IDLE;
}

const char *scan_status()
{
	if (ph == IDLE) return NULL;
	snprintf(status_line, sizeof(status_line), "scan %d/%d %s", code, last,
			ph == ZERO ? "0" : ph == SETTLE ? "wait" : "meas");
	return status_line;
}

static void phase(enum phase p)
{
	ph = p;
	t_phase = millis();
}

void scan_start(int from, int to, int s, int zero_s, int settle_s, int meas_s)
{
	if (from < 0) from = 0;
	if (to > 255) to = 255;
	if (s < 1) s = 1;
	if (from > to || zero_s < 0 || settle_s < 0 || meas_s < 1) {
		logln("scan: invalid parameters");
		return;
	}
	code = from;
	last = to;
	step = s;
	zero_ms = zero_s*1000;
	settle_ms = settle_s*1000;
	meas_ms = meas_s*1000;
	logf("scan: code %d to %d, step %d, %d s at 0, %d s wait, %d s "
			"measure; stops at %.0f W on-grid\n", from, to, s, zero_s,
			settle_s, meas_s, SCAN_PMAX);
	logln("scan,code,kohm,ongrid_W,ongrid_V,n,gen_V,gen_A,gen_W,"
			"cap_V,cap_A,cap_W,rpm");
	table_scan_clear();
	pot(0);
	phase(ZERO);
}

void scan_stop(const char *why)
{
	if (ph == IDLE) return;
	ph = IDLE;
	pot(0);
	logf("scan: stopped (%s), pot at 0; 'table take' turns it into "
			"the inverter table\n", why);
}

static void report()
{
	logf("scan,%d,%.1f,%.1f,%.1f,%d,%.2f,%.3f,%.1f,%.2f,%.3f,%.1f,%.0f\n",
			code, tpl0501_ohms(code, st.pot_rpar)/1000, avg(&p_on),
			avg(&v_on),
			p_on.n, avg(&gv), avg(&gi), avg(&gp), avg(&cv), avg(&ci),
			avg(&cp), avg(&rpm));
	table_scan_add(code, avg(&p_on));
}

void scan_poll()
{
	uint32_t now = millis();

	switch (ph) {
	case IDLE:
		return;
	case ZERO:
		if (now - t_phase < (uint32_t)zero_ms) return;
		pot(code);
		phase(SETTLE);
		return;
	case SETTLE:
		if (now - t_phase < (uint32_t)settle_ms) return;
		memset(&p_on, 0, sizeof(p_on));
		v_on = gv = gi = gp = cv = ci = cp = rpm = p_on;
		t_sample = now - 1000;		/* meteen een eerste monster */
		phase(MEASURE);
		return;
	case MEASURE:
		if (now - t_sample >= 1000) {
			t_sample += 1000;
			if (st.ongrid.valid) {
				add(&p_on, st.ongrid.power);
				add(&v_on, st.ongrid.voltage);
			}
			add(&gv, st.gen_v);
			add(&gi, st.gen_i);
			add(&gp, st.gen_p);
			add(&cv, st.cap_v);
			add(&ci, st.cap_i);
			add(&cp, st.cap_p);
			add(&rpm, st.rpm);
		}
		if (now - t_phase < (uint32_t)meas_ms) return;
		report();
		if (avg(&p_on) >= SCAN_PMAX) {
			scan_stop("on-grid power reached");
			return;
		}
		if (code + step > last) {
			scan_stop("last code");
			return;
		}
		code += step;
		pot(0);
		phase(ZERO);
		return;
	}
}
