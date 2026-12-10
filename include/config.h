/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Rik Snel */
#pragma once

/*
 * Pinmap T-Display-S3 (niet-touch versie), zoals bedraad op de breadboard
 * (rijnummers zoals op de breadboard gedrukt; USB-C wijst naar rij 1).
 *
 *   P2 op helft F-J (5V-kant):  rij 5:5V 6:GND 7:NC 8:NC 9:13 10:12 11:11
 *                               12:10 13:3 14:2 15:1 16:3V3
 *   P1 op helft A-E (3V3-kant): rij 5:3V3 6:GND 7:GND 8:NC 9:16 10:21 11:17
 *                               12:18 13:44 14:43 15:GND 16:GND
 *
 * Intern gebruikt (niet op de header): LCD 5..9, 38..42, 45..48;
 * GPIO15 = LCD-voeding, GPIO4 = accuspanning, GPIO0/14 = knoppen.
 *
 * Modules (SPI-pinnen allemaal op helft F-J):
 *   CS5460A #1 rij 30-37 (RST 30, CS 31, SDI 32, SDO 33, SLK 34)
 *   CS5460A #2 rij 45-52 (RST 45, CS 46, SDI 47, SDO 48, SLK 49)
 *   TPL0501    rij 59-61 (CS 59, DIN 60, SCLK 61; L/W/H op helft A-E)
 *   schema: docs/wiring.svg, breadboard: docs/breadboard.svg
 *   levelshifter rij 20-25, HV op F-J, LV op A-E (nog niet aangesloten)
 */

/* ---- SPI (zo bedraad) ---- */
#define PIN_SPI_SCK     2    /* rij 14 -> SLK rij 34, 49, SCLK 61 */
#define PIN_SPI_MOSI   10    /* rij 12 -> SDI rij 32, 47, DIN 60 */
#define PIN_SPI_MISO    3    /* rij 13 <- SDO rij 33, 48 */
#define PIN_CS_GEN     11    /* rij 11 -> CS5460A #1 (rij 31); wissel met
                                PIN_CS_CAP als #1 bij de condensator zit */
#define PIN_CS_CAP     43    /* rij 14 (A-E) -> oranje C14-C44 -> CS5460A #2
                                (rij 46); U0TXD wiebelt bij booten, voor de
                                CS5460A onschuldig (SYNC/reset in begin()) */
#define PIN_CS_POT     44    /* rij 13 (A-E) -> geel B13-B53 -> rij 55 ->
                                TPL0501 (rij 59); 10k pull-up naar 3V3 op A53 */

/* ---- overig (voorstel; past nog niet op de breadboard, zie
 *      docs/breadboard.svg, problemen 1-3) ---- */
#define PIN_SYSV_ADC    1    /* ADC1_CH0, enige vrije ADC1-pin */
#define PIN_RPM        12    /* puls-ingang, interne pull-up (was D5) */
#define PIN_RELAY      21    /* actief laag, zoals D0 (inverted) */
#define PIN_PZEM_TX    17    /* U1TXD, via levelshifter naar RX van de PZEM's */
#define PIN_PZEM_RX    18    /* U1RXD, via levelshifter van TX van de PZEM's */
#define PIN_OLED_SDA   13
#define PIN_OLED_SCL   16

/* ---- intern op het bord ---- */
#define PIN_LCD_POWER  15
#define PIN_LCD_BL     38    /* EN van de AW9364 backlight-driver */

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
