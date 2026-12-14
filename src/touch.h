/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Rik Snel */
#pragma once
/*
 * Touchcontroller (CST816 op I2C 0x15, SDA/SCL = PIN_OLED_SDA/SCL) van de
 * AMOLED met touchscreen.  Alleen pollen; coördinaten zoals de chip ze
 * geeft (ruw), de omrekening naar het scherm doet display.cpp.
 *
 * De 'knop' bovenaan het touchscreen geeft de chip als een aanraking
 * buiten het zichtbare deel; welke coördinaten precies, is per paneel
 * anders: zie TOUCH_BTN_* in config.h en 'debug touch'.
 */
#include <stdint.h>

/* de I2C-bus op PIN_OLED_SDA/SCL (Arduino Wire, 400 kHz), gedeeld door de
 * touchcontroller en het extra OLED-display (oled.cpp) */
void i2c_bus_begin();

void touch_begin();
bool touch_present();
/* lees de huidige stand; true = er wordt aangeraakt, x/y ruw */
bool touch_read(int16_t *x, int16_t *y);
void touch_i2c_scan();		/* console 'i2c' */
