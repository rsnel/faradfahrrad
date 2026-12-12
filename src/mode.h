/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Rik Snel */
#pragma once
/*
 * Regelmodus van de on-grid omvormer.
 *
 *   vrij  de fietser (of HA, of een scan) bepaalt de potmeter; de fietser
 *         let zelf op de spanning.  De pieper waarschuwt alleen boven
 *         CAP_FULL_V.
 *   cv    constante spanning: boven het instelpunt gaat de on-grid
 *         omvormer omhoog, eronder omlaag (PI-regelaar op het vermogen).
 *         Het gewenste vermogen gaat via de omvormertabel naar een
 *         potmetercode, want de omvormer reageert sterk niet-lineair.
 *         Kan alleen met een tabel.  Staat de omvormer al op zijn maximum
 *         en is de spanning toch te hoog, of op 0 en de spanning te laag,
 *         dan piept hij.
 *
 * De omvormertabel (potmetercode -> on-grid vermogen) komt uit een scan
 * ('tabel neem') of met de hand ('tabel zet'), en staat in NVS.
 *
 * NOG NIET BEPROEFD: de regelparameters CV_KP/CV_KI zijn een eerste gok.
 */
#include <stdint.h>
#include <Preferences.h>

enum mode { MODE_FREE, MODE_CV };

void mode_begin(Preferences *prefs, void (*set_pot)(uint8_t code, bool log));
bool mode_cmd(const char *c);	/* "modus ..." en "tabel ...": true = herkend */
void mode_tick();		/* 1x per seconde, na de relaisregeling */
enum mode mode_get();
bool mode_owns_pot();		/* cv: HA en scan blijven van de potmeter af */
const char *mode_status();	/* regel voor het display (cv), of NULL */
const char *mode_complaint();	/* melding voor de fietser, of NULL */

/* door scan.cpp: meetpunten van de laatste scan, voor 'tabel neem' */
void table_scan_clear();
void table_scan_add(uint8_t code, float watt);
