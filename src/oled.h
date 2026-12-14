/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Rik Snel */
#pragma once
/*
 * Het oude geel/blauwe I2C-display (SSD1306 128x64, OLED_ADDR) als
 * tweede scherm: bovenaan (geel, 16 px) "Power brief (W)", daaronder
 * (blauw) vier kwadranten generated, stored, used, AC out.
 */
void oled_begin();		/* zoekt het display; zonder display niets */
void oled_update();		/* 1x per seconde */
bool oled_present();
