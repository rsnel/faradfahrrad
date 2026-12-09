/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Rik Snel */
#pragma once
#include <stdint.h>

/* callback als Home Assistant de slider verzet */
typedef void (*pot_cb_t)(uint8_t code);

void ha_begin(pot_cb_t cb);
void ha_loop();			/* vaak aanroepen: (her)verbinden en berichten */
void ha_publish_states();	/* alle sensorwaarden */
void ha_publish_pot();
