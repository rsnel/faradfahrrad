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
 *
 * BOARD_NOTOUCH (env t-display-s3-notouch): het oude bord zonder touch.
 * Helft F-J is gelijk, maar op helft A-E schuift alles van GPIO40 t/m 46
 * één rij naar de USB toe (LilyGO-pinout T-Display-S3 AMOLED):
 *
 *   helft A-E (zonder touch): 3:39 4:3V3 5:3V3 6:GND 7:GND 8:40 9:41
 *                             10:42 11:43 12:44 13:45 14:46 15:GND 16:GND
 *
 * Dezelfde bedrading werkt dan met andere GPIO-nummers (zie onder).
 *
 * BOARD_AMOLED_TS (env t-display-s3-amoled-ts): een gewone AMOLED met een
 * touchscreen erop ("T-AMOLED-1.91 Inch" op de print).  Pinnen als
 * BOARD_NOTOUCH, volgens de opdruk op de print (foto 12-12-2026):
 *
 *   helft F-J: 3:16 4:5V 5:5V 6:GND 7:15 8:14 9:13 10:12 11:11 12:10
 *              13:3 14:2 15:1 16:3V3
 *   helft A-E: 3:39 4:VBAT 5:3V3 6:GND 7:GND 8:40 9:41 10:42 11:43 12:44
 *              13:45 14:46 15:GND 16:GND
 *
 * Let op: rij 4 A-E is hier VBAT, niet 3V3.  GPIO38 zit niet op de
 * header.  De touchcontroller zit op I2C 3/2 en wordt niet gebruikt.
 *
 * BOARD_LCD (env t-display-s3-lcd): de gewone T-Display-S3 met ST7789-LCD
 * (170x320, 8-bit parallel).  Twee headers van 12 pinnen, in rij 5-16:
 *
 *   helft F-J (P2): 5:5V 6:GND 7:NC 8:NC 9:13 10:12 11:11 12:10 13:3
 *                   14:2 15:1 16:3V3
 *   helft A-E (P1): 5:3V3 6:GND 7:GND 8:NC 9:16 10:21 11:17 12:18 13:44
 *                   14:43 15:GND 16:GND
 *
 * Voeding (J5 5V, J6 GND, A5 3V3, A7 GND) klopt zonder wijziging.  Rij 8
 * (F-J) is hier NC: SCK komt van GPIO12 (rij 10) met een extra draadje
 * H8-H10 (rood 0,2").  Weghalen als de Touch-versie erin gaat, anders zit
 * GPIO12 aan SCK vast.
 * Intern: LCD 5-9, 38 (backlight), 39-42, 45-48; GPIO15 LCD-voeding.
 */

/* ---- bordherkenning ----
 * Elke build hoort bij één bord.  Bij het opstarten vergelijkt de firmware
 * het MAC-adres (eFuse) met MAC_TOUCH, MAC_NOTOUCH, MAC_AMOLED_TS en MAC_LCD uit
 * include/secrets.h.  Hoort het MAC bij een ander bord, of bij geen enkel
 * bord, dan raakt de firmware geen display- of headerpin aan: alleen wifi
 * en OTA, zodat je de goede firmware kunt flashen ("veilige stand"). */
#if defined(BOARD_LCD)
#define BOARD_ID        "lcd"
#elif defined(BOARD_NOTOUCH)
#define BOARD_ID        "notouch"
#elif defined(BOARD_AMOLED_TS)
#define BOARD_ID        "amoled-ts"
#else
#define BOARD_ID        "touch"
#endif

/* ---- SPI ---- */
#ifdef BOARD_LCD
#define PIN_SPI_SCK    12    /* rij 10 -> rood H10-H8 -> rij 8 -> zie onder */
#else
#define PIN_SPI_SCK    14    /* rij 8 -> rood G8-G28 -> blauw F28-G34 ->
                                SLK rij 34, 49, SCLK 61 */
#endif
#define PIN_SPI_MOSI   10    /* rij 12 -> SDI rij 32, 47, DIN 60 */
#define PIN_SPI_MISO   13    /* rij 9 -> bruin F9-F19 -> SDO rij 33, 48 */
#define PIN_CS_CAP     11    /* rij 11 -> CS5460A #1 'cap' (rij 31), de
                                bovenste module, het dichtst bij de
                                condensator; wissel met PIN_CS_GEN als dat
                                andersom is */
#if defined(BOARD_LCD)
/* gewone T-Display-S3 (LCD): zelfde rijen */
#define PIN_CS_GEN     44    /* rij 13 (A-E) -> CS5460A #2 'gen'; U0RXD */
#define PIN_CS_POT     43    /* rij 14 (A-E).  U0TXD: de ROM-bootloader
                                schrijft hier tijdens het opstarten op, dus
                                de wiper kan dan even verspringen; de
                                firmware zet hem direct daarna goed */
#define PIN_RPM        16    /* rij 9 */
#define PIN_RELAY      21    /* rij 10 */
#define PIN_PZEM_TX    18    /* rij 12 -> LV4 */
#define PIN_PZEM_RX    17    /* rij 11 -> LV3 */
#elif !defined(BOARD_NOTOUCH) && !defined(BOARD_AMOLED_TS)
#define PIN_CS_GEN     44    /* rij 13 (A-E) -> oranje C13-C43 -> CS5460A #2
                                'gen' (rij 46).  U0RXD, alleen ingang tijdens
                                boot */
#define PIN_CS_POT     45    /* rij 14 (A-E) -> geel C14-C54 -> TPL0501
                                (rij 59).  Strapping (flashspanning): mag bij
                                reset niet hoog zijn, dus GEEN pull-up.  De
                                interne pull-down houdt CS laag, dan verandert
                                de wiper niet; zie tpl0501.h. */

/* ---- overig (voorstel, zie docs/breadboard.svg) ---- */
#define PIN_RPM        40    /* rij 9 A-E -> dupont direct in A9 (buiten het
                                display); interne pull-up */
#define PIN_RELAY      41    /* rij 10 A-E -> dupont direct in A10; actief laag */
#define PIN_PZEM_TX    43    /* via de levelshifter; PZEM's op 5V.
                                rij 12 A-E -> grijs A12-A20 -> LV4; HV4 ->
                                rood J20-J18 -> dupont I18 -> RX van de PZEM's */
#define PIN_PZEM_RX    42    /* rij 11 A-E -> bruin E11-E21 -> LV3; HV3 ->
                                groen I21-I26 -> dupont F26 <- TX van de PZEM's */
#else
/* oud bord zonder touch, en de AMOLED met touchscreen erop: zelfde rijen,
 * GPIO's een nummer hoger */
#define PIN_CS_GEN     45    /* rij 13 -> #2 'gen'; strapping, CS-module mag
                                geen pull-up
                                hebben (anders start de flash op 1.8 V) */
#define PIN_CS_POT     46    /* rij 14; strapping, alleen van belang in
                                downloadmodus */
#define PIN_RPM        41    /* rij 9 */
#define PIN_RELAY      42    /* rij 10 */
#define PIN_PZEM_TX    44    /* rij 12 -> LV4 */
#define PIN_PZEM_RX    43    /* rij 11 -> LV3; de bootloader schrijft hier
                                bij het opstarten even op, onschadelijk */
#endif
/* ---- dumplast (overspanningsbeveiliging, docs/dumpload.svg) ----
 * PIN_DUMP hoog = dumplast aan, via diode D5 naast de comparator; de
 * hardware schakelt bij ~31 V ook zelf, dit is alleen 'eerder'.
 * PIN_DUMP_SENSE leest de comparatoruitgang (deler 100k/33k): hoog = de
 * hardware grijpt in.  -1 = niet aangesloten. */
#if defined(BOARD_NOTOUCH) || defined(BOARD_AMOLED_TS)
#define PIN_DUMP       40    /* rij 8 A-E */
#define PIN_DUMP_SENSE 39    /* rij 3 A-E */
#elif !defined(BOARD_LCD)
#define PIN_DUMP       39    /* rij 3 A-E; 40 is hier de toerentalpin */
#define PIN_DUMP_SENSE -1
#else
#define PIN_DUMP       -1    /* LCD-bord: geen vrije pin */
#define PIN_DUMP_SENSE -1
#endif
#define DUMP_ON_V      30.0f /* firmware: dumplast aan vanaf (NVS: 'dump at') */
#define DUMP_OFF_V     29.5f /* ... en weer uit onder */
#define DUMP_FORCE_S   60    /* 'dump on': standaardduur in s */
#define DUMP_FORCE_MIN_V 20.0f /* 'dump on' stopt onder deze spanning */

#define PIN_BEEP        1    /* rij 15 F-J (alle drie de borden): passieve
                                piëzo naar GND; -1 = geen pieper */
#define PIN_OLED_SDA    3    /* AMOLED Touch: I2C van de touch, JST CN2;
                                LCD: rij 13/14 F-J, nog niet bedraad */
#define PIN_OLED_SCL    2

/* ---- intern op het bord ---- */
#define PIN_DISP_EN    38    /* AMOLED: display-voeding; LCD: backlight;
                                beide actief hoog */
#ifdef BOARD_LCD
#define PIN_LCD_POWER  15    /* LCD-voeding, nodig bij voeding via 5V-pin */
#else
#define PIN_TOUCH_INT  21    /* CST816, nog niet gebruikt (we pollen) */
#endif

/* ---- touchscreen (CST816), zie src/touch.h en src/menu.h ----
 * Alleen op de borden met touch; het bord zonder touch en het LCD-bord
 * hebben er geen.  Ruwe coördinaten gaan met TOUCH_SWAP_XY en
 * TOUCH_FLIP_* naar het scherm (passend bij DISP_ROTATION 2).  De knop
 * bovenaan geeft de chip als een aanraking buiten het beeld (TOUCH_BTN_*,
 * ruwe coördinaten).  Nakijken met 'debug touch on'. */
#if !defined(BOARD_LCD) && !defined(BOARD_NOTOUCH)
#define HAS_TOUCH       1
#else
#define HAS_TOUCH       0
#endif
/* gemeten op de amoled-ts (debug touch, 13-12-2026): de chip geeft
 * liggende coördinaten, x langs de lange kant (0 onderaan, 518 bovenaan
 * het beeld), y langs de korte kant (4 links, 239 rechts); de knop geeft
 * x 600, y 120.  Dus eerst x en y verwisselen, dan de lange as spiegelen. */
#define TOUCH_SWAP_XY   1
#define TOUCH_FLIP_X    0    /* na het verwisselen */
#define TOUCH_FLIP_Y    1
#define TOUCH_BTN_X0    536  /* ruw: voorbij de lange kant van het beeld */
#define TOUCH_BTN_X1    1000
#define TOUCH_BTN_Y0    0
#define TOUCH_BTN_Y1    1000

/* ---- proef: CS5460A als Ah-teller (docs/CS5460A_Ah_counter.md) ----
 * 0 = uit, 1 = gen (CS5460A #2), 2 = cap (#1).  Kortsluit VIN+ en VIN-
 * van die module en verbind ze met GND; de spanning wordt dan digitaal
 * op AH_TEST_VFORCE x volle schaal gezet en de console laat per cyclus
 * V, Irms, P, P/V en de opgetelde Ah zien.  Neem gen: cap levert de
 * systeemspanning voor het relais. */
#ifndef AH_TEST
#define AH_TEST         0
#endif
#define AH_TEST_VFORCE  0.5f

/* ---- display ---- */
/* helderheid 0..255 zolang er niets in NVS staat ('brightness', HA-slider) */
#define DISP_BRIGHTNESS 160
/* staand: 2 = USB-C boven (zoals in de breadboard-tekening), 0 = USB onder */
#define DISP_ROTATION   2

/* ---- netwerk ---- */
#define NODE_NAME      "faradfahrrad"
#define STATIC_IP      192, 168, 4, 7
#define GATEWAY_IP     192, 168, 4, 1
#define SUBNET_MASK    255, 255, 255, 0   /* in de oude yaml stond 192.168.4.255 */
#define MQTT_BROKER    "192.168.4.1"
#define MQTT_PORT      1883

/* ---- extra I2C-display (SSD1306 128x64, geel/blauw, zoals het oude) ----
 * Op dezelfde I2C-bus als de touch (GPIO3/2, Wire); bij het opstarten
 * gezocht op OLED_ADDR, zonder display gebeurt er niets.  Zie src/oled.cpp. */
#define OLED_ADDR      0x3C

/* ---- systeemspanning ----
 * Komt uit de CS5460A bij de condensator ('cap'); er is geen ADC-ingang
 * meer.  Zonder geldige meting gaat het relais (on-grid omvormer) uit.
 */

/* ---- toerental: zoals pulse_meter met internal_filter 333 ms ---- */
#define RPM_FILTER_US     333000UL
#define RPM_TIMEOUT_US    4000000UL
#define RPM_MULTIPLY      3.25f

/* ---- CS5460A ijking ----
 * VGAIN: spanning op VIN+/VIN- per volt busspanning (deler, zie README
 *        "Spanningsdeler"): 6k8 / (6k8 + 1M) = 0.00675 --> 30 V geeft
 *        0.203 V (max ±0.25 V, volle schaal 37.0 V)
 * IGAIN: spanning op IIN+/IIN- per ampère = shuntweerstand in ohm.
 *        Negatief maken als de stroom de verkeerde kant op telt.
 * GAIN50: 1 = PGA 50x (±50 mV ingang), 0 = 10x (±250 mV).
 */
#define GEN_VGAIN   0.00675f
#define GEN_IGAIN   0.001f
#define GEN_GAIN50  1
#define CAP_VGAIN   0.00675f
#define CAP_IGAIN   0.001f
#define CAP_GAIN50  1
/* beide CS5460A's elke zoveel seconden samen opnieuw starten (0 = alleen
 * bij het opstarten, na kalibratie en na een herstart): twee kristallen
 * van +-50 ppm lopen hoogstens 0.1 ms per seconde uit elkaar, dus na
 * 600 s hoogstens 60 ms van de 1000 */
#define CS_RESYNC_S     600
/* SPI naar de CS5460A's: langzaam en met zwakke flanken.  Op de
 * hometrainer (lange draden naast dynamo en omvormers) las config na de
 * reset soms 000002 in plaats van 000001: één bit verschoven, dus een
 * extra klokflank door rinkelen op SCK.  Lagere klok en de zwakste
 * uitgangsstroom (0 = ~5 mA, 3 = ~40 mA) maken de flanken trager. */
#define CS_SPI_HZ       200000
#define CS_SPI_DRIVE    0
/* aantal samples per meetcyclus; bij 4.096 MHz kristal = 4000 per seconde */
#define CS5460_CYCLE_COUNT 4000

/* ---- gen en cap: zelfde accuspanning ----
 * Beide meters zitten op dezelfde bus; de systeemspanning is hun
 * gemiddelde.  Verschillen ze meer dan VDIFF_MAX_V volt of VDIFF_MAX_REL
 * (fractie) van de spanning, wat het grootst is, dan een melding. */
#define VDIFF_MAX_V     0.5f
#define VDIFF_MAX_REL   0.03f

/* ---- stromen onder I_ZERO_A ampère (absoluut) tellen als 0, bij gen
 * en cap (stroom, vermogen, Wh, balans); ruis rond 0 telt zo niet op ---- */
#define I_ZERO_A        0.03f

/* ---- gen: stroom alleen uit de generator ----
 * Negatieve stroom wordt als 0 geteld (stroom, vermogen, Wh, opwek); onder
 * -GEN_I_NEG_WARN ampère, GEN_NEG_CYCLES cycli achter elkaar, volgt een
 * melding (ruis rond 0 niet). */
#define GEN_I_NEG_WARN  0.3f
#define GEN_NEG_CYCLES  3

/* ---- energie in de condensator ----
 * Op het display staat bij "cap" de energie in de condensator ten opzichte
 * van CAP_ZERO_V (het 0%-punt van de oude laadbalk): E = C/2 (V^2 - V0^2),
 * negatief eronder, positief erboven.  C schat de firmware zelf (capest.h);
 * CAP_FARAD_INIT is de beginwaarde zolang er nog geen schatting in NVS
 * staat (0 = onbekend).
 * CAP_CHARGE: welke stroom gaat de condensator in?
 *   0 = de stroom die meter "cap" meet (shunt in de condensatortak)
 *   1 = gen - cap ("cap" meet wat er naar de omvormers gaat) */
#define CAP_ZERO_V      21.0f
#define CAP_FULL_V      29.0f	/* 100 % van de laadbalk; erboven rood */
#define CAP_FARAD_INIT  0.0f
#define CAP_CHARGE      0

/* ---- mode cv (constante spanning), zie src/mode.h ----
 * NOG NIET BEPROEFD.  De regelversterking schaalt met de geschatte
 * capaciteit: een vermogensverschil dP verandert de spanning met
 * dP/(V*C) per seconde, dus KP = CV_KP_REL*V*C en KI = CV_KI_REL*V*C
 * (per seconde).  Zonder schatting geldt CV_C_DEFAULT.  De pieper gaat
 * af als de spanning CV_BEEP_DV van het instelpunt af zit en de omvormer
 * al op zijn maximum (te hoog) of op 0 (te laag) staat, en blijft dan
 * minstens CV_BEEP_HOLD_S seconden aan. */
#define CV_SETPOINT     28.0f
#define CV_KP_REL       0.3f
#define CV_KI_REL       0.15f
#define CV_C_DEFAULT    1.0f
#define CV_BEEP_DV      0.5f
#define CV_BEEP_HOLD_S  3

/* ---- mode load (constante last), zie src/mode.h ----
 * NOG NIET BEPROEFD.  Per seconde schuift het on-grid vermogen CL_KI maal
 * de fout (instelpunt min verbruik) op.  Onder CL_V_LOW piept hij laag
 * (de fietser levert de last niet); CL_WARN_W is de marge voor de
 * meldingen min. te hoog / max. bereikt. */
#define CL_SETPOINT     150.0f
#define CL_MAX_W        1000.0f
#define CL_KI           0.5f
#define CL_V_LOW        23.0f
#define CL_WARN_W       10.0f

/* ---- TPL0501 ----
 * De chip start zelf altijd op 0x80 (midden); de firmware zet hem zo
 * vroeg mogelijk in setup() op POT_BOOT_CODE.  Code 0 = wiper bij L:
 * laagste weerstand tussen W en L, 255 = wiper bij H.  Display en scan
 * rekenen de weerstand L-W uit met tpl0501_ohms() (src/tpl0501.h).
 */
#define POT_BOOT_CODE  0
#define POT_OHMS       100000.0f	/* R_TOTAL, datasheet 80..120 k */
#define POT_R_ZERO     125.0f		/* wiper (typ 25) + terminal (50..150) */
/* optionele weerstand parallel aan L-W (ohm, 0 = geen); overschreven door
 * 'pot rpar <ohm>' (NVS) */
#define POT_R_PARALLEL 0.0f

/* ---- on-grid totaal zolang er geen 'total reset/zet on' in NVS staat
 * (zoals oud: meterstand +947+2205 Wh) ---- */
#define TOTAL_OFFSET_WH (947 + 2205)
