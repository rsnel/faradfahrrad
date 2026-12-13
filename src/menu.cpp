/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Rik Snel */
#include <Arduino.h>
#include "config.h"
#include "log.h"
#include "state.h"
#include "mode.h"
#include "touch.h"
#include "display.h"
#include "menu.h"

#define MENU_TIMEOUT_MS	15000
#define POLL_MS		25
#define REPEAT_DELAY_MS	500	/* -/+ ingedrukt houden: eerst wachten, */
#define REPEAT_MS	150	/* dan zo vaak herhalen */
#define SWIPE_MIN	30	/* eenheden verticaal voor een veeg */

const struct menu_rect menu_rect[MB_N] = {
	{ 0, 42, 40, 64 }, { 44, 42, 84, 64 }, { 88, 42, 127, 64 },
	{ 0, 94, 34, 124 }, { 93, 94, 127, 124 },
	{ 0, 182, 34, 212 }, { 93, 182, 127, 212 },
};

static void (*bright)(uint8_t);
static bool open_, down;
static int pressed = -1;
static uint32_t t_poll, t_touch, t_repeat;
static float sx, sy, ex, ey;		/* begin en eind van een aanraking */
static bool s_ok;			/* begin lag op het scherm */

void menu_begin(void (*brightness)(uint8_t))
{
	bright = brightness;
}

bool menu_is_open()
{
	return open_;
}

int menu_pressed()
{
	return pressed;
}

void menu_toggle()
{
	open_ = !open_;
	t_touch = millis();
	pressed = -1;
	logf("menu %s\n", open_ ? "open" : "dicht");
}

static void cmd(const char *fmt, float v)
{
	char c[32];

	snprintf(c, sizeof(c), fmt, v);
	mode_cmd(c);
}

/* knop b indrukken (ook bij herhalen) */
static void action(int b)
{
	float v;

	switch (b) {
	case MB_FREE:
		if (mode_get() != MODE_FREE) mode_cmd("modus vrij");
		break;
	case MB_CV:
	case MB_CL:
		if (!mode_table_ok()) break;	/* grijs */
		if (mode_get() != (b == MB_CV ? MODE_CV : MODE_CL))
			mode_cmd(b == MB_CV ? "modus cv" : "modus last");
		break;
	case MB_SET_DN:
	case MB_SET_UP:
		if (mode_get() == MODE_CV) {
			v = mode_cv_setpoint() + (b == MB_SET_UP ? .5f : -.5f);
			if (v < CAP_ZERO_V + 1) v = CAP_ZERO_V + 1;
			if (v > CAP_FULL_V - .5f) v = CAP_FULL_V - .5f;
			if (v != mode_cv_setpoint()) cmd("modus cv %.1f", v);
		} else if (mode_get() == MODE_CL) {
			v = mode_cl_setpoint() + (b == MB_SET_UP ? 10 : -10);
			if (v < 0) v = 0;
			if (v > CL_MAX_W) v = CL_MAX_W;
			if (v != mode_cl_setpoint()) cmd("modus last %.0f", v);
		}
		break;
	case MB_BR_DN:
	case MB_BR_UP: {
		int l = st.brightness + (b == MB_BR_UP ? 16 : -16);

		if (l < 0) l = 0;
		if (l > 255) l = 255;
		/* helemaal donker kan alleen via console of HA */
		if (l < 16) l = 16;
		if (l != st.brightness && bright) bright(l);
		break;
	}
	}
}

static int hit(float x, float y)
{
	int b;

	for (b = 0; b < MB_N; b++)
		if (x >= menu_rect[b].x0 && x <= menu_rect[b].x1 &&
				y >= menu_rect[b].y0 && y <= menu_rect[b].y1)
			return b;
	return -1;
}

bool menu_poll()
{
	uint32_t now = millis();
	int16_t rx = 0, ry = 0;
	bool d, redraw = false;
	float x, y;

	if (now - t_poll < POLL_MS) return false;
	t_poll = now;
	if (open_ && now - t_touch > MENU_TIMEOUT_MS) {
		menu_toggle();
		return true;
	}
	if (!touch_present()) {
		/* toch proberen: een slapende chip wordt wakker bij aanraken */
		touch_read(&rx, &ry);
		return false;
	}
	d = touch_read(&rx, &ry);
	if (d) t_touch = now;
	if (d && display_touch_units(rx, ry, &x, &y)) {
		if (!down) {
			sx = x;
			sy = y;
			s_ok = true;
		}
		ex = x;
		ey = y;
	} else if (d && !down) {
		s_ok = false;
	}
	/* gewoon scherm: verticaal vegen = één stap omhoog/omlaag */
	if (!d && down && !open_ && s_ok) {
		float dx = ex - sx, dy = ey - sy;

		if (fabsf(dy) >= SWIPE_MIN && fabsf(dy) > 2*fabsf(dx)) {
			mode_step(dy < 0 ? +1 : -1);	/* omhoog = meer */
			redraw = true;
		}
		s_ok = false;
	}
	if (d && !down) {
		/* nieuwe aanraking */
		if (display_touch_button(rx, ry)) {
			menu_toggle();
			redraw = true;
		} else if (open_ && display_touch_units(rx, ry, &x, &y)) {
			pressed = hit(x, y);
			if (pressed >= 0) {
				action(pressed);
				t_repeat = now + REPEAT_DELAY_MS;
				redraw = true;
			}
		}
	} else if (d && pressed >= MB_SET_DN && (int32_t)(now - t_repeat) >= 0) {
		action(pressed);	/* -/+ ingedrukt gehouden */
		t_repeat = now + REPEAT_MS;
		redraw = true;
	} else if (!d && down && pressed >= 0) {
		pressed = -1;
		redraw = true;
	}
	down = d;
	return redraw;
}
