#!/usr/bin/env python3
# Tekent docs/dumpload.svg: snelle overspanningsbeveiliging (shuntregelaar)
# voor de gelijkrichteruitgang van de Fa(hr)rad.
#
# Werking: ½TLC3702 vergelijkt bus/12,4 met een LM4040 (2,500 V). Boven ~31 V
# wordt de uitgang hoog, de TC4420 zet de IRFB4110 aan en de dumplast trekt
# de bus omlaag. Met 6M8 terugkoppeling valt hij pas af onder ~29 V.
# Voeding: zener + emittervolger, alles samen ~0,4 mA ruststroom.
#
# Gebruik: pip install schemdraw; python3 scripts/dumpload.py [uitvoer.svg]
import sys
import schemdraw
import schemdraw.elements as elm
import schemdraw.logic as logic

uit = sys.argv[1] if len(sys.argv) > 1 else 'docs/dumpload.svg'
schemdraw.use('svg')

TOP = 15.0   # bus+ (gelijkrichter)
V12 = 11.0   # interne 12 V
GND = 0.0

with schemdraw.Drawing(file=uit, show=False) as d:
    d.config(fontsize=11, unit=2.5)

    def gnd(x):
        d.add(elm.Ground().at((x, GND)))

    # --- bus+ ingang, buffer-C en TVS ---
    d.add(elm.Dot(open=True).at((0, TOP)).label('gelijkrichter +\n(vóór alles wat\nde bank kan\nloskoppelen)', loc='left'))
    d.add(elm.Line().at((0, TOP)).to((40.5, TOP)))
    d.add(elm.Dot(open=True).at((0, GND)).label('gelijkrichter −', loc='left'))
    d.add(elm.Line().at((0, GND)).to((40.5, GND)))

    d.add(elm.Dot().at((2, TOP)))
    d.add(elm.Capacitor(polar=True).at((2, TOP)).down().toy(GND)
          .label('C1\n4700µ\n63V', loc='bottom'))
    d.add(elm.Dot().at((2, GND)))

    d.add(elm.Dot().at((5, TOP)))
    d.add(elm.Zener().at((5, GND)).up().toy(TOP)
          .label('D3 TVS\n1.5KE47A\n(optioneel)', loc='bottom'))
    d.add(elm.Dot().at((5, GND)))

    # --- 12 V voeding uit de bus: zener + emittervolger (laag ruststroom) ---
    ZY = 9.0
    d.add(elm.Dot().at((8, TOP)))
    d.add(elm.Resistor().at((8, TOP)).down().toy(ZY).label('R1\n220k', loc='bottom'))
    zn = d.add(elm.Dot())
    d.add(elm.Zener().at((8, GND)).up().toy(ZY).label('DZ1\nBZX79\nC12', loc='bottom'))
    d.add(elm.Dot().at((8, GND)))
    q2 = d.add(elm.BjtNpn().right().anchor('base').at((9.0, ZY))
               .label('Q2\nMPSA42', loc='right', ofst=(0.1, 0.2)))
    d.add(elm.Line().at(zn.center).to(q2.base))
    d.add(elm.Line().at(q2.collector).toy(TOP))
    d.add(elm.Dot())
    d.add(elm.Line().at(q2.emitter).toy(V12 - 4.5))
    e12 = d.add(elm.Dot())
    d.add(elm.Line().right().length(1.4))
    d.add(elm.Dot())
    d.add(elm.Line().up().length(0.6))
    d.add(elm.Vdd().label('+12V\n(≈11,4V)'))
    d.add(elm.Capacitor(polar=True).at(e12.center).down().toy(GND)
          .label('C2\n10µ', loc='bottom'))
    d.add(elm.Dot())
    d.add(elm.Capacitor().at((e12.center[0] + 1.4, e12.center[1])).down().toy(GND)
          .label('C3\n100n', loc='bottom'))
    d.add(elm.Dot())

    # --- spanningsdeler ---
    VSY = 4.5
    d.add(elm.Dot().at((15.5, TOP)))
    d.add(elm.Resistor().at((15.5, TOP)).down().length(3.5).label('R3\n1M1', loc='bottom'))
    d.add(elm.ResistorVar().down().toy(VSY).label('RV1\n100k trim\n(drempel)', loc='bottom'))
    vs = d.add(elm.Dot())
    vs_xy = vs.center
    d.add(elm.Resistor().down().length(2).label('R4\n100k', loc='bottom'))
    d.add(elm.Ground())
    d.add(elm.Line().at(vs_xy).left().length(1.2))
    d.add(elm.Capacitor().down().length(2).label('C4\n100p', loc='top'))
    d.add(elm.Ground())

    # --- referentie TL431 ---
    d.add(elm.Vdd().at((19, V12)).label('+12V'))
    d.add(elm.Resistor().at((19, V12)).down().length(2.5).label('R2\n100k', loc='bottom'))
    vr = d.add(elm.Dot())
    vr_xy = vr.center
    d.add(elm.Zener(reverse=True).down().length(2.2).label('U2\nLM4040\n-2.5', loc='bottom'))
    d.add(elm.Ground())

    # --- comparator ---
    op = d.add(elm.Opamp(leads=True).at((22, VSY)).anchor('in2').right()
               .label('U1 ½TLC3702\n(push-pull,\nVDD = 12V)', loc='top', ofst=(0, 0.6), fontsize=9))
    d.add(elm.Line().at(vs_xy).to(op.in2))
    d.add(elm.Wire('-|').at(vr_xy).to((op.in1[0] - 0.8, op.in1[1])))
    d.add(elm.Line().to(op.in1))
    out = op.out
    d.add(elm.Label().at((op.in1[0] + 0.15, op.in1[1] + 0.25)).label('6', fontsize=8, halign='left'))
    d.add(elm.Label().at((op.in2[0] + 0.15, op.in2[1] - 0.25)).label('5', fontsize=8, halign='left'))
    d.add(elm.Label().at((out[0] + 0.25, out[1] + 0.25)).label('7', fontsize=8))
    d.add(elm.Line().at(out).right().length(0.8))
    pu = d.add(elm.Dot())
    # terugkoppeling naar + (hysterese)
    fbx = 17.3
    d.add(elm.Dot().at((fbx, VSY)))
    d.add(elm.Line().at((fbx, VSY)).down().toy(2.0))
    d.add(elm.Resistor().right().tox(pu.center[0]).label('R6 6M8 (hysterese)', loc='bottom'))
    d.add(elm.Line().up().toy(pu.center[1]))

    # --- terugmelding naar de ESP32: deler 100k/33k van de comparatoruitgang ---
    px, py = pu.center
    RBY = 3.4
    d.add(elm.Dot().at((px, RBY)))
    d.add(elm.Resistor().at((px, RBY)).right().length(1.6).label('R10\n100k', loc='top', fontsize=9))
    sn = d.add(elm.Dot())
    d.add(elm.Resistor().at(sn.center).down().length(1.4).label('R11\n33k', loc='top', fontsize=9))
    d.add(elm.Ground())
    d.add(elm.Line().at(sn.center).right().length(1.5))
    d.add(elm.Dot(open=True).label('ESP32\nGPIO39\n(terugmelding)', loc='bottom', fontsize=8))

    # --- diode-OF: comparator of ESP32 zet de dumplast aan ---
    d.add(elm.Schottky().at(pu.center).right().length(4.5).label('D4 BAT85', loc='top', fontsize=9))
    nin = d.add(elm.Dot())
    nx, ny = nin.center
    d.add(elm.Resistor().at(nin.center).down().length(2.0).label('R9\n100k', loc='top', fontsize=9))
    d.add(elm.Ground())
    d.add(elm.Schottky().at((nx, ny + 2.4)).down().toy(ny).label('D5\nBAT85', loc='bottom', fontsize=9))
    d.add(elm.Dot(open=True).at((nx, ny + 2.4)).label('ESP32 GPIO40\n(dump aan)', loc='top', fontsize=9))

    # --- gate driver ---
    drv = d.add(logic.Buf().at((nx + 1.2, ny)).anchor('in1').right()
                .label('U3 TC4420\n(VDD = 12V)', loc='bottom', ofst=(0, -0.2), fontsize=9))
    d.add(elm.Line().at(nin.center).to(drv.in1))
    d.add(elm.Resistor().at(drv.out).right().length(2).label('R7 10Ω', loc='top'))
    gate = d.add(elm.Dot())

    # --- MOSFET en dumplast ---
    q = d.add(elm.NFet().anchor('gate').at((gate.center[0] + 2.4, gate.center[1]))
              .right().label('Q1\nIRFB4110', loc='right'))
    d.add(elm.Line().at(gate.center).to(q.gate))
    d.add(elm.Resistor().at(gate.center).down().toy(GND).label('R8\n10k', loc='bottom'))
    d.add(elm.Dot())
    d.add(elm.Line().at(q.source).toy(GND))
    d.add(elm.Dot())
    xd = q.drain[0]
    d.add(elm.Line().at(q.drain).up().length(0.8))
    dn = d.add(elm.Dot())
    d.add(elm.Resistor().at(dn.center).up().toy(TOP)
          .label('RL dumplast\n~1,9Ω ≥500W', loc='top'))
    d.add(elm.Dot())
    # vrijloopdiode
    d.add(elm.Line().at(dn.center).right().length(2.2))
    d.add(elm.Schottky().up().toy(TOP).label('D2\nMBR20100', loc='bottom'))
    d.add(elm.Line().left().tox(xd))
    d.add(elm.Line().at((xd + 2.2, TOP)).to((40.5, TOP)))
    d.add(elm.Line().at((30, GND)).to((40.5, GND)))
    d.add(elm.Dot(open=True).at((40.5, TOP)).label('naar bank /\nomvormers', loc='right'))
    d.add(elm.Dot(open=True).at((40.5, GND)))

    d.add(elm.Label().at((0, -2.2)).label(
        'Fa(hr)rad overspanningsbeveiliging (laag verbruik, ~0,25 mA in rust): aan bij ~31 V, uit bij ~29 V '
        '(RV1: 30,4–33 V). Reactie ~1 µs, ook als de condensatorbank wegvalt.', loc='right', halign='left'))
    d.add(elm.Label().at((0, -3.0)).label(
        'U1 = tweede helft van TLC3702 (pin 5/6/7, VDD pin 8, GND pin 4). Ongebruikte helft: 1IN+ (3) aan GND, '
        '1IN− (2) aan VS, 1OUT (1) los. 100n (C5) bij pin 8.', loc='right', halign='left'))
    d.add(elm.Label().at((0, -3.8)).label(
        'Ontkoppeling U3: 100n + 10µ. C1, D3, RL, D2 en Q1 met dikke draden op het vermogenspad, '
        'Q1 op koelprofiel. BOM: docs/dumpload-bom.md.', loc='right', halign='left'))
    d.add(elm.Label().at((0, -4.6)).label(
        'ESP32: GPIO40 hoog = dumplast aan (via D5, naast de comparator). GPIO39 leest de comparator: '
        'hoog (~2,8 V) = de hardware grijpt in. R9 houdt de driver uit als beide laag zijn. GND gedeeld (sterpunt).', loc='right', halign='left'))
print('geschreven:', uit)
