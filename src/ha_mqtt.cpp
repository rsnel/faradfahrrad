/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Rik Snel */
#include <WiFi.h>
#include <PubSubClient.h>
#include "log.h"
#include "config.h"
#include "secrets.h"
#include "state.h"
#include "ha_mqtt.h"
#include "debug.h"

#define TOPIC_BASE	NODE_NAME
#define TOPIC_AVAIL	TOPIC_BASE "/status"
#define TOPIC_POT_CMD	TOPIC_BASE "/number/pot/command"
#define TOPIC_POT_STATE	TOPIC_BASE "/number/pot/state"
#define TOPIC_BRIGHT_CMD	TOPIC_BASE "/number/brightness/command"
#define TOPIC_BRIGHT_STATE	TOPIC_BASE "/number/brightness/state"
#define TOPIC_HA_STATUS	"homeassistant/status"
#define TOPIC_CON_IN	TOPIC_BASE "/console/in"
#define TOPIC_CON_OUT	TOPIC_BASE "/console/out"

static WiFiClient net;
static PubSubClient mqtt(net);
static pot_cb_t pot_cb;
static cmd_cb_t cmd_cb;
static bright_cb_t bright_cb;
static uint32_t last_attempt;
static bool need_discovery;

struct ha_sensor {
	const char *id;		/* object_id, ook in het topic */
	const char *name;
	const char *unit;
	const char *dev_class;	/* NULL = geen */
	const char *state_class;
	int decimals;
	const float *val;
};

static float f_rpm, f_rssi;	/* omgerekend uit st bij publiceren */

/* namen gelijk aan de oude ESPHome-config waar mogelijk */
static const struct ha_sensor sensors[] = {
	{ "system_voltage", "System voltage", "V", "voltage", "measurement", 2, &st.sysv },
	{ "generator_rpm", "Generator rpm", "rpm", NULL, "measurement", 0, &f_rpm },
	{ "wifi_signal", "WiFi Signal Sensor", "dBm", "signal_strength", "measurement", 0, &f_rssi },

	{ "ff_current", "FF Current", "A", "current", "measurement", 3, &st.ongrid.current },
	{ "ff_voltage", "FF Voltage", "V", "voltage", "measurement", 1, &st.ongrid.voltage },
	{ "ff_power", "FF Power", "W", "power", "measurement", 1, &st.ongrid.power },
	{ "ff_generated", "FF Generated", "kWh", "energy", "total_increasing", 3, &st.ongrid.energy },
	{ "ff_frequency", "FF Frequency", "Hz", "frequency", "measurement", 1, &st.ongrid.frequency },
	{ "ff_power_factor", "FF Power Factor", NULL, "power_factor", "measurement", 2, &st.ongrid.pf },

	{ "offgrid_current", "Off-grid Current", "A", "current", "measurement", 3, &st.offgrid.current },
	{ "offgrid_voltage", "Off-grid Voltage", "V", "voltage", "measurement", 1, &st.offgrid.voltage },
	{ "offgrid_power", "Off-grid Power", "W", "power", "measurement", 1, &st.offgrid.power },
	{ "offgrid_generated", "Off-grid Generated", "kWh", "energy", "total_increasing", 3, &st.offgrid.energy },
	{ "offgrid_frequency", "Off-grid Frequency", "Hz", "frequency", "measurement", 1, &st.offgrid.frequency },
	{ "offgrid_power_factor", "Off-grid Power Factor", NULL, "power_factor", "measurement", 2, &st.offgrid.pf },

	{ "dc_gen_voltage", "DC Rectifier Voltage", "V", "voltage", "measurement", 2, &st.gen_v },
	{ "dc_gen_current", "DC Rectifier Current", "A", "current", "measurement", 3, &st.gen_i },
	{ "dc_gen_power", "DC Rectifier Power", "W", "power", "measurement", 1, &st.gen_p },
	{ "dc_cap_voltage", "DC Capacitor Voltage", "V", "voltage", "measurement", 2, &st.cap_v },
	{ "dc_cap_current", "DC Capacitor Current", "A", "current", "measurement", 3, &st.cap_i },
	{ "dc_cap_power", "DC Capacitor Power", "W", "power", "measurement", 1, &st.cap_p },
	{ "cap_energy", "Capacitor Energy", "Wh", "energy", "measurement", 2, &st.cap_e_wh },
	{ "power_generated", "Power Generated", "W", "power", "measurement", 1, &st.p_gen },
	{ "power_stored", "Power Stored", "W", "power", "measurement", 1, &st.p_stored },
	{ "power_used", "Power Used", "W", "power", "measurement", 1, &st.p_used },
	{ "cap_farad", "Capacitor Capacitance", "F", NULL, "measurement", 3, &st.cap_farad },
};
#define N_SENSORS (sizeof(sensors)/sizeof(sensors[0]))

static const char dev_json[] =
	"\"dev\":{\"ids\":[\"" NODE_NAME "\"],\"name\":\"Fa(hr)rad\","
	"\"mdl\":\"T-Display-S3\",\"mf\":\"home-made\"},"
	"\"avty_t\":\"" TOPIC_AVAIL "\"";

static void publish_discovery()
{
	char topic[128], payload[640];
	size_t i;

	for (i = 0; i < N_SENSORS; i++) {
		const struct ha_sensor *s = &sensors[i];
		int n;

		snprintf(topic, sizeof(topic),
				"homeassistant/sensor/" NODE_NAME "/%s/config", s->id);
		n = snprintf(payload, sizeof(payload),
				"{\"name\":\"%s\",\"uniq_id\":\"" NODE_NAME "_%s\","
				"\"stat_t\":\"" TOPIC_BASE "/sensor/%s/state\","
				"\"stat_cla\":\"%s\",\"sug_dsp_prc\":%d,",
				s->name, s->id, s->id, s->state_class, s->decimals);
		if (s->unit)
			n += snprintf(payload + n, sizeof(payload) - n,
					"\"unit_of_meas\":\"%s\",", s->unit);
		if (s->dev_class)
			n += snprintf(payload + n, sizeof(payload) - n,
					"\"dev_cla\":\"%s\",", s->dev_class);
		snprintf(payload + n, sizeof(payload) - n, "%s}", dev_json);
		mqtt.publish(topic, payload, true);
	}

	snprintf(payload, sizeof(payload),
			"{\"name\":\"Inverter potmeter\","
			"\"uniq_id\":\"" NODE_NAME "_pot\","
			"\"cmd_t\":\"" TOPIC_POT_CMD "\","
			"\"stat_t\":\"" TOPIC_POT_STATE "\","
			"\"min\":0,\"max\":255,\"step\":1,\"mode\":\"slider\","
			"\"ic\":\"mdi:knob\",%s}", dev_json);
	mqtt.publish("homeassistant/number/" NODE_NAME "/pot/config",
			payload, true);

	snprintf(payload, sizeof(payload),
			"{\"name\":\"Display brightness\","
			"\"uniq_id\":\"" NODE_NAME "_brightness\","
			"\"cmd_t\":\"" TOPIC_BRIGHT_CMD "\","
			"\"stat_t\":\"" TOPIC_BRIGHT_STATE "\","
			"\"min\":0,\"max\":255,\"step\":1,\"mode\":\"slider\","
			"\"ent_cat\":\"config\","
			"\"ic\":\"mdi:brightness-6\",%s}", dev_json);
	mqtt.publish("homeassistant/number/" NODE_NAME "/brightness/config",
			payload, true);

	/* dumplast: aan door de firmware / door de hardware (comparator) */
	{
		static const char *const ids[2] = { "dump_firmware", "dump_hardware" };
		static const char *const names[2] = { "Dump load (firmware)",
			"Dump load (hardware)" };

		for (int k = 0; k < 2; k++) {
			snprintf(topic, sizeof(topic), "homeassistant/binary_sensor/"
					NODE_NAME "/%s/config", ids[k]);
			snprintf(payload, sizeof(payload),
					"{\"name\":\"%s\","
					"\"uniq_id\":\"" NODE_NAME "_%s\","
					"\"stat_t\":\"" TOPIC_BASE "/binary_sensor/%s/state\","
					"\"dev_cla\":\"%s\","
					"\"ic\":\"mdi:heat-wave\",%s}", names[k], ids[k],
					ids[k], k ? "problem" : "running", dev_json);
			mqtt.publish(topic, payload, true);
		}
	}

	/* oude naam van de debugschakelaar 'capacitor': entiteit weghalen */
	mqtt.publish("homeassistant/switch/" NODE_NAME "/debug_condensator/config",
			"", true);

	/* een schakelaar per debug-subsysteem */
	for (int s = 0; s < DBG_N; s++) {
		const char *nm = debug_name(s);

		snprintf(topic, sizeof(topic), "homeassistant/switch/" NODE_NAME
				"/debug_%s/config", nm);
		snprintf(payload, sizeof(payload),
				"{\"name\":\"%s\","
				"\"uniq_id\":\"" NODE_NAME "_debug_%s\","
				"\"cmd_t\":\"" TOPIC_BASE "/switch/debug_%s/command\","
				"\"stat_t\":\"" TOPIC_BASE "/switch/debug_%s/state\","
				"\"ent_cat\":\"config\","
				"\"ic\":\"mdi:bug\",%s}", debug_label(s), nm,
				nm, nm, dev_json);
		mqtt.publish(topic, payload, true);
	}
}

static void on_message(char *topic, uint8_t *payload, unsigned int len)
{
	char buf[64];
	long v;

	if (len >= sizeof(buf)) return;
	/* eerst kopiëren: publiceren vanuit de callback hergebruikt de
	 * buffer van PubSubClient */
	memcpy(buf, payload, len);
	buf[len] = '\0';

	if (DBG(DBG_MQTT) && strcmp(topic, TOPIC_CON_IN))
		logf("mqtt in: %s = %s\n", topic, buf);

	if (!strncmp(topic, TOPIC_BASE "/switch/debug_",
				sizeof(TOPIC_BASE "/switch/debug_") - 1)) {
		const char *nm = topic + sizeof(TOPIC_BASE "/switch/debug_") - 1;

		for (int s = 0; s < DBG_N; s++) {
			size_t l = strlen(debug_name(s));

			if (!strncmp(nm, debug_name(s), l) &&
					!strcmp(nm + l, "/command"))
				debug_set(s, !strcmp(buf, "ON"));
		}
	} else if (!strcmp(topic, TOPIC_CON_IN)) {
		/* regeleinde van mosquitto_pub -l e.d. eraf */
		while (len && (buf[len - 1] == '\n' || buf[len - 1] == '\r'))
			buf[--len] = '\0';
		/* geen echo: de client toont het commando zelf */
		if (cmd_cb) cmd_cb(buf);
	} else if (!strcmp(topic, TOPIC_POT_CMD)) {
		v = lroundf(atof(buf));
		if (v < 0) v = 0;
		if (v > 255) v = 255;
		if (pot_cb) pot_cb((uint8_t)v);
	} else if (!strcmp(topic, TOPIC_BRIGHT_CMD)) {
		v = lroundf(atof(buf));
		if (v < 0) v = 0;
		if (v > 255) v = 255;
		if (bright_cb) bright_cb((uint8_t)v);
	} else if (!strcmp(topic, TOPIC_HA_STATUS) && !strcmp(buf, "online")) {
		need_discovery = true;	/* HA is herstart */
	}
}

void ha_begin(pot_cb_t cb, cmd_cb_t cmd, bright_cb_t bright)
{
	pot_cb = cb;
	cmd_cb = cmd;
	bright_cb = bright;
	mqtt.setServer(MQTT_BROKER, MQTT_PORT);
	mqtt.setBufferSize(768);
	mqtt.setCallback(on_message);
}

void ha_loop()
{
	if (WiFi.status() != WL_CONNECTED) {
		st.mqtt_ok = false;
		return;
	}
	if (!mqtt.connected()) {
		st.mqtt_ok = false;
		if (millis() - last_attempt < 5000) return;
		last_attempt = millis();
		logf("mqtt: connecting to %s:%d\n", MQTT_BROKER, MQTT_PORT);
		if (!mqtt.connect(NODE_NAME, MQTT_USER[0] ? MQTT_USER : NULL,
				MQTT_PASSWORD[0] ? MQTT_PASSWORD : NULL,
				TOPIC_AVAIL, 0, true, "offline")) {
			/* state: -4 timeout, -2 geen verbinding, 4/5 login geweigerd */
			logf("mqtt: failed, state %d\n", mqtt.state());
			return;
		}
		logln("mqtt: connected");
		mqtt.publish(TOPIC_AVAIL, "online", true);
		mqtt.subscribe(TOPIC_POT_CMD);
		mqtt.subscribe(TOPIC_BRIGHT_CMD);
		mqtt.subscribe(TOPIC_BASE "/switch/+/command");
		mqtt.subscribe(TOPIC_HA_STATUS);
		mqtt.subscribe(TOPIC_CON_IN);
		need_discovery = true;
	}
	st.mqtt_ok = true;
	if (need_discovery) {
		need_discovery = false;
		publish_discovery();
		ha_publish_pot();
		ha_publish_brightness();
		for (int s = 0; s < DBG_N; s++) ha_publish_debug(s);
	}
	mqtt.loop();

	/* console-uitvoer naar MQTT, een paar regels per keer */
	{
		char line[200];
		int i;

		for (i = 0; i < 8 && mqtt.connected() &&
				log_next_line(line, sizeof(line)); i++)
			mqtt.publish(TOPIC_CON_OUT, line);
	}
}

void ha_publish_states()
{
	char topic[96], val[24];
	size_t i;

	if (!mqtt.connected()) return;

	f_rpm = st.rpm;
	f_rssi = st.wifi_ok ? st.wifi_rssi : NAN;

	mqtt.publish(TOPIC_BASE "/binary_sensor/dump_firmware/state",
			st.dump_fw ? "ON" : "OFF");
	if (PIN_DUMP_SENSE >= 0)
		mqtt.publish(TOPIC_BASE "/binary_sensor/dump_hardware/state",
				st.dump_hw ? "ON" : "OFF");

	for (i = 0; i < N_SENSORS; i++) {
		float v = *sensors[i].val;

		if (isnan(v)) continue;		/* niets sturen i.p.v. onzin */
		snprintf(topic, sizeof(topic), TOPIC_BASE "/sensor/%s/state",
				sensors[i].id);
		snprintf(val, sizeof(val), "%.*f", sensors[i].decimals, v);
		mqtt.publish(topic, val);
	}
}

void ha_publish_pot()
{
	char val[8];

	if (!mqtt.connected()) return;
	snprintf(val, sizeof(val), "%u", st.pot);
	mqtt.publish(TOPIC_POT_STATE, val, true);
}

void ha_publish_brightness()
{
	char val[8];

	if (!mqtt.connected()) return;
	snprintf(val, sizeof(val), "%u", st.brightness);
	mqtt.publish(TOPIC_BRIGHT_STATE, val, true);
}

void ha_publish_debug(int s)
{
	char topic[96];

	if (!mqtt.connected()) return;
	snprintf(topic, sizeof(topic), TOPIC_BASE "/switch/debug_%s/state",
			debug_name(s));
	mqtt.publish(topic, DBG(s) ? "ON" : "OFF", true);
}
