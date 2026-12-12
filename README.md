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
