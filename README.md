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

* SPI: SCK 14, MOSI 10, MISO 13; CS 11 (CS5460A #1 "cap", bovenste module, bij de condensator),
  44 (CS5460A #2 "gen", onderste module, bij de generator), 45 (TPL0501, geen pull-up)
* toerental 40, relais 41, PZEM TX 43 / RX 42 (via de levelshifter, PZEM's op 5V)
* OLED (optioneel) op de I2C-bus van de touch: SDA 3, SCL 2, via JST-connector CN2
* dumplast (AMOLED met touchscreen en het bord zonder touch): GPIO40 = dump aan, GPIO39 =
  terugmelding van de comparator (zie onder)
* niet gebruiken: GPIO38 (display-voeding, rij 8 A-E), rij 4 A-E (VBAT), GPIO9 (TE van het display)

## Spanningsdeler voor de CS5460A's

De spanningsingang van de CS5460A (VIN+ tegen VIN−) kan maximaal ±250 mV aan en moet dicht bij
de GND van de module blijven. Elke module ("gen" direct na de brugcel, "cap" bij de condensator)
krijgt daarom een eigen deler van twee enkelvoudige weerstanden uit de standaardreeks:

```
DC+ ──[R1 1M]──┬───────── VIN+
               │
           [R2 6k8]   (‖ C 100 nF, alleen als het nodig blijkt)
               │
DC− (= GND) ───┴───────── VIN−
```

| onderdeel | waarde | waarom |
|---|---|---|
| R1 | 1 MΩ (E6/E12/E24), 1 % metaalfilm | beperkt de stroom tot ~30 µA |
| R2 | 6,8 kΩ (E6/E12/E24), 1 % metaalfilm | deelverhouding (R1+R2)/R2 = 148 : 1 |
| C (optioneel) | 100 nF over R2 | alleen als de meting onrustig is, zie onder |

* **Schaal:** 30 V geeft 0,203 V op VIN+; volle schaal (250 mV) zit bij **37,0 V**. Daarboven
  klemt de meting (de chip zet dan zijn overbereikvlag); kapot gaat er pas iets bij een paar
  honderd volt, omdat R1 de stroom beperkt. Meer marge nodig: R2 = 6,2 kΩ (E24) geeft 40,6 V,
  5,6 kΩ geeft 44,9 V.
* **In de firmware:** `GEN_VGAIN` en `CAP_VGAIN` in `include/config.h` zijn R2/(R1+R2) =
  6k8 / 1M0068 = **0.00675**. Andere weerstanden: die verhouding invullen en daarna ijken tegen
  een multimeter.
* **Condensator:** de grote condensator in het systeem vlakt rimpel en dips al af, en met het
  hoogdoorlaatfilter uit meet de chip √(DC² + rimpel²): een paar honderd mV rimpel op 29 V is
  verwaarloosbaar. Begin dus zonder. Springt een meting merkbaar (vooral "gen", direct na de
  brugcel), zet dan 100 nF over R2 van die deler.
* **Plaats:** bij de schroefklemmen van de module (VIN+/VIN−), met krimpkous of op een stukje
  gaatjesprint. Dan loopt de busspanning door de lange draad en de gedeelde spanning
  (impedantie 6,8 kΩ) alleen over de laatste centimeters, zodat er geen brom of schakelruis
  van de omvormers op komt. Op de breadboard is weinig ruimte (zie de groene balken in de
  tekening: rij 41 en de kolommen A/B).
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

## Kalibreren via de console

De firmware zelf (display, consolecommando's en -meldingen, Home Assistant) is Engelstalig;
`help` op de console geeft alle commando's.

Typ in de USB-console (`pio device monitor`); de waarden komen in het flashgeheugen (NVS) en
worden na elke start en elke chipreset teruggezet.

| commando | wanneer | doet |
|---|---|---|
| `cal v` | DC+ van beide delers aan GND | offsetkalibratie spanningskanalen (chip) |
| `cal i` | geen stroom door beide shunts | offsetkalibratie stroomkanalen (chip) |
| `cal vscale gen\|cap <V>` | echte spanning erop, multimeter meet `<V>` | VGAIN zo dat de meting `<V>` wordt |
| `cal iscale gen\|cap <A>` | bekende stroom `<A>` | IGAIN zo dat de meting `<A>` wordt |
| `cal shunt gen\|cap <mV> <mOhm>` | stroom loopt, multimeter meet `<mV>` over de shunt van `<mOhm>` | als `cal iscale` met I = mV/mOhm |
| `cal rshunt gen\|cap <mOhm>` | altijd | IGAIN = nominale shuntwaarde (zonder meting) |
| `cal show` | | offsets en schalen laten zien |
| `cal clear` | | alles terug naar `include/config.h` |

Energietellers per omvormer (on/off-grid), uit de meterstand van de PZEM's. Die tellen zelf door,
ook over een herstart van de ESP heen.

- **trip** begint na elke herstart op 0 en wordt niet bewaard. `trip reset` zet beide op 0,
  `trip reset on` of `trip reset off` één ervan.
- **tot** loopt vanaf een beginstand die in NVS staat en dus een herstart overleeft. `total reset [on|off]`
  zet het totaal op 0, `total set on|off <Wh>` op een gekozen waarde. Zonder bewaarde beginstand is
  on-grid tot = meterstand + `TOTAL_OFFSET_WH` (zoals de oude firmware) en off-grid tot = meterstand.
- De PZEM telt in hele Wh; trip en tot staan tot 9999 Wh in hele Wh, daarboven in kWh.
- Na de start staan vermogen, trip en tot op `----` tot de PZEM antwoordt. Valt een PZEM weg
  (on-grid: handschakelaar uit, dan heeft hij geen voeding), dan wordt zijn vermogen `----` en
  blijven trip en tot op de laatst bekende meterstand staan.

Verder: `cap reset` (capaciteitsschatting opnieuw), `brightness <0-255>` (helderheid van het display, ook als
slider "Display brightness" in Home Assistant, bewaard in NVS), `scan …` (zie onder).

### Modus: free, constante spanning (cv) of constante last (load)

- `mode free` (standaard): de fietser, Home Assistant of een scan bepaalt de potmeter; de fietser
  let zelf op de spanning.
- `mode cv [V]`: constante spanning (standaard 28.0 V). Boven het instelpunt gaat de on-grid
  omvormer omhoog, eronder omlaag. Een PI-regelaar berekent het gewenste vermogen; de
  omvormertabel zet dat om in een potmetercode. De versterking schaalt met de geschatte capaciteit
  (`CV_KP_REL`, `CV_KI_REL` in `config.h`). Kan alleen met een bruikbare tabel; HA en `scan`
  blijven dan van de potmeter af. **Nog niet beproefd**, alleen gesimuleerd.
- `mode load [W]`: constante last (standaard 150 W). Het verbruik (opgewekt min opslag: on-grid
  plus off-grid plus verliezen) blijft op het instelpunt doordat de on-grid omvormer bijregelt
  (`CL_KI`). Onder `CL_V_LOW` (23 V) piept hij laag met "pedal harder!": de fietser levert de last
  niet. Is het verbruik met de omvormer op zijn laagste stand al te hoog (off-grid verbruikt meer,
  of de omvormer levert op code 0 nog vermogen), dan staat er "min too high!" op het display; kan
  de omvormer niet meer opnemen, dan "max reached!" (geen piep: de fietser kan er niets aan doen).
  Ook alleen met een tabel. **Nog niet beproefd.**
- `mode` toont modus, instelpunten en tabel; de modus en de instelpunten staan in NVS. `debug cv`
  toont elke seconde wat de regelaar doet (in beide modi).

Omvormertabel (code → on-grid W, in NVS):

- `scan …`, daarna `table take`: de meetpunten van de laatste scan worden de tabel (gesorteerd,
  vermogen niet-dalend gemaakt) Stopte de scan voor code 255 (bij 250 W of met `scan stop`), dan
  geldt voor alle hogere codes hetzelfde vermogen als de laatste (te veel): de tabel krijgt een
  punt op 255 met dat vermogen, zodat de regelaars niet boven de laatste gemeten code komen.
- `table set <code> <W>`: één punt toevoegen of vervangen; `table show`, `table clear`.

Pieper (passieve piëzo van `PIN_BEEP`, rij 15 F-J, naar GND; `-1` = geen pieper): snel en hoog
met "pedal softer!" op het display als de spanning boven 29 V komt, of in mode cv te hoog is
terwijl de omvormer al op zijn maximum staat; langzaam en laag met "pedal harder!" als de spanning
in mode cv te laag is terwijl de omvormer al op 0 staat. Een melding blijft minstens 3 s staan.

Volgorde: eerst `cal v` (en `cal i`), dan pas de schaal. Wacht na het aansluiten een paar
seconden tot de meting stabiel is; de schaal wordt uit de laatste meetcyclus bepaald.

## Gen en cap meten dezelfde seconde

De twee CS5460A's worden samen gestart (vlak na elkaar, enkele µs), bij het opstarten, na `cal v`/
`cal i`/`cal clear`, na een herstart van een meter en elke `CS_RESYNC_S` (600) seconden. Zo meten ze
over dezelfde periode en is opwek min opslag het verbruik van die seconde. Elke module heeft een
eigen kristal; twee kristallen van ±50 ppm lopen hoogstens 0.1 ms per seconde uit elkaar, na 600 s
dus hoogstens 60 ms. Het periodiek herstarten gebeurt vlak na een meetcyclus van beide; het stukje
cyclus dat daarbij wegvalt, telt mee met het laatste vermogen. `debug cs` meldt elke herstart.

Helemaal zonder uitlopen: de CPUCLK-uitgang van de ene CS5460A naar XIN van de andere (en het
kristal van die tweede weg), dan lopen ze op één klok.

## Potmeter: weerstand L-W en parallelweerstand

De omvormer hangt aan L en W van de TPL0501 (A59 en A60 op de breadboardtekening). Volgens de
datasheet is de weerstand L-W = code/256 × R_TOTAL (100 kΩ, ±20 %), plus in serie de wiper- en
terminalweerstand (`POT_R_ZERO`, 125 Ω): code 0 ≈ 0.13 kΩ, code 1 ≈ 0.52 kΩ, 255 ≈ 99.7 kΩ. Display,
`pot` en de scan-CSV rekenen zo. Absoluut is dat ±20 %; de verhouding tussen de codes klopt wel.

Gebruikt de omvormer maar een klein deel van dat bereik, dan kan er een weerstand parallel aan
L-W (B59-B60 op de tekening, "Rpar (optie)"). Het bereik wordt dan 0.13 kΩ .. R_TOTAL‖Rpar, met
fijnere stappen bovenin: met 22 kΩ is code 128 ≈ 15.3 kΩ en 255 ≈ 18.0 kΩ, met 47 kΩ 24.3 en
31.9 kΩ. Geef de waarde door met `pot rpar <ohm>` (0 = geen, in NVS), dan kloppen display en
scan weer. Kies Rpar na een scan: iets boven de weerstand waarbij de omvormer zijn maximum haalt.

## Potmeter-scan (karakteristiek van de on-grid omvormer)

De potmeterbesturing van de omvormer heeft hysterese en is niet lineair. `scan` meet de
karakteristiek, altijd van onderaf benaderd:

    scan                      (= scan 0 255 1 3 8 4)
    scan <van> <tot> <stap> <nul_s> <wacht_s> <meet_s>
    scan stop

Per code: `nul_s` seconden op 0, dan de code, `wacht_s` seconden inregelen, en `meet_s`
seconden lang elke seconde meten. Per code komt er één CSV-regel:

    scan,code,kohm,ongrid_W,ongrid_V,n,gen_V,gen_A,gen_W,cap_V,cap_A,cap_W,rpm

De scan stopt bij `<tot>` of zodra de on-grid omvormer gemiddeld 250 W levert (`SCAN_PMAX` in
`src/scan.h`); de potmeter gaat daarna terug naar 0. Tijdens de scan negeert de firmware de
potmeter-slider in Home Assistant. Zorg voor een gelijkmatige bron (constant trappen of een
labvoeding op de bus), anders meet je de bron mee. Met de standaardinstelling duurt een stap
15 s; alle 256 codes zijn ruim een uur. Grof eerst, dan fijn: bijvoorbeeld `scan 0 255 8`, daarna
`scan 96 160 1` rond het interessante gebied. Opslaan: `pio device monitor | tee scan.log`, of
via MQTT (zie hieronder).

## Touchscreen: instellingenscherm

Op de borden met touchscreen (`t-display-s3-amoled-ts`, `t-display-s3`) opent de knop bovenaan
het touchscreen een instellingenscherm: modus (`free`, `cv`, `load`; zonder omvormertabel zijn
cv en load grijs), het instelpunt met `-`/`+` (cv 0.5 V, load 10 W per stap; vasthouden herhaalt)
en de helderheid. Wijzigingen gaan meteen in, net als de consolecommando's (NVS, Home Assistant).
Nog eens op de knop, of 15 s niets aanraken: terug naar het gewone scherm. `menu` op de console
doet hetzelfde als de knop.

Op het gewone scherm: verticaal vegen is één stap omhoog (veeg omhoog) of omlaag. In mode free
verandert dat het on-grid vermogen met 10 W (via de omvormertabel; zonder tabel 8 potmetercodes),
in cv het instelpunt met 0.5 V, in load met 10 W. De onderste regel toont het gevraagde on-grid
vermogen (free: volgens de tabel bij de huidige potmeterstand; cv/load: het doel van de regelaar),
zonder tabel de potmetercode.

De touchcontroller (CST816, I2C 0x15 op GPIO3/2) en vooral de plek van de knop zijn nog niet
nagekeken. Eerst: `i2c` (moet 0x15 vinden), dan `debug touch on`, op de knop en in de hoeken
drukken en de ruwe x/y bekijken. Klopt de knop of de spiegeling niet, pas dan `TOUCH_BTN_*` en
`TOUCH_FLIP_*` in `config.h` aan.

## Extra I2C-display (oude geel/blauwe OLED)

Een SSD1306 128x64 op 0x3C (`OLED_ADDR`) aan de I2C-bus van de touch (GPIO3 SDA, GPIO2 SCL; rij 13
en 14 F-J) wordt bij het opstarten gevonden en elke seconde bijgewerkt: bovenaan (geel)
"Power brief (W)", daaronder vier kwadranten generated, stored (met minteken bij ontladen), used
en AC out (on-grid plus off-grid volgens de PZEM's), hoogstens drie cijfers in FreeSansBold 12 pt.
Zonder display meldt de log `oled: no display` en gebeurt er verder niets.

## Dumplast (overspanningsbeveiliging)

Een losse analoge schakeling ([schema](docs/dumpload.svg), [breadboard](docs/breadboard-dumpload.svg),
[onderdelen](docs/dumpload-bom.md), uitleg in [docs/hardware.md](docs/hardware.md)) zet bij ~31 V
zelf een dumplast aan en bij ~29 V weer uit, ook als de ESP32 hangt. De firmware kan eerder
ingrijpen via GPIO40 (diode-OF naast de comparator) en leest op GPIO39 of de hardware zelf
ingrijpt.

* `dump`: stand tonen (modus, drempels, firmware/hardware aan of uit)
* `dump auto`: de firmware dumpt vanaf de aan-drempel tot onder de uit-drempel (standaard 30,0 en
  29,5 V); `dump off`: de firmware dumpt nooit (de hardware nog wel). Bewaard in NVS.
* `dump at <aan V> <uit V>`: drempels (NVS), 20 ≤ uit < aan ≤ 32 V
* `dump on [s]`: nu dumpen voor s seconden (standaard 60), voor een proef; stopt ook onder 20 V

Op het display staat onderaan "dump" (geel) zolang de firmware dumpt en "DUMP: hardware!" (rood)
als de comparator ingrijpt. In Home Assistant: binaire sensoren "Dump load (firmware)" en
"Dump load (hardware)".

## Debugmeldingen

Per subsysteem aan/uit met `debug <name> on|off` (of `debug all on|off`; `debug` toont de
stand), en in Home Assistant met een schakelaar per subsysteem (configuratie-entiteiten
"Debug …"). De stand staat in NVS, dus ook het opstarten is te volgen; zonder bewaarde stand
staan alleen `status` en `capacitor` aan. Alle meldingen beginnen vooraan de regel.

| naam | meldt |
|------|-------|
| `pzem` | elke Modbus-vraag aan de PZEM's: geen antwoord (met het verstuurde frame), te weinig bytes, verkeerde kop of Modbus-foutantwoord, CRC-fout (met de ontvangen bytes), of de gelezen waarden |
| `cs` | elke meetcyclus (1/s) van gen en cap: V, A, W en het statusregister |
| `touch` | elke aanraking met de ruwe x/y van de touchcontroller (bij aan/los en bij 8 px verschuiven) |
| `rpm` | elke seconde: niveau van de toerentalpin, aantal stijgende flanken (en hoeveel het 333 ms-filter weggooide), pulsen, periode, tijd sinds de laatste puls, rpm |
| `csreg` | elke 10 s per CS5460A: status, versie, config, cyclus, aantal cycli en herstarts |
| `cv` | elke seconde in mode cv: spanning, fout, C, doelvermogen, potmeter |
| `mqtt` | binnenkomende MQTT-berichten (behalve de console) |
| `wifi` | extra regel in de status: status, ssid, kanaal, bssid |
| `status` | de statusregel elke 10 s (standaard aan) |
| `capacitor` | de condensatorregel elke 10 s: C, aantal cycli, energie t.o.v. 21 V (standaard aan) |

De statusregel (elke 10 s) toont altijd of de PZEM's antwoorden (`pzem on ok off --`). Met
`debug csreg` komen daar de registers van beide CS5460A's bij, met `debug pzem` per PZEM de tellers:
ok, geen antwoord, te kort, verkeerde kop, CRC-fout.

## Console via MQTT

Alles wat op de USB-console komt, gaat ook naar `faradfahrrad/console/out` (niet retained), ook
de opstartlog van vóór de wifi (ringbuffer van 4 kB). Commando's gaan naar
`faradfahrrad/console/in`; de firmware herhaalt ze niet (de Python-client toont ze zelf).

    mosquitto_sub -h 192.168.4.1 -t faradfahrrad/console/out | tee console.log
    mosquitto_pub -h 192.168.4.1 -t faradfahrrad/console/in -m "cal show"

Zo kan een `scan` ook draaien zonder pc aan de USB.

Of met de Python-client (`pip install paho-mqtt prompt_toolkit`; met prompt_toolkit komt binnenkomende
uitvoer boven de invoerregel en blijft wat je aan het typen bent staan, zonder valt hij terug op
readline); broker, poort, gebruiker en wachtwoord komen
uit `include/config.h` en `include/secrets.h`:

    python3 scripts/console.py                       # interactief, met geschiedenis (pijltjes)
    python3 scripts/console.py -c "cal show"         # één commando; -w 3 = 3 s uitvoer afwachten
    python3 scripts/console.py | tee console.log     # alleen meelezen en bewaren

`--host`, `--port`, `--user`, `--password` (of `FARADFAHRRAD_MQTT_PASSWORD`) en `--node` gaan voor.

## OTA-update

De firmware luistert altijd naar ArduinoOTA (hostnaam `faradfahrrad`, wachtwoord `OTA_PASSWORD`
uit `include/secrets.h`), ook in de veilige stand. Per bord een eigen env:

    export FARADFAHRRAD_OTA_PASSWORD=...
    pio run -e ota-lcd -t upload        # gewone T-Display-S3 (LCD)
    pio run -e ota -t upload            # AMOLED Touch
    pio run -e ota-notouch -t upload    # oude AMOLED zonder touch
    pio run -e ota-amoled-ts -t upload  # gewone AMOLED met touchscreen erop

`upload_port` in `platformio.ini` is `faradfahrrad.iot.snel.it`; pas dat aan of gebruik het
IP-adres (`--upload-port 192.168.4.7`). Het bord moet wel met de wifi verbonden zijn.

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
`AH_TEST` op 1 (CS5460A #2, "gen"), kortsluit VIN+ en VIN- van die module naar GND en kijk op
de console naar de regels `ah-test:`.
