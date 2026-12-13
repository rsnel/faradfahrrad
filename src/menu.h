/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Rik Snel */
#pragma once
/*
 * Instellingenscherm op het touchscreen: modus (vrij/cv/last), het
 * instelpunt van cv (V) of last (W), en de helderheid.  Open en dicht met
 * de knop bovenaan het touchscreen (of 'menu' op de console); na
 * MENU_TIMEOUT_MS zonder aanraking vanzelf dicht.  Wijzigingen gaan
 * meteen in, via dezelfde weg als de consolecommando's (dus ook NVS en
 * Home Assistant).
 */
#include <stdint.h>

enum menu_btn {
	MB_FREE, MB_CV, MB_CL,		/* modus */
	MB_SET_DN, MB_SET_UP,		/* instelpunt */
	MB_BR_DN, MB_BR_UP,		/* helderheid */
	MB_N
};

/* knoppen in display-eenheden (128 breed), randen inclusief */
struct menu_rect {
	int16_t x0, y0, x1, y1;
};
extern const struct menu_rect menu_rect[MB_N];

void menu_begin(void (*brightness)(uint8_t level));
bool menu_poll();		/* elke loop(); true = scherm opnieuw tekenen */
bool menu_is_open();
void menu_toggle();		/* console 'menu' */
int menu_pressed();		/* ingedrukte knop, of -1 */
