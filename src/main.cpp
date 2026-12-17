/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Rik Snel */
/*
 * Fa(hr)rad -- hometrainer met 3-fase dynamo, nu op een T-Display-S3.
 *
 * Functioneel gelijk aan de oude ESPHome-config op de ESP8266:
 *  - systeemspanning, toerental, wifi-sterkte, 2x PZEM-004T (on/off-grid)
 *  - relais voor de on-grid omvormer met hysterese (regeling aan vanaf
 *    28.7 V); trip-timer loopt zolang de on-grid omvormer draait
 *    24 V aan / 21.1 V uit zolang de timer loopt
 *  - trip- en totaalteller op basis van de on-grid PZEM
 * Nieuw:
 *  - 2x CS5460A op de DC-kant (na gelijkrichter en bij condensator)
 *  - TPL0501 digitale potmeter voor de on-grid omvormer, met slider in HA
 *    (vervangt de servo)
 */
#include <Arduino.h>
#include <esp_system.h>
#include <esp_mac.h>
#include <WiFi.h>
#include <SPI.h>
#include <driver/gpio.h>
#include <ArduinoOTA.h>
#include <Preferences.h>
#include "log.h"
#include "config.h"
#include "secrets.h"
#include "state.h"
#include "cs5460a.h"
#include "tpl0501.h"
#include "pzem.h"
#include "display.h"
#include "ha_mqtt.h"
#include "scan.h"
#include "mode.h"
#include "beep.h"
#include "debug.h"
#include "dump.h"
#include "touch.h"
#include "menu.h"
#include "oled.h"
#include "capest.h"

struct state st;

static SPIClass spi(HSPI);	/* SPI3; SPI2 is voor het AMOLED-display */
static CS5460A meter_gen(spi, PIN_CS_GEN, GEN_VGAIN, GEN_IGAIN, GEN_GAIN50);
static CS5460A meter_cap(spi, PIN_CS_CAP, CAP_VGAIN, CAP_IGAIN, CAP_GAIN50);
static Preferences prefs;	/* NVS: offsetkalibratie */
static TPL0501 pot(spi, PIN_CS_POT);

/* ---- toerental, zoals ESPHome pulse_meter ---- */
static volatile uint32_t rpm_last_edge;		/* µs, laatst geaccepteerde flank */
static volatile uint32_t rpm_period;		/* µs, 0 = nog geen */
static volatile uint32_t rpm_pulses;
static volatile uint32_t rpm_edges;		/* alle stijgende flanken */
static volatile uint32_t rpm_rejected;		/* door het filter weggegooid */

static void IRAM_ATTR rpm_isr()
{
	uint32_t now = micros();
	uint32_t dt = now - rpm_last_edge;

	rpm_edges++;
	if (rpm_period == 0 && rpm_last_edge == 0) {	/* allereerste flank */
		rpm_last_edge = now;
		rpm_pulses++;
		return;
	}
	if (dt < RPM_FILTER_US) {		/* internal_filter 333 ms */
		rpm_rejected++;
		return;
	}
	rpm_period = dt;
	rpm_last_edge = now;
	rpm_pulses++;
}

static float rpm_get()
{
	uint32_t period, last;

	noInterrupts();
	period = rpm_period;
	last = rpm_last_edge;
	st.pulses = rpm_pulses;
	interrupts();

	if (period == 0 || micros() - last > RPM_TIMEOUT_US) return 0;
	return 60e6f/period*RPM_MULTIPLY;
}

/* debug rpm: elke seconde wat er op de pin gebeurde */
static void rpm_debug()
{
	static uint32_t e0, r0, p0;
	uint32_t e, r, p, period, last;

	noInterrupts();
	e = rpm_edges;
	r = rpm_rejected;
	p = rpm_pulses;
	period = rpm_period;
	last = rpm_last_edge;
	interrupts();
	logf("rpm: pin %d %s, edges +%lu (filtered +%lu), pulses +%lu, "
			"period %.0f ms, last %.1f s ago, %.0f rpm\n", PIN_RPM,
			digitalRead(PIN_RPM) ? "high" : "low",
			(unsigned long)(e - e0), (unsigned long)(r - r0),
			(unsigned long)(p - p0), period/1000.0,
			last ? (micros() - last)/1e6 : NAN, st.rpm);
	e0 = e;
	r0 = r;
	p0 = p;
}

/* ---- relais, actief laag (was D0 inverted) ---- */
static void capest_save(const char *why);

static void relay(bool on)
{
	/* relais gaat uit: moment om de condensatorschatting te bewaren */
	if (st.relay_on && !on) capest_save("relay off");
	st.relay_on = on;
	digitalWrite(PIN_RELAY, on ? LOW : HIGH);
}

static void pot_write(uint8_t code, bool log)
{
	pot.set(code);
	st.pot = code;
	ha_publish_pot();
	if (log) logf("pot: %u\n", code);
}

static void pot_set(uint8_t code)
{
	pot_write(code, true);
}

/* helderheid van het display, vanuit HA of de console; in NVS */
static void brightness_set(uint8_t level)
{
	display_brightness(level);
	/* alleen schrijven als hij verandert (default anders dan level) */
	if (prefs.getUChar("helder", level ^ 1) != level)
		prefs.putUChar("helder", level);
	ha_publish_brightness();
	logf("brightness: %u\n", level);
}

/* potmeter vanuit Home Assistant: een lopende scan gaat dan voor */
static void pot_from_ha(uint8_t code)
{
	if (scan_active() || mode_owns_pot()) {
		logf("pot %u from HA ignored: %s\n", code, scan_active() ?
				"a scan is running ('scan stop')" :
				"the mode controls the pot ('mode free')");
		ha_publish_pot();	/* slider terug op de echte waarde */
		return;
	}
	pot_set(code);
}

static void wifi_begin()
{
	WiFi.mode(WIFI_STA);
	WiFi.setHostname(NODE_NAME);
	WiFi.config(IPAddress(STATIC_IP), IPAddress(GATEWAY_IP),
			IPAddress(SUBNET_MASK), IPAddress(GATEWAY_IP));
	WiFi.setAutoReconnect(true);	/* geen reboot bij uitval, zoals reboot_timeout: 0s */
	WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
}

#if AH_TEST
/* Ah-teller-proef: met een vaste (geforceerde) spanning is P/V de
 * gemiddelde stroom over de cyclus, met teken; die tellen we op */
static void ah_test(CS5460A &m)
{
	static uint32_t prev;
	static double ah;
	uint32_t now = millis();
	float iavg = m.vrms > 0 ? m.power/m.vrms : NAN;

	if (prev && !isnan(iavg)) ah += (double)iavg*(now - prev)/3600000.;
	prev = now;
	logf("ah-test: V %.4f  Irms %.4f A  P %.4f W  P/V %.4f A  "
			"%.6f Ah\n", m.vrms, m.irms, m.power, iavg, ah);
}
#endif

/* ---- bordherkenning, zie config.h ---- */
#ifndef MAC_TOUCH
#define MAC_TOUCH	""
#endif
#ifndef MAC_NOTOUCH
#define MAC_NOTOUCH	""
#endif
#ifndef MAC_AMOLED_TS
#define MAC_AMOLED_TS	""
#endif
#ifndef MAC_LCD
#define MAC_LCD		""
#endif

static bool board_ok;
static char board_mac[18];
static int board_found = -1;	/* index in boards[], -1 = onbekend */

static const struct {
	const char *id, *env, *macname, *mac;
} boards[] = {
	{ "touch", "t-display-s3", "TOUCH", MAC_TOUCH },
	{ "notouch", "t-display-s3-notouch", "NOTOUCH", MAC_NOTOUCH },
	{ "amoled-ts", "t-display-s3-amoled-ts", "AMOLED_TS", MAC_AMOLED_TS },
	{ "lcd", "t-display-s3-lcd", "LCD", MAC_LCD },
};
#define N_BOARDS	(int)(sizeof(boards)/sizeof(boards[0]))

/* MAC uit de eFuses vergelijken met de bekende borden; raakt geen pin aan */
static bool board_check()
{
	uint8_t m[6];
	int i;

	esp_efuse_mac_get_default(m);
	snprintf(board_mac, sizeof(board_mac), "%02x:%02x:%02x:%02x:%02x:%02x",
			m[0], m[1], m[2], m[3], m[4], m[5]);
	for (i = 0; i < N_BOARDS; i++)
		if (boards[i].mac[0] && !strcasecmp(boards[i].mac, board_mac))
			board_found = i;
	return board_found >= 0 && !strcmp(boards[board_found].id, BOARD_ID);
}

static void safe_mode_msg()
{
	int i;

	if (board_found >= 0) {
		logf("SAFE MODE: this is board '%s', but this build "
				"is for '%s'. Flash: pio run -e %s -t upload\n",
				boards[board_found].id, BOARD_ID,
				boards[board_found].env);
		return;
	}
	for (i = 0; i < N_BOARDS && strcmp(boards[i].id, BOARD_ID); i++);
	logf("SAFE MODE: unknown board (MAC %s). If this is board '%s', "
			"put in include/secrets.h:\n  #define MAC_%s \"%s\"\n",
			board_mac, BOARD_ID, i < N_BOARDS ? boards[i].macname : "?",
			board_mac);
}

#ifndef BOARD_LCD
/* Zit het SCK-draadje H8-H10 van het LCD-bord erin?  Op de AMOLED-borden
 * verbindt dat GPIO14 (SCK, rij 8) met GPIO12 (rij 10).  GPIO14 even laag
 * en hoog sturen (de CS-lijnen zijn dan al inactief) en kijken of GPIO12
 * meegaat tegen zijn eigen pull-up/pull-down in. */
static bool bridge_present()
{
	int lo, hi;

	pinMode(12, INPUT_PULLUP);
	pinMode(PIN_SPI_SCK, OUTPUT);
	digitalWrite(PIN_SPI_SCK, LOW);
	delayMicroseconds(100);
	lo = digitalRead(12);
	pinMode(12, INPUT_PULLDOWN);
	digitalWrite(PIN_SPI_SCK, HIGH);
	delayMicroseconds(100);
	hi = digitalRead(12);
	digitalWrite(PIN_SPI_SCK, LOW);
	pinMode(12, INPUT);
	return lo == LOW && hi == HIGH;
}
#endif

/* ---- console-commando's: offsetkalibratie van de CS5460A's ---- */
static void cal_save()
{
	prefs.putUInt("gen_voff", meter_gen.voff);
	prefs.putUInt("gen_ioff", meter_gen.ioff);
	prefs.putUInt("cap_voff", meter_cap.voff);
	prefs.putUInt("cap_ioff", meter_cap.ioff);
	prefs.putFloat("gen_vgain", meter_gen.vgain);
	prefs.putFloat("gen_igain", meter_gen.igain);
	prefs.putFloat("cap_vgain", meter_cap.vgain);
	prefs.putFloat("cap_igain", meter_cap.igain);
}

static void cal_show()
{
	logf("offsets: gen V %.5f I %.5f, cap V %.5f I %.5f (FS)\n",
			CS5460A::off_frac(meter_gen.voff),
			CS5460A::off_frac(meter_gen.ioff),
			CS5460A::off_frac(meter_cap.voff),
			CS5460A::off_frac(meter_cap.ioff));
	logf("scale: gen VGAIN %.6f IGAIN %.6f, cap VGAIN %.6f IGAIN %.6f\n",
			meter_gen.vgain, meter_gen.igain,
			meter_cap.vgain, meter_cap.igain);
}

/* "cal vscale gen 24.31": de meting nu moet 24.31 V zijn */
static void cal_scale(char what, const char *which, float actual)
{
	CS5460A *m = !strcmp(which, "gen") ? &meter_gen :
		!strcmp(which, "cap") ? &meter_cap : NULL;
	float meas;

	if (!m || !(actual > 0)) {
		logln("usage: cal vscale gen|cap <volt> or "
				"cal iscale gen|cap <ampere>");
		return;
	}
	if (!m->valid) {
		logf("%s has no measurement yet\n", which);
		return;
	}
	meas = what == 'v' ? m->vrms : m->irms;
	if (!(meas > 0)) {
		logf("%s reads 0 now, cannot determine the scale\n", which);
		return;
	}
	if (what == 'v') {
		m->set_gain(m->vgain*meas/actual, m->igain);
		logf("%s: %.3f V measured, %.3f V actual -> VGAIN %.6f\n",
				which, meas, actual, m->vgain);
	} else {
		m->set_gain(m->vgain, m->igain*meas/actual);
		logf("%s: %.3f A measured, %.3f A actual -> IGAIN %.6f\n",
				which, meas, actual, m->igain);
	}
	m->valid = false;
	cal_save();
}

/* trip reset [on|off], total reset [on|off], total set on|off <Wh> */
static void meter_cmd(const char *c)
{
	bool tot = c[0] == 't' && c[1] == 'o', set = !strncmp(c, "total set ", 10);
	const char *w = c + (set ? 10 : tot ? 11 : 10);
	long wh = 0;
	bool on = true, off = true;

	while (*w == ' ') w++;
	if (!strncmp(w, "on", 2) && (w[2] == 0 || w[2] == ' ')) {
		off = false; w += 2;
	} else if (!strncmp(w, "off", 3) && (w[3] == 0 || w[3] == ' ')) {
		on = false; w += 3;
	} else if (set || *w) {
		logln("usage: trip reset [on|off], total reset [on|off], "
				"total set on|off <Wh>");
		return;
	}
	if (set) {
		char *end;

		wh = strtol(w, &end, 10);
		if (end == w || *end) {
			logln("usage: total set on|off <Wh>");
			return;
		}
	} else if (*w) {
		logln("usage: trip reset [on|off], total reset [on|off]");
		return;
	}
	for (int k = 0; k < 2; k++) {
		struct state::grid_meter &g = k ? st.off : st.on;
		const char *name = k ? "off" : "on";

		if (!(k ? off : on)) continue;
		if (!g.init) {
			logf("%s: no reading from the PZEM yet\n", name);
			continue;
		}
		if (!tot) {
			g.trip0 = g.wh;
			logf("trip %s reset to 0 (meter %lld Wh)\n", name,
					(long long)g.wh);
			continue;
		}
		g.tot0 = g.wh - wh;
		prefs.putInt(k ? "off_tot0" : "on_tot0", (int32_t)g.tot0);
		logf("total %s set to %ld Wh (meter %lld Wh), saved\n",
				name, wh, (long long)g.wh);
	}
}

/* pin <gpio> 0|1: een headerpin vast hoog of laag zetten, om met een
 * multimeter te zien op welke breadboardrij hij zit.  Alleen pinnen op de
 * header (geen display- of strappingpinnen); daarna resetten, want de pin
 * is dan zijn gewone functie kwijt. */
static void pin_cmd(const char *a)
{
	static const int ok[] = { 1, 2, 3, 10, 11, 12, 13, 14, 15, 16, 17, 18,
		21, 40, 41, 42, 43, 44, 45, 46 };
	char *end;
	long g = strtol(a, &end, 10);
	long v = strtol(end, &end, 10);
	unsigned i;

	for (i = 0; i < sizeof(ok)/sizeof(ok[0]) && ok[i] != g; i++);
	if (*end || (v != 0 && v != 1) || i == sizeof(ok)/sizeof(ok[0])) {
		logln("usage: pin <gpio> 0|1 (header pins only; "
				"reset afterwards)");
		return;
	}
#ifdef BOARD_LCD
	if (g == 15) {
		logln("pin 15: LCD power, leave alone");
		return;
	}
#else
	if (g == 17 || g == 18 || g == 21) {
		logf("pin %ld: internal (display/touch) on this board\n", g);
		return;
	}
#endif
	pinMode(g, OUTPUT);
	digitalWrite(g, v);
	logf("pin %ld: %ld (forced; reset to undo)\n", g, v);
}

/* tijd van de laatste DRDY per meter; de tijd tussen twee uitlezingen
 * dient alleen om gemiste cycli te melden (0 = niet melden) */
static uint32_t t_gen_wh, t_cap_wh;

/* Beide CS5460A's samen (opnieuw) starten, zodat hun meetcycli over
 * dezelfde periode gaan en opwek min opslag het verbruik van dezelfde
 * seconde is.  Elk heeft een eigen kristal (enkele tientallen ppm), dus
 * ze lopen langzaam uit elkaar: CS_RESYNC_S.  Het lopende deel van een
 * cyclus gaat bij het herstarten verloren; die energie wordt geschat met
 * het laatste vermogen. */
static uint32_t t_sync;

static void cs_sync(const char *why)
{
	uint32_t now = millis();

	if (t_gen_wh && !isnan(st.gen_p))
		st.gen_wh += (double)st.gen_p*(now - t_gen_wh)/3.6e6;
	if (t_cap_wh && !isnan(st.cap_p))
		st.cap_wh += (double)st.cap_p*(now - t_cap_wh)/3.6e6;
	CS5460A::start_together(meter_gen, meter_cap);
	t_gen_wh = t_cap_wh = 0;	/* geen 'cycles missed' */
	t_sync = now;
	if (DBG(DBG_CS)) logf("cs: gen and cap started together (%s)\n", why);
}

/* alle consolecommando's; ook na een onbekend commando */
static const char *const help_text[] = {
	"commands:",
	" help, ?                        this list",
	"calibration (NVS):",
	" cal show                       show calibration",
	" cal v | cal i                  voltage | current offset (input at 0)",
	" cal vscale gen|cap <V>         voltage scale from measured voltage",
	" cal iscale gen|cap <A>         current scale from measured current",
	" cal shunt gen|cap <mV> <mOhm>  current scale from shunt voltage",
	" cal rshunt gen|cap <mOhm>      current scale from shunt resistance",
	" cal clear                      clear calibration",
	"counters:",
	" trip reset [on|off]            trip to 0 (not saved)",
	" total reset [on|off]           total to 0 (NVS)",
	" total set on|off <Wh>          total to a value (NVS)",
	" cap reset                      restart capacitance estimate",
	"inverter:",
	" mode                           show mode, setpoints and table",
	" mode free                      pot free (HA, scan, by hand)",
	" mode cv [V]                    constant voltage (NVS)",
	" mode load [W]                  constant load (NVS)",
	" table [show]                   show inverter table",
	" table take                     last scan becomes the table",
	" table set <code> <W>           add or replace a point",
	" table clear                    clear the table",
	" scan [from to step zero_s wait_s meas_s]",
	"                                pot scan (default 0 255 1 3 8 4)",
	" scan stop                      abort scan",
	"other:",
	" cs test [gen|cap] [n]          SPI write/read-back test (default 200)",
	" brightness <0-255>             display brightness (NVS)",
	" debug                          show debug settings",
	" debug <name>|all on|off        on/off, saved in NVS; names:",
	"                                pzem cs csreg cv mqtt wifi status",
	"                                capacitor touch rpm",
	" dump                           show dump load state",
	" dump auto|off                  firmware dumps from 'at' on | never (NVS)",
	" dump on [s]                    dump now for s seconds (default 60)",
	" dump at <on V> <off V>         firmware thresholds (NVS, default 30.0 29.5)",
	" pot                            show pot code and resistance L-W",
	" pot rpar <ohm>                 resistor parallel to L-W, 0 = none (NVS)",
	" menu                           settings screen open/close",
	" i2c                            scan I2C bus (touch: 0x15)",
	" pin <gpio> 0|1                 force a header pin (reset afterwards)",
};

static void console_help()
{
	for (size_t i = 0; i < sizeof(help_text)/sizeof(help_text[0]); i++)
		logln(help_text[i]);
}

static void console_cmd(const char *c)
{
	if (!strcmp(c, "help") || !strcmp(c, "?")) {
		console_help();
	} else if (!strcmp(c, "cal v") || !strcmp(c, "cal i")) {
		bool v = c[4] == 'v';

		logf("offset calibration %s: the %s must be 0 now\n",
				v ? "voltage" : "current",
				v ? "input of both dividers (DC+ to GND)" :
				"current through both shunts");
		meter_gen.calibrate_offset(v, !v);
		meter_cap.calibrate_offset(v, !v);
		t_gen_wh = t_cap_wh = 0;	/* stilstand is geen gemiste cyclus */
		cs_sync("after calibration");
		cal_save();
		cal_show();
	} else if (!strncmp(c, "cal vscale ", 11) ||
			!strncmp(c, "cal iscale ", 11)) {
		char which[8] = "";
		float actual = NAN;

		sscanf(c + 11, "%7s %f", which, &actual);
		cal_scale(c[4], which, actual);
	} else if (!strncmp(c, "cal shunt ", 10)) {
		/* "cal shunt gen 37.5 1.5": multimeter meet nu 37.5 mV over een
		 * shunt van 1.5 mOhm, dus I = 25 A; daarop de stroomschaal */
		char which[8] = "";
		float mv = NAN, mohm = NAN;

		sscanf(c + 10, "%7s %f %f", which, &mv, &mohm);
		if (!(mv > 0) || !(mohm > 0)) {
			logln("usage: cal shunt gen|cap <mV across the shunt> "
					"<shunt in mOhm>");
			return;
		}
		logf("%s: %.3f mV / %.4f mOhm = %.3f A\n", which, mv, mohm,
				mv/mohm);
		cal_scale('i', which, mv/mohm);
	} else if (!strncmp(c, "cal rshunt ", 11)) {
		/* "cal rshunt gen 1.5": alleen de nominale shuntwaarde */
		char which[8] = "";
		float mohm = NAN;
		CS5460A *m;

		sscanf(c + 11, "%7s %f", which, &mohm);
		m = !strcmp(which, "gen") ? &meter_gen :
			!strcmp(which, "cap") ? &meter_cap : NULL;
		if (!m || !(mohm > 0)) {
			logln("usage: cal rshunt gen|cap <shunt in mOhm>");
			return;
		}
		/* IGAIN = shuntweerstand in ohm; het teken blijft */
		m->set_gain(m->vgain, copysignf(mohm/1000.f, m->igain));
		m->valid = false;
		logf("%s: IGAIN %.6f (shunt %.4f mOhm)\n", which, m->igain, mohm);
		cal_save();
	} else if (!strncmp(c, "trip reset", 10) ||
			!strncmp(c, "total reset", 11) ||
			!strncmp(c, "total set ", 10)) {
		meter_cmd(c);
	} else if (!strcmp(c, "cap reset")) {
		prefs.remove("cap_farad");
		prefs.remove("capest");
		capest_begin(CAP_FARAD_INIT);
		st.cap_farad = capest_farad();
		logln("capest: saved capacitance cleared, estimate starts over");
	} else if (!strcmp(c, "scan stop")) {
		scan_stop("command");
	} else if (!strncmp(c, "brightness ", 11)) {
		char *end;
		long v = strtol(c + 11, &end, 10);

		if (end == c + 11 || *end || v < 0 || v > 255)
			logln("usage: brightness <0-255>");
		else
			brightness_set(v);
	} else if (!strcmp(c, "pot")) {
		logf("pot: code %u, L-W %.0f ohm%s", st.pot,
				tpl0501_ohms(st.pot, 0), st.pot_rpar > 0 ? "" : "\n");
		if (st.pot_rpar > 0)
			logf(", with %.0f ohm parallel %.0f ohm (max %.0f)\n",
					st.pot_rpar, tpl0501_ohms(st.pot, st.pot_rpar),
					tpl0501_ohms(255, st.pot_rpar));
	} else if (!strncmp(c, "pot rpar ", 9)) {
		char *end;
		float r = strtof(c + 9, &end);

		if (end == c + 9 || *end || !(r >= 0)) {
			logln("usage: pot rpar <ohm> (0 = none)");
		} else {
			st.pot_rpar = r;
			prefs.putFloat("pot_rpar", r);
			if (r > 0)
				logf("pot: %.0f ohm parallel to L-W, range %.0f.."
						"%.0f ohm\n", r, tpl0501_ohms(0, r),
						tpl0501_ohms(255, r));
			else
				logln("pot: no parallel resistor");
		}
	} else if (!strcmp(c, "i2c")) {
		touch_i2c_scan();
	} else if (!strcmp(c, "menu")) {
		menu_toggle();
		display_update();
	} else if (!strncmp(c, "pin ", 4)) {
		pin_cmd(c + 4);
	} else if (dump_cmd(c)) {
		/* dumplast: dump.cpp */
	} else if (debug_cmd(c)) {
		/* debug: debug.cpp */
	} else if (mode_cmd(c)) {
		/* modus en tabel: mode.cpp */
	} else if (!strncmp(c, "scan", 4) && (c[4] == 0 || c[4] == ' ') &&
			mode_owns_pot()) {
		logln("scan: first 'mode free'");
	} else if (!strncmp(c, "scan", 4) && (c[4] == 0 || c[4] == ' ')) {
		/* scan [van tot stap nul_s wacht_s meet_s] */
		int a[6] = { 0, 255, 1, 3, 8, 4 };

		sscanf(c + 4, "%d %d %d %d %d %d", &a[0], &a[1], &a[2], &a[3],
				&a[4], &a[5]);
		scan_start(a[0], a[1], a[2], a[3], a[4], a[5]);
	} else if (!strncmp(c, "cs test", 7) && (!c[7] || c[7] == ' ')) {
		/* "cs test", "cs test gen", "cs test cap 1000" */
		char which[8] = "";
		int n = 200;

		sscanf(c + 7, "%7s %d", which, &n);
		if (isdigit((unsigned char)which[0])) {
			n = atoi(which);
			which[0] = '\0';
		}
		if (n < 1) n = 1;
		if (n > 100000) n = 100000;
		if (which[0] && strcmp(which, "gen") && strcmp(which, "cap")) {
			logln("usage: cs test [gen|cap] [n]");
			return;
		}
		if (!which[0] || !strcmp(which, "gen")) {
			meter_gen.spitest(n);
			st.gen_ok = meter_gen.ok;
		}
		if (!which[0] || !strcmp(which, "cap")) {
			meter_cap.spitest(n);
			st.cap_ok = meter_cap.ok;
		}
		t_gen_wh = t_cap_wh = 0;
		cs_sync("after cs test");
	} else if (!strcmp(c, "cal show")) {
		cal_show();
	} else if (!strcmp(c, "cal clear")) {
		meter_gen.voff = meter_gen.ioff = 0;
		meter_cap.voff = meter_cap.ioff = 0;
		meter_gen.set_gain(GEN_VGAIN, GEN_IGAIN);
		meter_cap.set_gain(CAP_VGAIN, CAP_IGAIN);
		cal_save();
		meter_gen.begin(false);
		meter_cap.begin(false);
		t_gen_wh = t_cap_wh = 0;
		cs_sync("after cal clear");
		cal_show();
	} else if (c[0]) {
		logf("unknown command '%s'\n", c);
		console_help();
	}
}

static void console_poll()
{
	static char line[32];
	static unsigned n;
	int ch;

	while ((ch = Serial.read()) >= 0) {
		if (ch == '\r' || ch == '\n') {
			line[n] = 0;
			n = 0;
			console_cmd(line);
		} else if (n < sizeof(line) - 1) {
			line[n++] = (char)ch;
		}
	}
}

/* duur van één meetcyclus: N samples bij 4.096 MHz / 1024 = 4000/s */
#define CYCLE_S		(CS5460_CYCLE_COUNT/4000.0)

/* per DRDY precies één cyclus energie optellen (t_gen_wh/t_cap_wh: zie
 * boven console_cmd) */

static void add_wh(double *wh, float p, uint32_t *t, const char *name)
{
	uint32_t now = millis();

	if (!isnan(p))
		*wh += (double)p*CYCLE_S/3600.;
	if (*t && now - *t > (uint32_t)(1500*CYCLE_S))
		logf("%s: %lu ms between two cycles, %ld cycle(s) missed\n",
				name, (unsigned long)(now - *t),
				lround((now - *t)/(1000*CYCLE_S)) - 1);
	*t = now;
}

/* Toestand van de capaciteitsschatting in NVS bewaren, op het moment dat
 * het relais uitgaat, maar hoogstens eens per CAPEST_SAVE_MS (sinds de
 * start of de vorige keer): flash slijt. */
#define CAPEST_SAVE_MS	(20*60*1000UL)

static void capest_save(const char *why)
{
	static uint32_t t_last;			/* 0 = sinds de start */
	struct capest_state cs;

	if (millis() - t_last < CAPEST_SAVE_MS) return;
	t_last = millis();
	capest_get(&cs);
	prefs.putBytes("capest", &cs, sizeof(cs));
	logf("capest: state saved (%s), C = %.4f F (%d cycles)\n", why,
			cs.farad, capest_samples());
}

/* Per meetcyclus van "cap": capaciteitsschatting bijwerken en de energie
 * t.o.v. CAP_ZERO_V uitrekenen.  Gemiddelde stroom = P/V (met teken), niet
 * de RMS-stroom. */
static void cap_cycle()
{
	float v = meter_cap.vrms, i;
	float ic = meter_cap.vrms > 0 ? meter_cap.power/meter_cap.vrms : NAN;

#if CAP_CHARGE == 1
	float ig = meter_gen.valid && meter_gen.vrms > 0 ?
		st.gen_p/meter_gen.vrms : NAN;

	i = ig - ic;
#else
	i = ic;
#endif
	capest_update(i, v, CYCLE_S);

	/* vermogensbalans: opgewekt = opgeslagen + verbruikt */
	st.p_gen = meter_gen.valid ? st.gen_p : NAN;
#if CAP_CHARGE == 1
	st.p_stored = st.p_gen - st.cap_p;
#else
	st.p_stored = st.cap_p;
#endif
	st.p_used = st.p_gen - st.p_stored;
	st.cap_farad = capest_farad();
	st.cap_e_wh = isnan(st.cap_farad) || isnan(st.sysv) ? NAN :
		st.cap_farad/2*(st.sysv*st.sysv - CAP_ZERO_V*CAP_ZERO_V)/3600;
}

/* wifi-wijzigingen meteen melden */
static void wifi_watch()
{
	static wl_status_t prev = WL_NO_SHIELD;
	wl_status_t s = WiFi.status();

	if (s == prev) return;
	prev = s;
	if (s == WL_CONNECTED)
		logf("wifi: connected to %s, ip %s, rssi %d dBm\n",
				WiFi.SSID().c_str(),
				WiFi.localIP().toString().c_str(), WiFi.RSSI());
	else
		/* 1 ssid niet gevonden, 4 mislukt, 5 verbinding weg, 6 niet verbonden */
		logf("wifi: not connected (status %d)\n", (int)s);
}

/* elke 10 s een statusregel op de console */
static void print_status()
{
	if (DBG(DBG_STATUS)) {
		char wifi[40] = "--";

		if (st.wifi_ok)
			snprintf(wifi, sizeof(wifi), "ok (%s, %d dBm)",
					WiFi.localIP().toString().c_str(),
					st.wifi_rssi);
		logf("status: wifi %s | mqtt %s:%d %s | pot %u | gen %s cap %s"
				" | pzem on %s off %s | U %.1f V\n", wifi,
				MQTT_BROKER, MQTT_PORT, st.mqtt_ok ? "ok" : "--",
				st.pot, st.gen_ok ? "ok" : "--",
				st.cap_ok ? "ok" : "--",
				st.ongrid.valid ? "ok" : "--",
				st.offgrid.valid ? "ok" : "--", st.sysv);
	}
	if (DBG(DBG_COND))
		logf("capacitor: C %.4f F (%d cycles), E %+.2f Wh relative to "
				"%.1f V\n", st.cap_farad, capest_samples(),
				st.cap_e_wh, CAP_ZERO_V);
	/* details per meter alleen met 'debug csreg' / 'debug pzem' */
	if (DBG(DBG_CSREG) && meter_gen.ok) meter_gen.report();
	if (DBG(DBG_CSREG) && meter_cap.ok) meter_cap.report();
	/* PZEM's: tellers sinds de start (ok/time-out/te kort/kop/CRC) */
	for (int a = 1; DBG(DBG_PZEM) && a <= PZEM_MAX_ADDR; a++) {
		const struct pzem_stats &p = pzem_stats[a];
		const struct pzem_values &v = a == 1 ? st.ongrid : st.offgrid;

		logf("pzem %d (%s): %s, ok %lu, no reply %lu, "
				"short %lu, header %lu, crc %lu\n", a,
				a == 1 ? "on-grid" : "off-grid",
				v.valid ? "answers" : "--",
				(unsigned long)p.ok, (unsigned long)p.timeout,
				(unsigned long)p.short_rx, (unsigned long)p.bad_hdr,
				(unsigned long)p.bad_crc);
	}
	if (DBG(DBG_WIFI))
		logf("wifi: status %d, ssid %s, channel %d, bssid %s\n",
				(int)WiFi.status(), WiFi.SSID().c_str(),
				WiFi.channel(), WiFi.BSSIDstr().c_str());
}

static void ota_begin()
{
	ArduinoOTA.setHostname(NODE_NAME);
	ArduinoOTA.setPassword(OTA_PASSWORD);
	/* in de veilige stand geen enkele pin aanraken, ook het relais niet */
	ArduinoOTA.onStart([]() { if (board_ok) relay(false); });
	ArduinoOTA.begin();
}

/* systeemspanning = spanning die de CS5460A bij de condensator meet */
static void read_sysv()
{
	float g = meter_gen.ok && meter_gen.valid ? meter_gen.vrms : NAN;
	float c = meter_cap.ok && meter_cap.valid ? meter_cap.vrms : NAN;
	bool bad = false;

	if (!isnan(g) && !isnan(c)) {
		float avg = (g + c)/2;
		float lim = fmaxf(VDIFF_MAX_V, VDIFF_MAX_REL*avg);

		st.sysv = avg;
		bad = fabsf(g - c) > lim;
	} else {
		/* één meter: die dan maar */
		st.sysv = isnan(c) ? g : c;
	}
	if (bad != st.vdiff_bad)
		logf("voltage gen %.2f V, cap %.2f V: %s\n", g, c,
				bad ? "TOO MUCH DIFFERENCE (check divider or meter)" :
				isnan(g) || isnan(c) ? "no comparison anymore" :
				"equal again");
	st.vdiff_bad = bad;
}

/* elke seconde, zoals de display-lambda in de oude config */
static void tick_1s()
{
	if (st.sysv >= 28.7f && !st.timer_active) st.timer_active = true;

	/* laatste bekende meterstand: met de schakelaar uit heeft de on-grid
	 * PZEM geen voeding en antwoordt hij niet; dan blijven trip en tot
	 * staan */
	for (int k = 0; k < 2; k++) {
		struct state::grid_meter &g = k ? st.off : st.on;
		const struct pzem_values &r = k ? st.offgrid : st.ongrid;

		if (!r.valid || !r.energy_ok) continue;
		g.wh = r.energy_wh;
		if (!g.init) {
			g.init = true;
			g.trip0 = g.wh;		/* trip begint na een herstart op 0 */
		}
	}

	if (st.timer_active) {
		/* geen meting: on-grid omvormer veilig uit */
		if (isnan(st.sysv)) relay(false);
		else if (st.sysv > 24) relay(true);
		else if (st.sysv < 21.1f) relay(false);
	}

	/* De klok loopt zolang het relais aan staat, dus tussen de afgesproken
	 * spanningen (aan boven 24 V, uit onder 21.1 V), ook als de on-grid
	 * omvormer met de handschakelaar uit staat. */
	if (st.relay_on) st.seconds++;

	/* mode cv: potmeter bijregelen; en de pieper */
	mode_tick();

	if (DBG(DBG_RPM)) rpm_debug();
}

static void nan_pzem(struct pzem_values *v)
{
	v->valid = false;
	v->voltage = v->current = v->power = v->energy = NAN;
	v->frequency = v->pf = NAN;
	v->energy_ok = false;
}

void setup()
{
	/* eerst kijken of deze build bij dit bord hoort: nog geen pin aanraken */
	board_ok = board_check();

	/* relais uit, voordat er iets anders gebeurt */
	if (board_ok) {
		pinMode(PIN_RELAY, OUTPUT);
		relay(false);
		dump_pins_early();

		/* SPI en potmeter zo vroeg mogelijk: de TPL0501 start zelf op
		 * het midden (0x80) en moet daar zo kort mogelijk blijven.
		 * Gemeld wordt pas als de console er is.  Eerst alle CS-lijnen
		 * hoog voor de bus actief wordt. */
		pinMode(PIN_CS_GEN, OUTPUT);
		digitalWrite(PIN_CS_GEN, HIGH);
		pinMode(PIN_CS_CAP, OUTPUT);
		digitalWrite(PIN_CS_CAP, HIGH);
		/* CS van de potmeter blijft laag tot pot.begin(), zie tpl0501.h */
		digitalWrite(PIN_CS_POT, LOW);
		pinMode(PIN_CS_POT, OUTPUT);
#ifndef BOARD_LCD
		/* het SCK-draadje H8-H10 van het LCD-bord mag hier niet zitten */
		if (bridge_present())
			st.warning = "remove H8-H10!";
#endif
		spi.begin(PIN_SPI_SCK, PIN_SPI_MISO, PIN_SPI_MOSI, -1);
		/* zwakke flanken tegen rinkelen op de lange draden, zie
		 * CS_SPI_DRIVE; na spi.begin(), dat de pinnen instelt */
		gpio_set_drive_capability((gpio_num_t)PIN_SPI_SCK,
				(gpio_drive_cap_t)CS_SPI_DRIVE);
		gpio_set_drive_capability((gpio_num_t)PIN_SPI_MOSI,
				(gpio_drive_cap_t)CS_SPI_DRIVE);

		pot.begin(POT_BOOT_CODE);
		st.pot = POT_BOOT_CODE;
	}

	/* groot genoeg voor 'help' in één keer; logf gooit weg wat niet past */
	Serial.setTxBufferSize(4096);
	Serial.begin(115200);
#if ARDUINO_USB_MODE && ARDUINO_USB_CDC_ON_BOOT
	/* Hangt de USB aan een pc maar luistert er geen terminal, dan loopt
	 * de zendbuffer vol en wacht elke print op een time-out: de firmware
	 * komt dan nauwelijks vooruit.  Met 0 gaat tekst zonder luisteraar
	 * gewoon verloren. */
	Serial.setTxTimeoutMs(0);
#endif
	/* display meteen aan (opstartscherm), niet pas na het wachten op de
	 * monitor hieronder: zonder pc duurt dat wachten de volle 3 s */
	if (board_ok) {
		/* NVS al hier: de helderheid is nodig voor display_begin() */
		prefs.begin("faradfahrrad", false);
		st.brightness = prefs.getUChar("helder", DISP_BRIGHTNESS);
		display_begin();
		display_splash("starting");
	}

	/* USB-CDC: even wachten tot er een monitor luistert, anders is de
	 * opstartlog al voorbij voordat de pc de poort heeft geopend */
	while (!Serial && millis() < 3000) delay(10);
	delay(200);
	logf("Fa(hr)rad start, reset reason %d\n", (int)esp_reset_reason());
	logf("build %s, board %s (MAC %s)\n", BOARD_ID,
			board_found >= 0 ? boards[board_found].id : "unknown", board_mac);
	if (!board_ok) {
		safe_mode_msg();
		wifi_begin();
		ota_begin();
		return;
	}

	nan_pzem(&st.ongrid);
	nan_pzem(&st.offgrid);
	st.gen_v = st.gen_i = st.gen_p = NAN;
	st.cap_v = st.cap_i = st.cap_p = NAN;
	st.p_gen = st.p_stored = st.p_used = NAN;
	st.rpm = 0;


	logf("spi ok, pot: %u (boot value)\n", st.pot);
	if (st.warning)
		logln("WARNING: rows 8 and 10 (F-J) are connected; the "
				"H8-H10 wire is only for the LCD board. GPIO12 "
				"stays an input, but remove the wire.");
	/* offsetkalibratie uit NVS; begin() schrijft hem in de chips */
	/* totaaltellers: zonder bewaarde stand on-grid zoals de oude
	 * firmware (meterstand + TOTAL_OFFSET_WH), off-grid de meterstand */
	st.on.tot0 = prefs.getInt("on_tot0", -(int32_t)TOTAL_OFFSET_WH);
	st.off.tot0 = prefs.getInt("off_tot0", 0);
	debug_begin(&prefs);
	st.pot_rpar = prefs.getFloat("pot_rpar", POT_R_PARALLEL);
	mode_begin(&prefs, pot_write);
	dump_begin(&prefs);
	menu_begin(brightness_set);
	beep_begin();
	meter_gen.voff = prefs.getUInt("gen_voff", 0);
	meter_gen.ioff = prefs.getUInt("gen_ioff", 0);
	meter_cap.voff = prefs.getUInt("cap_voff", 0);
	meter_cap.ioff = prefs.getUInt("cap_ioff", 0);
	{
		struct capest_state cs;

		capest_begin(CAP_FARAD_INIT);
		if (prefs.getBytes("capest", &cs, sizeof(cs)) == sizeof(cs) &&
				capest_set(&cs))
			logf("capest: state from NVS, C = %.4f F (%d cycles)\n",
					capest_farad(), capest_samples());
	}
	st.cap_farad = capest_farad();
	st.cap_e_wh = NAN;
	meter_gen.set_gain(prefs.getFloat("gen_vgain", GEN_VGAIN),
			prefs.getFloat("gen_igain", GEN_IGAIN));
	meter_cap.set_gain(prefs.getFloat("cap_vgain", CAP_VGAIN),
			prefs.getFloat("cap_igain", CAP_IGAIN));
	logf("offsets from NVS: gen V %.5f I %.5f, cap V %.5f I %.5f (FS)\n",
			CS5460A::off_frac(meter_gen.voff),
			CS5460A::off_frac(meter_gen.ioff),
			CS5460A::off_frac(meter_cap.voff),
			CS5460A::off_frac(meter_cap.ioff));
#if AH_TEST == 1
	meter_gen.force_voltage(AH_TEST_VFORCE);
#elif AH_TEST == 2
	meter_cap.force_voltage(AH_TEST_VFORCE);
#endif
	display_splash("meters");
	st.gen_ok = meter_gen.begin(false);
	st.cap_ok = meter_cap.begin(false);
	cs_sync("boot");

	pzem_begin(Serial1, PIN_PZEM_RX, PIN_PZEM_TX);
	touch_begin();
	oled_begin();

	pinMode(PIN_RPM, INPUT_PULLUP);
	attachInterrupt(digitalPinToInterrupt(PIN_RPM), rpm_isr, RISING);

	logln("pzem/rpm ok, starting wifi");
	display_splash("wifi");
	wifi_begin();
	ota_begin();
	scan_begin(pot_set);
	ha_begin(pot_from_ha, console_cmd, brightness_set);
	logln("setup done; 'help' lists the console commands");
}

void loop()
{
	static uint32_t t_1s, t_pzem, t_publish, t_sysv, t_retry, t_status;
	static bool pzem_toggle;
	uint32_t now = millis();

	if (!board_ok) {
		/* veilige stand: alleen OTA, elke 5 s de melding */
		ArduinoOTA.handle();
		wifi_watch();
		if (now - t_status >= 5000) {
			t_status = now;
			safe_mode_msg();
		}
		return;
	}

	ArduinoOTA.handle();
	ha_loop();

	console_poll();
	if (menu_poll()) display_update();
	scan_poll();
	beep_poll();
	wifi_watch();
	st.wifi_ok = WiFi.status() == WL_CONNECTED;
	st.wifi_rssi = st.wifi_ok ? WiFi.RSSI() : 0;

	/* DC-meters: DRDY elke ~1 s, gewoon pollen */
	if (meter_gen.poll()) {
		st.gen_v = meter_gen.vrms;
		/* stroom loopt alleen uit de generator: negatief is ruis of een
		 * fout (shunt verkeerd om, offset); niet meetellen, en melden
		 * als het meer dan ruis is (GEN_I_NEG_WARN, GEN_NEG_CYCLES
		 * cycli achter elkaar) */
		{
			static int neg;
			bool bad;

			if (meter_gen.current < -GEN_I_NEG_WARN) neg++;
			else neg = 0;
			bad = neg >= GEN_NEG_CYCLES;
			if (bad != st.gen_neg)
				logf("gen: %s\n", bad ? "NEGATIVE CURRENT "
						"(check shunt direction or 'cal i')" :
						"current no longer negative");
			st.gen_neg = bad;
			if (bad && neg == GEN_NEG_CYCLES)
				logf("gen: %.3f A\n", meter_gen.current);
		}
		/* onder I_ZERO_A (en negatief) telt als 0 */
		st.gen_i = meter_gen.current >= I_ZERO_A ? meter_gen.current : 0;
		st.gen_p = st.gen_i > 0 && meter_gen.power > 0 ?
			meter_gen.power : 0;
		if (isnan(meter_gen.current)) st.gen_i = NAN;
		if (isnan(meter_gen.power)) st.gen_p = NAN;
		add_wh(&st.gen_wh, st.gen_p, &t_gen_wh, "gen");
		if (DBG(DBG_CS))
			logf("cs gen: %.3f V %.3f A %.2f W status %06lx %s\n",
					st.gen_v, meter_gen.current, meter_gen.power,
					(unsigned long)meter_gen.status,
					CS5460A::flags(meter_gen.status));
#if AH_TEST == 1
		ah_test(meter_gen);
#endif
	}
	if (meter_cap.poll()) {
		st.cap_v = meter_cap.vrms;
		/* |I| onder I_ZERO_A telt als 0 (de capaciteitsschatting
		 * gebruikt de ruwe meting) */
		st.cap_i = fabsf(meter_cap.current) < I_ZERO_A ? 0 :
			meter_cap.current;
		st.cap_p = st.cap_i == 0 ? 0 : meter_cap.power;
		add_wh(&st.cap_wh, st.cap_p, &t_cap_wh, "cap");
		if (DBG(DBG_CS))
			logf("cs cap: %.3f V %.3f A %.2f W status %06lx %s\n",
					st.cap_v, st.cap_i, st.cap_p,
					(unsigned long)meter_cap.status,
					CS5460A::flags(meter_cap.status));
		cap_cycle();
#if AH_TEST == 2
		ah_test(meter_cap);
#endif
	}
	/* niet gevonden bij opstarten (bijv. 5V-kant nog niet gevoed)? later opnieuw */
	if (now - t_retry >= 10000) {
		t_retry = now;
		if ((!meter_gen.ok && (st.gen_ok = meter_gen.begin(false))) |
				(!meter_cap.ok && (st.cap_ok = meter_cap.begin(false))))
			cs_sync("meter found");
	}

	/* een meter herstart (poll) of tijd voor de periodieke
	 * hersynchronisatie: beide samen opnieuw starten.  Periodiek alleen
	 * vlak na een meetcyclus van beide, dan valt er bijna niets weg. */
	if (meter_gen.restart_pending || meter_cap.restart_pending) {
		cs_sync("meter restarted");
	} else if (CS_RESYNC_S && now - t_sync >= CS_RESYNC_S*1000UL &&
			((now - t_gen_wh < 100 && now - t_cap_wh < 100) ||
			 now - t_sync >= CS_RESYNC_S*1000UL + 10000)) {
		cs_sync("periodic");
	}

	if (now - t_sysv >= 250) {
		t_sysv = now;
		read_sysv();
		st.rpm = rpm_get();
		dump_poll(st.sysv);
	}

	/* PZEM's om de beurt, elk 1x per seconde */
	if (now - t_pzem >= 500) {
		t_pzem = now;
		pzem_toggle = !pzem_toggle;
		if (pzem_toggle) pzem_read(1, &st.ongrid);
		else pzem_read(2, &st.offgrid);
	}

	if (now - t_1s >= 1000) {
		t_1s += 1000;
		if (now - t_1s >= 1000) t_1s = now;	/* niet inhalen na hapering */
		tick_1s();
		display_update();
		oled_update();
	}

	if (now - t_publish >= 2000) {
		t_publish = now;
		ha_publish_states();
	}

	if (now - t_status >= 10000) {
		t_status = now;
		print_status();
	}

	delay(2);
}
