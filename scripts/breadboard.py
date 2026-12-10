#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Rik Snel
#
# Genereert docs/breadboard.svg: bovenaanzicht van de breadboard zoals op de
# foto's (display boven, 5V-kant links), met draadbruggen in standaardlengte
# en -kleur.
#
#   python3 scripts/breadboard.py > docs/breadboard.svg
#   python3 scripts/breadboard.py --nieuw > docs/breadboard-nieuw.svg
#
# Met --nieuw alleen de eindsituatie: geen weg te halen draden en geen
# onderscheid tussen bestaand en nieuw.

import math
import sys

NIEUW = "--nieuw" in sys.argv[1:]

P = 24				# rastermaat in px (= 0,1 inch)
RMIN, RMAX = -1, 62		# rijen op het bord (gedrukt: 1..60)
X0, Y0 = 270, 150		# linkerbovenhoek van het raster
W, H = 1860, Y0 + (RMAX - RMIN + 8) * P + 40

# kolomposities in rastermaten, zoals op foto 1 (rij 1 onder):
# LO/LI = rails naast A, RI/RO = rails naast J
POS = {"LO": 0, "LI": 1, "A": 5, "B": 6, "C": 7, "D": 8, "E": 9,
       "F": 12, "G": 13, "H": 14, "I": 15, "J": 16, "RI": 20, "RO": 21}
RAILROWS = [r for a in (1, 7, 13, 19, 25, 32, 38, 44, 50, 56)
	    for r in range(a, a + 5)]

# kleurcode van voorgevormde draadbruggen: weerstandskleur van de lengte in
# 0,1 inch; 2", 3", 4" volgen dezelfde code (rood, oranje, geel)
WIRE = {"bruin": "#7b4a2a", "rood": "#d32f2f", "oranje": "#f57c00",
	"geel": "#f2c200", "groen": "#2e9e44", "blauw": "#1e6fd9",
	"paars": "#5b3cc4", "grijs": "#8c8c8c", "wit": "#f4f4f4"}
CODE = {1: "bruin", 2: "rood", 3: "oranje", 4: "geel", 5: "groen", 6: "blauw",
	7: "paars", 8: "grijs", 9: "wit", 20: "rood", 30: "oranje", 40: "geel"}

out = []
FONT = "font-family='DejaVu Sans, Arial, sans-serif'"
MONO = "font-family='DejaVu Sans Mono, Consolas, monospace'"


def e(s):
	out.append(s)


def esc(s):
	return s.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")


def text(x, y, s, size=12, anchor="start", weight="normal", color="#111",
		mono=False, italic=False):
	it = " font-style='italic'" if italic else ""
	e(f"<text x='{x:.1f}' y='{y:.1f}' font-size='{size}' text-anchor='{anchor}' "
	  f"font-weight='{weight}' fill='{color}' {MONO if mono else FONT}{it}>"
	  f"{esc(s)}</text>")


def X(c):
	"""gespiegeld: in dit aanzicht staat RO links en LO rechts"""
	p = POS[c] if isinstance(c, str) else c
	return X0 + (21 - p) * P


def Y(r):
	return Y0 + (r - RMIN) * P


# ------------------------------------------------------------------ bord
def board():
	bx0, bx1 = X("RO") - P * 1.2, X("LO") + P * 1.2
	by0, by1 = Y(RMIN) - P * 1.6, Y(RMAX) + P * 1.6
	e(f"<rect x='{bx0}' y='{by0}' width='{bx1 - bx0}' height='{by1 - by0}' "
	  f"rx='10' fill='#f3f1ea' stroke='#c9c4b5' stroke-width='2'/>")
	# middengoot
	gx = (X("E") + X("F")) / 2
	e(f"<rect x='{gx - P * 0.5}' y='{by0 + 6}' width='{P}' height='{by1 - by0 - 12}' "
	  f"fill='#e4e0d4'/>")
	# railstroken
	for a, b, lab in (("RO", "RI", "rechts"), ("LI", "LO", "links")):
		xa, xb = min(X(a), X(b)) - P * 0.6, max(X(a), X(b)) + P * 0.6
		e(f"<rect x='{xa}' y='{by0 + 6}' width='{xb - xa}' height='{by1 - by0 - 12}' "
		  f"rx='4' fill='#ebe8de'/>")
	# raillabels en kleurstreep
	for i, (c, net, col) in enumerate((("RO", "5V", "#c0392b"),
			("RI", "GND", "#333"), ("LI", "3V3", "#d35400"),
			("LO", "GND", "#333"))):
		x = X(c)
		by0s = by0 - (14 if i % 2 else 0)
		e(f"<line x1='{x}' y1='{Y(1) - P * 0.6}' x2='{x}' y2='{Y(60) + P * 0.6}' "
		  f"stroke='{col}' stroke-width='1.2' stroke-opacity='0.35'/>")
		text(x, by0s - 6, net, 11, "middle", "bold", col)
	# gaatjes
	for r in range(RMIN, RMAX + 1):
		for c in "ABCDEFGHIJ":
			e(f"<rect x='{X(c) - 3.5}' y='{Y(r) - 3.5}' width='7' height='7' "
			  f"fill='#7d7768'/>")
	for r in RAILROWS:
		for c in ("LO", "LI", "RI", "RO"):
			e(f"<rect x='{X(c) - 3.5}' y='{Y(r) - 3.5}' width='7' height='7' "
			  f"fill='#7d7768'/>")
	# rails zijn in het midden gedeeld: markering
	for c in ("LO", "LI", "RI", "RO"):
		y = (Y(29) + Y(32)) / 2
		e(f"<line x1='{X(c) - 6}' y1='{y}' x2='{X(c) + 6}' y2='{y}' "
		  f"stroke='#b00' stroke-width='1.5'/>")
	# nummers en letters
	for r in [1] + list(range(5, 61, 5)):
		text(X("J") - P * 1.3, Y(r) + 4, str(r), 10, "middle", color="#8a8577")
		text(X("A") + P * 1.3, Y(r) + 4, str(r), 10, "middle", color="#8a8577")
	for c in "ABCDEFGHIJ":
		text(X(c), by0 + 14, c, 10, "middle", color="#8a8577")
		text(X(c), by1 - 6, c, 10, "middle", color="#8a8577")


# ------------------------------------------------------------------ draden
def wire(c1, r1, c2, r2, color, status="bestaand", flex=None, label=None):
	"""status: bestaand, nieuw, verplaatst, weg"""
	if NIEUW:
		if status == "weg":
			return
		status = "bestaand"
	x1, y1, x2, y2 = X(c1), Y(r1), X(c2), Y(r2)
	col = WIRE.get(color, color)
	op = " stroke-opacity='0.3'" if status == "weg" else ""
	if flex:
		d = f"M {x1} {y1} C {flex[0]} {flex[1]} {flex[2]} {flex[3]} {x2} {y2}"
	else:
		d = f"M {x1} {y1} L {x2} {y2}"
	if color == "wit":
		e(f"<path d='{d}' fill='none' stroke='#9a9a9a' stroke-width='8.5' "
		  f"stroke-linecap='round'{op}/>")
	e(f"<path d='{d}' fill='none' stroke='{col}' stroke-width='6.5' "
	  f"stroke-linecap='round'{op}/>")
	if status in ("nieuw", "verplaatst"):
		e(f"<path d='{d}' fill='none' stroke='#000' stroke-width='1.3' "
		  f"stroke-dasharray='4 3'/>")
	for x, y in ((x1, y1), (x2, y2)):
		e(f"<circle cx='{x}' cy='{y}' r='3.2' fill='#cfcfcf' stroke='#555' "
		  f"stroke-width='0.8'{op}/>")
	if status == "weg":
		mx, my = (x1 + x2) / 2, (y1 + y2) / 2
		if flex:
			mx, my = flex[2], flex[3]
		e(f"<path d='M {mx - 8} {my - 8} L {mx + 8} {my + 8} M {mx - 8} {my + 8} "
		  f"L {mx + 8} {my - 8}' stroke='#d00' stroke-width='3'/>")
	if label:
		text((x1 + x2) / 2 + 9, (y1 + y2) / 2 + 4, label, 10, color="#000",
		     weight="bold")


def resistor(c1, r1, c2, r2, label,
	     bands=("#7b4a2a", "#000", "#f57c00", "#c9a227")):
	x1, y1, x2, y2 = X(c1), Y(r1), X(c2), Y(r2)
	e(f"<line x1='{x1}' y1='{y1}' x2='{x2}' y2='{y2}' stroke='#9a9a9a' "
	  f"stroke-width='2'/>")
	mx, my = (x1 + x2) / 2, (y1 + y2) / 2
	ang = math.degrees(math.atan2(y2 - y1, x2 - x1))
	if ang > 90: ang -= 180
	if ang < -90: ang += 180
	e(f"<g transform='rotate({ang:.1f} {mx} {my})'>")
	e(f"<rect x='{mx - 15}' y='{my - 5.5}' width='30' height='11' rx='5' "
	  f"fill='#e9d3a6' stroke='#8a6d3b'/>")
	for i, col in enumerate(bands):
		e(f"<rect x='{mx - 10 + i * 6}' y='{my - 5.5}' width='2.5' height='11' "
		  f"fill='{col}'/>")
	e("</g>")
	if abs(ang) > 45:
		e(f"<rect x='{mx - 74}' y='{my - 8}' width='58' height='15' rx='3' "
		  f"fill='#fff' fill-opacity='0.9'/>")
		text(mx - 19, my + 4, label, 10, "end", "bold")
	else:
		text(mx, my - 11, label, 10, "middle", "bold")
	for x, y in ((x1, y1), (x2, y2)):
		e(f"<circle cx='{x}' cy='{y}' r='3' fill='#bbb' stroke='#555' stroke-width='0.8'/>")


def capacitor(c1, r1, c2, r2, label, at=0.5):
	"""keramische condensator; at = plaats van het lijf langs de poten"""
	x1, y1, x2, y2 = X(c1), Y(r1), X(c2), Y(r2)
	e(f"<line x1='{x1}' y1='{y1}' x2='{x2}' y2='{y2}' stroke='#9a9a9a' "
	  f"stroke-width='2'/>")
	mx, my = x1 + (x2 - x1) * at, y1 + (y2 - y1) * at
	e(f"<ellipse cx='{mx}' cy='{my}' rx='9' ry='7' fill='#e08a1e' stroke='#7a4a0c'/>")
	text(mx + 13, my + 4, label, 10, weight="bold")
	for x, y in ((x1, y1), (x2, y2)):
		e(f"<circle cx='{x}' cy='{y}' r='3' fill='#bbb' stroke='#555' stroke-width='0.8'/>")


def dupont(c, r, tx, ty, label, color="#333"):
	"""losse draad van de breadboard af, naar een label"""
	x, y = X(c), Y(r)
	e(f"<path d='M {x} {y} C {(x + tx) / 2} {y} {(x + tx) / 2} {ty} {tx} {ty}' "
	  f"fill='none' stroke='{color}' stroke-width='2.5' stroke-dasharray='6 3'/>")
	e(f"<rect x='{x - 4}' y='{y - 4}' width='8' height='8' fill='#222'/>")
	anchor = "end" if tx < x else "start"
	text(tx + (-6 if tx < x else 6), ty + 4, label, 11, anchor)


# ------------------------------------------------------------------ modules
def module(c0, c1, r0, r1, title, fill="#1d1d1d", op=0.55, tcol="#fff"):
	x0, x1 = sorted((X(c0), X(c1)))
	y0, y1 = Y(r0), Y(r1)
	e(f"<rect x='{x0}' y='{y0}' width='{x1 - x0}' height='{y1 - y0}' rx='6' "
	  f"fill='{fill}' fill-opacity='{op}' stroke='#000' stroke-width='1.5'/>")
	text((x0 + x1) / 2, y0 + 16, title, 12, "middle", "bold", tcol)


def pins(c, rows, names, side, tcol="#fff"):
	for r, n in zip(rows, names):
		x, y = X(c), Y(r)
		e(f"<rect x='{x - 4.5}' y='{y - 4.5}' width='9' height='9' fill='#d4af37' "
		  f"stroke='#6b5a1e'/>")
		if n:
			if side == "in-r":
				text(x + 9, y + 4, n, 9, "start", "bold", tcol, mono=True)
			else:
				text(x - 9, y + 4, n, 9, "end", "bold", tcol, mono=True)


def marker(c, r, n, w=1.0, h=1.0):
	x, y = X(c), Y(r)
	e(f"<circle cx='{x}' cy='{y}' r='13' fill='#ff0000' fill-opacity='0.12' "
	  f"stroke='#d00' stroke-width='2'/>")
	text(x, y + 5, n, 14, "middle", "bold", "#d00")


# ================================================================== tekening
e(f"<svg xmlns='http://www.w3.org/2000/svg' width='{W}' height='{H}' "
  f"viewBox='0 0 {W} {H}'>")
e(f"<rect width='{W}' height='{H}' fill='white'/>")
text(40, 40, "Fa(hr)rad — breadboard-opzet, eindsituatie (bovenaanzicht)" if NIEUW
     else "Fa(hr)rad — breadboard-opzet (bovenaanzicht, zoals op de foto's)",
     22, weight="bold")
text(40, 64, "display boven, 5V-kant links; draadbruggen in standaardlengte "
     "en -kleur; modules half doorzichtig zodat de draden eronder zichtbaar zijn",
     12, color="#444")
text(40, 82, "header- en modulepinkolommen (D en I) afgeleid uit de bedrading; "
     "railgaatjes schematisch", 11, color="#777", italic=True)

board()

# --- draden onder modules en display eerst
# voeding display (bestaand)
wire("A", 5, "LI", 5, "geel")
wire("A", 7, "LO", 7, "groen")
wire("J", 6, "RI", 8, "groen")
wire("J", 5, "RO", 5, "groen")
for c in ("LO", "LI", "RI", "RO"):
	wire(c, 29, c, 32, "oranje")

# SPI (bestaand)
wire("G", 14, "G", 34, "rood", "weg")
wire("H", 12, "H", 32, "rood")
wire("J", 11, "J", 31, "rood")
wire("J", 13, "J", 19, "blauw", "weg")
wire("I", 19, "I", 27, "grijs")
wire("F", 27, "F", 33, "blauw")
wire("F", 34, "F", 40, "blauw")
wire("H", 40, "H", 49, "wit")
wire("J", 49, "J", 54, "groen")
wire("G", 54, "G", 61, "paars")
wire("J", 32, "J", 38, "blauw")
wire("G", 38, "G", 47, "wit")
wire("F", 47, "F", 53, "blauw")
wire("H", 53, "H", 60, "paars")
wire("H", 33, "H", 39, "blauw")
wire("J", 39, "J", 48, "wit")
wire("E", 55, "F", 59, "groen")
wire("D", 54, "D", 55, "bruin")

# SCK en MISO van GPIO2/3 (touch-I2C) naar GPIO14/13
wire("G", 8, "G", 28, "rood", "nieuw")
wire("F", 28, "G", 34, "blauw", "nieuw")
wire("F", 9, "F", 19, "bruin", "nieuw")

# rode flexibele draad GPIO1 -> rij 2: loopt dood
wire("G", 15, "B", 2, "rood", "weg",
     flex=(X("G") + 40, Y(15) - 60, X("B") + 10, Y(2) + 40))

# CS #2 (GPIO44, rij 13) en CS potmeter (GPIO45, rij 14): zoals bedraad
wire("C", 13, "C", 43, "oranje")
wire("D", 43, "F", 46, "groen")
wire("B", 14, "B", 54, "geel")

# levelshifter: GPIO43 -> LV4 (rij 20), GPIO42 -> LV3 (rij 21)
wire("A", 12, "A", 20, "grijs", "nieuw")
wire("E", 11, "E", 21, "bruin", "nieuw")
# voeding levelshifter: LV = 3V3 (rij 23), GND (rij 22), HV = 5V
wire("A", 23, "LI", 23, "geel", "nieuw")
wire("A", 22, "LO", 22, "groen", "nieuw")
wire("J", 23, "RO", 23, "groen", "nieuw")
wire("J", 22, "RI", 22, "geel", "nieuw")
# HV4 (rij 20) -> rij 18 (onder rood J11-J31), HV3 (rij 21) -> rij 26
wire("J", 20, "J", 18, "rood", "nieuw")
wire("I", 21, "I", 26, "groen", "nieuw")

# systeemspanning: deler onder het display, in rij 1 (DC+) en rij 15 F-J
# (GPIO1 zelf is het knooppunt). Rij 1-2 en 17 zijn de enige rijen onder
# het display zonder headerpin; rij 3-16 zitten aan een pin vast.
# R1 ligt schuin in de goot, R2 naar de GND-rail, C naar GND (rij 6 F-J).
resistor("E", 1, "F", 15, "R1 120k", ("#7b4a2a", "#d32f2f", "#f2c200", "#c9a227"))
resistor("J", 15, "RI", 15, "R2 10k")
capacitor("H", 15, "H", 6, "100n", 0.6)

# voeding CS5460A's, A-E-kant: GND en VD+ (3V3)
wire("A", 35, "LO", 35, "groen", "nieuw")
wire("A", 37, "LI", 38, "geel", "nieuw")
wire("A", 50, "LO", 50, "groen", "nieuw")
wire("A", 52, "LI", 52, "geel", "nieuw")
# F-J-kant: GND en VA+ (5V), poten onder de blauwe/groene draad in kolom J
wire("J", 36, "RI", 36, "geel", "nieuw")
wire("J", 37, "RO", 38, "groen", "nieuw")
wire("J", 51, "RI", 51, "geel", "nieuw")
wire("J", 52, "RO", 52, "groen", "nieuw")

# --- modules
# display: steekt aan de bovenkant buiten het bord
module(6.3, 16.7, -3.6, 17.6, "T-Display-S3 AMOLED Touch", "#101820", 0.42)
text((X(6.3) + X(16.7)) / 2, Y(-3.6) + 32, "USB-C ↑", 11, "middle", color="#fff")
p6 = ["16", "VBUS", "VBUS", "GND", "15", "14", "13", "12", "11", "10", "3", "2", "1", "3V3"]
p5 = ["39", "VBAT", "3V3", "GND", "GND", "38", "40", "41", "42", "43", "44", "45", "46", "GND"]
# de vrije gaatjes van die rijen doorkruisen: daar nooit iets insteken
for r in (4, 8):
	for c in "ABCE":
		x, y = X(c), Y(r)
		e(f"<path d='M {x - 7} {y - 7} L {x + 7} {y + 7} M {x - 7} {y + 7} "
		  f"L {x + 7} {y - 7}' stroke='#ff2020' stroke-width='2.8' "
		  f"stroke-linecap='round'/>")
pins("I", range(3, 17), p6, "in-r")
pins("D", range(3, 17), p5, "in-l")
# niet aansluiten: VBAT (rij 4) en GPIO38 = display-voeding (rij 8), A-E

module(7.2, 16.3, 26.8, 40.3, "CS5460A #1")
pins("I", range(30, 38), ["RST", "CS", "SDI", "SDO", "SLK", "INT", "GND", "VA+"], "in-r")
pins("D", range(30, 38), ["ULK", "MDE", "PON", "EUT", "EIR", "GND", "GND", "VD+"], "in-l")
module(7.2, 16.3, 41.8, 55.2, "CS5460A #2")
pins("I", range(45, 53), ["RST", "CS", "SDI", "SDO", "SLK", "INT", "GND", "VA+"], "in-r")
pins("D", range(45, 53), ["ULK", "MDE", "PON", "EUT", "EIR", "GND", "GND", "VD+"], "in-l")
module(7.6, 12.4, 19.3, 25.7, "", "#1e4fa8", 0.45)
text((X(7.6) + X(12.4)) / 2, Y(19.3) - 4, "levelshifter", 11, "middle", "bold",
     "#1e4fa8")
pins("F", range(20, 26), ["HV4", "HV3", "GND", "HV", "HV2", "HV1"], "in-r")
pins("D", range(20, 26), ["LV4", "LV3", "GND", "LV", "LV2", "LV1"], "in-l")
module(7.0, 16.0, 55.6, 66.2, "TPL0501", "#8e1f5c", 0.5)
pins("I", range(59, 62), ["CS", "DIN", "SCLK"], "in-r")
pins("D", range(59, 62), ["L", "W", "H"], "in-l")


# potmeter voeding (dupont, nieuw)
# header van de potmeter steekt aan de onderkant buiten het bord
for c, r, hx, lab, col in (("RO", 58, 11.2, "VCC", "#c0392b"),
			   ("RI", 57, 12.2, "GND", "#333")):
	x, y = X(c), Y(r)
	tx, ty = X(hx), Y(65.6)
	e(f"<path d='M {x} {y} C {x} {ty + 40} {tx} {ty + 40} {tx} {ty}' fill='none' "
	  f"stroke='{col}' stroke-width='2.5' stroke-dasharray='6 3'/>")
	e(f"<rect x='{x - 4}' y='{y - 4}' width='8' height='8' fill='#222'/>")
	e(f"<rect x='{tx - 4}' y='{ty - 4}' width='8' height='8' fill='#d4af37' "
	  f"stroke='#6b5a1e'/>")
text(X(11.7), Y(67.6), "dupont: rails → VCC/GND-header potmeter", 11, "middle")

# losse dupontdraden van het bord af (nieuw)
L = X("RO") - 40
dupont("A", 9, X("LO") + 40, Y(8.6), "toerentalsensor (GPIO40)")
dupont("A", 10, X("LO") + 40, Y(10.4), "relaismodule IN (GPIO41)")
dupont("A", 1, X("LO") + 40, Y(1), "DC+ (bus) → R1", "#c0392b")
dupont("I", 18, L, Y(18), "PZEM RX (beide meters)")
dupont("RI", 21, L, Y(21), "PZEM GND")
dupont("RO", 25, L, Y(24.5), "PZEM 5V", "#c0392b")
dupont("F", 26, L, Y(26.5), "PZEM TX (beide meters)")

# ------------------------------------------------------------------ legenda en lijst
LX = X("LO") + 260
ly = 150
if not NIEUW:
	text(LX, ly, "Legenda", 15, weight="bold")
ly += 10
for i, (st, desc) in enumerate((("bestaand", "zoals op de foto's"),
				("verplaatst", "verplaatst of nieuw (gestreept)"),
				("weg", "verwijderen")) if not NIEUW else ()):
	y = ly + 18 + i * 22
	d = f"M {LX} {y} L {LX + 50} {y}"
	op = " stroke-opacity='0.3'" if st == "weg" else ""
	e(f"<path d='{d}' stroke='{WIRE['blauw']}' stroke-width='6.5' "
	  f"stroke-linecap='round'{op}/>")
	if st == "verplaatst":
		e(f"<path d='{d}' stroke='#000' stroke-width='1.3' stroke-dasharray='4 3'/>")
	text(LX + 62, y + 4, desc, 12)
ly += 0 if NIEUW else 90
text(LX, ly, "kleurcode (lengte in 0,1 inch):", 12, weight="bold")
ly += 8
for i, (n, c) in enumerate(((2, "rood"), (3, "oranje"), (4, "geel"), (5, "groen"),
			    (6, "blauw"), (7, "paars"), (8, "grijs"), (9, "wit"))):
	x = LX + (i % 4) * 150
	y = ly + 18 + (i // 4) * 22
	e(f"<line x1='{x}' y1='{y}' x2='{x + 30}' y2='{y}' stroke='{WIRE[c]}' "
	  f"stroke-width='6.5' stroke-linecap='round'/>")
	text(x + 38, y + 4, f"0,{n}\" {c}", 11)
ly += 70
text(LX, ly, "lang: 1\" bruin, 2\" rood, 3\" oranje, 4\" geel (zelfde code)", 11, color="#555")

ly += 34
rows = [
	"bord: T-Display-S3 AMOLED Touch (headers P5/P6, rij 3-16)",
	"rood 2\"    G14→G34  weg (GPIO2 = touch-SCL)",
	"blauw 0,6\"  J13→J19  weg (GPIO3 = touch-SDA)",
	"rood flex.  G15→B2   weg (GPIO1, loopt dood)",
	"rood 2\"    G8→G28   GPIO14 = SCK",
	"blauw 0,6\"  F28→G34  SCK naar rij 34 (schuin)",
	"bruin 1\"   F9→F19   GPIO13 = MISO",
	"oranje/geel blijven: GPIO44 = CS #2, GPIO45 = CS pot",
	"grijs 0,8\"  A12→A20  GPIO43 → LV4",
	"bruin 1\"   E11→E21  GPIO42 → LV3",
	"geel/groen  A23→3V3, A22→GND, J23→5V, J22→GND (shifter)",
	"rood 0,2\"   J20→J18  HV4, dupont I18 → PZEM RX",
	"groen 0,5\"  I21→I26  HV3, dupont F26 ← PZEM TX",
	"groen/geel  A35, A50 → GND; A37, A52 → 3V3   (VD+ #1, #2)",
	"geel/groen  J36, J51 → GND; J37, J52 → 5V    (VA+ #1, #2)",
	"R1 120k     E1→F15  schuin in de goot (DC+ → GPIO1)",
	"R2 10k      J15→RI15  (GPIO1 → GND-rail)",
	"C 100 nF    H15→H6   (GPIO1 → GND, rij 6)",
	"dupont      A1 → DC+ van de bus",
	"dupont      A9 → toerental (GPIO40), A10 → relais (GPIO41)",
	"dupont      5V/GND-rails → PZEM's en potmeter",
	"rode kruisjes rij 4 en 8 (A-E): VBAT en GPIO38, nooit gebruiken",
]
if NIEUW:
	rows = [
		"bord: T-Display-S3 AMOLED Touch (headers P5/P6, rij 3-16)",
		"SCK  14   rij 8 → 28 → 34 (#1) → 40 → 49 (#2) → 54 → 61",
		"MOSI 10   rij 12 → 32 (#1) → 38 → 47 (#2) → 53 → 60",
		"MISO 13   rij 9 → 19 → 27 → 33 (#1) → 39 → 48 (#2)",
		"CS   11   rij 11 → 31 (#1)",
		"CS   44   rij 13 → 43 → 46 (#2)",
		"CS   45   rij 14 → 54 → 55 → 59 (pot)",
		"PZEM 43   rij 12 → LV4/HV4 → 18, dupont I18 → RX",
		"PZEM 42   rij 11 → LV3/HV3 → 26, dupont F26 ← TX",
		"rpm  40   dupont A9;  relais 41: dupont A10",
		"ADC   1   deler onder het display: R1 E1-F15, R2 J15-RI15,",
		"          C H15-H6; DC+ met dupont in A1",
		"voeding   shifter LV 3V3 / HV 5V; CS5460A VD+ 3V3, VA+ 5V",
		"          PZEM's 5V/GND en potmeter VCC/GND via dupont",
		"rode kruisjes rij 4 en 8 (A-E): VBAT en GPIO38, nooit gebruiken",
	]
	text(LX, ly, "Signalen", 15, weight="bold")
else:
	text(LX, ly, "Wijzigingen", 15, weight="bold")
for i, s in enumerate(rows):
	text(LX, ly + 22 + i * 18, s, 11, mono=True)
ly += 22 + len(rows) * 18 + 20

text(LX, ly, "Opmerkingen", 15, weight="bold")
notes = [
	"Stapelen mag: één poot per gaatje, geen poot in een rij van een",
	"ander net; poten onder het lijf van een andere draad zijn prima.",
	"Volgorde: eerst de korte draden (J20-J18, I21-I26, J36/37, J51/52),",
	"dan de lange eroverheen; dupontstekkers alleen in vrije gaatjes.",
	"Toerental op GPIO40 i.p.v. 12: aan de F-J-kant zijn rij 18 en 26 de",
	"enige vrije uitgangen, nodig voor de PZEM-lijnen. Kanaal 1/2 vrij.",
	"I18 ligt vlak naast de rand van het display (omtrek geschat): past",
	"de dupontstekker niet, buig de pin of gebruik een haakse stekker.",
	"Deler: R1, R2 en C vóór het display en vóór de draden in kolom F,",
	"H en J steken (rood J11-J31 en H12-H32 even los). R1 en C liggen",
	"plat; R1 in de goot, C in kolom H tussen rij 6 en 12 (lege gaatjes).",
]
for i, s in enumerate(notes):
	text(LX, ly + 22 + i * 18, s, 12)
ly += 22 + len(notes) * 18 + 24

# kader: spanningsdeler op de breadboard
text(LX, ly, "Spanningsdeler systeemspanning (GPIO1)", 15, weight="bold")
bx, by = LX + 20, ly + 30


def zigzag(x, y0, y1):
	m = (y0 + y1) / 2
	pts = [f"{x} {y0}", f"{x} {m - 21}"]
	for k in range(6):
		pts.append(f"{x + (7 if k % 2 == 0 else -7)} {m - 18 + k * 7}")
	pts += [f"{x} {m + 21}", f"{x} {y1}"]
	e(f"<polyline points='{' '.join(pts)}' fill='none' stroke='#111' "
	  f"stroke-width='1.8'/>")


nx, ny = bx + 40, by + 90		# knooppunt
text(nx, by + 4, "DC+ (bus) → dupont A1, rij 1 A-E", 11, "middle", "bold")
e(f"<line x1='{nx}' y1='{by + 10}' x2='{nx}' y2='{by + 20}' stroke='#111' "
  f"stroke-width='1.8'/>")
zigzag(nx, by + 20, ny)
text(nx + 14, by + 58, "R1 120k", 11)
zigzag(nx, ny, ny + 70)
text(nx + 14, ny + 38, "R2 10k", 11)
# condensator parallel aan R2
cx = nx + 80
e(f"<path d='M {nx} {ny} H {cx} V {ny + 30} M {cx - 12} {ny + 30} H {cx + 12} "
  f"M {cx - 12} {ny + 37} H {cx + 12} M {cx} {ny + 37} V {ny + 70} H {nx}' "
  f"fill='none' stroke='#111' stroke-width='1.8'/>")
text(cx + 16, ny + 38, "100 nF", 11)
e(f"<circle cx='{nx}' cy='{ny}' r='3.5' fill='#111'/>")
e(f"<line x1='{nx}' y1='{ny + 70}' x2='{nx}' y2='{ny + 84}' stroke='#111' "
  f"stroke-width='1.8'/>")
text(nx, ny + 98, "GND: rail (R2), rij 6 F-J (C)", 11, "middle", "bold")
e(f"<line x1='{nx}' y1='{ny}' x2='{nx - 30}' y2='{ny}' stroke='#2e7d32' "
  f"stroke-width='2.5' stroke-dasharray='6 3'/>")
text(nx - 36, ny + 4, "rij 15 F-J = GPIO1", 11, "end", "bold", "#2e7d32")
for i, s in enumerate((
		"Alles op de breadboard, onder het display: het",
		"knooppunt is de rij van GPIO1 zelf (rij 15, F-J).",
		"120k/10k = 13 : 1: 40 V geeft 3,08 V op GPIO1",
		"(bereik ADC ~3,1 V). Hogere busspanning mogelijk?",
		"Neem dan 150k/10k (52 V) en pas SYSV_ADC_SCALE aan.",
		"De oude deler kan ook, als bij de hoogste",
		"busspanning niet meer dan 3,1 V op GPIO1 komt.")):
	text(bx + 190, by + 40 + i * 18, s, 12)

text(40, H - 14, "gegenereerd door scripts/breadboard.py · GPLv3 of later", 10,
     color="#999")
e("</svg>")
print("\n".join(out))
