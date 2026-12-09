/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Rik Snel */
#pragma once

/*
 * Pinmap T-Display-S3 (niet-touch versie).
 *
 * Zoals het bord op de breadboard zit (5V-rail links, 3V3-rail rechts,
 * voedingspinnen onderaan):
 *
 *   linker header P2 (van boven):   3V3  1  2  3  10  11  12  13  NC  NC  GND 5V
 *   rechter header P1 (van boven):  GND GND 43 44  18  17  21  16  NC  GND GND 3V3
 *
 * Intern gebruikt (niet op de header): LCD 5..9, 38..42, 45..48;
 * GPIO15 = LCD-voeding, GPIO4 = accuspanning, GPIO0/14 = knoppen.
 *
 * Voorstel: hele SPI-bus op de rechter header (dicht bij de SPI-kant van
 * de modules), al het andere links.  Pas aan naar wat je feitelijk bedraad
 * hebt; de code gebruikt alleen deze defines.
 */

/* ---- SPI (rechter header) ---- */
#define PIN_SPI_SCK    18
#define PIN_SPI_MOSI   21    /* naar SDI van CS5460A's en DIN van TPL0501 */
#define PIN_SPI_MISO   17    /* van SDO van CS5460A's (TPL0501 heeft geen uitgang) */
#define PIN_CS_GEN     43    /* CS5460A direct na de bruggelijkrichter */
#define PIN_CS_CAP     44    /* CS5460A het dichtst bij de condensator */
#define PIN_CS_POT     16    /* TPL0501: geen boot-, strapping- of UART-functie */

/* ---- overig (linker header) ---- */
#define PIN_SYSV_ADC    1    /* ADC1_CH0; ADC2 werkt niet samen met wifi */
#define PIN_RPM         2    /* puls-ingang, interne pull-up (was D5) */
#define PIN_OLED_SCL    3
#define PIN_RELAY      10    /* actief laag, zoals D0 (inverted) */
#define PIN_PZEM_TX    11    /* via levelshifter naar RX van de PZEM's */
#define PIN_PZEM_RX    12    /* via levelshifter van TX van de PZEM's */
#define PIN_OLED_SDA   13

/* ---- intern op het bord ---- */
#define PIN_LCD_POWER  15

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
