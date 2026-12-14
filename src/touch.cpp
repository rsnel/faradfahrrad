/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Rik Snel */
#include <Arduino.h>
#include <Wire.h>
#include "config.h"
#include "log.h"
#include "debug.h"
#include "touch.h"

#define CST816_ADDR	0x15
#define REG_GESTURE	0x01	/* daarna aantal vingers, XH, XL, YH, YL */
#define REG_CHIPID	0xA7	/* B4 = CST816S, B5 = CST816T, B6 = CST816D */
#define REG_FWVER	0xA9
#define REG_DISAUTOSLEEP 0xFE	/* 1 = niet vanzelf slapen */

static bool wire_up, present;

void i2c_bus_begin()
{
	if (wire_up) return;
	Wire.begin(PIN_OLED_SDA, PIN_OLED_SCL, 400000);
	wire_up = true;
}

static bool reg_read(uint8_t reg, uint8_t *buf, uint8_t n)
{
	uint8_t i;

	Wire.beginTransmission(CST816_ADDR);
	Wire.write(reg);
	if (Wire.endTransmission(false) != 0) return false;
	if (Wire.requestFrom((uint8_t)CST816_ADDR, n) != n) return false;
	for (i = 0; i < n; i++) buf[i] = Wire.read();
	return true;
}

static bool reg_write(uint8_t reg, uint8_t v)
{
	Wire.beginTransmission(CST816_ADDR);
	Wire.write(reg);
	Wire.write(v);
	return Wire.endTransmission() == 0;
}

void touch_begin()
{
#if HAS_TOUCH
	uint8_t id = 0, fw = 0;

	i2c_bus_begin();
	present = reg_read(REG_CHIPID, &id, 1);
	if (!present) {
		/* de chip slaapt soms al; een aanraking maakt hem wakker */
		logf("touch: no reply on I2C 0x%02x (SDA %d, SCL %d); "
				"'i2c' scans the bus\n", CST816_ADDR,
				PIN_OLED_SDA, PIN_OLED_SCL);
		return;
	}
	reg_read(REG_FWVER, &fw, 1);
	reg_write(REG_DISAUTOSLEEP, 1);
	logf("touch: CST816 chip-id %02x (%s), firmware %02x\n", id,
			id == 0xB4 ? "CST816S" : id == 0xB5 ? "CST816T" :
			id == 0xB6 ? "CST816D" : "unknown", fw);
#endif
}

bool touch_present()
{
	return present;
}

bool touch_read(int16_t *x, int16_t *y)
{
#if HAS_TOUCH
	static bool was;
	static int16_t lx, ly;
	uint8_t r[6];
	bool down;

	if (!reg_read(REG_GESTURE, r, 6)) {
		/* geen antwoord: niet aangeraakt (of de chip slaapt) */
		if (!present) return false;
		down = false;
	} else {
		if (!present) {
			present = true;
			reg_write(REG_DISAUTOSLEEP, 1);
			logln("touch: CST816 answers now");
		}
		down = (r[1] & 0x0F) != 0;
		*x = ((r[2] & 0x0F) << 8) | r[3];
		*y = ((r[4] & 0x0F) << 8) | r[5];
	}
	/* debug: bij aan/los, en tijdens het aanraken als hij 8 px of meer
	 * verschuift */
	if (DBG(DBG_TOUCH) && (down != was || (down &&
				(abs(*x - lx) >= 8 || abs(*y - ly) >= 8)))) {
		logf("touch: %s x %d y %d (raw)\n", down ? "down" : "up", *x, *y);
		lx = *x;
		ly = *y;
	}
	was = down;
	return down;
#else
	(void)x;
	(void)y;
	return false;
#endif
}

void touch_i2c_scan()
{
	int a, n = 0;

	i2c_bus_begin();
	logf("i2c (SDA %d, SCL %d):", PIN_OLED_SDA, PIN_OLED_SCL);
	for (a = 1; a < 0x78; a++) {
		Wire.beginTransmission(a);
		if (Wire.endTransmission() == 0) {
			logf(" 0x%02x", a);
			n++;
		}
	}
	logf(n ? "\n" : " nothing found\n");
}
