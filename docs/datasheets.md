# Datasheets

De PDF's zelf staan niet in deze repository:

* **Texas Instruments** geeft alleen toestemming om de documenten te gebruiken bij het
  ontwikkelen met de betreffende TI-chip. Elke andere vorm van reproductie en weergave is
  verboden.
* **Cirrus Logic** staat kopiëren alleen toe voor intern gebruik binnen je eigen organisatie.
* Voor de **PZEM-004T**-handleiding en de **LilyGO**-documentatie is geen licentie bekend
  die herverspreiding toestaat.

Daarom alleen links:

| onderdeel | document |
|-----------|----------|
| TPL0501 digitale potmeter | https://www.ti.com/lit/ds/symlink/tpl0501-100.pdf (SLIS136) |
| CS5460A vermogens-/energie-IC | https://statics.cirrus.com/pubs/proDatasheet/CS5460A_F5.pdf (DS487F5) |
| T-Display-S3 (schema, pinout, voorbeelden) | https://github.com/Xinyuan-LilyGO/T-Display-S3 |
| ESP32-S3 datasheet | https://www.espressif.com/sites/default/files/documentation/esp32-s3_datasheet_en.pdf |
| ESP32-S3 technical reference manual | https://www.espressif.com/sites/default/files/documentation/esp32-s3_technical_reference_manual_en.pdf |
| PZEM-004T v3 | handleiding van Peacefair (Modbus-registers staan ook in [hardware.md](hardware.md)) |

## Gebruikte bronnen voor de firmware

* De initialisatie en schaling van de CS5460A zijn gebaseerd op de ESPHome-component
  [`cs5460a`](https://github.com/esphome/esphome/tree/dev/esphome/components/cs5460a).
* De LovyanGFX-configuratie voor de T-Display-S3 komt van de pinnen in LilyGO's voorbeelden.
