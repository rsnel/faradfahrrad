#!/usr/bin/env python3
# Tekent docs/dumpload.svg: snelle overspanningsbeveiliging (shuntregelaar)
# voor de gelijkrichteruitgang van de Fa(hr)rad.
#
# Werking: LM393 vergelijkt bus/12,4 met een TL431 (2,495 V). Boven ~31 V
# wordt de uitgang hoog, de TC4420 zet de IRFB4110 aan en de dumplast trekt
# de bus omlaag. Met 680k terugkoppeling valt hij pas af onder ~29 V.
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
    d.add(elm.Line().at((0, TOP)).to((33, TOP)))
    d.add(elm.Dot(open=True).at((0, GND)).label('gelijkrichter −', loc='left'))
    d.add(elm.Line().at((0, GND)).to((33, GND)))

    d.add(elm.Dot().at((2, TOP)))
    d.add(elm.Capacitor(polar=True).at((2, TOP)).down().toy(GND)
          .label('C1\n4700µ\n63V', loc='bottom'))
    d.add(elm.Dot().at((2, GND)))

    d.add(elm.Dot().at((5, TOP)))
    d.add(elm.Zener().at((5, GND)).up().toy(TOP)
          .label('D3 TVS\n1.5KE47A\n(optioneel)', loc='bottom'))
    d.add(elm.Dot().at((5, GND)))

    # --- 12 V voeding uit de bus ---
    d.add(elm.Dot().at((8, TOP)))
    d.add(elm.Resistor().at((8, TOP)).down().toy(V12).label('R1\n1k5\n5W', loc='bottom'))
    d.add(elm.Dot())
    d.add(elm.Line().right().length(2))
    d.add(elm.Dot())
    d.add(elm.Line().up().length(0.6))
    d.add(elm.Vdd().label('+12V'))
    d.add(elm.Zener().at((8, GND)).up().toy(V12).label('DZ1\n12V\n1,3W', loc='bottom'))
    d.add(elm.Dot().at((8, GND)))
    d.add(elm.Capacitor(polar=True).at((10, V12)).down().toy(GND)
          .label('C2\n100µ\n25V', loc='bottom'))
    d.add(elm.Dot().at((10, GND)))

    # --- spanningsdeler ---
    VSY = 4.5
    d.add(elm.Dot().at((13, TOP)))
    d.add(elm.Resistor().at((13, TOP)).down().length(3.5).label('R3\n110k', loc='bottom'))
    d.add(elm.ResistorVar().down().toy(VSY).label('RV1\n10k trim\n(drempel)', loc='bottom'))
    vs = d.add(elm.Dot())
    vs_xy = vs.center
    d.add(elm.Resistor().down().length(2).label('R4\n10k', loc='bottom'))
    d.add(elm.Ground())
    d.add(elm.Line().at(vs_xy).left().length(1.2))
    d.add(elm.Capacitor().down().length(2).label('C4\n1n', loc='top'))
    d.add(elm.Ground())

    # --- referentie TL431 ---
    d.add(elm.Vdd().at((16.5, V12)).label('+12V'))
    d.add(elm.Resistor().at((16.5, V12)).down().length(2.5).label('R2\n4k7', loc='bottom'))
    vr = d.add(elm.Dot())
    vr_xy = vr.center
    d.add(elm.Zener(reverse=True).down().length(2.2).label('U2\nTL431\n2,495V', loc='bottom'))
    d.add(elm.Ground())

    # --- comparator ---
    op = d.add(elm.Opamp(leads=True).at((19.5, VSY)).anchor('in2').right()
               .label('U1 ½LM393\n(V+ = 12V)', loc='top', ofst=(0, 0.6), fontsize=9))
    d.add(elm.Line().at(vs_xy).to(op.in2))
    d.add(elm.Wire('-|').at(vr_xy).to((op.in1[0] - 0.8, op.in1[1])))
    d.add(elm.Line().to(op.in1))
    out = op.out
    d.add(elm.Line().at(out).right().length(0.8))
    pu = d.add(elm.Dot())
    d.add(elm.Resistor().at(pu.center).up().length(3).label('R5\n4k7', loc='bottom'))
    d.add(elm.Vdd().label('+12V'))
    # terugkoppeling naar + (hysterese)
    fbx = 14.8
    d.add(elm.Dot().at((fbx, VSY)))
    d.add(elm.Line().at((fbx, VSY)).down().toy(2.0))
    d.add(elm.Resistor().right().tox(pu.center[0]).label('R6 680k (hysterese)', loc='bottom'))
    d.add(elm.Line().up().toy(pu.center[1]))

    # --- gate driver ---
    drv = d.add(logic.Buf().at((pu.center[0] + 1.2, pu.center[1])).anchor('in1').right()
                .label('U3 TC4420\n(VDD = 12V)', loc='bottom', ofst=(0, -0.2), fontsize=9))
    d.add(elm.Line().at(pu.center).to(drv.in1))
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
    d.add(elm.Line().at((xd + 2.2, TOP)).to((33, TOP)))
    d.add(elm.Line().at((30, GND)).to((33, GND)))
    d.add(elm.Dot(open=True).at((33, TOP)).label('naar bank /\nomvormers', loc='right'))
    d.add(elm.Dot(open=True).at((33, GND)))

    d.add(elm.Label().at((0, -2.2)).label(
        'Fa(hr)rad overspanningsbeveiliging: aan bij ~31 V, uit bij ~29 V (RV1: 30,3–32,9 V). '
        'Reactie < 2 µs, ook als de condensatorbank wegvalt.', loc='right', halign='left'))
    d.add(elm.Label().at((0, -3.0)).label(
        'Ontkoppeling: 100n bij U1, 1µ+100n bij U3. Ongebruikte helft LM393: + aan GND, − aan TL431. TL431: ref aan kathode. '
        'Q1 op koelprofiel, dikke draden voor RL/Q1/D2.', loc='right', halign='left'))
print('geschreven:', uit)
