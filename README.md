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

Zie [docs/hardware.md](docs/hardware.md) voor de bedrading op de breadboard; de defines staan in
`include/config.h`. In het kort: SPI SCK 2, MOSI 10, MISO 3; CS 11 (CS5460A #1), 44 (CS5460A #2)
en 16 (TPL0501, met 10k pull-up). Daarnaast ADC op GPIO1, toerental 12, relais 21, PZEM 17/18 en
OLED 13/43.

## Te ijken

* `SYSV_ADC_SCALE`: de oude factor 34.48 gold voor de ESP8266-chip achter de 220k/100k-deler
  van de NodeMCU.
* `GEN_/CAP_VGAIN` (deler) en `GEN_/CAP_IGAIN` (shunt in ohm; negatief maken als het teken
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
