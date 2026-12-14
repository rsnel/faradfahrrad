/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Rik Snel */
#include <Arduino.h>
#include <Wire.h>
#include <LovyanGFX.hpp>
#include "config.h"
#include "log.h"
#include "state.h"
#include "touch.h"
#include "oled.h"

/*
 * Tekenen in een 1-bit sprite van LovyanGFX (fonts), versturen met Wire:
 * de I2C-bus wordt gedeeld met de touchcontroller (touch.cpp), en twee
 * I2C-drivers op dezelfde pinnen gaat niet.  De SSD1306 krijgt het beeld
 * per pagina van 8 rijen, één byte per kolom (bit 0 = bovenste rij).
 */

#define W	128
#define H	64
#define CHUNK	16		/* databytes per I2C-overdracht */

static LGFX_Sprite cv;
static bool present;

static bool cmds(const uint8_t *c, int n)
{
	Wire.beginTransmission((uint8_t)OLED_ADDR);
	Wire.write(0x00);		/* Co = 0, D/C = 0: commando's */
	while (n--) Wire.write(*c++);
	return Wire.endTransmission() == 0;
}

void oled_begin()
{
	static const uint8_t init[] = {
		0xAE,			/* uit */
		0xD5, 0x80,		/* klok */
		0xA8, 0x3F,		/* 64 rijen */
		0xD3, 0x00,		/* geen offset */
		0x40,			/* startrij 0 */
		0x8D, 0x14,		/* laadpomp aan */
		0x20, 0x00,		/* horizontale adressering */
		0xA1, 0xC8,		/* niet gespiegeld (rotation 0, zoals ESPHome) */
		0xDA, 0x12,		/* COM-pinnen */
		0x81, 0xCF,		/* contrast */
		0xD9, 0xF1,		/* precharge */
		0xDB, 0x40,		/* VCOMH */
		0xA4, 0xA6,		/* beeld uit RAM, niet geïnverteerd */
		0xAF,			/* aan */
	};

	i2c_bus_begin();
	Wire.beginTransmission((uint8_t)OLED_ADDR);
	if (Wire.endTransmission() != 0) {
		logf("oled: no display on I2C 0x%02x\n", OLED_ADDR);
		return;
	}
	if (!cmds(init, sizeof(init))) {
		logln("oled: init failed");
		return;
	}
	cv.setColorDepth(1);
	if (!cv.createSprite(W, H)) {
		logln("oled: no memory for the sprite");
		return;
	}
	present = true;
	logf("oled: SSD1306 on I2C 0x%02x\n", OLED_ADDR);
	oled_update();
}

bool oled_present()
{
	return present;
}

/* sprite (rij per rij) naar de SSD1306 (pagina's van 8 rijen) */
static void push()
{
	static const uint8_t win[] = { 0x21, 0, W - 1, 0x22, 0, H/8 - 1 };
	uint8_t buf[CHUNK];
	int page, x, i, n = 0;

	if (!cmds(win, sizeof(win))) return;
	for (page = 0; page < H/8; page++)
		for (x = 0; x < W; x++) {
			uint8_t b = 0;

			for (i = 0; i < 8; i++)
				if (cv.readPixelValue(x, page*8 + i)) b |= 1 << i;
			buf[n++] = b;
			if (n == CHUNK) {
				Wire.beginTransmission((uint8_t)OLED_ADDR);
				Wire.write(0x40);	/* data */
				Wire.write(buf, n);
				if (Wire.endTransmission() != 0) return;
				n = 0;
			}
		}
}

/* kwadrant: titel klein linksboven, getal (hoogstens 3 cijfers, met een
 * eventueel minteken) zo groot als past, rechts uitgelijnd */
static void quad(int x, int y, const char *title, float v)
{
	char s[8];

	if (isnan(v)) snprintf(s, sizeof(s), "---");
	else {
		if (v > 999) v = 999;
		if (v < -999) v = -999;
		snprintf(s, sizeof(s), "%.0f", v);
		if (!strcmp(s, "-0")) snprintf(s, sizeof(s), "0");
	}
	cv.setFont(&fonts::Font0);			/* 6x8 */
	cv.setTextDatum(textdatum_t::top_left);
	cv.drawString(title, x + 1, y);
	/* FreeSansBold12pt: cijfers 17 px hoog, 13 px breed; "-999" is
	 * 47 px.  Onder de titel (8 px) is 16..17 px over: past net. */
	cv.setFont(&fonts::FreeSansBold12pt7b);
	cv.setTextDatum(textdatum_t::baseline_right);
	cv.drawString(s, x + 63, y + 24);
}

void oled_update()
{
	static const char *title = "Power brief (W)";
	float ac = NAN;

	if (!present) return;
	cv.fillScreen(0);
	cv.setTextColor(1, 0);

	/* geel deel (rij 0-15): de grootste letter die past */
	cv.setTextDatum(textdatum_t::middle_center);
	cv.setFont(&fonts::Font2);			/* 16 px hoog */
	if (cv.textWidth(title) > W) cv.setFont(&fonts::Font0);
	cv.drawString(title, W/2, 8);

	/* blauw deel (rij 16-63): vier kwadranten van 64x24 */
	if (st.ongrid.valid || st.offgrid.valid)
		ac = (st.ongrid.valid ? st.ongrid.power : 0) +
			(st.offgrid.valid ? st.offgrid.power : 0);
	quad(0, 16, "generated", st.p_gen);
	quad(64, 16, "stored", st.p_stored);
	quad(0, 40, "used", st.p_used);
	quad(64, 40, "AC out", ac);
	push();
}
