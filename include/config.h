/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Rik Snel */
#pragma once

/*
 * Pinmap LilyGO T-Display-S3 AMOLED (1.91", RM67162), zoals bedraad op de
 * breadboard (rijnummers zoals op de breadboard gedrukt; USB-C wijst naar
 * rij 1).  14 pinnen per kant, rij 3 t/m 16:
 *
 *   helft F-J (5V-kant):  3:16 4:VSYS 5:VSYS 6:GND 7:15 8:14 9:13 10:12
 *                         11:11 12:10 13:3 14:2 15:1 16:3V3
 *   helft A-E (3V3-kant): 3:39 4:3V3 5:3V3 6:GND 7:GND 8:40 9:41 10:42
 *                         11:43 12:44 13:45 14:46 15:GND 16:GND
 *
 * Intern (niet op de header): display QSPI 6 (CS), 47 (CLK), 18, 7, 48, 5
 * (D0-D3), 17 (RST), 9 (display-voeding volgens LovyanGFX), 8 (SDO);
 * GPIO38 LED of display-enable;
 * GPIO4 accuspanning; GPIO0 BOOT, GPIO21 gebruikersknop.
 *
 * Modules (SPI-pinnen allemaal op helft F-J):
 *   CS5460A #1 rij 30-37 (RST 30, CS 31, SDI 32, SDO 33, SLK 34)
 *   CS5460A #2 rij 45-52 (RST 45, CS 46, SDI 47, SDO 48, SLK 49)
 *   TPL0501    rij 59-61 (CS 59, DIN 60, SCLK 61; L/W/H op helft A-E)
 *   schema: docs/wiring.svg, breadboard: docs/breadboard.svg
 */

/* ---- SPI (zo bedraad) ---- */
#define PIN_SPI_SCK     2    /* rij 14 -> SLK rij 34, 49, SCLK 61 */
#define PIN_SPI_MOSI   10    /* rij 12 -> SDI rij 32, 47, DIN 60 */
#define PIN_SPI_MISO    3    /* rij 13 <- SDO rij 33, 48 */
#define PIN_CS_GEN     11    /* rij 11 -> CS5460A #1 (rij 31); wissel met
                                PIN_CS_CAP als #1 bij de condensator zit */
#define PIN_CS_CAP     45    /* rij 13 (A-E) -> oranje C13-C43 -> CS5460A #2
                                (rij 46).  Strapping (flashspanning): mag bij
                                reset NIET hoog getrokken worden, dus geen
                                pull-up op deze CS (ook niet op de module!) */
#define PIN_CS_POT     46    /* rij 14 (A-E) -> geel B14-B54 -> TPL0501
                                (rij 59).  Strapping alleen in downloadmodus;
                                interne pull-down houdt CS laag tijdens reset,
                                dan verandert de wiper niet.  Geen pull-up. */

/* ---- overig (voorstel, nog niet bedraad) ---- */
#define PIN_SYSV_ADC    1    /* ADC1_CH0 (rij 15, F-J) */
#define PIN_RPM        12    /* puls-ingang, interne pull-up (rij 10, F-J) */
#define PIN_RELAY      42    /* actief laag (rij 10, A-E) */
#define PIN_PZEM_TX    43    /* U0TXD, ook op de JST-SH (Qwiic) connector */
#define PIN_PZEM_RX    44    /* U0RXD, idem; PZEM's op 3V3 voeden, geen
                                levelshifter nodig */
#define PIN_OLED_SDA   13
#define PIN_OLED_SCL   14

/* ---- intern op het bord ---- */
#define PIN_DISP_EN    38    /* groene LED (v1) of display-enable (later) */

/* ---- netwerk ---- */
#define NODE_NAME      "faradfahrrad"
#define STATIC_IP      192, 168, 4, 7
#define GATEWAY_IP     192, 168, 4, 1
#define SUBNET_MASK    255, 255, 255, 0   /* in de oude yaml stond 192.168.4.255 */
#define MQTT_BROKER    "192.168.4.1"
#define MQTT_PORT      1883

/* ---- extra I2C-display (SSD1306 128x64 op 0x3C) ---- */
#define USE_OLED       0

/* ---- systeemspanning ----
 * Oud: ESPHome-ADC op de ESP8266 (0..1 V op de chip) * 34.47761.
 * De NodeMCU heeft zelf 220k/100k voor A0, dus de externe deler is
 * ongeveer 34.47761 / 3.2 = 10.77.  Bij 29 V geeft dat 2.7 V op GPIO1:
 * binnen bereik (11 dB demping, ~3.1 V max).  Opnieuw ijken, want de
 * NodeMCU-deler belastte de externe deler.
 */
#define SYSV_ADC_SCALE    10.77f
/* 1: systeemspanning uit de CS5460A bij de condensator i.p.v. de ADC
 * (pas doen als die geijkt is) */
#define SYSV_FROM_CS5460  0

/* ---- toerental: zoals pulse_meter met internal_filter 333 ms ---- */
#define RPM_FILTER_US     333000UL
#define RPM_TIMEOUT_US    4000000UL
#define RPM_MULTIPLY      3.25f

/* ---- CS5460A ijking ----
 * VGAIN: spanning op VIN+/VIN- per volt busspanning (deler), bijv.
 *        10k / (10k + 1M5) = 0.00662 --> 30 V geeft 0.199 V (max ±0.25 V)
 * IGAIN: spanning op IIN+/IIN- per ampère = shuntweerstand in ohm.
 *        Negatief maken als de stroom de verkeerde kant op telt.
 * GAIN50: 1 = PGA 50x (±50 mV ingang), 0 = 10x (±250 mV).
 */
#define GEN_VGAIN   0.00662f
#define GEN_IGAIN   0.001f
#define GEN_GAIN50  1
#define CAP_VGAIN   0.00662f
#define CAP_IGAIN   0.001f
#define CAP_GAIN50  1
/* aantal samples per meetcyclus; bij 4.096 MHz kristal = 4000 per seconde */
#define CS5460_CYCLE_COUNT 4000

/* ---- TPL0501 ----
 * De chip start altijd op 0x80 (midden).  Bij boot schrijven we dit.
 * Code 0 = wiper bij L, 255 = wiper bij H.
 */
#define POT_BOOT_CODE  0x80
#define POT_OHMS       100000.0f

/* ---- totaal-teller op het display (zoals oud: +947+2205 Wh) ---- */
#define TOTAL_OFFSET_WH (947.0f + 2205.0f)
