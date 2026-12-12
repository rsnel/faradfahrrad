/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Rik Snel */
#pragma once

void display_begin();
void display_brightness(uint8_t level);	/* 0..255 */
void display_splash(const char *msg);	/* opstartscherm met statusregel */
void display_update();	/* 1x per seconde aanroepen */
