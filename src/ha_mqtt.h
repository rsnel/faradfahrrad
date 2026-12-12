/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Rik Snel */
#pragma once
#include <stdint.h>

/* callback als Home Assistant de slider verzet */
typedef void (*pot_cb_t)(uint8_t code);

/* callback voor een consolecommando via MQTT (faradfahrrad/console/in) */
typedef void (*cmd_cb_t)(const char *cmd);

/* callback als Home Assistant de helderheid van het display verzet */
typedef void (*bright_cb_t)(uint8_t level);

void ha_begin(pot_cb_t cb, cmd_cb_t cmd, bright_cb_t bright);
void ha_loop();			/* vaak aanroepen: (her)verbinden en berichten */
void ha_publish_states();	/* alle sensorwaarden */
void ha_publish_pot();
void ha_publish_brightness();
void ha_publish_debug(int s);	/* stand van een debugschakelaar */
