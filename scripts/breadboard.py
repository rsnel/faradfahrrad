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
#   python3 scripts/breadboard.py --draden > docs/breadboard-draden.svg
#   python3 scripts/breadboard.py --lcd > docs/breadboard-lcd.svg
#
# Met --nieuw alleen de eindsituatie: geen weg te halen draden en geen
# onderscheid tussen bestaand en nieuw.

import math
import sys

DRADEN = "--draden" in sys.argv[1:]	# alleen draadbruggen, geen modules
LCD = "--lcd" in sys.argv[1:]		# gewone T-Display-S3 (LCD), eindsituatie
NIEUW = "--nieuw" in sys.argv[1:] or DRADEN or LCD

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
	bx0, bx1 = X("RO") - P * 1.8, X("LO") + P * 1.8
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
	for r in range(1, RMAX + 1):
		# buiten de rails, zodat draden ze niet afdekken
		text(X("RO") - P * 1.15, Y(r) + 4, str(r), 10, "middle", color="#8a8577")
		text(X("LO") + P * 1.15, Y(r) + 4, str(r), 10, "middle", color="#8a8577")
	for c in "ABCDEFGHIJ":
		text(X(c), by0 + 14, c, 10, "middle", color="#8a8577")
		text(X(c), by1 - 6, c, 10, "middle", color="#8a8577")


# ------------------------------------------------------------------ draden
VSEG = []	# getekende verticale draden: (x, ymin, ymax)
LEGS = {}	# bezette gaatjes: (kolom, rij) -> wat erin zit


def leg(c, r, what):
	"""één poot per gaatje: bij een dubbele melding op stderr"""
	if (c, r) in LEGS:
		sys.stderr.write(f"LET OP: {c}{r} dubbel: {LEGS[(c, r)]} en {what}\n")
	LEGS[(c, r)] = what


def wire(c1, r1, c2, r2, color, status="bestaand", flex=None, label=None):
	"""status: bestaand, nieuw, verplaatst, weg"""
	if NIEUW:
		if status == "weg":
			return
		status = "bestaand"
	if status != "weg" and not flex:
		leg(c1, r1, f"{color} {c1}{r1}-{c2}{r2}")
		leg(c2, r2, f"{color} {c1}{r1}-{c2}{r2}")
	x1, y1, x2, y2 = X(c1), Y(r1), X(c2), Y(r2)
	col = WIRE.get(color, color)
	op = " stroke-opacity='0.3'" if status == "weg" else ""
	if flex:
		d = f"M {x1} {y1} C {flex[0]} {flex[1]} {flex[2]} {flex[3]} {x2} {y2}"
	elif x1 == x2:
		# draden in dezelfde kolom die elkaar overlappen iets opzij
		# tekenen, met een knikje naar het gaatje, zodat je ziet waar elke
		# draad begint en eindigt
		lo, hi = sorted((y1, y2))
		n = sum(1 for (x, a, b) in VSEG if x == x1 and a < hi and lo < b)
		VSEG.append((x1, lo, hi))
		o = (0, 9, -9, 18, -18)[min(n, 4)]
		if o:
			sg = 1 if y2 > y1 else -1
			d = (f"M {x1} {y1} L {x1 + o} {y1 + sg * 9} "
			     f"L {x2 + o} {y2 - sg * 9} L {x2} {y2}")
		else:
			d = f"M {x1} {y1} L {x2} {y2}"
	else:
		d = f"M {x1} {y1} L {x2} {y2}"
	if color == "wit":
		e(f"<path d='{d}' fill='none' stroke='#9a9a9a' stroke-width='8.5' "
		  f"stroke-linecap='round' stroke-linejoin='round'{op}/>")
	e(f"<path d='{d}' fill='none' stroke='{col}' stroke-width='6.5' "
	  f"stroke-linecap='round' stroke-linejoin='round'{op}/>")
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
	leg(c, r, f"dupont {label}")
	x, y = X(c), Y(r)
	e(f"<path d='M {x} {y} C {(x + tx) / 2} {y} {(x + tx) / 2} {ty} {tx} {ty}' "
	  f"fill='none' stroke='{color}' stroke-width='2.5' stroke-dasharray='6 3'/>")
	e(f"<rect x='{x - 4}' y='{y - 4}' width='8' height='8' fill='#222'/>")
	anchor = "end" if tx < x else "start"
	text(tx + (-6 if tx < x else 6), ty + 4, label, 11, anchor)


# ------------------------------------------------------------------ modules
MODS = []	# omtrek van de modules: (kolom0, kolom1, rij0, rij1) in pitch


def module(c0, c1, r0, r1, title, fill="#1d1d1d", op=0.55, tcol="#fff"):
	MODS.append((min(c0, c1), max(c0, c1), r0, r1))
	if DRADEN:
		return
	x0, x1 = sorted((X(c0), X(c1)))
	y0, y1 = Y(r0), Y(r1)
	e(f"<rect x='{x0}' y='{y0}' width='{x1 - x0}' height='{y1 - y0}' rx='6' "
	  f"fill='{fill}' fill-opacity='{op}' stroke='#000' stroke-width='1.5'/>")
	text((x0 + x1) / 2, y0 + 16, title, 12, "middle", "bold", tcol)


def pins(c, rows, names, side, tcol="#fff"):
	for r, n in zip(rows, names):
		leg(c, r, f"pin {n}")
		x, y = X(c), Y(r)
		if DRADEN:	# alleen aangeven waar later een pin komt
			e(f"<rect x='{x - 5.5}' y='{y - 5.5}' width='11' height='11' fill='none' "
			  f"stroke='#b8962a' stroke-width='1.6'/>")
			continue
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
text(40, 40, "Fa(hr)rad — breadboard met de gewone T-Display-S3 (LCD)" if LCD
     else "Fa(hr)rad — breadboard, alleen draadbruggen (eindsituatie)" if DRADEN
     else "Fa(hr)rad — breadboard-opzet, eindsituatie (bovenaanzicht)" if NIEUW
     else "Fa(hr)rad — breadboard-opzet (bovenaanzicht, zoals op de foto's)",
     22, weight="bold")
text(40, 64, "display boven, 5V-kant links; draadbruggen in standaardlengte "
     "en -kleur; " + ("gouden kaders: hier komen later de pinnen van display en modules"
     if DRADEN else "modules half doorzichtig zodat de draden eronder zichtbaar zijn"),
     12, color="#444")
text(40, 82, "display-header in B en I (0,9\" uit elkaar), modules in D en I; "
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
if LCD:
	# LCD-bord: rij 8 is NC, SCK komt van GPIO12 in rij 10
	wire("H", 8, "H", 10, "rood", "nieuw")
wire("F", 28, "G", 34, "blauw", "nieuw")
wire("F", 9, "F", 19, "bruin", "nieuw")

# rode flexibele draad GPIO1 -> rij 2: loopt dood
wire("G", 15, "B", 2, "rood", "weg",
     flex=(X("G") + 40, Y(15) - 60, X("B") + 10, Y(2) + 40))

# CS #2 (rij 13: GPIO45, LCD 44) en CS potmeter (rij 14: GPIO46, LCD 43)
wire("C", 13, "C", 43, "oranje")
wire("D", 43, "F", 46, "groen")
# geel 4": B14 is een pin van het display (header in B), dus één kolom naar
# binnen; ligt over de oranje heen, C43 zit onder het lijf
wire("B", 14, "B", 54, "geel", "weg")
wire("C", 14, "C", 54, "geel", "verplaatst")

# levelshifter: rij 12 (GPIO44, LCD 18) -> LV4 (rij 20), rij 11 (GPIO43,
# LCD 17) -> LV3 (rij 21)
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

# stuurpinnen van de CS5460A's vastleggen (zweefden):
# RESET hoog: schuin onder de module door naar VD+ (3V3) aan de A-E-kant,
# niet naar de 5V-rail (RESET hoort in het VD+-domein)
wire("G", 30, "E", 37, "grijs", "nieuw")
wire("G", 45, "E", 52, "grijs", "nieuw")
# MODE laag (anders auto-boot vanuit een EEPROM): naar de GND-pinrij
wire("B", 31, "B", 36, "groen", "nieuw")
wire("B", 46, "B", 51, "groen", "nieuw")
# PFMON hoog (anders staat LSD, lage voeding, steeds aan): naar 3V3
# LI32 is bezet door het oranje railbrugje 29-32: schuin naar LI33
wire("A", 32, "LI", 33, "geel", "nieuw")
wire("A", 47, "LI", 47, "geel", "nieuw")

# --- modules
# display: steekt aan de bovenkant buiten het bord
# kaal bord 25,5 mm breed, pinnen 0,9" uit elkaar (B en I)
module(5.43, 15.57, -3.6, 17.6,
       "T-Display-S3 (LCD)" if LCD else "T-Display-S3 AMOLED (touch)", "#101820", 0.42)
if not DRADEN:
	text((X(5.43) + X(15.57)) / 2, Y(-3.6) + 32, "USB-C ↑", 11, "middle", color="#fff")
if LCD:
	# 12 pinnen per kant, rij 5-16
	p6 = ["5V", "GND", "NC", "NC", "13", "12", "11", "10", "3", "2", "1", "3V3"]
	p5 = ["3V3", "GND", "GND", "NC", "16", "21", "17", "18", "44", "43", "GND", "GND"]
	prow = range(5, 17)
else:
	p6 = ["16", "VBUS", "VBUS", "GND", "15", "14", "13", "12", "11", "10", "3", "2", "1", "3V3"]
	# AMOLED met touchscreen (amoled-ts), volgens de opdruk op de print:
	# 40 t/m 46 in rij 8-14, onderaan twee keer GND (rij 15 en 16)
	p5 = ["39", "VBAT", "3V3", "GND", "GND", "40", "41", "42", "43", "44", "45", "46", "GND", "GND"]
	prow = range(3, 17)
# de vrije gaatjes van die rijen doorkruisen: daar nooit iets insteken
for r in (() if LCD else (4,)):
	for c in "ACDE":
		x, y = X(c), Y(r)
		e(f"<path d='M {x - 7} {y - 7} L {x + 7} {y + 7} M {x - 7} {y + 7} "
		  f"L {x + 7} {y - 7}' stroke='#ff2020' stroke-width='2.8' "
		  f"stroke-linecap='round'/>")
pins("I", prow, p6, "in-r")
pins("B", prow, p5, "in-l")

# I2C (OLED, en op de Touch-versie ook de touchcontroller): GPIO3 = SDA in
# rij 13, GPIO2 = SCL in rij 14, op alle drie de borden aan de F-J-kant.
# Alle vrije gaatjes van die rijen liggen onder draadlijven: aansluiten
# kan alleen met een draad die daar een poot onder heeft, of (Touch) via
# de JST-connector CN2.
I2C_COL = "#00a6c8"
for r, n in ((13, "SDA"), (14, "SCL")):
	for c in "FGHIJ":
		e(f"<circle cx='{X(c)}' cy='{Y(r)}' r='8' fill='none' "
		  f"stroke='{I2C_COL}' stroke-width='2.2'/>")
	text(X("RO") - P * 1.9, Y(r) + 4, f"I2C {n} (GPIO{3 if n == 'SDA' else 2})",
	     11, "end", "bold", I2C_COL)
# niet aansluiten: VBAT (rij 4, A-E)

module(7.2, 16.3, 26.8, 40.3, "CS5460A #1 cap")
pins("I", range(30, 38), ["RST", "CS", "SDI", "SDO", "SLK", "INT", "GND", "VA+"], "in-r")
pins("D", range(30, 38), ["ULK", "MDE", "PON", "EUT", "EIR", "GND", "GND", "VD+"], "in-l")
module(7.2, 16.3, 41.8, 55.2, "CS5460A #2 gen")
pins("I", range(45, 53), ["RST", "CS", "SDI", "SDO", "SLK", "INT", "GND", "VA+"], "in-r")
pins("D", range(45, 53), ["ULK", "MDE", "PON", "EUT", "EIR", "GND", "GND", "VD+"], "in-l")
module(7.6, 12.4, 19.3, 25.7, "", "#1e4fa8", 0.45)
if not DRADEN:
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
L = X("RO") - 60
dupont("A", 9, X("LO") + 60, Y(8.6), "toerentalsensor (GPIO%d)" % (16 if LCD else 41))
dupont("A", 10, X("LO") + 60, Y(10.4), "relaismodule IN (GPIO%d)" % (21 if LCD else 42))
dupont("I", 18, L, Y(18), "PZEM RX (beide meters)")
dupont("RI", 21, L, Y(21), "PZEM GND")
dupont("RO", 25, L, Y(24.5), "PZEM 5V", "#c0392b")
dupont("F", 26, L, Y(26.5), "PZEM TX (beide meters)")

# aansluitpunten van de spanningsmeting (van de gebruiker): een rij is
# hiermee bezet, dus geen "vrije groep" meer
def tap(c, r, label, color):
	leg(c, r, label)
	x, y = X(c), Y(r)
	e(f"<rect x='{x - 6}' y='{y - 6}' width='12' height='12' rx='2' "
	  f"fill='{color}' stroke='#000' stroke-width='1'/>")
	if c in "ABCDE":	# label rechts van het bord
		xe, xt, anchor = X("LO") + 40, X("LO") + 46, "start"
	else:			# label links van het bord
		xe, xt, anchor = X("RO") - P*1.6, X("RO") - P*1.9, "end"
	e(f"<line x1='{x + (7 if xe > x else -7)}' y1='{y}' x2='{xe}' y2='{y}' "
	  f"stroke='{color}' stroke-width='1.5' stroke-dasharray='3 2'/>")
	text(xt, y + 4, label, 11, anchor, "bold", color)


# potmeter L en W naar de on-grid omvormer; optioneel een weerstand
# parallel aan L-W (firmware: 'pot rpar <ohm>')
tap("A", 59, "pot L → omvormer", "#8e1f5c")
tap("A", 60, "pot W → omvormer", "#8e1f5c")
resistor("B", 59, "B", 60, "Rpar (optie)",
	 bands=("#999", "#999", "#999", "#999"))
leg("B", 59, "Rpar")
leg("B", 60, "Rpar")

tap("A", 26, "cap_V−", "#1565c0")
tap("A", 27, "cap_V+", "#c62828")
tap("A", 41, "gen_V−", "#1565c0")
tap("A", 42, "gen_V+", "#c62828")
tap("J", 41, "cap_I−", "#1565c0")
tap("J", 42, "cap_I+", "#c62828")
tap("J", 55, "gen_I−", "#1565c0")
tap("J", 56, "gen_I+", "#c62828")

# ------------------------------------------------------------------ vrije groepen
# Groepen van 5 (een halve rij, A-E of F-J) zonder enige poot en niet onder
# een module: daar kan iets nieuws in, zoals de spanningsdelers.  Draden
# die er alleen overheen lopen tellen niet mee (die zie je in de tekening).
FREE = []


def covered(c, r):
	"""ligt gaatje c,r onder een module?"""
	return any(m[0] - 0.5 < POS[c] < m[1] + 0.5 and m[2] - 0.5 < r < m[3] + 0.5
		   for m in MODS)


for r in range(1, RMAX + 1):
	for half in ("ABCDE", "FGHIJ"):
		if any((c, r) in LEGS for c in half):
			continue
		open_ = [c for c in half if not covered(c, r)]
		if len(open_) < 2:	# minstens twee poten kwijt kunnen
			continue
		FREE.append((half, r, len(open_)))
		xa, xb = sorted((X(half[0]), X(half[-1])))
		e(f"<rect x='{xa - 10}' y='{Y(r) - 9}' width='{xb - xa + 20}' "
		  f"height='18' rx='9' fill='#43a047' fill-opacity='0.18' "
		  f"stroke='#2e7d32' stroke-width='1.4'/>")
		for c in open_:		# bereikbare gaatjes extra aangeven
			e(f"<circle cx='{X(c)}' cy='{Y(r)}' r='6' fill='none' "
			  f"stroke='#1b5e20' stroke-width='1.8'/>")
sys.stderr.write("vrije groepen: " + ", ".join(
	f"{r}{'A-E' if h[0] == 'A' else 'F-J'}({n})" for h, r, n in FREE) + "\n")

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
	"bord: T-Display-S3 AMOLED met touchscreen (rij 3-16)",
	"rood 2\"    G14→G34  weg (GPIO2 = touch-SCL)",
	"blauw 0,6\"  J13→J19  weg (GPIO3 = touch-SDA)",
	"rood flex.  G15→B2   weg (GPIO1, loopt dood)",
	"rood 2\"    G8→G28   GPIO14 = SCK",
	"blauw 0,6\"  F28→G34  SCK naar rij 34 (schuin)",
	"bruin 1\"   F9→F19   GPIO13 = MISO",
	"oranje 3\"  C13→C43  blijft: GPIO45 = CS #2 (gen)",
	"geel 4\"    B14→B54  → C14→C54 (B14 is een displaypin)",
	"grijs 0,8\"  A12→A20  GPIO44 → LV4",
	"bruin 1\"   E11→E21  GPIO43 → LV3",
	"geel/groen  A23→3V3, A22→GND, J23→5V, J22→GND (shifter)",
	"rood 0,2\"   J20→J18  HV4, dupont I18 → PZEM RX",
	"groen 0,5\"  I21→I26  HV3, dupont F26 ← PZEM TX",
	"groen/geel  A35, A50 → GND; A37, A52 → 3V3   (VD+ #1, #2)",
	"geel/groen  J36, J51 → GND; J37, J52 → 5V    (VA+ #1, #2)",
	"grijs 0,8\"  G30→E37, G45→E52  RESET → VD+ (3V3), schuin",
	"I2C         rij 13 SDA (GPIO3), rij 14 SCL (GPIO2), F-J: blauwe rondjes",
	"groen 0,5\"  B31→B36, B46→B51  MODE → GND",
	"geel 0,4\"   A32→LI33, A47→LI47  PFMON → 3V3",
	"dupont      A9 → toerental (GPIO41), A10 → relais (GPIO42)",
	"dupont      5V/GND-rails → PZEM's en potmeter",
	"rood kruisje rij 4 (A-E): VBAT, nooit gebruiken",
]
if LCD:
	rows = [
		"bord: T-Display-S3 met LCD (headers P1/P2, rij 5-16)",
		"SCK  12   rij 10 → H10-H8 (nieuw, rood 0,2\") → 8 → 28 → 34 → 49 → 61",
		"MOSI 10   rij 12 → 32 (#1) → 38 → 47 (#2) → 53 → 60",
		"MISO 13   rij 9 → 19 → 27 → 33 (#1) → 39 → 48 (#2)",
		"CS   11   rij 11 → 31 (#1)",
		"CS   44   rij 13 → 43 → 46 (#2)",
		"CS   43   rij 14 → 54 (C14-C54) → 55 → 59 (pot)",
		"PZEM 18   rij 12 → LV4/HV4 → 18, dupont I18 → RX",
		"PZEM 17   rij 11 → LV3/HV3 → 26, dupont F26 ← TX",
		"rpm  16   dupont A9;  relais 21: dupont A10",
		"voeding   J5 5V, J6 GND, A5 3V3, A7 GND: klopt zo",
		"I2C       rij 13 SDA (GPIO3), rij 14 SCL (GPIO2), F-J (blauwe rondjes)",
		"CS5460A   RESET hoog (G30-E37, G45-E52), MODE laag (B31-B36,",
		"          B46-B51), PFMON hoog (A32-LI33, A47-LI47)",
		"firmware: pio run -e t-display-s3-lcd -t upload",
		"H8-H10 weghalen als de Touch-versie erin gaat",
	]
	text(LX, ly, "Signalen", 15, weight="bold")
elif NIEUW:
	rows = [
		"bord: T-Display-S3 AMOLED met touchscreen (rij 3-16)",
		"SCK  14   rij 8 → 28 → 34 (#1) → 40 → 49 (#2) → 54 → 61",
		"MOSI 10   rij 12 → 32 (#1) → 38 → 47 (#2) → 53 → 60",
		"MISO 13   rij 9 → 19 → 27 → 33 (#1) → 39 → 48 (#2)",
		"CS   11   rij 11 → 31 (#1)",
		"CS   45   rij 13 → 43 → 46 (#2)",
		"CS   46   rij 14 → 54 (C14-C54) → 55 → 59 (pot)",
		"PZEM 44   rij 12 → LV4/HV4 → 18, dupont I18 → RX",
		"PZEM 43   rij 11 → LV3/HV3 → 26, dupont F26 ← TX",
		"rpm  41   dupont A9;  relais 42: dupont A10",
		"voeding   shifter LV 3V3 / HV 5V; CS5460A VD+ 3V3, VA+ 5V",
		"I2C       rij 13 SDA (GPIO3), rij 14 SCL (GPIO2), F-J (blauwe rondjes)",
		"CS5460A   RESET hoog (G30-E37, G45-E52), MODE laag (B31-B36,",
		"          B46-B51), PFMON hoog (A32-LI33, A47-LI47)",
		"          PZEM's 5V/GND en potmeter VCC/GND via dupont",
		"rood kruisje rij 4 (A-E): VBAT, nooit gebruiken",
		"firmware: pio run -e t-display-s3-amoled-ts -t upload",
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
]
if LCD:
	notes += [
		"GPIO43 (CS pot) is U0TXD: tijdens het opstarten kan de wiper even",
		"verspringen, de firmware zet hem direct daarna goed.",
		"Rij 3-4 zijn hier leeg (header is 12 pinnen). Kanaal 1/2 vrij.",
	]
else:
	notes += [
		"Toerental op GPIO41 i.p.v. 12: aan de F-J-kant zijn rij 18 en 26 de",
		"enige vrije uitgangen, nodig voor de PZEM-lijnen. Kanaal 1/2 vrij.",
	]
notes += [
	"A26/A27 en A41/A42: aansluitpunten spanningsmeting cap en gen (V−/V+);",
	"J41/J42 en J55/J56: aansluitpunten stroommeting cap en gen (I−/I+).",
	"Groene balken: groepen van 5 zonder poot; omcirkeld = niet onder een",
	"module (gaatjes onder een draadlijf zie je aan de draad erover).",
	"Geen ADC-ingang: de systeemspanning komt uit CS5460A 'cap'.",
	"I18 ligt vlak naast de rand van het display (omtrek geschat): past",
	"de dupontstekker niet, buig de pin of gebruik een haakse stekker.",
]
for i, s in enumerate(notes):
	text(LX, ly + 22 + i * 18, s, 12)
ly += 22 + len(notes) * 18 + 24

text(40, H - 14, "gegenereerd door scripts/breadboard.py · GPLv3 of later", 10,
     color="#999")
e("</svg>")
print("\n".join(out))
