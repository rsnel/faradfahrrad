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
 *   last  constante last: het verbruik (opgewekt min opslag, dus on-grid
 *         plus off-grid plus verliezen) blijft op het instelpunt doordat
 *         de on-grid omvormer bijregelt (I-regelaar op het verbruik).  De
 *         fietser moet dat vermogen leveren: zakt de spanning onder
 *         CL_V_LOW, dan piept hij laag.  Is de last al met de omvormer op
 *         zijn laagste stand te hoog (off-grid verbruikt meer dan het
 *         instelpunt, of de omvormer levert op code 0 nog vermogen), dan
 *         staat er "min. te hoog!"; kan de omvormer niet meer opnemen,
 *         dan "max. bereikt!".  Ook alleen met een tabel.
 *
 * De omvormertabel (potmetercode -> on-grid vermogen) komt uit een scan
 * ('tabel neem') of met de hand ('tabel zet'), en staat in NVS.
 *
 * NOG NIET BEPROEFD: de regelparameters (CV_*, CL_*) zijn een eerste gok.
 */
#include <stdint.h>
#include <Preferences.h>

enum mode { MODE_FREE, MODE_CV, MODE_CL };

void mode_begin(Preferences *prefs, void (*set_pot)(uint8_t code, bool log));
bool mode_cmd(const char *c);	/* "modus ..." en "tabel ...": true = herkend */
void mode_tick();		/* 1x per seconde, na de relaisregeling */
enum mode mode_get();
float mode_cv_setpoint();	/* V */
float mode_cl_setpoint();	/* W */
bool mode_table_ok();		/* cv en last mogelijk */
/* gevraagd on-grid vermogen in W: vrij uit de tabel bij de huidige
 * potmeterstand, cv/last het doel van de regelaar; NAN zonder tabel */
float mode_inverter_request();
/* één stap omhoog (+1) of omlaag (-1) van wat de modus regelt: vrij het
 * on-grid vermogen (10 W; zonder tabel 8 potmetercodes), cv het
 * instelpunt (0.5 V), last het instelpunt (10 W) */
void mode_step(int dir);
bool mode_owns_pot();		/* cv/last: HA en scan blijven van de potmeter af */
const char *mode_status();	/* modus en doel: "cv 28.0V", "last 150W",
				 * "vrij 120W" (zonder tabel "vrij pot 16") */
const char *mode_complaint();	/* melding voor de fietser (piept), of NULL */
const char *mode_warning();	/* melding over de regeling (piept niet) */

/* door scan.cpp: meetpunten van de laatste scan, voor 'tabel neem' */
void table_scan_clear();
void table_scan_add(uint8_t code, float watt);
