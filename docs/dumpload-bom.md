# Onderdelenlijst overspanningsbeveiliging (dumplast)

Bij het schema [dumpload.svg](dumpload.svg) en de breadboard-opbouw
[breadboard-dumpload.svg](breadboard-dumpload.svg); uitleg in
[hardware.md](hardware.md#overspanningsbeveiliging-dumplast). Typenummers zijn
voorbeelden; een gelijkwaardig onderdeel is prima.

## Stuurgedeelte (breadboard)

| Ref | Waarde | Voorbeeld / type | Behuizing | Opmerking |
|-----|--------|------------------|-----------|-----------|
| U1 | dubbele comparator | TI TLC3702CP | DIP-8 | push-pull, 3–16 V, ~9 µA per helft; helft 2 gebruikt |
| U2 | 2,5 V-referentie | TI LM4040C25ILP / LM4040CIZ-2.5 | TO-92 | min. 60 µA; pinout controleren |
| U3 | MOSFET-driver | Microchip TC4420CPA | DIP-8 | niet-inverterend, 4,5–18 V |
| Q2 | NPN 300 V | MPSA42 | TO-92 | emittervolger voor +12 V |
| DZ1 | zener 12 V | BZX79-C12 | DO-35 | 0,5 W is ruim genoeg |
| R1 | 220 kΩ | metaalfilm 0,25 W | axiaal | |
| R2 | 100 kΩ | metaalfilm 0,25 W | axiaal | |
| R3 | 1,1 MΩ | metaalfilm 1 % | axiaal | |
| RV1 | 100 kΩ | Bourns 3296W-1-104 (meerslags) | 3 pennen op 0,1" | drempel 30,4–33 V |
| R4 | 100 kΩ | metaalfilm 1 % | axiaal | |
| R6 | 6,8 MΩ | metaalfilm 0,25 W | axiaal | hysterese |
| R7 | 10 Ω | metaalfilm 0,25 W | axiaal | gateweerstand |
| R8 | 10 kΩ | metaalfilm 0,25 W | axiaal | gate-pulldown |
| R9 | 100 kΩ | metaalfilm 0,25 W | axiaal | pulldown driveringang |
| R10 | 100 kΩ | metaalfilm 0,25 W | axiaal | terugmelding naar GPIO39 |
| R11 | 33 kΩ | metaalfilm 0,25 W | axiaal | terugmelding naar GPIO39 |
| D4, D5 | Schottky 30 V | BAT85 (2×) | DO-34/DO-35 | diode-OF comparator / ESP32 |
| C2 | 10 µF / 25 V | elco | radiaal | +12 V |
| C3 | 100 nF | keramisch X7R | radiaal | +12 V |
| C4 | 100 pF | keramisch C0G | radiaal | filter op IN+ |
| C5 | 100 nF | keramisch X7R | radiaal | bij U1 pin 8 |
| C6 | 100 nF | keramisch X7R | radiaal | bij U3 |
| C7 | 10 µF / 25 V | elco | radiaal | bij U3 (gatepieken) |

## Vermogenspad (dikke draden, niet op de breadboard)

| Ref | Waarde | Voorbeeld / type | Opmerking |
|-----|--------|------------------|-----------|
| Q1 | N-MOSFET 100 V | Infineon IRFB4110PBF (TO-220) | ~1,2 W bij 16 A: klein koelprofiel; isolatieplaatje als het koelprofiel ook iets anders koelt |
| RL | ~2 Ω, ≥ 470 W | bv. 4× 8,2 Ω 200 W in aluminium behuizing parallel (Arcol HS200 8R2 J of gelijkwaardig) | samen 2,05 Ω, ~470 W bij 31 V; alleen op een koelplaat haalt zo'n weerstand zijn vermogen |
| D2 | Schottky 100 V / 20 A | MBR20100CT (TO-220) | vrijloopdiode over RL; beide helften parallel |
| C1 | 4700 µF / 63 V | elco, laag-ESR | direct op de gelijkrichter |
| D3 | TVS 47 V | 1.5KE47A | optioneel |

## Breadboard en bedrading

| Aantal | Onderdeel | Voorbeeld / type | Opmerking |
|--------|-----------|------------------|-----------|
| 1 | halve breadboard | 400 gaten: 30 rijen a–j, twee rails aan elke kant (bv. BB400 of gelijkwaardig) | de opbouw gebruikt rij 1–30 en alle vier de rails |
| 1 set | voorgevormde draadbruggen | assortiment 0,1"–2" (bv. 140-delige set) | korte bruggen naar de rails |
| ~6 | flexibele jumperdraden (male-male) | 10–15 cm | voor de lange verbindingen schuin over de goot en naar de +12V-rail |
| 2 | soepele draden | ~0,5 mm², rood en zwart | BUS+ en GND van de gelijkrichter naar de rails |
| 2 | jumperdraden (male-male of male-female) | lengte naar de ESP32 | rij 18 → GPIO40, rij 17 → GPIO39 |
| 1 | getwist draadpaar | ~0,5 mm², zo kort mogelijk | gate (via R7) en source naar Q1 op het koelprofiel |
| – | vermogensdraad | ~2,5 mm² | gelijkrichter, RL, D2, Q1 (16 A) |

## Voor de proef

- Lampje als last i.p.v. RL, bv. 24 V / 5 W (gloeit bij 31 V wat feller, voor
  een proef geen probleem).
- Labvoeding tot ~35 V om de drempel af te stellen (zonder dynamo).
