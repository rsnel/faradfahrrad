/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Rik Snel */
#pragma once
#include <stdint.h>

void display_begin();
void display_brightness(uint8_t level);	/* 0..255 */
void display_splash(const char *msg);	/* opstartscherm met statusregel */
void display_update();	/* 1x per seconde, en na een aanraking */
/* touch: ruwe coördinaten van de chip naar display-eenheden (128 breed);
 * false = buiten het scherm */
bool display_touch_units(int16_t rx, int16_t ry, float *x, float *y);
bool display_touch_button(int16_t rx, int16_t ry);	/* knop bovenaan */
