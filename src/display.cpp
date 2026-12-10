/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Rik Snel */
#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include "config.h"
#include "state.h"
#include "display.h"

/* ST7789 170x320 via 8-bit parallel bus, pinnen van LilyGO */
class LGFX_TDisplayS3 : public lgfx::LGFX_Device {
	lgfx::Panel_ST7789 panel;
	lgfx::Bus_Parallel8 bus;
public:
	LGFX_TDisplayS3()
	{
		{
			auto cfg = bus.config();
			cfg.freq_write = 20000000;
			cfg.pin_wr = 8;
			cfg.pin_rd = 9;
			cfg.pin_rs = 7;		/* D/C */
			cfg.pin_d0 = 39;
			cfg.pin_d1 = 40;
			cfg.pin_d2 = 41;
			cfg.pin_d3 = 42;
			cfg.pin_d4 = 45;
			cfg.pin_d5 = 46;
			cfg.pin_d6 = 47;
			cfg.pin_d7 = 48;
			bus.config(cfg);
			panel.setBus(&bus);
		}
		{
			auto cfg = panel.config();
			cfg.pin_cs = 6;
			cfg.pin_rst = 5;
			cfg.pin_busy = -1;
			cfg.panel_width = 170;
			cfg.panel_height = 320;
			cfg.offset_x = 35;
			cfg.offset_y = 0;
			cfg.offset_rotation = 0;
			cfg.readable = false;
			cfg.invert = true;
			cfg.rgb_order = false;
			cfg.dlen_16bit = false;
			cfg.bus_shared = false;
			panel.config(cfg);
		}
		setPanel(&panel);
	}
};

static LGFX_TDisplayS3 lcd;
static LGFX_Sprite canvas(&lcd);

#if USE_OLED
class LGFX_OLED : public lgfx::LGFX_Device {
	lgfx::Panel_SSD1306 panel;
	lgfx::Bus_I2C bus;
public:
	LGFX_OLED()
	{
		{
			auto cfg = bus.config();
			cfg.i2c_port = 0;
			cfg.freq_write = 400000;
			cfg.freq_read = 400000;
			cfg.pin_sda = PIN_OLED_SDA;
			cfg.pin_scl = PIN_OLED_SCL;
			cfg.i2c_addr = 0x3C;
			bus.config(cfg);
			panel.setBus(&bus);
		}
		{
			auto cfg = panel.config();
			cfg.pin_rst = -1;
			cfg.panel_width = 128;
			cfg.panel_height = 64;
			cfg.memory_width = 128;
			cfg.memory_height = 64;
			panel.config(cfg);
		}
		setPanel(&panel);
	}
};

static LGFX_OLED oled;
static LGFX_Sprite oled_canvas(&oled);
#endif

/* zelfde curves als de oude lambda */
static float perc(float v, float lo, float hi)
{
	if (v < lo) return 0;
	if (v > hi) return 100;
	return (v*v - lo*lo)/(hi*hi - lo*lo)*100;
}

/* "%*.*f" of streepjes bij NAN */
static const char *fmt(char *buf, int width, int prec, float v)
{
	if (isnan(v)) snprintf(buf, 16, "%*s", width, "---");
	else snprintf(buf, 16, "%*.*f", width, prec, v);
	return buf;
}

void display_begin()
{
	/* LCD-voeding; nodig bij voeden via accu/5V-pin */
	pinMode(PIN_LCD_POWER, OUTPUT);
	digitalWrite(PIN_LCD_POWER, HIGH);

	lcd.init();
	lcd.setRotation(1);		/* liggend, 320x170 */

	/* Achtergrondverlichting: GPIO38 is de EN van een AW9364-LED-driver.
	 * Die regelt de helderheid met telpulsen; PWM laat hem steeds een
	 * stap zakken en eventueel uitgaan.  Daarom gewoon hoog: volle sterkte. */
	pinMode(PIN_LCD_BL, OUTPUT);
	digitalWrite(PIN_LCD_BL, HIGH);
	lcd.fillScreen(TFT_BLACK);

	canvas.setColorDepth(8);	/* 54 kB, past in intern RAM */
	canvas.createSprite(320, 170);

#if USE_OLED
	oled.init();
	oled_canvas.setColorDepth(1);
	oled_canvas.createSprite(128, 64);
#endif
}

static void draw_wifi(int x, int y)
{
	int bars, i;

	if (!st.wifi_ok) {
		canvas.drawLine(x, y, x + 18, y + 16, TFT_RED);
		canvas.drawLine(x, y + 16, x + 18, y, TFT_RED);
		return;
	}
	if (st.wifi_rssi > -67) bars = 4;
	else if (st.wifi_rssi > -70) bars = 3;
	else if (st.wifi_rssi > -80) bars = 2;
	else bars = 1;
	for (i = 0; i < 4; i++) {
		int h = 4 + 4*i;
		if (i < bars)
			canvas.fillRect(x + 5*i, y + 16 - h, 4, h, TFT_WHITE);
		else
			canvas.drawRect(x + 5*i, y + 16 - h, 4, h, TFT_DARKGREY);
	}
	if (!st.mqtt_ok) canvas.fillCircle(x - 6, y + 12, 3, TFT_ORANGE);
}

static void draw_battery(int x, int y, float p)
{
	canvas.drawRect(x, y, 34, 16, TFT_WHITE);
	canvas.fillRect(x + 34, y + 4, 3, 8, TFT_WHITE);
	canvas.fillRect(x + 2, y + 2, (int)(30*p/100), 12,
			p > 20 ? TFT_GREEN : TFT_RED);
}

void display_update()
{
	char a[16], b[16], c[16], line[48];
	float p5 = perc(st.sysv, 6, 29), p21 = perc(st.sysv, 21, 29);
	int minutes = (st.seconds/60)%100, secs = st.seconds%60;
	float trip = NAN, tot = NAN;
	const int x2 = 166, dy = 22;
	int y = 38;

	if (st.start_energy_init) {
		trip = (st.ongrid.energy - st.start_energy)*1000;
		tot = st.ongrid.energy*1000 + TOTAL_OFFSET_WH;
	}

	canvas.fillScreen(TFT_BLACK);

	/* kop */
	canvas.setTextDatum(textdatum_t::top_left);
	canvas.setFont(&fonts::FreeSansBold12pt7b);
	canvas.setTextColor(TFT_YELLOW, TFT_BLACK);
	canvas.drawString("Fa(hr)rad", 4, 2);
	draw_battery(250, 4, p5);
	draw_wifi(296, 4);

	/* laadbalk 21..29 V, zoals de lijn onder de kop */
	canvas.drawRect(0, 27, 320, 7, TFT_DARKGREY);
	if (p21 > 0) canvas.fillRect(1, 28, (int)(318*p21/100), 5, TFT_GREEN);

	canvas.setFont(&fonts::FreeMonoBold9pt7b);
	canvas.setTextColor(TFT_WHITE, TFT_BLACK);

	snprintf(line, sizeof(line), "U %sV", fmt(a, 5, 1, st.sysv));
	canvas.drawString(line, 4, y);
	snprintf(line, sizeof(line), "n %srpm", fmt(a, 4, 0, st.rpm));
	canvas.drawString(line, x2, y);
	y += dy;

	canvas.setTextColor(st.timer_active ? TFT_WHITE : TFT_DARKGREY, TFT_BLACK);
	snprintf(line, sizeof(line), "t %2d:%02d %s", minutes, secs,
			st.relay_on ? "[R]" : "");
	canvas.drawString(line, 4, y);
	canvas.setTextColor(TFT_WHITE, TFT_BLACK);
	snprintf(line, sizeof(line), "pot %3u %3.0fk", st.pot,
			st.pot*POT_OHMS/256/1000);
	canvas.drawString(line, x2, y);
	y += dy;

	canvas.setTextColor(TFT_CYAN, TFT_BLACK);
	snprintf(line, sizeof(line), "AC on %sW", fmt(a, 4, 0, st.ongrid.power));
	canvas.drawString(line, 4, y);
	snprintf(line, sizeof(line), "off %sW", fmt(a, 4, 0, st.offgrid.power));
	canvas.drawString(line, x2, y);
	y += dy;

	canvas.setTextColor(TFT_ORANGE, TFT_BLACK);
	snprintf(line, sizeof(line), "gen %sV %sA %sW",
			fmt(a, 5, 1, st.gen_v), fmt(b, 6, 2, st.gen_i),
			fmt(c, 4, 0, st.gen_p));
	canvas.drawString(line, 4, y);
	y += dy;
	snprintf(line, sizeof(line), "cap %sV %sA %sW",
			fmt(a, 5, 1, st.cap_v), fmt(b, 6, 2, st.cap_i),
			fmt(c, 4, 0, st.cap_p));
	canvas.drawString(line, 4, y);
	y += dy;

	canvas.setTextColor(TFT_GREEN, TFT_BLACK);
	snprintf(line, sizeof(line), "trip %sWh  tot %sWh",
			fmt(a, 5, 0, trip), fmt(b, 6, 0, tot));
	canvas.drawString(line, 4, y);

	canvas.pushSprite(0, 0);

#if USE_OLED
	oled_canvas.fillScreen(0);
	oled_canvas.setFont(&fonts::Font0);
	oled_canvas.setTextColor(1, 0);
	oled_canvas.setTextDatum(textdatum_t::top_left);
	oled_canvas.drawString("Fa(hr)rad", 0, 0);
	snprintf(line, sizeof(line), "%sV %srpm", fmt(a, 5, 1, st.sysv),
			fmt(b, 4, 0, st.rpm));
	oled_canvas.drawString(line, 0, 12);
	snprintf(line, sizeof(line), "%2d:%02d   %sW", minutes, secs,
			fmt(a, 4, 0, st.ongrid.power));
	oled_canvas.drawString(line, 0, 24);
	snprintf(line, sizeof(line), "trip %sWh", fmt(a, 6, 0, trip));
	oled_canvas.drawString(line, 0, 40);
	snprintf(line, sizeof(line), "tot  %sWh", fmt(a, 6, 0, tot));
	oled_canvas.drawString(line, 0, 52);
	oled_canvas.pushSprite(0, 0);
#endif
}
