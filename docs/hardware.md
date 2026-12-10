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

## Aansluitschema

![aansluitschema](wiring.svg)

Gegenereerd met `python3 scripts/wiring.py > docs/wiring.svg`. Doorgetrokken lijnen zijn bedraad
zoals op de foto's, gestreepte lijnen moeten nog worden aangelegd of zijn gewijzigd.

## Breadboard-opzet

![breadboard](breadboard.svg)

Gegenereerd met `python3 scripts/breadboard.py > docs/breadboard.svg`. Rood omcirkeld: wat
in deze opzet niet past (levelshifter HV-kant, 5V/GND van de CS5460A's op de F-J-kant en de
uitgangen onder het display).


Rijnummers zijn zoals ze op de breadboard staan gedrukt. De USB-C van de T-Display-S3 wijst
naar rij 1. Op helft A-E zit header P1 en de 3V3-rail; op helft F-J zit header P2 en de 5V-rail.

| rij | P2 (F-J) | P1 (A-E) |
|-----|----------|----------|
| 5   | 5V → 5V-rail   | 3V3 → 3V3-rail |
| 6   | GND → rail     | GND |
| 7   | NC             | GND → rail |
| 8   | NC             | NC |
| 9   | 13             | 16 |
| 10  | 12             | 21 |
| 11  | 11             | 17 |
| 12  | 10             | 18 |
| 13  | 3              | 44 |
| 14  | 2              | 43 |
| 15  | 1              | GND |
| 16  | 3V3            | GND |

| module | rijen | pinnen op F-J | pinnen op A-E |
|--------|-------|---------------|---------------|
| levelshifter | 20-25 | HV4 HV3 GND HV HV2 HV1 | LV4 LV3 GND LV LV2 LV1 |
| CS5460A #1 | 30-37 | RST CS SDI SDO SLK INT GND VA+ | ULK MDE PON EUT EIR GND GND VD+ |
| CS5460A #2 | 45-52 | idem | idem |
| TPL0501 | 59-61 | CS DIN SCLK | L W H |

De SPI-bus zoals bedraad:

| signaal | GPIO | route |
|---------|------|-------|
| SCK  | 2  | rij 14 → 34 (#1) → 40 → 49 (#2) → 54 → 61 (pot) |
| MOSI | 10 | rij 12 → 32 (#1) → 38 → 47 (#2) → 53 → 60 (pot) |
| MISO | 3  | rij 13 → 19 → 27 → 33 (#1) → 39 → 48 (#2) |
| CS #1 | 11 | rij 11 → 31 |
| CS #2 | 43 | rij 14 (A-E) → 44 → 46 (F-J) (oranje en groen één rij verschuiven) |
| CS pot | 44 | rij 13 (A-E) → 53 → 55 → 59 (F-J); geel één rij verschuiven, 10k pull-up A53 → 3V3 |

GPIO1 (rij 15) heeft een draad naar rij 2 op helft A-E; daar zit verder nog niets.

## Pintoewijzing

Alles staat in [`include/config.h`](../include/config.h).

| functie                          | GPIO | status |
|----------------------------------|------|--------|
| SPI SCK / MOSI / MISO            | 2 / 10 / 3 | bedraad |
| CS CS5460A #1 / #2               | 11 / 43 | #2 verschuift één rij |
| CS TPL0501                       | 44   | gele draad één rij verschuiven, plus 10k pull-up naar 3V3 |
| systeemspanning                  | 1    | ADC1_CH0, enige vrije ADC1-pin |
| toerental-puls                   | 12   | voorstel |
| relais off-grid (actief laag)    | 21   | voorstel |
| PZEM TX → levelshifter → PZEM RX | 17   | voorstel (U1TXD) |
| PZEM RX ← levelshifter ← PZEM TX | 18   | voorstel (U1RXD) |
| OLED SDA / SCL (optioneel)       | 13 / 16 | voorstel |

### Aandachtspunten bij deze bedrading

* **CS van #2 en van de potmeter verwisseld.** GPIO43 is U0TXD: ROM en bootloader schrijven
  daar bij elke reset hun log, en CS wiebelt dan mee. De CS5460A merkt daar niets van, want
  `begin()` synchroniseert en reset de chip. De TPL0501 neemt bij elke opgaande flank van CS
  het schuifregister over, terwijl SCK zweeft. Daarom zit de potmeter nu op GPIO44 (U0RXD,
  alleen ingang) met een pull-up van 10k naar 3V3, en CS5460A #2 op GPIO43. Met draden van
  standaardlengte kost dat alleen het verschuiven van bestaande draden; een route naar GPIO16
  past niet.
* **MISO op GPIO3** is een strapping-pin (JTAG-bron). Dat telt alleen als de eFuse
  STRAP_JTAG_SEL is gebrand; standaard dus geen probleem.
* **Voeding is nog niet aangesloten.**
  * CS5460A: VD+ (rij 37/52, A-E) naar 3V3, VA+ (rij 37/52, F-J) naar 5V, GND naar GND
    (rij 35/36, 50/51).
  * TPL0501: de VCC/GND-header steekt buiten de breadboard.
  * RST van de CS5460A's (rij 30/45): controleer of het breakoutboard een pull-up heeft.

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
* De TTL-kant is 5 V en loopt via de bidirectionele levelshifter (rij 20-25; HV op F-J,
  LV op A-E). Gebruik twee kanalen voor TX/RX; de andere twee blijven vrij.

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
`include/config.h`; het display zit op SDA 13 en SCL 16.
