/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Rik Snel
 *
 * Diagnose voor het "T-AMOLED 1.91 inch" bord: welke variant is het en
 * hoe gaat het display aan?  Alleen gebouwd in env:diag:
 *
 *   pio run -e diag -t upload -t monitor
 *
 * Stappen (herhalen elke ronde):
 *   1. I2C-scan op een paar pinparen (PMU 0x6A, touch 0x15, RTC 0x51, ...)
 *   2. display via QSPI (LovyanGFX Panel_RM67162), GPIO9 als ingang
 *   3. idem met GPIO9 hoog (LovyanGFX: "power enable for LCD")
 *   4. display via gewone SPI met D/C op GPIO7 (zoals de AMOLED Plus)
 * Bij elke displaystap: rood, groen, blauw, wit, elk 1 s.
 */
#include <Arduino.h>
#include <Wire.h>
#include <SPI.h>
#include <esp_chip_info.h>
#include <esp_flash.h>
#define LGFX_USE_V1
#include <LovyanGFX.hpp>

#define P_SCK	47
#define P_D0	18	/* MOSI in SPI-modus */
#define P_D1	7	/* D/C in SPI-modus */
#define P_D2	48
#define P_D3	5
#define P_CS	6
#define P_RST	17
#define P_TE	9
#define P_EN	38

class LGFX_QSPI : public lgfx::LGFX_Device {
	lgfx::Panel_RM67162 panel;
	lgfx::Bus_SPI bus;
public:
	LGFX_QSPI()
	{
		{
			auto cfg = bus.config();
			cfg.spi_host = SPI2_HOST;
			cfg.spi_mode = 0;
			cfg.freq_write = 40000000;
			cfg.freq_read = 20000000;
			cfg.pin_sclk = P_SCK;
			cfg.pin_io0 = P_D0;
			cfg.pin_io1 = P_D1;
			cfg.pin_io2 = P_D2;
			cfg.pin_io3 = P_D3;
			cfg.dma_channel = SPI_DMA_CH_AUTO;
			bus.config(cfg);
			panel.setBus(&bus);
		}
		{
			auto cfg = panel.config();
			cfg.pin_cs = P_CS;
			cfg.pin_rst = P_RST;
			cfg.pin_busy = -1;
			cfg.panel_width = 240;
			cfg.panel_height = 536;
			cfg.readable = false;
			panel.config(cfg);
		}
		setPanel(&panel);
	}
};

static LGFX_QSPI lcd;
static bool lcd_ok;

static void i2c_scan(int sda, int scl)
{
	int n = 0, a;

	Wire.begin(sda, scl, 100000);
	Serial.printf("  I2C SDA=%d SCL=%d:", sda, scl);
	for (a = 0x08; a < 0x78; a++) {
		Wire.beginTransmission(a);
		if (Wire.endTransmission() == 0) {
			Serial.printf(" 0x%02X", a);
			n++;
		}
	}
	Serial.println(n ? "" : " niets");
	Wire.end();
	/* pinnen weer los laten */
	pinMode(sda, INPUT);
	pinMode(scl, INPUT);
}

static void colours_lgfx(const char *what)
{
	static const uint32_t col[] = { TFT_RED, TFT_GREEN, TFT_BLUE, TFT_WHITE };
	static const char *name[] = { "rood", "groen", "blauw", "wit" };
	int i;

	for (i = 0; i < 4; i++) {
		Serial.printf("  %s: %s\n", what, name[i]);
		lcd.fillScreen(col[i]);
		delay(1000);
	}
	lcd.fillScreen(TFT_BLACK);
}

/* ---- gewone SPI met D/C, init volgens LilyGO rm67162_spi_cmd ---- */
static SPIClass rawspi(HSPI);

static void raw_cmd(uint8_t c, const uint8_t *d, int n)
{
	rawspi.beginTransaction(SPISettings(20000000, MSBFIRST, SPI_MODE0));
	digitalWrite(P_CS, LOW);
	digitalWrite(P_D1, LOW);
	rawspi.transfer(c);
	digitalWrite(P_D1, HIGH);
	while (n--) rawspi.transfer(*d++);
	digitalWrite(P_CS, HIGH);
	rawspi.endTransaction();
}

static void raw_cmd1(uint8_t c, uint8_t v)
{
	raw_cmd(c, &v, 1);
}

static void raw_fill(uint16_t rgb565)
{
	uint8_t caset[4] = { 0, 0, 0, 239 }, raset[4] = { 0, 0, 0x02, 0x17 };
	uint8_t line[2*240];
	int i, y;

	for (i = 0; i < 240; i++) {
		line[2*i] = rgb565 >> 8;
		line[2*i + 1] = rgb565;
	}
	raw_cmd(0x2A, caset, 4);
	raw_cmd(0x2B, raset, 4);
	rawspi.beginTransaction(SPISettings(20000000, MSBFIRST, SPI_MODE0));
	digitalWrite(P_CS, LOW);
	digitalWrite(P_D1, LOW);
	rawspi.transfer(0x2C);
	digitalWrite(P_D1, HIGH);
	for (y = 0; y < 536; y++) rawspi.writeBytes(line, sizeof(line));
	digitalWrite(P_CS, HIGH);
	rawspi.endTransaction();
}

static void try_raw_spi(void)
{
	static const uint16_t col[] = { 0xF800, 0x07E0, 0x001F, 0xFFFF };
	static const char *name[] = { "rood", "groen", "blauw", "wit" };
	int i;

	Serial.println("stap 4: display via gewone SPI (D/C op GPIO7)");
	pinMode(P_CS, OUTPUT);
	digitalWrite(P_CS, HIGH);
	pinMode(P_D1, OUTPUT);
	pinMode(P_RST, OUTPUT);
	rawspi.begin(P_SCK, -1, P_D0, -1);

	digitalWrite(P_RST, HIGH);
	delay(20);
	digitalWrite(P_RST, LOW);
	delay(20);
	digitalWrite(P_RST, HIGH);
	delay(150);

	raw_cmd1(0xFE, 0x04); raw_cmd1(0x6A, 0x00);
	raw_cmd1(0xFE, 0x05); raw_cmd1(0xFE, 0x07); raw_cmd1(0x07, 0x4F);
	raw_cmd1(0xFE, 0x01); raw_cmd1(0x2A, 0x02); raw_cmd1(0x2B, 0x73);
	raw_cmd1(0xFE, 0x0A); raw_cmd1(0x29, 0x10);
	raw_cmd1(0xFE, 0x00);
	raw_cmd1(0x51, 0xAF); raw_cmd1(0x53, 0x20); raw_cmd1(0x35, 0x00);
	raw_cmd1(0x3A, 0x75); raw_cmd1(0xC4, 0x80);
	raw_cmd(0x11, NULL, 0); delay(120);
	raw_cmd(0x29, NULL, 0); delay(120);

	for (i = 0; i < 4; i++) {
		Serial.printf("  SPI: %s\n", name[i]);
		raw_fill(col[i]);
		delay(1000);
	}
	raw_fill(0);
	rawspi.end();
}

void setup()
{
	esp_chip_info_t ci;
	uint32_t fs = 0;

	Serial.begin(115200);
	while (!Serial && millis() < 5000) delay(10);
	delay(300);

	esp_chip_info(&ci);
	esp_flash_get_size(NULL, &fs);
	Serial.printf("\n=== diag T-AMOLED 1.91 ===\nchip rev %d, %d cores, flash %lu MB, PSRAM %lu kB\n",
			ci.revision, ci.cores, (unsigned long)(fs >> 20),
			(unsigned long)(ESP.getPsramSize() >> 10));
	Serial.printf("GPIO9 bij opstart (ingang): %d\n", (pinMode(P_TE, INPUT), digitalRead(P_TE)));

	pinMode(P_EN, OUTPUT);
	digitalWrite(P_EN, HIGH);
	Serial.println("GPIO38 hoog (display-enable of LED)");
	delay(50);
}

void loop()
{
	static int ronde;

	Serial.printf("\n--- ronde %d ---\nstap 1: I2C-scan\n", ++ronde);
	i2c_scan(3, 2);
	i2c_scan(1, 2);
	i2c_scan(6, 7);
	i2c_scan(44, 43);
	i2c_scan(13, 14);

	Serial.println("stap 2: display via QSPI, GPIO9 als ingang");
	pinMode(P_TE, INPUT);
	lcd_ok = lcd.init();
	Serial.printf("  init: %s, %dx%d, GPIO9=%d\n", lcd_ok ? "ok" : "MISLUKT",
			lcd.width(), lcd.height(), digitalRead(P_TE));
	colours_lgfx("QSPI");

	Serial.println("stap 3: display via QSPI, GPIO9 hoog");
	pinMode(P_TE, OUTPUT);
	digitalWrite(P_TE, HIGH);
	delay(50);
	lcd_ok = lcd.init();
	Serial.printf("  init: %s\n", lcd_ok ? "ok" : "MISLUKT");
	colours_lgfx("QSPI+GPIO9");
	pinMode(P_TE, INPUT);

	try_raw_spi();

	Serial.println("einde ronde; zag je ergens kleuren? noteer de stap");
	delay(3000);
}
