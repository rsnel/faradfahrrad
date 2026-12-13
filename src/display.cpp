/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Rik Snel */
#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include "log.h"
#include "config.h"
#include "state.h"
#include "display.h"
#include "font_mdi.h"
#include "scan.h"
#include "mode.h"
#include "menu.h"
#include "tpl0501.h"
#if __has_include("font_courier.h")
#include "font_courier.h"		/* zelf maken, zie scripts/mkfont.py */
#define HAVE_COURIER 1
#endif

#ifdef BOARD_LCD
/* gewone T-Display-S3: ST7789 170x320 via 8-bit parallel, pinnen van LilyGO */
class LGFX_LCD : public lgfx::LGFX_Device {
	lgfx::Panel_ST7789 panel;
	lgfx::Bus_Parallel8 bus;
	lgfx::Light_PWM light;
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
		{
			/* backlight GPIO38 met PWM, voor setBrightness() */
			auto cfg = light.config();
			cfg.pin_bl = PIN_DISP_EN;
			cfg.invert = false;
			cfg.freq = 12000;
			cfg.pwm_channel = 7;
			light.config(cfg);
			panel.setLight(&light);
		}
		setPanel(&panel);
	}
};

static LGFX_LCD lcd;
static const int DW = 170, DH = 320;	/* staand */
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
#endif
static LGFX_Sprite canvas(&lcd);

/* De indeling is die van de oude 128x64 OLED (ESPHome), in dezelfde
 * coördinaten, geschaald naar de breedte van het display.  Daaronder
 * (vanaf y = 64) de meetwaarden die de OLED niet had. */
static const float S = DW/128.f;

#ifdef HAVE_COURIER
#define FONT		font_courier
#define FONT_SMALL	font_courier_small
#elif defined(BOARD_LCD)
#define FONT		fonts::FreeMonoBold9pt7b	/* zonder Courier New */
#define FONT_SMALL	fonts::FreeMono9pt7b
#else
#define FONT		fonts::FreeMonoBold12pt7b
#define FONT_SMALL	fonts::FreeMono9pt7b
#endif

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

	if (!lcd.init()) logln("display: init failed");
	/* staand; 2 = omgekeerd, USB-C boven zoals in de breadboard-tekening */
	lcd.setRotation(DISP_ROTATION);
	/* AMOLED: commando 0x51; LCD: PWM op de backlight */
	lcd.setBrightness(st.brightness);
	logf("display: %dx%d\n", lcd.width(), lcd.height());

	lcd.fillScreen(TFT_BLACK);

	/* 16 bit in PSRAM (AMOLED 257 kB, LCD 109 kB); anders 8 bit intern */
	canvas.setPsram(true);
	canvas.setColorDepth(16);
	if (!canvas.createSprite(DW, DH)) {
		canvas.setPsram(false);
		canvas.setColorDepth(8);
		if (!canvas.createSprite(DW, DH))
			logln("display: no memory for the sprite");
	}

#if USE_OLED
	oled.init();
	oled_canvas.setColorDepth(1);
	oled_canvas.createSprite(128, 64);
#endif
}

/* kleur en extra verschuiving (in pixels) voor put() en hline():
 * de kop (titelregel en laadbalk) geel, de rest lichtblauw en 4 px lager */
static uint16_t fg = TFT_WHITE;
static int yoff;
#define COL_HEAD	TFT_YELLOW
#define COL_REST	lgfx::color565(0x87, 0xCE, 0xFA)	/* lichtblauw */
#define YOFF_REST	4

/* tekst of pictogram op oude OLED-coördinaten */
static void put(const lgfx::IFont &f, textdatum_t d, float x, float y,
		const char *str)
{
	canvas.setFont(&f);
	canvas.setTextDatum(d);
	canvas.setTextColor(fg);
	canvas.drawString(str, (int)(x*S + .5f), (int)(y*S + .5f) + yoff);
}

static void hline(float x0, float x1, float y)
{
	canvas.drawFastHLine((int)(x0*S + .5f), (int)(y*S + .5f) + yoff,
			(int)((x1 - x0 + 1)*S + .5f), fg);
}

/* gevuld blok op OLED-coördinaten, randen inclusief (zoals it.line) */
static void block(float x0, float x1, float y0, float y1)
{
	int px0 = (int)(x0*S + .5f), py0 = (int)(y0*S + .5f) + yoff;
	int px1 = (int)((x1 + 1)*S + .5f), py1 = (int)((y1 + 1)*S + .5f) + yoff;

	canvas.fillRect(px0, py0, px1 - px0, py1 - py0, fg);
}

/* condensatorsymbool -||- (de MDI-font heeft er geen), even groot als een
 * pictogram uit font_mdi met de linkeronderkant op (x, y) */
static void cap_icon(float x, float y)
{
	block(x, x + 4, y - 6, y - 6);		/* aansluitdraden */
	block(x + 9, x + 13, y - 6, y - 6);
	block(x + 4, x + 5, y - 11, y - 1);	/* platen */
	block(x + 8, x + 9, y - 11, y - 1);
}

/* Wh met zoveel decimalen als in de kolom past (6 tekens incl. "Wh"):
 * 1.23Wh, 12.3Wh, 123Wh; met plus: altijd een teken (+1.2Wh, -12Wh) */
static const char *fmt_wh(char *buf, size_t n, double wh, bool plus = false)
{
	int d;

	if (isnan(wh)) {
		snprintf(buf, n, "?Wh");
		return buf;
	}
	for (d = 2; d > 0; d--) {
		snprintf(buf, n, plus ? "%+.*fWh" : "%.*fWh", d, wh);
		if (strlen(buf) <= 6) return buf;
	}
	snprintf(buf, n, plus ? "%+.0fWh" : "%.0fWh", wh);
	return buf;
}

/* getal in hoogstens 4 tekens, met zoveel decimalen als past */
static const char *fmt4(char *buf, size_t n, double v)
{
	int d;

	if (isnan(v)) {
		snprintf(buf, n, "----");
		return buf;
	}
	for (d = 2; d > 0; d--) {
		snprintf(buf, n, "%.*f", d, v);
		if (strlen(buf) <= 4) return buf;
	}
	snprintf(buf, n, "%.0f", v);
	return buf;
}

/* energie uit een PZEM-meterstand (hele Wh): tot 9999 als heel getal in Wh,
 * daarboven in kWh met zoveel decimalen als in 4 tekens past */
static const char *fmt_e(char *buf, size_t n, bool ok, int64_t wh,
		const char **unit)
{
	*unit = "Wh";
	if (!ok) snprintf(buf, n, "----");
	else if (wh > -1000 && wh < 10000) snprintf(buf, n, "%lld", (long long)wh);
	else {
		*unit = "kWh";
		return fmt4(buf, n, wh/1000.0);
	}
	return buf;
}

static const char *bat_icon(float p)
{
	static const char *ic[] = { IC_BAT_10, IC_BAT_20, IC_BAT_30, IC_BAT_40,
		IC_BAT_50, IC_BAT_60, IC_BAT_70, IC_BAT_80, IC_BAT_90 };

	if (p <= 0) return IC_BAT_0;
	if (p > 90) return IC_BAT_100;
	return ic[((int)ceilf(p/10)) - 1];
}

static const char *wifi_icon()
{
	if (!st.wifi_ok) return IC_WIFI_OFF;
	if (st.wifi_rssi > -67) return IC_WIFI_4;
	if (st.wifi_rssi > -70) return IC_WIFI_3;
	if (st.wifi_rssi > -80) return IC_WIFI_2;
	return IC_WIFI_1;
}

void display_brightness(uint8_t level)
{
	st.brightness = level;
	lcd.setBrightness(level);
}

/* opstartscherm: grote fiets, titel en een statusregel onderaan; blijft
 * minstens SPLASH_MS staan, ook als setup() sneller klaar is */
#define SPLASH_MS 2000
static uint32_t splash_t;

void display_splash(const char *msg)
{
	const textdatum_t D_BC = textdatum_t::baseline_center;
	float h = DH/S, c = h/2;	/* hoogte en midden in eenheden */

	if (!splash_t) splash_t = millis() | 1;
	canvas.fillScreen(TFT_BLACK);
	yoff = 0;
	fg = COL_HEAD;
	put(font_mdi_splash, D_BC, 64, c - 6, IC_BICYCLE);
	put(FONT, D_BC, 64, c + 14, "Farad");
	put(FONT, D_BC, 64, c + 27, "Fahrrad");
	hline(30, 97, c + 32);
	fg = COL_REST;
	put(FONT, D_BC, 64, c + 47, "grid-tied");
	put(FONT, D_BC, 64, c + 60, "home trainer");
	if (msg) put(FONT_SMALL, D_BC, 64, h - 22, msg);
	fg = lgfx::color565(0x60, 0x60, 0x60);
	put(FONT_SMALL, D_BC, 64, h - 8, "board " BOARD_ID ", GPLv3");
	canvas.pushSprite(0, 0);
}

/* ---- touch: ruwe coördinaten naar het scherm ---- */
bool display_touch_button(int16_t rx, int16_t ry)
{
	return rx >= TOUCH_BTN_X0 && rx <= TOUCH_BTN_X1 &&
		ry >= TOUCH_BTN_Y0 && ry <= TOUCH_BTN_Y1;
}

bool display_touch_units(int16_t rx, int16_t ry, float *x, float *y)
{
	int a = TOUCH_SWAP_XY ? ry : rx, b = TOUCH_SWAP_XY ? rx : ry;
	int px = TOUCH_FLIP_X ? DW - 1 - a : a;
	int py = TOUCH_FLIP_Y ? DH - 1 - b : b;

	if (px < 0 || px >= DW || py < 0 || py >= DH) return false;
	*x = px/S;
	*y = py/S;
	return true;
}

/* ---- instellingenscherm (menu.cpp) ---- */
static void menu_button(int b, const char *label, bool on, bool grey)
{
	const struct menu_rect &r = menu_rect[b];
	int x0 = (int)(r.x0*S + .5f), y0 = (int)(r.y0*S + .5f);
	int w = (int)((r.x1 + 1)*S + .5f) - x0, h = (int)((r.y1 + 1)*S + .5f) - y0;
	uint16_t c = grey ? lgfx::color565(0x50, 0x50, 0x50) :
		on ? COL_HEAD : COL_REST;

	if (on || menu_pressed() == b)
		canvas.fillRoundRect(x0, y0, w, h, (int)(3*S),
				menu_pressed() == b ? lgfx::color565(0x30, 0x50, 0x60) :
				lgfx::color565(0x4a, 0x44, 0x00));
	canvas.drawRoundRect(x0, y0, w, h, (int)(3*S), c);
	canvas.drawRoundRect(x0 + 1, y0 + 1, w - 2, h - 2, (int)(3*S), c);
	fg = c;
	put(FONT, textdatum_t::middle_center, (r.x0 + r.x1 + 1)/2.f,
			(r.y0 + r.y1 + 1)/2.f, label);
}

static void draw_menu()
{
	const textdatum_t D_BL = textdatum_t::baseline_left;
	const textdatum_t D_BC = textdatum_t::baseline_center;
	enum mode m = mode_get();
	bool tab = mode_table_ok();
	char line[24];

	canvas.fillScreen(TFT_BLACK);
	yoff = 0;
	fg = COL_HEAD;
	put(FONT, D_BC, 64, 14, "settings");
	hline(0, 127, 19);

	fg = COL_REST;
	put(FONT, D_BL, 0, 36, "mode");
	menu_button(MB_FREE, "free", m == MODE_FREE, false);
	menu_button(MB_CV, "cv", m == MODE_CV, !tab);
	menu_button(MB_CL, "load", m == MODE_CL, !tab);

	fg = COL_REST;
	if (m == MODE_FREE) {
		put(FONT, D_BL, 0, 86, "pot free");
		put(FONT_SMALL, D_BC, 64, 112, "via HA, scan or console");
		if (!tab) {
			put(FONT_SMALL, D_BC, 64, 128, "no table: cv and load");
			put(FONT_SMALL, D_BC, 64, 140, "after scan + table take");
		}
	} else {
		put(FONT, D_BL, 0, 86, m == MODE_CV ? "cv: voltage" :
				"load: power");
		menu_button(MB_SET_DN, "-", false, false);
		menu_button(MB_SET_UP, "+", false, false);
		if (m == MODE_CV)
			snprintf(line, sizeof(line), "%.1fV", mode_cv_setpoint());
		else
			snprintf(line, sizeof(line), "%.0fW", mode_cl_setpoint());
		fg = COL_HEAD;
		put(FONT, D_BC, 64, 113, line);
		fg = COL_REST;
		put(FONT_SMALL, D_BC, 64, 140, m == MODE_CV ? "step 0.5 V" :
				"step 10 W");
	}
	fg = lgfx::color565(0x3a, 0x3a, 0x3a);
	hline(0, 127, 156);

	fg = COL_REST;
	put(FONT, D_BL, 0, 174, "brightness");
	menu_button(MB_BR_DN, "-", false, false);
	menu_button(MB_BR_UP, "+", false, false);
	canvas.drawRect((int)(38*S), (int)(192*S), (int)(52*S), (int)(11*S), COL_REST);
	canvas.fillRect((int)(38*S), (int)(192*S),
			(int)(52*S*st.brightness/255), (int)(11*S), COL_REST);
	fg = lgfx::color565(0x3a, 0x3a, 0x3a);
	hline(0, 127, 224);

	fg = COL_REST;
	put(FONT_SMALL, D_BC, 64, 244, "top button: back");
	put(FONT_SMALL, D_BC, 64, 256, "or wait 15 s");
	if (mode_complaint()) {
		fg = TFT_RED;
		put(FONT, D_BC, 64, 278, mode_complaint());
	} else if (mode_warning()) {
		fg = COL_HEAD;
		put(FONT, D_BC, 64, 278, mode_warning());
	}
	canvas.pushSprite(0, 0);
}

void display_update()
{
	char a[16], b[16], line[32];

	(void)b;			/* alleen voor de OLED */
	if (splash_t) {
		if (millis() - splash_t < SPLASH_MS) return;
		splash_t = 0;
	}
	if (menu_is_open()) {
		draw_menu();
		return;
	}
	float p5 = perc(st.sysv, 6, 29);
	float p21 = perc(st.sysv, CAP_ZERO_V, CAP_FULL_V);
	int minutes = (st.seconds/60)%100, secs = st.seconds%60;
	const textdatum_t D_TL = textdatum_t::top_left, D_TR = textdatum_t::top_right;
	const textdatum_t D_BL = textdatum_t::baseline_left;
	const textdatum_t D_BR = textdatum_t::baseline_right;

	canvas.fillScreen(TFT_BLACK);

	/* ---- de oude OLED, regel voor regel als in de ESPHome-lambda ---- */
	/* kop: titelregel en laadbalk, geel */
	fg = COL_HEAD;
	yoff = 0;
	/* twee regels: grote fiets, Farad boven Fahrrad met wifi boven de
	 * laatste d, rechts een grote accu */
	put(font_mdi, D_BL, 88, 12, wifi_icon());
	put(font_mdi_super, D_BR, 128, 25, bat_icon(p5));
	put(font_mdi_super, D_BL, 0, 25, IC_BICYCLE);

	/* laadbalk tussen de twee streepjes: energie in de condensator,
	 * 0 % bij CAP_ZERO_V, 100 % bij CAP_FULL_V (met de geschatte C; zonder
	 * schatting dezelfde verhouding uit V^2, C valt er toch uit) */
	hline(0, 13, 28);
	hline(114, 127, 28);
	if (!isnan(st.cap_farad) && !isnan(st.cap_e_wh)) {
		float full = st.cap_farad/2*(CAP_FULL_V*CAP_FULL_V -
				CAP_ZERO_V*CAP_ZERO_V)/3600;

		p21 = 100*st.cap_e_wh/full;
		if (p21 < 0) p21 = 0;
		if (p21 > 100) p21 = 100;
	}
	/* op de OLED drie lijnen van 1 px onder elkaar (y 13-15) = een dicht
	 * blok; geschaald zouden er gaten tussen vallen, dus als blok.
	 * Boven CAP_FULL_V rood. */
	if (st.sysv > CAP_FULL_V) fg = TFT_RED;
	if (p21 > 0) block(14, p21 + 13, 27, 29);
	fg = COL_HEAD;

	put(FONT, D_BL, 36, 11, "Farad");
	put(FONT, D_BL, 36, 24, "Fahrrad");

	/* de rest: lichtblauw, 4 pixels lager */
	fg = COL_REST;
	yoff = YOFF_REST;
	put(font_mdi, D_BL, 0, 40, IC_CAR_BATTERY);
	snprintf(line, sizeof(line), "%sV", fmt(a, 4, 1, st.sysv));
	put(FONT, D_BL, 16, 39, line);

	put(font_mdi, D_BL, 0, 52, IC_TIMER);
	snprintf(line, sizeof(line), "%2d:%02d", minutes, secs);
	put(FONT, D_BL, 16, 51, line);
	put(font_mdi, D_BL, 64, 40, IC_SPEEDOMETER);
	put(FONT, D_BL, 84, 39, fmt(a, 3, 0, st.rpm));
	put(FONT_SMALL, D_BR, 128, 39, "rpm");
	/* geschatte capaciteit van de grote condensator */
	cap_icon(64, 52);
	if (isnan(st.cap_farad))
		snprintf(line, sizeof(line), "?F");
	else
		snprintf(line, sizeof(line), "%.*fF",
				st.cap_farad < 10 ? 2 : st.cap_farad < 100 ? 1 : 0,
				st.cap_farad);
	put(FONT, D_BR, 128, 51, line);

	/* ---- de omvormers naast elkaar: on-grid (mast) links, off-grid
	 * (bliksem) rechts; per omvormer vermogen, trip (sinds de start) en
	 * totaal (sinds 'total reset', bewaard in NVS) ---- */
	put(font_mdi, D_BL, 0, 64, IC_TOWER);
	put(FONT, D_BL, 16, 63, "on");
	put(font_mdi, D_BL, 66, 64, IC_LIGHTNING);
	put(FONT, D_BL, 82, 63, "off");
	for (int k = 0; k < 2; k++) {
		const struct state::grid_meter &g = k ? st.off : st.on;
		const struct pzem_values &r = k ? st.offgrid : st.ongrid;
		float x = k ? 128 : 60;

		const char *u;

		/* streepjes zolang de PZEM niet antwoordt (on-grid: met de
		 * handschakelaar uit heeft hij geen voeding); trip en tot ook
		 * tot er een eerste meterstand is, daarna blijven ze op de
		 * laatst bekende stand staan */
		if (r.valid) snprintf(line, sizeof(line), "%.0fW", r.power);
		else snprintf(line, sizeof(line), "----W");
		put(FONT, D_BR, x, 75, line);
		fmt_e(line, sizeof(line), g.init, g.wh - g.trip0, &u);
		put(FONT, D_BR, x - (u[0] == 'k' ? 19 : 12), 87, line);
		put(FONT_SMALL, D_BR, x, 87, u);
		fmt_e(line, sizeof(line), g.init, g.wh - g.tot0, &u);
		put(FONT, D_BR, x - (u[0] == 'k' ? 19 : 12), 99, line);
		put(FONT_SMALL, D_BR, x, 99, u);
	}

	/* ---- nieuw: de twee CS5460A's naast elkaar, gen links, cap rechts ---- */
	hline(0, 127, 103);
	put(font_mdi, D_BL, 0, 117, IC_GEN);
	put(FONT, D_BL, 16, 116, "gen");
	put(font_mdi, D_BL, 66, 117, IC_CAP);
	put(FONT, D_BL, 82, 116, "cap");

	/* geen spanning per meter: gen en cap horen gelijk te zijn, hun
	 * gemiddelde staat bovenaan als accuspanning; verschillen ze te veel,
	 * dan een waarschuwing onderaan */
	snprintf(line, sizeof(line), "%sA", fmt(a, 5, 2, st.gen_i));
	put(FONT, D_BR, 60, 128, line);
	snprintf(line, sizeof(line), "%sA", fmt(a, 5, 2, st.cap_i));
	put(FONT, D_BR, 128, 128, line);
	snprintf(line, sizeof(line), "%sW", fmt(a, 4, 0, st.gen_p));
	put(FONT, D_BR, 60, 140, line);
	snprintf(line, sizeof(line), "%sW", fmt(a, 4, 0, st.cap_p));
	put(FONT, D_BR, 128, 140, line);
	/* energie sinds de start */
	put(FONT, D_BR, 60, 152, fmt_wh(line, sizeof(line), st.gen_wh));
	/* cap: energie in de condensator t.o.v. CAP_ZERO_V (0% van de balk) */
	put(FONT, D_BR, 128, 152, fmt_wh(line, sizeof(line), st.cap_e_wh, true));

	/* vermogensbalans: opgewekt = opgeslagen + verbruikt */
	hline(0, 127, 156);
	snprintf(line, sizeof(line), "%sW", fmt(a, 5, 0, st.p_gen));
	put(FONT, D_BL, 0, 169, "produced");
	put(FONT, D_BR, 128, 169, line);
	snprintf(line, sizeof(line), "%sW", fmt(a, 5, 0, st.p_stored));
	put(FONT, D_BL, 0, 181, "stored");
	put(FONT, D_BR, 128, 181, line);
	snprintf(line, sizeof(line), "%sW", fmt(a, 5, 0, st.p_used));
	put(FONT, D_BL, 0, 193, "consumed");
	put(FONT, D_BR, 128, 193, line);

	/* potmeter: gevraagd on-grid vermogen (zonder tabel de code) en de
	 * weerstand op één regel */
	hline(0, 127, 197);
	put(font_mdi, D_BL, 0, 211, IC_KNOB);
	if (isnan(mode_inverter_request()))
		snprintf(line, sizeof(line), "%3u", st.pot);
	else
		snprintf(line, sizeof(line), "%3.0fW", mode_inverter_request());
	put(FONT, D_BR, 56, 210, line);
	put(font_mdi, D_BL, 64, 211, IC_RESISTOR);
	{
		/* weerstand L-W (met de eventuele parallelweerstand) */
		float k = tpl0501_ohms(st.pot, st.pot_rpar)/1000;

		snprintf(line, sizeof(line), k < 10 ? "%.2fk" : k < 100 ?
				"%.1fk" : "%.0fk", k);
	}
	put(FONT, D_BR, 128, 210, line);

	/* onderaan: modus en doel, of in plaats daarvan de meldingen onder
	 * elkaar */
	{
		float y = 226;

		if (!mode_complaint() && !mode_warning() && !scan_status() &&
				!st.vdiff_bad && !st.gen_neg && !st.warning) {
			fg = COL_REST;
			put(FONT, D_BL, 0, y, mode_status());
		}
		if (mode_complaint()) {
			fg = TFT_RED;
			put(FONT, D_BL, 0, y, mode_complaint());
			y += 12;
		}
		if (mode_warning()) {
			fg = COL_HEAD;
			put(FONT, D_BL, 0, y, mode_warning());
			y += 12;
		}
		if (scan_status()) {
			fg = TFT_YELLOW;
			put(FONT, D_BL, 0, y, scan_status());
			y += 12;
		}
		if (st.vdiff_bad) {
			fg = TFT_RED;
			snprintf(line, sizeof(line), "gen-cap %sV!",
					fmt(a, 4, 1, st.gen_v - st.cap_v));
			put(FONT, D_BL, 0, y, line);
			y += 12;
		}
		if (st.gen_neg) {
			fg = TFT_RED;
			put(FONT, D_BL, 0, y, "gen I < 0!");
			y += 12;
		}
		if (st.warning) {
			fg = TFT_RED;
			put(FONT, D_BL, 0, y, st.warning);
		}
	}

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
	snprintf(line, sizeof(line), "trip %sWh", fmt(a, 6, 0,
			st.on.init ? (float)(st.on.wh - st.on.trip0) : NAN));
	oled_canvas.drawString(line, 0, 40);
	snprintf(line, sizeof(line), "tot  %sWh", fmt(a, 6, 0,
			st.on.init ? (float)(st.on.wh - st.on.tot0) : NAN));
	oled_canvas.drawString(line, 0, 52);
	oled_canvas.pushSprite(0, 0);
#endif
}
