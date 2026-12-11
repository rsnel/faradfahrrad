/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Rik Snel */
#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include "config.h"
#include "state.h"
#include "display.h"

#ifdef BOARD_LCD
/* gewone T-Display-S3: ST7789 170x320 via 8-bit parallel, pinnen van LilyGO */
class LGFX_LCD : public lgfx::LGFX_Device {
	lgfx::Panel_ST7789 panel;
	lgfx::Bus_Parallel8 bus;
public:
	LGFX_LCD()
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

static LGFX_LCD lcd;
static const int DW = 170, DH = 320;	/* staand */

/* indeling: lettertypes, regelafstand, kop; regels max 15 tekens */
#define FONT_TITLE	fonts::FreeSansBold9pt7b
#define FONT_LINE	fonts::FreeMonoBold9pt7b
static const int DY = 23, Y0 = 34;
static const int BAR_Y = 24, BAR_H = 6;
static const int ICON = 2;		/* schaal accu- en wifi-icoon */
#else
/* T-Display-S3 AMOLED Touch: RM67162 via QSPI, pinnen volgens LilyGO.
 * Bewust NIET LovyanGFX' lgfx_user/Lilygo_T_Display_S3_AMOLED.hpp: die
 * maakt GPIO9 hoog, maar dat is de TE-uitgang van het display.
 * Display-voeding is GPIO38 (PIN_DISP_EN), zie display_begin(). */
class LGFX_AMOLED : public lgfx::LGFX_Device {
	lgfx::Panel_RM67162 panel;
	lgfx::Bus_SPI bus;
public:
	LGFX_AMOLED()
	{
		{
			auto cfg = bus.config();
			cfg.spi_host = SPI2_HOST;	/* de modules zitten op SPI3 (HSPI) */
			cfg.spi_mode = 0;
			cfg.freq_write = 75000000;
			cfg.freq_read = 20000000;
			cfg.pin_sclk = 47;
			cfg.pin_io0 = 18;
			cfg.pin_io1 = 7;
			cfg.pin_io2 = 48;
			cfg.pin_io3 = 5;
			cfg.dma_channel = SPI_DMA_CH_AUTO;
			bus.config(cfg);
			panel.setBus(&bus);
		}
		{
			auto cfg = panel.config();
			cfg.pin_cs = 6;
			cfg.pin_rst = 17;
			cfg.pin_busy = -1;
			cfg.panel_width = 240;
			cfg.panel_height = 536;
			cfg.readable = false;
			cfg.bus_shared = false;
			panel.config(cfg);
		}
		setPanel(&panel);
	}
};

static LGFX_AMOLED lcd;
static const int DW = 240, DH = 536;	/* staand */

#define FONT_TITLE	fonts::FreeSansBold12pt7b
#define FONT_LINE	fonts::FreeMonoBold12pt7b
static const int DY = 38, Y0 = 50;
static const int BAR_Y = 34, BAR_H = 9;
static const int ICON = 3;
#endif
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
	if (isnan(v) || v < lo) return 0;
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
#ifdef BOARD_LCD
	/* LCD-voeding (nodig bij voeding via de 5V-pin) en backlight aan */
	pinMode(PIN_LCD_POWER, OUTPUT);
	digitalWrite(PIN_LCD_POWER, HIGH);
#endif
	/* AMOLED: display-voeding; LCD: backlight */
	pinMode(PIN_DISP_EN, OUTPUT);
	digitalWrite(PIN_DISP_EN, HIGH);
	delay(20);

	if (!lcd.init()) Serial.println("display: init mislukt");
	/* staand; 2 = omgekeerd, USB-C boven zoals in de breadboard-tekening */
	lcd.setRotation(DISP_ROTATION);
#ifndef BOARD_LCD
	lcd.setBrightness(160);		/* AMOLED: helderheid via commando 0x51 */
#endif
	Serial.printf("display: %dx%d\n", lcd.width(), lcd.height());

	/* kleurentest direct op het scherm (zonder sprite) */
	lcd.fillScreen(TFT_RED);
	delay(400);
	lcd.fillScreen(TFT_GREEN);
	delay(400);
	lcd.fillScreen(TFT_BLUE);
	delay(400);
	lcd.fillScreen(TFT_BLACK);
	Serial.println("display: kleurentest klaar");

	/* 16 bit in PSRAM (AMOLED 257 kB, LCD 109 kB); anders 8 bit intern */
	canvas.setPsram(true);
	canvas.setColorDepth(16);
	if (!canvas.createSprite(DW, DH)) {
		canvas.setPsram(false);
		canvas.setColorDepth(8);
		if (!canvas.createSprite(DW, DH))
			Serial.println("display: geen geheugen voor de sprite");
	}

#if USE_OLED
	oled.init();
	oled_canvas.setColorDepth(1);
	oled_canvas.createSprite(128, 64);
#endif
}

static void draw_wifi(int x, int y)
{
	int bars, i;

	/* afmetingen in stappen van ICON pixels: AMOLED 3, LCD 2 */
	const int u = ICON;

	if (!st.wifi_ok) {
		canvas.drawLine(x, y, x + 10*u, y + 8*u, TFT_RED);
		canvas.drawLine(x, y + 8*u, x + 10*u, y, TFT_RED);
		return;
	}
	if (st.wifi_rssi > -67) bars = 4;
	else if (st.wifi_rssi > -70) bars = 3;
	else if (st.wifi_rssi > -80) bars = 2;
	else bars = 1;
	for (i = 0; i < 4; i++) {
		int h = 2*u + 2*u*i;
		if (i < bars)
			canvas.fillRect(x + 8*u/3*i, y + 8*u - h, 2*u, h, TFT_WHITE);
		else
			canvas.drawRect(x + 8*u/3*i, y + 8*u - h, 2*u, h, TFT_DARKGREY);
	}
	if (!st.mqtt_ok) canvas.fillCircle(x - 3*u, y + 6*u, u + 1, TFT_ORANGE);
}

static void draw_battery(int x, int y, float p)
{
	const int u = ICON, w = 50*u/3, h = 8*u;

	canvas.drawRect(x, y, w, h, TFT_WHITE);
	canvas.fillRect(x + w, y + 2*u, 4*u/3, 4*u, TFT_WHITE);
	canvas.fillRect(x + u, y + u, (int)((w - 2*u)*p/100), h - 2*u,
			p > 20 ? TFT_GREEN : TFT_RED);
}

void display_update()
{
	char a[16], b[16], line[48];
	float p5 = perc(st.sysv, 6, 29), p21 = perc(st.sysv, 21, 29);
	int minutes = (st.seconds/60)%100, secs = st.seconds%60;
	float trip = NAN, tot = NAN;
	const int dy = DY;
	int y = Y0;

	if (st.start_energy_init) {
		trip = (st.ongrid.energy - st.start_energy)*1000;
		tot = st.ongrid.energy*1000 + TOTAL_OFFSET_WH;
	}

	canvas.fillScreen(TFT_BLACK);

	/* kop */
	canvas.setTextDatum(textdatum_t::top_left);
	canvas.setFont(&FONT_TITLE);
	canvas.setTextColor(TFT_YELLOW, TFT_BLACK);
	canvas.drawString("Fa(hr)rad", 2, 2);
	draw_battery(DW - 37*ICON, 2*ICON, p5);
	draw_wifi(DW - 13*ICON, 2*ICON);

	/* laadbalk 21..29 V, zoals de lijn onder de kop */
	canvas.drawRect(0, BAR_Y, DW, BAR_H, TFT_DARKGREY);
	if (p21 > 0) canvas.fillRect(1, BAR_Y + 1, (int)((DW - 2)*p21/100),
			BAR_H - 2, TFT_GREEN);

	/* één kolom, regels van hoogstens 15 tekens */
	canvas.setFont(&FONT_LINE);
	canvas.setTextColor(TFT_WHITE, TFT_BLACK);
	snprintf(line, sizeof(line), "U  %sV", fmt(a, 5, 1, st.sysv));
	canvas.drawString(line, 2, y);
	y += dy;
	snprintf(line, sizeof(line), "n  %srpm", fmt(a, 4, 0, st.rpm));
	canvas.drawString(line, 2, y);
	y += dy;

	canvas.setTextColor(st.timer_active ? TFT_WHITE : TFT_DARKGREY, TFT_BLACK);
	snprintf(line, sizeof(line), "t %2d:%02d %s", minutes, secs,
			st.relay_on ? "[R]" : "");
	canvas.drawString(line, 2, y);
	y += dy;
	canvas.setTextColor(TFT_WHITE, TFT_BLACK);
	snprintf(line, sizeof(line), "pot %3u %3.0fk", st.pot,
			st.pot*POT_OHMS/256/1000);
	canvas.drawString(line, 2, y);
	y += dy;

	canvas.setTextColor(TFT_CYAN, TFT_BLACK);
	snprintf(line, sizeof(line), "on  %sW", fmt(a, 4, 0, st.ongrid.power));
	canvas.drawString(line, 2, y);
	y += dy;
	snprintf(line, sizeof(line), "off %sW", fmt(a, 4, 0, st.offgrid.power));
	canvas.drawString(line, 2, y);
	y += dy;

	canvas.setTextColor(TFT_ORANGE, TFT_BLACK);
	snprintf(line, sizeof(line), "gen %sV", fmt(a, 5, 1, st.gen_v));
	canvas.drawString(line, 2, y);
	y += dy;
	snprintf(line, sizeof(line), "  %sA %sW",
			fmt(a, 6, 2, st.gen_i), fmt(b, 4, 0, st.gen_p));
	canvas.drawString(line, 2, y);
	y += dy;
	snprintf(line, sizeof(line), "cap %sV", fmt(a, 5, 1, st.cap_v));
	canvas.drawString(line, 2, y);
	y += dy;
	snprintf(line, sizeof(line), "  %sA %sW",
			fmt(a, 6, 2, st.cap_i), fmt(b, 4, 0, st.cap_p));
	canvas.drawString(line, 2, y);
	y += dy;

	canvas.setTextColor(TFT_GREEN, TFT_BLACK);
	snprintf(line, sizeof(line), "trip %sWh", fmt(a, 5, 0, trip));
	canvas.drawString(line, 2, y);
	y += dy;
	snprintf(line, sizeof(line), "tot %sWh", fmt(a, 6, 0, tot));
	canvas.drawString(line, 2, y);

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
