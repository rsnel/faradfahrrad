# Hardware

![breadboard-opzet](breadboard.jpg)

## Systeemoverzicht

    3-fase dynamo (nominaal 24 V)
        │
    bruggelijkrichter ── CS5460A "gen"  (stroom + spanning direct na de gelijkrichter)
        │
    grote condensator ── CS5460A "cap"  (stroom in/uit de condensator, bidirectioneel)
        │
        ├── on-grid omvormer ── PZEM-004T adres 1 ("FF")       ← vermogen geregeld met TPL0501
        ├── off-grid omvormer ── PZEM-004T adres 2 ("Off-grid") ← aan/uit via relais
        └── DC/DC 5 V en 12 V

De CS5460A's meten de DC-kant en de PZEM's de AC-kant.

## Controller: LilyGO T-Display-S3

ESP32-S3R8 met een ST7789 van 1,9" (170×320) op een 8-bit parallelle bus.

| intern                 | GPIO                    |
|------------------------|-------------------------|
| LCD D0..D7             | 39 40 41 42 45 46 47 48 |
| LCD WR / RD / DC / CS / RST | 8 / 9 / 7 / 6 / 5  |
| achtergrondverlichting | 38                      |
| LCD-voeding (hoog maken) | 15                    |
| accuspanning           | 4                       |
| knoppen                | 0, 14                   |

Headers zoals het bord op de breadboard zit (5V-rail links, 3V3-rail rechts, voedingspinnen onderaan):

    links  (P2), van boven:  3V3  1  2  3  10  11  12  13  NC  NC  GND  5V
    rechts (P1), van boven:  GND GND 43 44  18  17  21  16  NC  GND GND 3V3

## Pintoewijzing

Alles staat in [`include/config.h`](../include/config.h).

| functie                          | GPIO | opmerking |
|----------------------------------|------|-----------|
| SPI SCK                          | 18   | |
| SPI MOSI → SDI / DIN             | 21   | |
| SPI MISO ← SDO                   | 17   | alleen de CS5460A's hebben een uitgang |
| CS CS5460A gen                   | 43   | U0TXD; wiebelt bij het booten, onschuldig voor de CS5460A |
| CS CS5460A cap                   | 44   | U0RXD |
| CS TPL0501                       | 16   | geen boot-, strapping- of UART-functie |
| systeemspanning                  | 1    | ADC1_CH0 (ADC2 werkt niet samen met wifi) |
| toerental-puls                   | 2    | interne pull-up |
| OLED SCL (optioneel)             | 3    | |
| relais off-grid                  | 10   | actief laag |
| PZEM TX → levelshifter → PZEM RX | 11   | UART1 |
| PZEM RX ← levelshifter ← PZEM TX | 12   | UART1 |
| OLED SDA (optioneel)             | 13   | |

## Modules

### CS5460A-breakout (2×)

Op het breakoutboard is de verbinding tussen VD+ en VA+ onderbroken:

* **VD+ = 3,3 V**: SPI-logica op 3,3 V, direct op de ESP32.
* **VA+ = 5 V**: analoge voeding.

Het kristal is 4,096 MHz (K=1), met 4000 samples per seconde en één meetcyclus per seconde.

De firmware zet de hoogdoorlaatfilters uit, zodat de CS5460A DC meet. Over RMS:

* RMS heeft geen teken. De stroom krijgt daarom het teken van het gemiddelde vermogen (E-register).
* Bij rimpel is de RMS-stroom iets hoger dan de gemiddelde stroom.

Aandachtspunten:

* AGND van beide modules is ook de massa van de ESP32. Zet de shunts daarom in de **min-leiding** (low-side).
* Ingangsbereik spanningskanaal: ±250 mV. Een deler van ongeveer 1:150 geeft circa 0,2 V bij 30 V.
* Ingangsbereik stroomkanaal: ±250 mV bij PGA 10x, ±50 mV bij PGA 50x.
* Controleer of RST op het breakoutboard een pull-up heeft; anders RST aan 3V3 leggen.
* Een DC-offsetkalibratie (ingangen kortsluiten, kalibratiecommando) zit nog niet in de firmware.

### TPL0501-100 (digitale potmeter)

* 256 standen en alleen te schrijven: 8 bits MSB-eerst, SPI mode 0.
* De wiper neemt de waarde over bij de opgaande flank van CS.
* VIH is minimaal 1,8 V, dus 3,3 V-logica werkt ook als de chip op 5 V staat.
* Bij het opstarten staat de wiper op 0x80 (midden); de firmware schrijft `POT_BOOT_CODE`.
* H, L en W moeten tussen 0 en VDD blijven, met hooguit ±5 mA continu.

Gevolg: het regelcircuit van de on-grid omvormer moet een gemeenschappelijke massa met de
controller hebben en binnen 0–5 V blijven. Anders is isolatie nodig.

De TPL0501 vervangt de servo die in de oude opzet aan een echte potmeter draaide.

### PZEM-004T v3 (2×)

* Modbus-RTU op 9600 8N1. De twee meters hangen op één bus met adres 1 en 2.
* De TTL-kant is 5 V en loopt via de bidirectionele levelshifter: 5 V links en 3,3 V rechts,
  kanaal 1 en 2. Kanaal 3 en 4 zijn vrij.

Registers 0x0000..0x0009 (input registers, functie 0x04):

| reg | inhoud                 | eenheid |
|-----|------------------------|---------|
| 0   | spanning               | 0,1 V |
| 1-2 | stroom (laag, hoog)    | 0,001 A |
| 3-4 | vermogen (laag, hoog)  | 0,1 W |
| 5-6 | energie (laag, hoog)   | 1 Wh |
| 7   | frequentie             | 0,1 Hz |
| 8   | arbeidsfactor          | 0,01 |
| 9   | alarm                  | |

### SSD1306 128×64 (optioneel)

Het oude I2C-display (adres 0x3C) kan als tweede scherm. Zet daarvoor `USE_OLED 1` in
`include/config.h`; het display zit op SDA 13 en SCL 3.
