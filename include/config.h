/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Rik Snel */
#pragma once

/*
 * Pinmap LilyGO T-Display-S3 AMOLED Touch (1.91", RM67162 via QSPI, CST816
 * touch), volgens LilyGO's schema PCB_PINMAP V1.0 (20-11-2023).  Rijnummers
 * zoals op de breadboard gedrukt; USB-C wijst naar rij 1.  14 pinnen per
 * kant, rij 3 t/m 16:
 *
 *   helft F-J (P6, 5V-kant):  3:16 4:VBUS 5:VBUS 6:GND 7:15 8:14 9:13 10:12
 *                             11:11 12:10 13:3 14:2 15:1 16:3V3
 *   helft A-E (P5, 3V3-kant): 3:39 4:VBAT 5:3V3 6:GND 7:GND 8:38 9:40
 *                             10:41 11:42 12:43 13:44 14:45 15:46 16:GND
 *
 * Let op: rij 4 (A-E) is VBAT, rij 8 (A-E) is GPIO38 = display-voeding:
 * daar niets op aansluiten.  GPIO2/3 zijn de I2C-bus van de touch (CST816,
 * 0x15) en zitten ook op de JST-connector CN2 (SCL, SDA, 3V3, GND); CN1 is
 * UART (43/44, 3V3, GND).
 *
 * Intern (niet op de header): display QSPI 6 (CS), 47 (CLK), 18, 7, 48, 5
 * (D0-D3), 17 (RST), 9 (TE: uitgang van het display, NOOIT aansturen);
 * touch-interrupt 21; GPIO4 accuspanning; GPIO0 BOOT.
 *
 * Modules (SPI-pinnen allemaal op helft F-J):
 *   CS5460A #1 rij 30-37 (RST 30, CS 31, SDI 32, SDO 33, SLK 34)
 *   CS5460A #2 rij 45-52 (RST 45, CS 46, SDI 47, SDO 48, SLK 49)
 *   TPL0501    rij 59-61 (CS 59, DIN 60, SCLK 61; L/W/H op helft A-E)
 *   schema: docs/wiring.svg, breadboard: docs/breadboard.svg
 */

/* ---- SPI ---- */
#define PIN_SPI_SCK    14    /* rij 8 -> rood G8-G28 -> blauw F28-G34 ->
                                SLK rij 34, 49, SCLK 61 */
#define PIN_SPI_MOSI   10    /* rij 12 -> SDI rij 32, 47, DIN 60 */
#define PIN_SPI_MISO   13    /* rij 9 -> bruin F9-F19 -> SDO rij 33, 48 */
#define PIN_CS_GEN     11    /* rij 11 -> CS5460A #1 (rij 31); wissel met
                                PIN_CS_CAP als #1 bij de condensator zit */
#define PIN_CS_CAP     44    /* rij 13 (A-E) -> oranje C13-C43 -> CS5460A #2
                                (rij 46).  U0RXD, alleen ingang tijdens boot */
#define PIN_CS_POT     45    /* rij 14 (A-E) -> geel B14-B54 -> TPL0501
                                (rij 59).  Strapping (flashspanning): mag bij
                                reset niet hoog zijn, dus GEEN pull-up.  De
                                interne pull-down houdt CS laag, dan verandert
                                de wiper niet; zie tpl0501.h. */

/* ---- overig (voorstel, zie docs/breadboard.svg) ---- */
#define PIN_SYSV_ADC    1    /* ADC1_CH0 (rij 15, F-J) = knooppunt deler onder
                                het display: R1 120k E1-F15 (DC+ via dupont A1),
                                R2 10k J15-RI15, 100 nF H15-H6 */
#define PIN_RPM        40    /* rij 9 A-E -> dupont direct in A9 (buiten het
                                display); interne pull-up */
#define PIN_RELAY      41    /* rij 10 A-E -> dupont direct in A10; actief laag */
#define PIN_PZEM_TX    43    /* via de levelshifter; PZEM's op 5V.
                                rij 12 A-E -> grijs A12-A20 -> LV4; HV4 ->
                                rood J20-J18 -> dupont I18 -> RX van de PZEM's */
#define PIN_PZEM_RX    42    /* rij 11 A-E -> bruin E11-E21 -> LV3; HV3 ->
                                groen I21-I26 -> dupont F26 <- TX van de PZEM's */
#define PIN_OLED_SDA    3    /* I2C van de touch, via JST CN2 */
#define PIN_OLED_SCL    2

/* ---- intern op het bord ---- */
#define PIN_DISP_EN    38    /* display-voeding, actief hoog */
#define PIN_TOUCH_INT  21    /* CST816, nog niet gebruikt */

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
 * Nieuwe deler R1 = 120k, R2 = 10k (+ 100 nF over R2): (120+10)/10 = 13.
 * 40 V geeft 3.08 V op GPIO1 (11 dB demping, ~3.1 V max).  Nog ijken.
 * Met de oude deler: de oude ESPHome-factor 34.47761 gold voor de
 * NodeMCU met zijn eigen 220k/100k voor A0, dus ongeveer
 * 34.47761 / 3.2 = 10.77 (opnieuw ijken, die deler werd belast).
 */
#define SYSV_ADC_SCALE    13.0f
/* 1: systeemspanning uit de CS5460A bij de condensator i.p.v. de ADC.
 * Op 1 laten zolang GPIO1 nog niet aan de deler hangt (de ADC zweeft dan
 * en het relais schakelt op ruis); de CS5460A moet dan wel geijkt zijn. */
#define SYSV_FROM_CS5460  1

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
