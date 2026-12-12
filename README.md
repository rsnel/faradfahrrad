# Fa(hr)rad op ESP32-S3 (T-Display-S3)

Controller voor een hometrainer met een 3-fase dynamo (nominaal 24 V), een bruggelijkrichter,
een grote condensator, een on-grid en een off-grid omvormer en DC/DC-converters voor 5 V en 12 V.

Opvolger van de ESPHome-config op een ESP8266 met SSD1306
([`esphome-legacy/faradfahrrad.yaml`](esphome-legacy/faradfahrrad.yaml)).

* [docs/hardware.md](docs/hardware.md): systeemoverzicht, pinnen, modules en aandachtspunten
* [docs/datasheets.md](docs/datasheets.md): links naar de datasheets

## Bouwen

    cp include/secrets.h.example include/secrets.h   # invullen
    pio run -e t-display-s3 -t upload                # eerste keer via USB-C
    FARADFAHRRAD_OTA_PASSWORD=... pio run -e ota -t upload

De eerste keer moet via USB: ESPHome-OTA en ArduinoOTA zijn verschillende protocollen.
Stopt de build bij `bootloader.bin` met `No module named 'intelhex'`, dan installeert
`scripts/esptool_deps.py` die module zelf in de PlatformIO-omgeving; draai de build gewoon
opnieuw. Handmatig kan het ook: `~/.platformio/penv/bin/python -m pip install intelhex`.

Lukt uploaden niet, houd dan BOOT ingedrukt, druk op RST en laat BOOT los.

## Pinnen

![aansluitschema](docs/wiring.svg)

Bord: LilyGO **T-Display-S3 AMOLED Touch** (1.91", RM67162 via QSPI, touch CST816). Zie
[docs/hardware.md](docs/hardware.md) en `include/config.h`. In het kort:

* SPI: SCK 14, MOSI 10, MISO 13; CS 11 (CS5460A #1), 44 (CS5460A #2), 45 (TPL0501, geen pull-up)
* toerental 40, relais 41, PZEM TX 43 / RX 42 (via de levelshifter, PZEM's op 5V)
* OLED (optioneel) op de I2C-bus van de touch: SDA 3, SCL 2, via JST-connector CN2
* niet gebruiken: GPIO38 (display-voeding, rij 8 A-E), rij 4 A-E (VBAT), GPIO9 (TE van het display)

## Spanningsdeler voor de CS5460A's

De spanningsingang van de CS5460A (VIN+ tegen VIN−) kan maximaal ±250 mV aan en moet dicht bij
de GND van de module blijven. Elke module ("gen" direct na de brugcel, "cap" bij de condensator)
krijgt daarom een eigen deler:

```
DC+ ──[R1 1M5]──┬───────── VIN+
                │
             [R2 10k]  ‖ C 100 nF
                │
DC− (= GND) ────┴───────── VIN−
```

| onderdeel | waarde | waarom |
|---|---|---|
| R1 | 1,5 MΩ (bijv. 1 MΩ + 470 kΩ + 33 kΩ in serie) | beperkt de stroom tot ~20 µA; een kortgesloten R1 is dan nog geen ramp als hij uit meerdere stuks bestaat |
| R2 | 10 kΩ | deelverhouding (R1+R2)/R2 = 151 : 1 |
| C | 100 nF over R2 | onderdrukt pieken en brom; voor een DC-meting kost het niets |

* **Schaal:** 30 V geeft 0,199 V op VIN+; volle schaal (250 mV) zit bij ±37,7 V. Komt de bus
  hoger, neem dan een grotere R1 (2,2 MΩ geeft 0,25 V pas bij 55 V).
* **In de firmware:** `GEN_VGAIN` en `CAP_VGAIN` in `include/config.h` zijn R2/(R1+R2) =
  10k / 1M51 = **0.00662**. Andere weerstanden: die verhouding invullen en daarna ijken tegen een
  multimeter.
* **Plaats:** bij de schroefklemmen van de module (VIN+/VIN−) of bij de DC-bus, met krimpkous of
  op een stukje gaatjesprint. Dan loopt er alleen een paar honderd mV door de draad naar de
  module. Op de breadboard is weinig ruimte (zie de groene balken in de tekening: rij 41 en de
  kolommen A/B).
* **Gemeenschappelijke min:** VIN− en de bus-min moeten hetzelfde punt zijn als de GND van de
  controller (0 Ω tussen bus-min en de GND-rail). Zit de stroomshunt in de min, verbind dan GND
  aan de kant van de bus-min van de shunt en IIN− aan de GND-kant.
* **Veiligheid:** niet elke on-grid omvormer scheidt zijn DC-ingang van het net. Meet één keer
  met draaiende omvormer de AC-spanning tussen bus-min en randaarde: dat moet hooguit een paar
  volt zijn. Tot dat zeker is geen laptop via USB aansluiten terwijl de omvormer op het net
  staat; gebruik OTA en de console via het netwerk.
* **Zonder deler** zweeft de ingang: kortgesloten maar niet aan GND gaf ~1,7 V op het display,
  en een vinger op de pads ~33 V (50 Hz-brom via je lichaam). Dat is normaal en verdwijnt zodra
  R2 erover zit. Wat dan overblijft is de offset van de omzetter; een offsetkalibratie volgt nog.

## Te ijken

* `GEN_/CAP_VGAIN` (deler; `CAP_VGAIN` bepaalt ook de systeemspanning en dus het relais) en `GEN_/CAP_IGAIN` (shunt in ohm; negatief maken als het teken
  niet klopt). De vermogensschaal komt uit de ESPHome-component cs5460a. Controleer die
  tegen een multimeter.
* Een DC-offsetkalibratie van de CS5460A (ingangen kortsluiten) zit er nog niet in.

## Onzeker / niet getest

* Niet gecompileerd (PlatformIO-registry was niet bereikbaar). `pzem.cpp`, `cs5460a.cpp` en
  `ha_mqtt.cpp` zijn tegen stub-headers syntactisch gecontroleerd.
* Staat het beeld verschoven of op z'n kop, kijk dan naar `offset_x`/`offset_rotation` in
  `display.cpp` en naar `setRotation(1)` (of 3).

## Licentie

GPLv3 of later; zie [LICENSE](LICENSE).

## Lettertypes van het display

Het display gebruikt de indeling van de oude OLED, met Courier New en Material Design Icons.
`include/font_mdi.h` (Apache 2.0) staat in de repo. Courier New mag niet in de repo; maak
`include/font_courier.h` zelf uit je eigen `Courier_New.ttf` (Pillow nodig):

    python3 scripts/mkfont.py courier Courier_New.ttf > include/font_courier.h

Zonder dat bestand valt de firmware terug op FreeMono. De pictogrammen opnieuw maken:
`python3 scripts/mkfont.py mdi materialdesignicons-webfont.ttf > include/font_mdi.h`.

## Zijproject: CS5460A als Ah-teller

Plan voor een Ah-teller in een aftakking van de thuisaccu: [`docs/CS5460A_Ah_counter.md`](docs/CS5460A_Ah_counter.md).
De firmware heeft een proefstand om de methode te testen: zet in `include/config.h`
`AH_TEST` op 1 (CS5460A #1, "gen"), kortsluit VIN+ en VIN- van die module naar GND en kijk op
de console naar de regels `ah-test:`.
