# Hardware

![breadboard-opzet](breadboard.jpg)

## Systeemoverzicht

    3-fase dynamo (nominaal 24 V)
        │
    bruggelijkrichter ── CS5460A "gen"  (stroom + spanning direct na de gelijkrichter)
        │
    grote condensator ── CS5460A "cap"  (stroom in/uit de condensator, bidirectioneel)
        │
        ├── on-grid omvormer ── PZEM-004T adres 1 ("FF")       ← vermogen geregeld met TPL0501,
        │                                                        aan/uit via relais en een handschakelaar
        │                                                        (schakelaar uit: ook de PZEM zonder voeding)
        ├── off-grid omvormer ── PZEM-004T adres 2 ("Off-grid")
        └── DC/DC 5 V en 12 V

De CS5460A's meten de DC-kant en de PZEM's de AC-kant.

## Controller: LilyGO T-Display-S3 AMOLED Touch

ESP32-S3R8 (16 MB flash, 8 MB PSRAM) met een AMOLED van 1,91" (240×536, RM67162 via QSPI) en
touch (CST816). **Het bord dat hier gebruikt wordt ("T-AMOLED-1.91 Inch" op de print, build
`t-display-s3-amoled-ts`) heeft een andere pinvolgorde op helft A-E dan LilyGO's schema
`T-Display-S3-AMOLED-Touch.pdf`**: geen GPIO38 op de header, 40 t/m 46 een rij hoger en onderaan
twee keer GND. De tabel hieronder en de breadboardtekeningen volgen de opdruk op de print. De
build `t-display-s3` volgt nog het schema (38 in rij 8).

| intern                    | GPIO                         |
|---------------------------|------------------------------|
| display QSPI D0..D3       | 18, 7, 48, 5                 |
| display CLK / CS / RST    | 47 / 6 / 17                  |
| display TE (uitgang!)     | 9: nooit aansturen           |
| display-voeding           | 38, actief hoog (ook op de header, P5 pin 9) |
| touch CST816 (0x15)       | SDA 3, SCL 2, INT 21         |
| accuspanning / BOOT       | 4 / 0                        |

JST-connectoren: CN1 = UART (RXD 44, TXD 43, 3V3, GND), CN2 = I2C (SCL 2, SDA 3, 3V3, GND).

Het vorige bord (zonder touch, met een eerdere firmware die het als de LCD-versie aanstuurde)
gaf geen beeld meer. Die LCD-firmware dreef GPIO9 (TE) en GPIO8 (SDO van het display) als
uitgang; daarom raakt de firmware GPIO9 nu nooit meer aan.

## Aansluitschema

![aansluitschema](wiring.svg)

Gegenereerd met `python3 scripts/wiring.py > docs/wiring.svg`. Doorgetrokken lijnen zijn bedraad
zoals op de foto's, gestreepte lijnen moeten nog worden aangelegd of zijn gewijzigd.

## Breadboard-opzet

![breadboard](breadboard.svg)

Alleen de eindsituatie, zonder weg te halen draden:
[`breadboard-nieuw.svg`](breadboard-nieuw.svg)
(`python3 scripts/breadboard.py --nieuw > docs/breadboard-nieuw.svg`).
Alleen de draadbruggen, zonder display en modules (gouden kaders = waar later pinnen komen):
[`breadboard-draden.svg`](breadboard-draden.svg)
(`python3 scripts/breadboard.py --draden > docs/breadboard-draden.svg`).

Gegenereerd met `python3 scripts/breadboard.py > docs/breadboard.svg`. Gestreept: nieuw aan
te leggen. Draden mogen gestapeld worden: één poot per gaatje, geen poot in een rij van een
ander net, en poten onder het lijf van een andere draad zijn prima (eerst de korte draden
steken, dan de lange eroverheen). Dupontstekkers alleen in vrije gaatjes.


Rijnummers zijn zoals ze op de breadboard staan gedrukt. De USB-C wijst naar rij 1. Op helft
A-E zit header P5 en de 3V3-rail; op helft F-J zit header P6 en de 5V-rail. De headers staan 0,9"
uit elkaar: P5 in kolom B, P6 in kolom I (de modules zitten in D en I).

| rij | P6 (F-J) | P5 (A-E) |
|-----|----------|----------|
| 3   | 16             | 39 |
| 4   | VBUS           | **VBAT: vrijlaten** |
| 5   | VBUS → 5V-rail | 3V3 → 3V3-rail |
| 6   | GND → rail     | GND |
| 7   | 15             | GND → rail |
| 8   | 14 (SCK)       | 40 |
| 9   | 13 (MISO)      | 41 (toerental, dupont A9) |
| 10  | 12             | 42 (relais, dupont A10) |
| 11  | 11 (CS #1 cap) | 43 (PZEM RX, via LV3) |
| 12  | 10 (MOSI)      | 44 (PZEM TX, via LV4) |
| 13  | 3 (touch SDA)  | 45 (CS #2 gen) |
| 14  | 2 (touch SCL)  | 46 (CS pot) |
| 15  | 1 (pieper)     | GND |
| 16  | 3V3            | GND |

| module | rijen | pinnen op F-J | pinnen op A-E |
|--------|-------|---------------|---------------|
| levelshifter | 20-25 | HV4 HV3 GND HV HV2 HV1 | LV4 LV3 GND LV LV2 LV1 |
| CS5460A #1 'cap' (bij de condensator) | 30-37 | RST CS SDI SDO SLK INT GND VA+ | ULK MDE PON EUT EIR GND GND VD+ |
| CS5460A #2 'gen' (bij de generator) | 45-52 | idem | idem |
| TPL0501 | 59-61 | CS DIN SCLK | L W H |

De SPI-bus (wijzigingen t.o.v. de foto's: SCK en MISO verhuizen van GPIO2/3 naar 14/13,
want 2/3 zijn de I2C-bus van de touch):

| signaal | GPIO | route |
|---------|------|-------|
| SCK  | 14 | rij 8 → 28 (rood 2", nieuw) → 34 (blauw 0,6", nieuw) (#1) → 40 → 49 (#2) → 54 → 61 (pot) |
| MOSI | 10 | rij 12 → 32 (#1) → 38 → 47 (#2) → 53 → 60 (pot) |
| MISO | 13 | rij 9 → 19 (bruin 1", nieuw) → 27 → 33 (#1) → 39 → 48 (#2) |
| CS #1 (cap) | 11 | rij 11 → 31 |
| CS #2 (gen) | 44 | rij 13 (A-E) → 43 → 46 (F-J) |
| CS pot | 45 | rij 14 (A-E) → 54 (geel 4" C14→C54, was B14: dat is een displaypin) → 55 → 59 (F-J) |

Weg: rood G14→G34 (oude SCK), blauw J13→J19 (oude MISO) en de rode flexibele draad G15→B2.
De blauwe SCK-draad loopt schuin F28→G34, zodat G28 niet twee poten krijgt.

Overige routes:

| signaal | GPIO | route |
|---------|------|-------|
| PZEM TX | 43 | rij 12 A-E → A20 (grijs 0,8") = LV4; HV4 rij 20 → J18 (rood 0,2") → dupont I18 → RX van de PZEM's |
| PZEM RX | 42 | rij 11 A-E → E21 (bruin 1") = LV3; HV3 rij 21 → I26 (groen 0,5") → dupont F26 ← TX van de PZEM's |
| toerental | 40 | rij 9 A-E → dupont A9 (buiten het display) |
| relais | 41 | rij 10 A-E → dupont A10 |

Levelshifter: LV (A23) → 3V3-rail, GND (A22 en J22) → GND-rails, HV (J23) → 5V-rail. De PZEM's
krijgen 5V/GND met dupontdraden uit de rails (RO25, RI21). Kanaal 1 en 2 blijven vrij.

Het toerental zit op GPIO40 in plaats van 12: aan de F-J-kant zijn rij 18 en 26 de enige
vrije uitgangen naast het display en de levelshifter, en die zijn nodig voor de PZEM-lijnen.
Er is geen ADC-ingang meer: de systeemspanning komt uit de CS5460A bij de condensator
('cap'). Zonder geldige meting van die chip gaat het relais van de on-grid omvormer uit.

## Pintoewijzing

Alles staat in [`include/config.h`](../include/config.h).

| functie                          | GPIO | status |
|----------------------------------|------|--------|
| SPI SCK / MOSI / MISO            | 14 / 10 / 13 | SCK en MISO nieuw bedraden |
| CS CS5460A #1 / #2               | 11 / 44 | bedraad |
| CS TPL0501                       | 45   | bedraad; geen pull-up (strapping) |
| systeemspanning                  | –    | uit CS5460A 'cap' |
| toerental-puls                   | 40   | nieuw |
| relais on-grid omvormer (actief laag) | 41 | nieuw |
| pieper (passieve piëzo naar GND) | 1 (rij 15 F-J, alle borden) | nieuw, nog niet bedraad |
| PZEM TX → PZEM RX                | 43   | nieuw; via levelshifter, PZEM's op 5V |
| PZEM RX ← PZEM TX                | 42   | nieuw; via levelshifter |
| OLED SDA / SCL (optioneel)       | 3 / 2 | touch-I2C via JST CN2 |

### Aandachtspunten bij deze bedrading

* **CS van de potmeter op GPIO45.** GPIO45 bepaalt bij reset de flashspanning en moet dan
  laag zijn, dus geen pull-up. De interne pull-down houdt CS laag tijdens reset. De TPL0501
  neemt pas bij een opgaande flank van CS een waarde over, en de firmware schuift eerst de
  beginwaarde in en maakt dan pas CS hoog (`tpl0501.h`). Zo verspringt de wiper niet.
* **CS van CS5460A #2 op GPIO44** (U0RXD): tijdens het booten alleen ingang. Als de module
  zelf een pull-up op CS heeft, is dat hier geen probleem.
* **Rij 4 (VBAT) en rij 8 (GPIO38, display-voeding) op A-E vrijlaten** (rode kruisjes in de
  tekening): die gaatjes zitten aan de pin van het display vast.
* **Voeding (nieuw):**
  * CS5460A: VD+ (A37, A52) naar 3V3, VA+ (J37, J52) naar 5V, GND (A35, A50, J36, J51)
    naar GND.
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
* De TTL-kant zit op 5V, zoals in de oude opzet. De ESP32-S3 is niet 5V-tolerant, dus TX en
  RX gaan via de levelshifter (kanaal 4 en 3).
* Alternatief zonder levelshifter: de TTL-kant op 3V3 voeden. Met twee meters op één bus kan
  de RX-optocoupler dan krap worden (1k-mod van Tasmota).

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

Het oude I2C-display (adres 0x3C, `OLED_ADDR`) werkt als tweede scherm zodra het is
aangesloten; de firmware zoekt het bij het opstarten (`src/oled.cpp`). Het zit op de I2C-bus
van de touch (SDA 3, SCL 2; rij 13/14 F-J of JST-connector CN2); de touch-controller zit op
0x15, dus er is geen adresconflict. Beide gaan via Arduino Wire, zodat ze de bus delen.

## Testen met het oude bord (zonder touch)

Het bord zonder touch heeft op helft A-E een andere pinvolgorde dan de Touch-versie (rij 3-16):
39, 3V3, 3V3, GND, GND, 40, 41, 42, 43, 44, 45, 46, GND, GND. GPIO40 t/m 46 zitten daar één rij
dichter bij de USB. De bedrading blijft hetzelfde; flash dan `pio run -e t-display-s3-notouch -t upload`. Een gewone AMOLED met een touchscreen erop heeft dezelfde
pinvolgorde: `pio run -e t-display-s3-amoled-ts -t upload` (MAC in `MAC_AMOLED_TS`).
Die build gebruikt voor dezelfde rijen: toerental 41, relais 42, PZEM RX 43, PZEM TX 44,
CS CS5460A #2 45, CS potmeter 46. Rij 4 en 8 (A-E) zijn op dat bord 3V3 en GPIO40; daar zit niets op.

## Gewone T-Display-S3 (LCD)

De gewone T-Display-S3 (ST7789-LCD, 170x320) heeft twee headers van 12 pinnen. Met de USB naar
rij 1 komen ze in rij 5-16:

| rij | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | 14 | 15 | 16 |
|-----|---|---|---|---|---|----|----|----|----|----|----|----|
| F-J (P2) | 5V | GND | NC | NC | 13 | 12 | 11 | 10 | 3 | 2 | 1 | 3V3 |
| A-E (P1) | 3V3 | GND | GND | NC | 16 | 21 | 17 | 18 | 44 | 43 | GND | GND |

De voeding (J5, J6, A5, A7) en alle signaalrijen passen zonder wijziging, op één punt na: rij 8
(F-J) is NC, dus SCK komt van GPIO12 in rij 10 via een extra rood draadje van 0,2" H8→H10.
Haal dat weg als de Touch-versie erin gaat. Flashen: `pio run -e t-display-s3-lcd -t upload`.
Tekening: [`breadboard-lcd.svg`](breadboard-lcd.svg).

| functie | rij | GPIO |
|---|---|---|
| SCK | 10 (F-J) | 12 |
| MOSI / MISO / CS #1 | 12 / 9 / 11 (F-J) | 10 / 13 / 11 |
| toerental / relais | 9 / 10 (A-E) | 16 / 21 |
| PZEM RX / TX | 11 / 12 (A-E) | 17 / 18 |
| CS #2 / CS potmeter | 13 / 14 (A-E) | 44 / 43 |

GPIO43 is U0TXD: de ROM-bootloader schrijft er tijdens het opstarten op, dus de wiper van de
potmeter kan dan even verspringen; de firmware zet hem direct daarna goed.

## Bordherkenning en veilige stand

Een build voor het verkeerde bord kan het display kapotmaken (de LCD-build stuurt bijvoorbeeld
GPIO8/9 aan, op de AMOLED uitgangen van het display). Daarom vergelijkt de firmware bij het
opstarten, voordat hij ook maar één pin aanraakt, het MAC-adres met `MAC_TOUCH`, `MAC_NOTOUCH`, `MAC_AMOLED_TS` en
`MAC_LCD` in `include/secrets.h`:

* hoort het MAC bij het bord van deze build: normaal opstarten;
* hoort het bij een ander bord, of bij geen enkel bord: **veilige stand**. Er wordt geen display-,
  header- of relaispin aangeraakt; alleen wifi en OTA draaien. De console meldt elke 5 s welk bord
  het is en welke build je moet flashen, of (bij een onbekend bord) de regel voor `secrets.h`.

Bij een nieuw bord: eerst flashen, de MAC-regel uit de console in `secrets.h` zetten, opnieuw
flashen.

Op de AMOLED-borden controleert de firmware ook of het SCK-draadje H8-H10 van het LCD-bord er nog in
zit (rij 8 en 10 doorverbonden). Is dat zo, dan blijft GPIO12 een ingang, maar meldt de console het
en staat er in rood "brug H8-H10 weg!" op het display. Op het LCD-bord kan de firmware dat
draadje niet zien (rij 8 is daar NC); antwoorden de CS5460A's daar niet, kijk dan eerst of het erin
zit.

## Stuurpinnen van de CS5460A's vastgelegd

De breakouts hebben geen pull-weerstanden op RESET, MODE en PFMON. Zwevend gaan de chips
willekeurig in reset (en staan daarna stil), of in de auto-boot-stand, en staat LSD (lage
voeding) steeds aan. Daarom:

| pin | #1 | #2 | naar | draad |
|---|---|---|---|---|
| RESET (F-J) | rij 30 | rij 45 | VD+ (3V3) van dezelfde module | grijs 0,8" G30→E37, G45→E52, schuin onder de module door |
| MODE (A-E) | rij 31 | rij 46 | GND-pinrij van de module | groen 0,5" B31→B36, B46→B51 |
| PFMON (A-E) | rij 32 | rij 47 | 3V3-rail | geel 0,4" A32→LI33, A47→LI47 |

RESET niet naar de 5V-rail: die pin hoort bij het VD+-domein (3,3 V). De grijze draden moeten erin
voordat de modules erop gaan; G45 zit onder het lijf van de witte G38→G47.

## Overspanningsbeveiliging (dumplast)

![Schema overspanningsbeveiliging](dumpload.svg)

Losse analoge schakeling, onafhankelijk van de ESP32 (die kan vastlopen of
midden in een OTA-update zitten). Getekend met `scripts/dumpload.py`
(`pip install schemdraw`).

Waarom snel: als de condensatorbank wegvalt (beveiligingsprint opent, losse
draad) hangt de dynamo alleen nog aan de gelijkrichter en schiet de spanning
binnen milliseconden naar de open-klemspanning. Een relaismodule met
meetvertraging of een SSR (~1 ms) is dan te laat.

- **Plaats:** direct op de uitgang van de gelijkrichter, vóór alles wat de bank
  kan loskoppelen. C1 (4700 µF / 63 V) beperkt de stijging zonder bank tot
  ~3 V/ms bij 15 A.
- **Voeding (laag verbruik):** R1 (220k) houdt DZ1 (12 V) op ~60 µA; Q2
  (MPSA42, 300 V) is een emittervolger die alleen levert wat de schakeling
  vraagt, ~11,4 V. Werkt tot ver boven 80 V op de bus.
- **Drempel:** een helft van een TLC3702 (DIP-8, push-pull, 3–16 V, ~9 µA
  per helft) vergelijkt de deler (R3 + RV1 / R4, ≈ 1:12,4, ~26 µA) met een
  LM4040-2.5 (min. 60 µA, hier ~90 µA via R2). Aan bij ~31 V, met RV1
  instelbaar van 30,4 tot 33 V. De TLC3702 hangt aan de +12 V-rail, niet aan
  de bus: die blijft ook bij 80 V op de bus onder ~12 V.
- **Ongebruikte helft:** 1IN+ (pin 3) aan GND, 1IN− (pin 2) aan VS, 1OUT
  (pin 1) los; zo ligt de uitgang vast op laag.
- **Hysterese:** R6 (6M8) van de push-pull-uitgang naar IN+ geeft ~2 V: uit
  bij ~29 V.
  Zonder hysterese komt de MOSFET half in geleiding en verstookt hij het
  vermogen zelf.
- **Schakelen:** TC4420 geeft flanken van ~50 ns, zodat Q1 ook bij een paar
  honderd Hz–1 kHz (bank weg) koel blijft. In rust (ingang laag) trekt hij
  maar 55 µA. IRFB4110: 100 V, ~4 mΩ, ~1,2 W bij 16 A; op een klein
  koelprofiel. De gate ziet nooit de bus.
- **D2** (Schottky) over de dumplast is verplicht (snelle flanken,
  draadgewonden weerstand). **D3** (TVS) is een optioneel vangnet voor de
  eerste microseconden.
- **Gedrag:** met bank: rustige cycli van seconden tussen 31 en 29 V. Zonder
  bank: snelle shuntregelaar die de bus tussen 29 en 31 V houdt, zodat de
  omvormers heel blijven.

- **ESP32 (eerder ingrijpen):** GPIO40 zet via D5 (BAT85) de dumplast aan,
  naast de comparator via D4 (diode-OF op de ingang van de TC4420, R9 100k
  houdt die laag als beide laag zijn). De hysterese van de comparator blijft
  zo ongemoeid, en hangt of herstart de ESP32, dan blijft de hardware
  gewoon werken. 3,3 V − ~0,25 V ≈ 3 V is ruim boven de 2,4 V van de
  TC4420; de 11 V van de comparator komt door D5 niet bij de ESP32.
- **Terugmelding:** R10/R11 (100k/33k) delen de comparatoruitgang naar
  ~2,8 V voor GPIO39: hoog = de hardware grijpt in. Kost alleen stroom
  terwijl de comparator hoog is.
- **Firmware:** dumpt standaard vanaf 30,0 V tot onder 29,5 V (`dump at`,
  zie README). In mode cv houdt de on-grid omvormer de spanning normaal al
  op 28 V; de dumplast is voor als dat niet lukt. Ook de ESP32-GND moet
  naar het sterpunt.

Ruststroom (bus onder de drempel), samen ~0,25 mA (was ~13 mA met een gewone
zenervoeding): R1/DZ1 ~60 µA, deler ~26 µA, LM4040 ~90 µA, TLC3702 ~18 µA,
TC4420 ~55 µA. Een volle bank (42 F, ~30 V) loopt daardoor pas na ongeveer
twee maanden leeg.

Onderdelenlijst: [dumpload-bom.md](dumpload-bom.md).

### Breadboard

![Breadboard overspanningsbeveiliging](breadboard-dumpload.svg)

Past op een halve breadboard (30 rijen). Gemaakt met
`scripts/breadboard_dumpload.py`; het script controleert dat de verbindingen
op de breadboard precies de netten van het schema vormen.

- Bovenste buitenrail = BUS+ (~31 V!), onderste buitenrail = +12 V uit Q2,
  beide binnenrails = GND (aan beide uiteinden doorverbonden).
- U1 (TLC3702) zit gedraaid: pin 1 rechtsboven, inkeping rechts. Pinout:
  1 1OUT, 2 1IN−, 3 1IN+, 4 GND, 5 2IN+, 6 2IN−, 7 2OUT, 8 VDD. Gebruikt
  wordt helft 2 (pin 5/6/7), aan de onderkant bij de +12 V-rail.
- Pinouts (benen naar beneden, platte kant naar je toe): MPSA42 = E B C,
  IRFB4110 = G D S. LM4040 in TO-92: pin 1 nc, 2 kathode, 3 anode (volgens de
  datasheet, onderaanzicht): controleer dit vóór het insteken.
- RV1 wordt als regelweerstand gebruikt: alleen eind 1 en de loper, eind 2
  los.
- C5, C6 (100n) en C7 (10µ) zitten tussen de +12V- en GND-rail, vlak bij de
  IC's.
- Twee draden naar de ESP32: rij 18 (onder) → GPIO40 (dump aan, via D5) en
  rij 17 (onder) → GPIO39 (terugmelding). Op de AMOLED met touchscreen zijn
  dat rij 8 en rij 3 aan de A-E-kant van het display.
- Q1 staat er alleen voor een proef met een kleine last (lampje aan D). Voor
  de echte dumplast (16 A): Q1 op een koelprofiel naast RL, gate (via R7) en
  source met een kort getwist draadpaar naar de breadboard; RL, D2, C1 en D3
  met dikke draden op de gelijkrichter.

Afstellen: voed de schakeling met een labvoeding op BUS+/GND (zonder
dynamo), draai RV1 tot Q1 net inschakelt bij 31,0 V (lampje gaat aan), en
controleer dat hij afvalt rond 29 V.
