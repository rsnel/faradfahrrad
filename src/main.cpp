/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Rik Snel */
/*
 * Fa(hr)rad -- hometrainer met 3-fase dynamo, nu op een T-Display-S3.
 *
 * Functioneel gelijk aan de oude ESPHome-config op de ESP8266:
 *  - systeemspanning, toerental, wifi-sterkte, 2x PZEM-004T (on/off-grid)
 *  - trip-timer die start bij >= 28.7 V, off-grid relais met hysterese
 *    24 V aan / 21.1 V uit zolang de timer loopt
 *  - trip- en totaalteller op basis van de on-grid PZEM
 * Nieuw:
 *  - 2x CS5460A op de DC-kant (na gelijkrichter en bij condensator)
 *  - TPL0501 digitale potmeter voor de on-grid omvormer, met slider in HA
 *    (vervangt de servo)
 */
#include <Arduino.h>
#include <esp_system.h>
#include <WiFi.h>
#include <SPI.h>
#include <ArduinoOTA.h>
#include "config.h"
#include "secrets.h"
#include "state.h"
#include "cs5460a.h"
#include "tpl0501.h"
#include "pzem.h"
#include "display.h"
#include "ha_mqtt.h"

struct state st;

static SPIClass spi(HSPI);	/* SPI3; SPI2 is voor het AMOLED-display */
static CS5460A meter_gen(spi, PIN_CS_GEN, GEN_VGAIN, GEN_IGAIN, GEN_GAIN50);
static CS5460A meter_cap(spi, PIN_CS_CAP, CAP_VGAIN, CAP_IGAIN, CAP_GAIN50);
static TPL0501 pot(spi, PIN_CS_POT);

/* ---- toerental, zoals ESPHome pulse_meter ---- */
static volatile uint32_t rpm_last_edge;		/* µs, laatst geaccepteerde flank */
static volatile uint32_t rpm_period;		/* µs, 0 = nog geen */
static volatile uint32_t rpm_pulses;

static void IRAM_ATTR rpm_isr()
{
	uint32_t now = micros();
	uint32_t dt = now - rpm_last_edge;

	if (rpm_period == 0 && rpm_last_edge == 0) {	/* allereerste flank */
		rpm_last_edge = now;
		rpm_pulses++;
		return;
	}
	if (dt < RPM_FILTER_US) return;		/* internal_filter 333 ms */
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

/* ---- relais, actief laag (was D0 inverted) ---- */
static void relay(bool on)
{
	st.relay_on = on;
	digitalWrite(PIN_RELAY, on ? LOW : HIGH);
}

static void pot_set(uint8_t code)
{
	pot.set(code);
	st.pot = code;
	ha_publish_pot();
	Serial.printf("pot: %u\n", code);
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
	Serial.printf("ah-test: V %.4f  Irms %.4f A  P %.4f W  P/V %.4f A  "
			"%.6f Ah\n", m.vrms, m.irms, m.power, iavg, ah);
}
#endif

/* wifi-wijzigingen meteen melden */
static void wifi_watch()
{
	static wl_status_t prev = WL_NO_SHIELD;
	wl_status_t s = WiFi.status();

	if (s == prev) return;
	prev = s;
	if (s == WL_CONNECTED)
		Serial.printf("wifi: verbonden met %s, ip %s, rssi %d dBm\n",
				WiFi.SSID().c_str(),
				WiFi.localIP().toString().c_str(), WiFi.RSSI());
	else
		/* 1 ssid niet gevonden, 4 mislukt, 5 verbinding weg, 6 niet verbonden */
		Serial.printf("wifi: niet verbonden (status %d)\n", (int)s);
}

/* elke 10 s een statusregel op de console */
static void print_status()
{
	Serial.printf("status: wifi %s",
			st.wifi_ok ? "ok" : "--");
	if (st.wifi_ok)
		Serial.printf(" (%s, %d dBm)",
				WiFi.localIP().toString().c_str(), st.wifi_rssi);
	Serial.printf(" | mqtt %s:%d %s | pot %u | gen %s cap %s | U %.1f V\n",
			MQTT_BROKER, MQTT_PORT, st.mqtt_ok ? "ok" : "--",
			st.pot, st.gen_ok ? "ok" : "--", st.cap_ok ? "ok" : "--",
			st.sysv);
}

static void ota_begin()
{
	ArduinoOTA.setHostname(NODE_NAME);
	ArduinoOTA.setPassword(OTA_PASSWORD);
	ArduinoOTA.onStart([]() { relay(false); });
	ArduinoOTA.begin();
}

/* systeemspanning = spanning die de CS5460A bij de condensator meet */
static void read_sysv()
{
	st.sysv = meter_cap.ok && meter_cap.valid ? meter_cap.vrms : NAN;
}

/* elke seconde, zoals de display-lambda in de oude config */
static void tick_1s()
{
	if (st.sysv >= 28.7f && !st.timer_active) st.timer_active = true;

	if (!st.start_energy_init && st.ongrid.valid && !isnan(st.ongrid.energy)) {
		st.start_energy_init = true;
		st.start_energy = st.ongrid.energy;
	}

	if (st.timer_active) {
		st.seconds++;
		/* geen meting: off-grid omvormer veilig uit */
		if (isnan(st.sysv)) relay(false);
		else if (st.sysv > 24) relay(true);
		else if (st.sysv < 21.1f) relay(false);
	}
}

static void nan_pzem(struct pzem_values *v)
{
	v->valid = false;
	v->voltage = v->current = v->power = v->energy = NAN;
	v->frequency = v->pf = NAN;
}

void setup()
{
	/* relais eerst uit, voordat er iets anders gebeurt */
	pinMode(PIN_RELAY, OUTPUT);
	relay(false);

	Serial.begin(115200);
	/* USB-CDC: even wachten tot er een monitor luistert, anders is de
	 * opstartlog al voorbij voordat de pc de poort heeft geopend */
	while (!Serial && millis() < 3000) delay(10);
	delay(200);
	Serial.printf("Fa(hr)rad start, reset reason %d\n", (int)esp_reset_reason());

	nan_pzem(&st.ongrid);
	nan_pzem(&st.offgrid);
	st.gen_v = st.gen_i = st.gen_p = NAN;
	st.cap_v = st.cap_i = st.cap_p = NAN;
	st.rpm = 0;

	Serial.println("display_begin");
	display_begin();
	Serial.println("display ok");

	/* alle CS-lijnen hoog voor de bus actief wordt */
	pinMode(PIN_CS_GEN, OUTPUT);
	digitalWrite(PIN_CS_GEN, HIGH);
	pinMode(PIN_CS_CAP, OUTPUT);
	digitalWrite(PIN_CS_CAP, HIGH);
	/* CS van de potmeter blijft laag tot pot.begin(), zie tpl0501.h */
	digitalWrite(PIN_CS_POT, LOW);
	pinMode(PIN_CS_POT, OUTPUT);
	spi.begin(PIN_SPI_SCK, PIN_SPI_MISO, PIN_SPI_MOSI, -1);
	Serial.println("spi ok");

	pot.begin(POT_BOOT_CODE);
	st.pot = POT_BOOT_CODE;
	Serial.printf("pot: %u (opstartwaarde)\n", st.pot);
#if AH_TEST == 1
	meter_gen.force_voltage(AH_TEST_VFORCE);
#elif AH_TEST == 2
	meter_cap.force_voltage(AH_TEST_VFORCE);
#endif
	st.gen_ok = meter_gen.begin();
	st.cap_ok = meter_cap.begin();

	pzem_begin(Serial1, PIN_PZEM_RX, PIN_PZEM_TX);

	pinMode(PIN_RPM, INPUT_PULLUP);
	attachInterrupt(digitalPinToInterrupt(PIN_RPM), rpm_isr, RISING);

	Serial.println("pzem/rpm ok, wifi starten");
	wifi_begin();
	ota_begin();
	ha_begin(pot_set);
	Serial.println("setup klaar");
}

void loop()
{
	static uint32_t t_1s, t_pzem, t_publish, t_sysv, t_retry, t_status;
	static bool pzem_toggle;
	uint32_t now = millis();

	ArduinoOTA.handle();
	ha_loop();

	wifi_watch();
	st.wifi_ok = WiFi.status() == WL_CONNECTED;
	st.wifi_rssi = st.wifi_ok ? WiFi.RSSI() : 0;

	/* DC-meters: DRDY elke ~1 s, gewoon pollen */
	if (meter_gen.poll()) {
		st.gen_v = meter_gen.vrms;
		st.gen_i = meter_gen.current;
		st.gen_p = meter_gen.power;
#if AH_TEST == 1
		ah_test(meter_gen);
#endif
	}
	if (meter_cap.poll()) {
		st.cap_v = meter_cap.vrms;
		st.cap_i = meter_cap.current;
		st.cap_p = meter_cap.power;
#if AH_TEST == 2
		ah_test(meter_cap);
#endif
	}
	/* niet gevonden bij opstarten (bijv. 5V-kant nog niet gevoed)? later opnieuw */
	if (now - t_retry >= 10000) {
		t_retry = now;
		if (!meter_gen.ok) st.gen_ok = meter_gen.begin();
		if (!meter_cap.ok) st.cap_ok = meter_cap.begin();
	}

	if (now - t_sysv >= 250) {
		t_sysv = now;
		read_sysv();
		st.rpm = rpm_get();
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
