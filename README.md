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
Lukt uploaden niet, houd dan BOOT ingedrukt, druk op RST en laat BOOT los.

## Pinnen (voorstel, alles in `include/config.h`)

| functie                        | GPIO | header        |
|--------------------------------|------|---------------|
| SPI SCK                        | 18   | rechts (P1)   |
| SPI MOSI → SDI / DIN           | 21   | rechts        |
| SPI MISO ← SDO (CS5460A's)     | 17   | rechts        |
| CS CS5460A gelijkrichter       | 43   | rechts        |
| CS CS5460A condensator         | 44   | rechts        |
| **CS TPL0501 (potmeter)**      | **16** | rechts      |
| systeemspanning (ADC1_CH0)     | 1    | links (P2)    |
| toerental-puls (pull-up)       | 2    | links         |
| OLED SCL (optioneel)           | 3    | links         |
| relais off-grid (actief laag)  | 10   | links         |
| PZEM TX → levelshifter → PZEM RX | 11 | links         |
| PZEM RX ← levelshifter ← PZEM TX | 12 | links         |
| OLED SDA (optioneel)           | 13   | links         |

Levelshifterkanalen 3 en 4 zijn vrij.

Waarom GPIO16 voor de potmeter: geen strapping-pin, geen UART0 en op de niet-touch versie
nergens aan verbonden. GPIO43 (U0TXD) wiebelt tijdens het booten met de ROM-log. Dat is
onschuldig voor een CS5460A (die resetten we toch met SYNC), maar bij de TPL0501 neemt de
wiper de inhoud van het schuifregister over bij elke opgaande flank van CS.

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
