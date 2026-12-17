#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Rik Snel
#
# Genereert docs/breadboard-dumpload.svg: breadboard-opbouw van het
# stuurgedeelte van de overspanningsbeveiliging (docs/dumpload.svg).
# Het script controleert zelf dat de verbindingen op de breadboard precies
# de netten van het schema vormen (anders stopt het met een fout).
#
#   python3 scripts/breadboard_dumpload.py > docs/breadboard-dumpload.svg
#
# Rails boven: buitenste = BUS+ (~31 V!), binnenste = GND.
# Rails onder: binnenste = GND, buitenste = +12V (uit Q2).
# C1, D3, de dumplast RL en D2 zitten niet op de breadboard; Q1 alleen voor
# een proef met een kleine last (lampje), voor 16 A op een koelprofiel met
# dikke draden.

import sys

P = 26				# rastermaat in px
NCOL = 40
X0, Y0 = 150, 200
ROWS = "abcdefghij"
RY = {"BUS": -3, "GNDT": -2, "GNDB": 12, "V12": 13}
for i, r in enumerate(ROWS):
	RY[r] = i if i < 5 else i + 1
W = X0 + (NCOL + 3) * P + 260
H = Y0 + 23 * P

out = []
FONT = "font-family='DejaVu Sans, Arial, sans-serif'"


def e(s):
	out.append(s)


def esc(s):
	return s.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")


def text(x, y, s, size=11, anchor="middle", color="#111", weight="normal"):
	for i, line in enumerate(s.split("\n")):
		e(f"<text x='{x:.1f}' y='{y + i * (size + 2):.1f}' font-size='{size}' "
		  f"text-anchor='{anchor}' font-weight='{weight}' fill='{color}' "
		  f"{FONT}>"
		  f"{esc(line)}</text>")


def hole(h):
	"""h = 'e14' (rij+kolom) of 'BUS7', 'GNDT7', 'GNDB7', 'V127' (rail+kolom)"""
	for rail in ("GNDT", "GNDB", "BUS", "V12"):
		if h.startswith(rail):
			c = int(h[len(rail):])
			return X0 + c * P, Y0 + RY[rail] * P
	return X0 + int(h[1:]) * P, Y0 + RY[h[0]] * P


def node(h):
	"""elektrisch knooppunt van een gat"""
	for rail in ("GNDT", "GNDB", "BUS", "V12"):
		if h.startswith(rail):
			return rail
	r, c = h[0], int(h[1:])
	return ("T" if r in "abcde" else "B") + str(c)


# ------------------------------------------------------------- onderdelen
parts = []	# (naam, soort, {pin: gat}, label, extra)
jumpers = []	# (gat1, gat2, kleur)


def part(name, kind, pins, label="", **kw):
	parts.append((name, kind, pins, label, kw))


def wire(a, b, color):
	jumpers.append((a, b, color))


RED, BLK, ORA, GRN, YEL, BLU, PUR, WHT = ("#d32f2f", "#222", "#f57c00",
	"#2e9e44", "#e0b400", "#1e6fd9", "#7b4fc4", "#bbb")

# voeding: R1 + DZ1 + Q2 (emittervolger)
wire("a1", "BUS1", RED)
part("R1", "res", {"1": "b1", "2": "b5"}, "R1 220k")
wire("a4", "BUS4", RED)
part("DZ1", "zener", {"K": "a5", "A": "GNDT5"}, "DZ1\nBZX79C12")
part("Q2", "to92", {"C": "d4", "B": "d5", "E": "d6"}, "Q2 MPSA42", lab_left=True)
wire("e6", "V126", ORA)
part("C2", "elco", {"+": "V127", "-": "GNDB7"}, "C2 10µ", below=True)
part("C3", "cer", {"1": "V1210", "2": "GNDB10"}, "C3 100n", below=True)

# deler
wire("a10", "BUS10", RED)
part("R3", "res", {"1": "b10", "2": "b15"}, "R3 1M1")
part("RV1", "trim", {"E1": "d15", "W": "d16", "E2": "d17"}, "RV1 100k")
part("R4", "res", {"1": "a16", "2": "GNDT16"}, "R4\n100k", side=1)
wire("c16", "c26", GRN)			# VS -> 1IN- (ongebruikte helft)
wire("e16", "g24", GRN)			# VS -> 2IN+

# referentie (onderste helft)
wire("j16", "V1216", ORA)
part("R2", "res", {"1": "g16", "2": "g19"}, "R2 100k", lab_up=True)
part("U2", "to92", {"NC": "h18", "K": "h19", "A": "h20"}, "U2 LM4040-2.5", lab_left=True)
wire("j20", "GNDB20", BLK)
wire("i19", "i25", BLU)			# VREF -> 2IN-

# comparator TLC3702 (DIP-8, gedraaid: pin 1 rechtsboven); helft 2 gebruikt
part("U1", "dip8", {"1": "e27", "2": "e26", "3": "e25", "4": "e24",
	"5": "f24", "6": "f25", "7": "f26", "8": "f27"}, "U1 TLC3702", notch="right")
wire("a24", "GNDT24", BLK)
wire("d24", "d25", BLK)			# 1IN+ aan GND
part("C4", "cer", {"1": "j24", "2": "GNDB24"}, "C4 100p", lab_dx=-66)
part("R6", "res", {"1": "h24", "2": "h26"}, "R6 6M8", lab_left=True)
wire("j27", "V1227", ORA)
part("C5", "cer", {"1": "g27", "2": "g28"}, "C5 100n", lab_dx=22)
wire("j28", "GNDB28", BLK)
wire("i26", "i30", YEL)			# 2OUT -> TC4420 IN

# gate driver TC4420 (DIP-8, pin 1 linksonder)
part("U3", "dip8", {"1": "f29", "2": "f30", "3": "f31", "4": "f32",
	"5": "e32", "6": "e31", "7": "e30", "8": "e29"}, "U3 TC4420")
wire("j29", "V1229", ORA)
wire("j32", "GNDB32", BLK)
wire("a32", "GNDT32", BLK)
part("C6", "cer", {"1": "h29", "2": "h32"}, "C6 100n", lab_dx=48)
part("C7", "elco", {"+": "V1234", "-": "GNDB34"}, "C7 10µ", below=True)

# MOSFET (proefopstelling) + gateweerstanden
part("R7", "res", {"1": "b31", "2": "b35"}, "R7 10Ω")
part("Q1", "to220", {"G": "d35", "D": "d36", "S": "d37"}, "Q1 IRFB4110")
part("R8", "res", {"1": "c35", "2": "c37"}, "R8 10k", lab_left=True)
wire("a37", "GNDT37", BLK)

# beide GND-rails verbinden
wire("GNDT0", "GNDB0", BLK)
wire("GNDT39", "GNDB39", BLK)

# ------------------------------------------------- controle tegen het schema
EXPECT = {
	"BUS": {"R1.1", "Q2.C", "R3.1"},
	"ZN": {"R1.2", "DZ1.K", "Q2.B"},
	"V12": {"Q2.E", "C2.+", "C3.1", "R2.1", "U1.8", "C5.1",
		"U3.1", "U3.8", "C7.+", "C6.1"},
	"GND": {"DZ1.A", "C2.-", "C3.2", "R4.2", "U1.4", "U1.3", "U2.A", "C4.2",
		"C5.2", "U3.4", "U3.5", "C6.2", "C7.-", "R8.2", "Q1.S"},
	"X": {"R3.2", "RV1.E1"},
	"VS": {"RV1.W", "R4.1", "R6.1", "U1.5", "U1.2", "C4.1"},
	"VREF": {"R2.2", "U2.K", "U1.6"},
	"OUT": {"U1.7", "R6.2", "U3.2"},
	"DRV": {"U3.6", "U3.7", "R7.1"},
	"GATE": {"R7.2", "R8.1", "Q1.G"},
	"NC1": {"U2.NC"}, "NC2": {"RV1.E2"}, "NC3": {"U1.1"},
	"NC4": {"U3.3"}, "NC5": {"Q1.D"},
}
# U3.1 en U3.8 (VDD) zijn intern verbonden, net als 4/5 en 6/7.

uf = {}


def find(a):
	while uf.setdefault(a, a) != a:
		a = uf[a]
	return a


def union(a, b):
	uf[find(a)] = find(b)


for a, b, _ in jumpers:
	union(node(a), node(b))
for p in ("1", "8"), ("4", "5"), ("6", "7"):
	pass
pinnet = {}
used = {}
for name, kind, pins, _, _ in parts:
	for pin, h in pins.items():
		pinnet[f"{name}.{pin}"] = find(node(h))
		if not h[0].isupper():
			if h in used:
				sys.exit(f"gat {h} dubbel gebruikt: {used[h]} en {name}.{pin}")
			used[h] = f"{name}.{pin}"
for a, b, _ in jumpers:
	for h in (a, b):
		if not h[0].isupper():
			if h in used:
				sys.exit(f"gat {h} dubbel gebruikt: {used[h]} en draad")
			used[h] = "draad"
# interne verbindingen van U3
for a, b in (("U3.1", "U3.8"), ("U3.4", "U3.5"), ("U3.6", "U3.7")):
	union(pinnet[a], pinnet[b])
pinnet = {k: find(v) for k, v in pinnet.items()}
got = {}
for k, v in pinnet.items():
	got.setdefault(v, set()).add(k)
exp_sets = sorted(sorted(s) for s in EXPECT.values())
got_sets = sorted(sorted(s) for s in got.values())
if exp_sets != got_sets:
	for s in got_sets:
		if s not in exp_sets:
			print("onverwacht net:", s, file=sys.stderr)
	for s in exp_sets:
		if s not in got_sets:
			print("ontbrekend net:", s, file=sys.stderr)
	sys.exit("breadboard klopt niet met het schema")
for rail, want in (("BUS", "R1.1"), ("GNDT", "R4.2"), ("GNDB", "R4.2"), ("V12", "U1.8")):
	assert find(rail) == pinnet[want], rail

# ------------------------------------------------------------------ tekenen
e(f"<svg xmlns='http://www.w3.org/2000/svg' width='{W}' height='{H}' "
  f"viewBox='0 0 {W} {H}'>")
e(f"<rect width='{W}' height='{H}' fill='white'/>")
text(X0, 40, "Fa(hr)rad – overspanningsbeveiliging, stuurgedeelte op breadboard",
     16, "start", weight="bold")
text(X0, 62, "Schema: docs/dumpload.svg. Bovenste buitenrail = BUS+ (~31 V!), "
     "onderste buitenrail = +12V uit Q2. Beide binnenrails = GND.", 12, "start")

bx0, bx1 = X0 - P * 1.2, X0 + (NCOL - 0.2) * P
by0, by1 = Y0 + (RY["BUS"] - 1) * P, Y0 + (RY["V12"] + 1) * P
e(f"<rect x='{bx0}' y='{by0}' width='{bx1 - bx0}' height='{by1 - by0}' rx='10' "
  f"fill='#f3f1ea' stroke='#c9c4b5' stroke-width='2'/>")
# middengoot
gy = Y0 + 5 * P
e(f"<rect x='{bx0 + 6}' y='{gy - 5}' width='{bx1 - bx0 - 12}' height='10' "
  f"fill='#e2ded2'/>")
RAILC = {"BUS": RED, "GNDT": BLU, "GNDB": BLU, "V12": ORA}
RAILN = {"BUS": "BUS+", "GNDT": "GND", "GNDB": "GND", "V12": "+12V"}
for rail, col in RAILC.items():
	y = Y0 + RY[rail] * P
	off = -P * 0.5 if rail in ("BUS", "GNDB") else P * 0.5
	if rail in ("GNDT",):
		off = P * 0.5
	if rail == "BUS":
		off = -P * 0.5
	off = {"BUS": -0.5, "GNDT": 0.45, "GNDB": -0.45, "V12": 0.5}[rail] * P
	e(f"<line x1='{bx0 + 10}' y1='{y + off}' x2='{bx1 - 10}' y2='{y + off}' "
	  f"stroke='{col}' stroke-width='2'/>")
	text(bx0 - 8, y + 4, RAILN[rail], 11, "end", col, "bold")
	for c in range(0, NCOL):
		x = X0 + c * P
		e(f"<rect x='{x - 3}' y='{y - 3}' width='6' height='6' fill='#555'/>")
for r in ROWS:
	y = Y0 + RY[r] * P
	text(bx0 + 8, y + 4, r, 10, "middle", "#888")
	for c in range(1, NCOL - 1):
		x = X0 + c * P
		e(f"<rect x='{x - 3}' y='{y - 3}' width='6' height='6' fill='#555'/>")
for c in range(1, NCOL - 1, 1):
	if c % 5 == 0 or c == 1:
		text(X0 + c * P, Y0 + (RY["a"] - 0.55) * P + 4, str(c), 9, "middle", "#888")
		text(X0 + c * P, Y0 + (RY["j"] + 0.75) * P + 4, str(c), 9, "middle", "#888")


def line(x1, y1, x2, y2, col, w=3):
	e(f"<line x1='{x1:.1f}' y1='{y1:.1f}' x2='{x2:.1f}' y2='{y2:.1f}' "
	  f"stroke='{col}' stroke-width='{w}' stroke-linecap='round'/>")


def leg(h, x, y):
	hx, hy = hole(h)
	line(hx, hy, x, y, "#8a8a8a", 2)
	e(f"<circle cx='{hx}' cy='{hy}' r='3.5' fill='#8a8a8a'/>")


import math

for name, kind, pins, label, kw in parts:
	hs = list(pins.values())
	pts = [hole(h) for h in hs]
	cx = sum(p[0] for p in pts) / len(pts)
	cy = sum(p[1] for p in pts) / len(pts)
	if kind in ("res", "zener", "cer", "elco"):
		(x1, y1), (x2, y2) = pts
		ang = math.degrees(math.atan2(y2 - y1, x2 - x1))
		dist = math.hypot(x2 - x1, y2 - y1)
		for h in hs:
			leg(h, cx, cy)
		e(f"<g transform='translate({cx:.1f},{cy:.1f}) rotate({ang:.1f})'>")
		if kind == "res":
			L = min(dist - 14, 44)
			e(f"<rect x='{-L / 2}' y='-6' width='{L}' height='12' rx='5' "
			  f"fill='#e8cf9b' stroke='#9c8250'/>")
		elif kind == "zener":
			L = min(dist - 12, 30)
			e(f"<rect x='{-L / 2}' y='-5' width='{L}' height='10' rx='4' "
			  f"fill='#f2a64a' stroke='#a8661c'/>")
			# band aan de kathodekant (pin K is eerste punt)
			e(f"<rect x='{-L / 2 + 2}' y='-5' width='4' height='10' fill='#222'/>")
		elif kind == "cer":
			e(f"<circle r='7' fill='#e6a23c' stroke='#9a6a1e'/>")
		elif kind == "elco":
			e(f"<g transform='rotate({-ang:.1f})'><circle cx='14' cy='0' r='10' "
			  f"fill='#2850a0' stroke='#13285a'/>"
			  f"<path d='M 14 -10 A 10 10 0 0 1 24 0 L 14 0 Z' fill='#9db4e6'/></g>")
		e("</g>")
		lx, ly = cx, cy
		if kind == "res" and abs(ang) < 30:
			ly += 22 if kw.get("lab_down") else -12
		elif kind == "res":
			lx += 30 * kw.get("side", 1)
			ly += 0
		elif kind == "elco":
			lx += 44
			ly += 4
		else:
			lx += kw.get("lab_dx", 34)
			ly += 4
		if kw.get("below"):
			lx, ly = cx + (14 if kind == "elco" else 0), cy + 28
			text(lx, ly, label, 10)
			continue
		if kw.get("lab_left") and kind == "res":
			(x1, y1), (x2, y2) = pts
			text(min(x1, x2) - 8, cy + 4, label, 10, "end")
			continue
		if kw.get("lab_right"):
			(x1, y1), (x2, y2) = pts
			text(max(x1, x2) + 8, cy + 4, label, 10, "start")
			continue
		if kw.get("lab_up"):
			ly = cy - 12
		text(lx, ly, label, 10, "middle" if (kind == "res" and abs(ang) < 30)
		     else "start" if kind != "res" else "start")
	elif kind == "to92":
		x1 = min(p[0] for p in pts) - 9
		x2 = max(p[0] for p in pts) + 9
		y = pts[0][1]
		# platte kant boven (naar rij a), bolle kant onder
		e(f"<path d='M {x1} {y - 8} L {x2} {y - 8} L {x2} {y} "
		  f"A {(x2 - x1) / 2} 12 0 0 1 {x1} {y} Z' fill='#333'/>")
		for pin, h in pins.items():
			hx, hy = hole(h)
			text(hx, y + 2, pin, 8, "middle", "#fff")
		if kw.get("lab_right"):
			text(x2 + 6, y + 4, label, 10, "start")
		elif kw.get("lab_left"):
			text(x1 - 6, y + 4, label, 10, "end")
		else:
			text(cx, y + 26, label, 10)
	elif kind == "to220":
		x1 = min(p[0] for p in pts) - 16
		x2 = max(p[0] for p in pts) + 16
		y = pts[0][1]
		e(f"<rect x='{x1}' y='{y - 7}' width='{x2 - x1}' height='12' fill='#222'/>")
		e(f"<rect x='{x1}' y='{y - 10}' width='{x2 - x1}' height='3' fill='#b8b8b8'/>")
		for pin, h in pins.items():
			hx, hy = hole(h)
			text(hx, y + 18, pin, 9, "middle", "#000")
		text(cx, y + 34, label, 10)
	elif kind == "trim":
		x1 = min(p[0] for p in pts) - 11
		x2 = max(p[0] for p in pts) + 11
		y = pts[0][1]
		e(f"<rect x='{x1}' y='{y - 11}' width='{x2 - x1}' height='18' rx='2' "
		  f"fill='#2f6fd0' stroke='#173c78'/>")
		e(f"<circle cx='{x2 - 8}' cy='{y - 2}' r='4' fill='#e8e8e8'/>")
		for pin, h in pins.items():
			hx, hy = hole(h)
			text(hx, y + 19, pin, 8, "middle", "#000")
		text(x1 - 4, y + 2, label, 10, "end")
	elif kind in ("dip8", "adapter"):
		x1 = min(p[0] for p in pts) - 10
		x2 = max(p[0] for p in pts) + 10
		y1 = min(p[1] for p in pts) + 2
		y2 = max(p[1] for p in pts) - 2
		fill = "#222" if kind == "dip8" else "#1f7a3a"
		e(f"<rect x='{x1}' y='{y1}' width='{x2 - x1}' height='{y2 - y1}' rx='3' "
		  f"fill='{fill}'/>")
		if kind == "dip8":
			nx = x2 - 8 if kw.get("notch") == "right" else x1 + 8
			e(f"<circle cx='{nx}' cy='{(y1 + y2) / 2}' r='5' fill='#555'/>")
		else:
			e(f"<rect x='{(x1 + x2) / 2 - 7}' y='{(y1 + y2) / 2 - 6}' width='14' "
			  f"height='12' fill='#222'/>")
		for pin, h in pins.items():
			hx, hy = hole(h)
			e(f"<rect x='{hx - 4}' y='{hy - 4}' width='8' height='8' fill='#c0c0c0'/>")
			dy = -10 if hy < (y1 + y2) / 2 else 18
			text(hx, hy + dy, pin, 8, "middle", "#000")
		if kind == "adapter":
			text(x2 + 6, (y1 + y2) / 2 + 4, label + "\n(adapter)", 10, "start")
		else:
			text(cx, (y1 + y2) / 2 + 4, label, 10, "middle", "#fff")

for a, b, col in jumpers:
	(x1, y1), (x2, y2) = hole(a), hole(b)
	line(x1, y1, x2, y2, col, 4)
	for x, y in ((x1, y1), (x2, y2)):
		e(f"<circle cx='{x}' cy='{y}' r='4' fill='{col}' stroke='#000' "
		  f"stroke-width='0.8'/>")

# aansluitingen van buiten
x, y = hole("BUS0")
line(x, y, x, by0 - 18, RED, 4)
text(x, by0 - 24, "gelijkrichter +", 10, "middle", RED)
x, y = hole("GNDB0")
line(x, y, x, by1 + 18, BLK, 4)
text(x, by1 + 32, "gelijkrichter −", 10, "middle")
x, y = hole("d37")
line(x + 16, y - 10, bx1 + 30, y - 70, PUR, 4)
text(bx1 + 34, y - 74, "D (tab) → dumplast RL (−);\nRL (+) en D2 aan BUS+.\nProef: lampje i.p.v. RL", 10, "start", PUR)

# opmerkingen
notes = [
	"• U1 TLC3702 zit gedraaid (pin 1 rechtsboven, inkeping rechts). Gebruikt: helft 2 (pin 5 IN+, 6 IN−, 7 OUT); "
	"ongebruikte helft 1: pin 3 aan GND, pin 2 aan VS, pin 1 los.",
	"• Pinouts (benen naar beneden, platte kant naar je toe): MPSA42 = E B C; IRFB4110 = G D S. "
	"LM4040 TO-92: pin 1 nc, 2 kathode, 3 anode (datasheet, onderaanzicht) – controleer vóór het insteken.",
	"• RV1 als regelweerstand: alleen eind 1 en loper gebruikt, eind 2 los. Draaien = drempel 30,4–33 V.",
	"• Afstellen met labvoeding op BUS+/GND (zonder dynamo): RV1 zo draaien dat Q1 inschakelt bij 31,0 V; "
	"afvallen rond 29 V.",
	"• Voor de echte dumplast (16 A): Q1 op koelprofiel naast RL, gate (R7) en source met een kort getwist "
	"draadpaar naar de breadboard; RL, D2, C1 en D3 met dikke draden op de gelijkrichter. Onderdelen: docs/dumpload-bom.md.",
]
for i, n in enumerate(notes):
	text(X0 - P, by1 + 60 + i * 18, n, 11, "start")

e("</svg>")
print("\n".join(out))
