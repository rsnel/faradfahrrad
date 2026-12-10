#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Rik Snel
#
# Genereert docs/wiring.svg: aansluitschema van de Fa(hr)rad-controller.
# Doorgetrokken lijn = zo bedraad op de breadboard, gestreept = nog aan te leggen.
#
#   python3 scripts/wiring.py > docs/wiring.svg

W, H = 1700, 1920
out = []

FONT = "font-family='DejaVu Sans, Arial, sans-serif'"
MONO = "font-family='DejaVu Sans Mono, Consolas, monospace'"

C = {
	"sck": "#d62728", "mosi": "#1f5fbf", "miso": "#2a9d3a",
	"cs1": "#8e44ad", "cs2": "#e67e22", "csp": "#8b5a2b",
	"pwr5": "#c0392b", "pwr3": "#d35400", "gnd": "#333333",
	"sig": "#444444", "box": "#222222",
}


def e(s):
	out.append(s)


def text(x, y, s, size=13, anchor="start", weight="normal", color="#111",
		mono=False, italic=False):
	s = s.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")
	e(f"<text x='{x}' y='{y}' font-size='{size}' text-anchor='{anchor}' "
	  f"font-weight='{weight}' fill='{color}' {MONO if mono else FONT}"
	  f"{' font-style=\"italic\"' if italic else ''}>{s}</text>")


def line(x1, y1, x2, y2, color, new=False, width=2.2):
	dash = " stroke-dasharray='7 5'" if new else ""
	e(f"<line x1='{x1}' y1='{y1}' x2='{x2}' y2='{y2}' stroke='{color}' "
	  f"stroke-width='{width}'{dash} stroke-linecap='round'/>")


V = []	# verticale draden (x, y1, y2), voor de boogjes bij kruisingen


def vwire(x, y1, y2, color, new=False):
	line(x, y1, x, y2, color, new)


def hline(y, x1, x2, color, new=False):
	"""horizontale draad; boogje over elke verticale draad uit V die hij kruist"""
	if x1 > x2:
		x1, x2 = x2, x1
	hops = [x for x, a, b in V if x1 < x < x2 and min(a, b) < y < max(a, b)]
	dash = " stroke-dasharray='7 5'" if new else ""
	d = f"M {x1} {y}"
	for hx in sorted(h for h in hops if x1 < h < x2):
		d += f" L {hx - 6} {y} A 6 6 0 0 1 {hx + 6} {y}"
	d += f" L {x2} {y}"
	e(f"<path d='{d}' fill='none' stroke='{color}' stroke-width='2.2'{dash} "
	  f"stroke-linecap='round'/>")


def dot(x, y, color):
	e(f"<circle cx='{x}' cy='{y}' r='4.5' fill='{color}'/>")


def box(x, y, w, h, title, sub=None):
	e(f"<rect x='{x}' y='{y}' width='{w}' height='{h}' rx='6' fill='#fbfbf7' "
	  f"stroke='{C['box']}' stroke-width='2'/>")
	text(x + w / 2, y + 20, title, 14, "middle", "bold")
	if sub:
		text(x + w / 2, y + 37, sub, 11, "middle", color="#555")


def pin_l(x, y, name):
	"""pin op de linkerrand van een module"""
	line(x - 8, y, x, y, C["box"], width=2)
	text(x + 6, y + 4, name, 12, mono=True)


def pin_r(x, y, name):
	line(x, y, x + 8, y, C["box"], width=2)
	text(x - 6, y + 4, name, 12, "end", mono=True)


def flag(x, y, net, new=True, side="r"):
	"""voedingslabel aan het eind van een draadje"""
	col = {"5V": C["pwr5"], "3V3": C["pwr3"], "GND": C["gnd"]}[net]
	dx = 34 if side == "r" else -34
	line(x, y, x + dx, y, col, new)
	ex = x + dx
	if net == "GND":
		line(ex, y - 8, ex, y + 8, col, width=2.5)
		line(ex + (4 if side == "r" else -4), y - 5,
		     ex + (4 if side == "r" else -4), y + 5, col, width=2)
		line(ex + (8 if side == "r" else -8), y - 2,
		     ex + (8 if side == "r" else -8), y + 2, col, width=2)
		text(ex + (14 if side == "r" else -14), y + 4, "GND", 11,
		     "start" if side == "r" else "end", "bold", col)
	else:
		line(ex, y - 8, ex, y + 8, col, width=3)
		text(ex + (7 if side == "r" else -7), y + 4, net, 12,
		     "start" if side == "r" else "end", "bold", col)


def resistor(x1, y, x2, label, color, new=True):
	"""horizontale weerstand (zigzag) tussen x1 en x2"""
	mid = (x1 + x2) / 2
	a, b = mid - 18, mid + 18
	line(x1, y, a, y, color, new)
	line(b, y, x2, y, color, new)
	pts = [(a, y)]
	for i in range(1, 6):
		pts.append((a + i * 6, y + (-6 if i % 2 else 6)))
	pts.append((b, y))
	e("<polyline points='" + " ".join(f"{px},{py}" for px, py in pts) +
	  f"' fill='none' stroke='{color}' stroke-width='2'/>")
	text(mid, y - 10, label, 11, "middle", color=color)


def vresistor(x, y1, y2, label, color, new=True, left=False):
	mid = (y1 + y2) / 2
	a, b = mid - 18, mid + 18
	line(x, y1, x, a, color, new)
	line(x, b, x, y2, color, new)
	pts = [(x, a)]
	for i in range(1, 6):
		pts.append((x + (-6 if i % 2 else 6), a + i * 6))
	pts.append((x, b))
	e("<polyline points='" + " ".join(f"{px},{py}" for px, py in pts) +
	  f"' fill='none' stroke='{color}' stroke-width='2'/>")
	if left:
		text(x - 12, mid + 4, label, 11, "end", color=color)
	else:
		text(x + 12, mid + 4, label, 11, color=color)


# ------------------------------------------------------------------ kop
e(f"<svg xmlns='http://www.w3.org/2000/svg' width='{W}' height='{H}' "
  f"viewBox='0 0 {W} {H}'>")
e(f"<rect width='{W}' height='{H}' fill='white'/>")
text(40, 42, "Fa(hr)rad — aansluitschema controller (ESP32-S3 T-Display-S3)",
     22, weight="bold")
text(40, 66, "rij = rijnummer op de breadboard (USB-C wijst naar rij 1); "
     "P1 zit op helft A-E (3V3-rail), P2 op helft F-J (5V-rail)", 13,
     color="#444")

lx, ly = 1250, 24
e(f"<rect x='{lx}' y='{ly}' width='420' height='120' rx='6' fill='#f4f4f4' "
  f"stroke='#999'/>")
line(lx + 15, ly + 22, lx + 70, ly + 22, "#333")
text(lx + 80, ly + 26, "bedraad (volgens de foto's)", 12)
line(lx + 15, ly + 44, lx + 70, ly + 44, "#333", new=True)
text(lx + 80, ly + 48, "nog aan te leggen of gewijzigd", 12)
dot(lx + 42, ly + 66, "#333")
text(lx + 80, ly + 70, "verbinding; kruising zonder punt (of met", 12)
text(lx + 80, ly + 86, "boogje) is geen verbinding", 12)
text(lx + 15, ly + 108, "SCK rood · MOSI blauw · MISO groen · CS paars / oranje / bruin",
     11, color="#555")

# ------------------------------------------------------------------ ESP32
EX0, EX1 = 40, 330
box(EX0, 100, EX1 - EX0, 1780, "LilyGO T-Display-S3",
    "ESP32-S3R8 · ST7789 170×320 (intern)")

# naam: (y, pinnaam, header/rij, functie)
esp = {
	"5V": (150, "5V", "P2 r5", "voeding in (5V DC/DC)"),
	"GND": (180, "GND", "P2 r6, P1 r6/7", ""),
	"3V3": (210, "3V3", "P1 r5", "voedt de 3V3-rail"),
	"2": (260, "GPIO2", "P2 r14", "SPI SCK"),
	"10": (290, "GPIO10", "P2 r12", "SPI MOSI"),
	"3": (320, "GPIO3", "P2 r13", "SPI MISO"),
	"11": (370, "GPIO11", "P2 r11", "CS CS5460A #1"),
	"44": (400, "GPIO44", "P1 r13", "CS CS5460A #2"),
	"16": (430, "GPIO16", "P1 r9", "CS TPL0501"),
	"17": (1345, "GPIO17", "P1 r11", "PZEM TX (U1TXD)"),
	"18": (1375, "GPIO18", "P1 r12", "PZEM RX (U1RXD)"),
	"1": (1580, "GPIO1", "P2 r15", "systeemspanning (ADC1)"),
	"12": (1680, "GPIO12", "P2 r10", "toerental-puls"),
	"21": (1740, "GPIO21", "P1 r10", "relais off-grid"),
	"13": (1810, "GPIO13", "P2 r9", "OLED SDA"),
	"43": (1840, "GPIO43", "P1 r14", "OLED SCL"),
}
for k, (y, name, hdr, fn) in esp.items():
	pin_r(EX1, y, name)
	text(EX0 + 12, y + 4, hdr, 11, color="#666", mono=True)
	if fn:
		text(EX1 - 6, y + 18, fn, 10, "end", color="#777", italic=True)

text(EX0 + 12, 500, "intern: LCD 5-9, 38-42, 45-48;", 11, color="#777")
text(EX0 + 12, 516, "GPIO15 LCD-voeding, GPIO4 accu,", 11, color="#777")
text(EX0 + 12, 532, "GPIO0/14 knoppen", 11, color="#777")
text(EX0 + 12, 570, "gewijzigd: CS potmeter was GPIO43;", 11, color="#b00")
text(EX0 + 12, 586, "gele draad van rij 14 naar rij 9 (A-E)", 11, color="#b00")
text(EX0 + 12, 616, "GPIO1 (rij 15) heeft nu een draad naar", 11, color="#b00")
text(EX0 + 12, 632, "rij 2 (A-E); daar zit verder niets", 11, color="#b00")

flag(EX1 + 8, esp["5V"][0], "5V", new=False)
flag(EX1 + 8, esp["GND"][0], "GND", new=False)
flag(EX1 + 8, esp["3V3"][0], "3V3", new=False)

# ------------------------------------------------------------------ modules
MX, MW = 760, 250
XS = {"sck": 420, "mosi": 450, "miso": 480, "cs1": 530, "cs2": 560, "csp": 590}

M1, M2, MP = 470, 760, 1050
m1 = {"SLK": 510, "SDI": 535, "SDO": 560, "CS": 585, "RST": 620,
      "VD+": 645, "VA+": 670, "GND": 695}
m2 = {k: v + (M2 - M1) for k, v in m1.items()}
mp = {"SCLK": 1090, "DIN": 1115, "CS": 1140, "VCC": 1175, "GND": 1200}

PWRC = {"3V3": C["pwr3"], "5V": C["pwr5"], "GND": C["gnd"]}

for top, pins, title, sub, rows in (
		(M1, m1, "CS5460A #1  ‘gen’", "direct na de bruggelijkrichter", "rij 30-37"),
		(M2, m2, "CS5460A #2  ‘cap’", "bij de condensator", "rij 45-52")):
	box(MX, top, MW, 250, title, sub)
	text(MX + MW - 8, top + 244, rows, 11, "end", color="#777")
	for n, y in pins.items():
		pin_l(MX, y, n)
	for n, net in (("RST", "3V3"), ("VD+", "3V3"), ("VA+", "5V"), ("GND", "GND")):
		y = pins[n]
		line(MX - 8, y, 712, y, PWRC[net], True)
		flag(712, y, net, side="l")
	text(MX + 50, pins["RST"] + 4, "als de breakout geen pull-up heeft",
	     9, color="#777", italic=True)
	text(MX + 50, pins["VD+"] + 4, "digitaal, SPI-niveau", 9, color="#777",
	     italic=True)
	text(MX + 50, pins["VA+"] + 4, "analoog", 9, color="#777", italic=True)
	for i, (n, desc) in enumerate((
			("VIN+", "deler van DC+ (≈1:150; max ±250 mV)"),
			("VIN−", "DC− (min-leiding)"),
			("IIN+", "over de shunt in de min-leiding"),
			("IIN−", "(±50 mV bij PGA 50×, ±250 mV bij 10×)"))):
		y = top + 62 + i * 24
		pin_r(MX + MW, y, n)
		line(MX + MW + 8, y, MX + MW + 40, y, "#777", True)
		text(MX + MW + 46, y + 4, desc, 11, color="#555")

box(MX, MP, MW, 175, "TPL0501-100 (100k)", "digitale potmeter · rij 59-61")
for n, y in mp.items():
	pin_l(MX, y, n)
for n, net in (("VCC", "5V"), ("GND", "GND")):
	line(MX - 8, mp[n], 712, mp[n], PWRC[net], True)
	flag(712, mp[n], net, side="l")
for i, n in enumerate(("H", "W", "L")):
	y = MP + 80 + i * 28
	pin_r(MX + MW, y, n)
	line(MX + MW + 8, y, MX + MW + 60, y, "#777", True)
line(MX + MW + 60, MP + 80, MX + MW + 60, MP + 136, "#777", True)
tx = MX + MW + 72
text(tx, MP + 94, "regelingang on-grid omvormer", 12, weight="bold")
text(tx, MP + 112, "(vervangt de servo met potmeter)", 11, color="#555")
text(tx, MP + 130, "H/W/L binnen 0..VCC, max 5 mA, gedeelde massa met de ESP", 11,
     color="#b00")
text(tx, MP + 148, "VCC 5V of 3V3, afhankelijk van de omvormer", 11, color="#555")

# ------------------------------------------------------------------ SPI-bus
PX, PW = 1220, 230
BX1, BX2 = 1110, 1150
LV1Y, LV2Y = 1345, 1375
PZ1, PZ2 = 1295, 1445
branches = {
	"sck": [m1["SLK"], m2["SLK"], mp["SCLK"]],
	"mosi": [m1["SDI"], m2["SDI"], mp["DIN"]],
	"miso": [m1["SDO"], m2["SDO"]],
}
cslist = (("cs1", "11", m1["CS"], False), ("cs2", "44", m2["CS"], False),
	  ("csp", "16", mp["CS"], True))
for net, pin in (("sck", "2"), ("mosi", "10"), ("miso", "3")):
	V.append((XS[net], esp[pin][0], max(branches[net])))
for net, pin, ty, new in cslist:
	V.append((XS[net], esp[pin][0], ty))
V.append((BX1, LV1Y, PZ2 + 50))
V.append((BX2, LV2Y, PZ2 + 80))

for net, pin in (("sck", "2"), ("mosi", "10"), ("miso", "3")):
	y0 = esp[pin][0]
	hline(y0, EX1 + 8, XS[net], C[net])
	line(XS[net], y0, XS[net], max(branches[net]), C[net])
	for y in branches[net]:
		hline(y, XS[net], MX - 8, C[net])
		if y != max(branches[net]):
			dot(XS[net], y, C[net])

for net, pin, ty, new in cslist:
	y0 = esp[pin][0]
	hline(y0, EX1 + 8, XS[net], C[net], new)
	line(XS[net], y0, XS[net], ty, C[net], new)
	hline(ty, XS[net], MX - 8, C[net], new)

# pull-up op CS van de potmeter
dot(XS["csp"], mp["CS"], C["csp"])
line(XS["csp"], mp["CS"], XS["csp"], mp["CS"] + 10, C["csp"], True)
vresistor(XS["csp"], mp["CS"] + 10, mp["CS"] + 70, "10k pull-up", C["csp"], left=True)
flag(XS["csp"], mp["CS"] + 70, "3V3", side="l")

# ------------------------------------------------------------------ levelshifter + PZEM
LT = 1290
lv = {"LV": 1315, "LV1": 1345, "LV2": 1375, "LV3": 1405, "LV4": 1435, "GND": 1465}
box(MX, LT, 230, 200, "levelshifter 4×", "BSS138 · rij 20-25")
for n, y in lv.items():
	pin_l(MX, y, n)
	pin_r(MX + 230, y, n.replace("LV", "HV"))
text(MX + 115, 1424, "kanaal 3/4 vrij", 11, "middle", color="#777")
for n, net in (("LV", "3V3"), ("GND", "GND")):
	line(MX - 8, lv[n], 712, lv[n], PWRC[net], True)
	flag(712, lv[n], net, side="l")
flag(MX + 238, lv["LV"], "5V")
flag(MX + 238, lv["GND"], "GND")
hline(esp["17"][0], EX1 + 8, MX - 8, C["sig"], True)
hline(esp["18"][0], EX1 + 8, MX - 8, C["sig"], True)

pz = []
for i, (title, sub) in enumerate((("PZEM-004T v3 #1", "adres 1 · on-grid AC (‘FF’)"),
				  ("PZEM-004T v3 #2", "adres 2 · off-grid AC"))):
	top = (PZ1, PZ2)[i]
	box(PX, top, PW, 125, title, sub)
	p = {"RX": top + 50, "TX": top + 80}
	for n, y in p.items():
		pin_l(PX, y, n)
	for j, (n, net) in enumerate((("5V", "5V"), ("GND", "GND"))):
		y = top + 50 + j * 30
		pin_r(PX + PW, y, n)
		flag(PX + PW + 8, y, net)
	pz.append(p)

# HV1 -> RX van beide, TX van beide -> HV2
hline(lv["LV1"], MX + 238, PX - 8, C["sig"], True)
line(BX1, lv["LV1"], BX1, pz[1]["RX"], C["sig"], True)
dot(BX1, lv["LV1"], C["sig"])
hline(lv["LV2"], MX + 238, PX - 8, C["sig"], True)
line(BX2, lv["LV2"], BX2, pz[1]["TX"], C["sig"], True)
dot(BX2, lv["LV2"], C["sig"])
hline(pz[1]["RX"], BX1, PX - 8, C["sig"], True)
hline(pz[1]["TX"], BX2, PX - 8, C["sig"], True)
# lijnen op HV1/HV2-hoogte lopen precies naar RX/TX van PZEM #1
text(PX, 1600, "TTL-kant op 5V; beide meters parallel op één bus,", 11, color="#555")
text(PX, 1616, "zoals in de oude opzet (TX is open-collector via optocoupler)", 11,
     color="#555")

# ------------------------------------------------------------------ overig
# systeemspanning: GPIO1 naar het knooppunt van de deler
y = esp["1"][0]
DX = 800
hline(y, EX1 + 8, DX, C["sig"], True)
dot(DX, y, C["sig"])
vresistor(DX, y - 60, y, "R1", C["sig"])
line(DX, y - 60, DX, y - 66, C["sig"], True)
text(DX, y - 72, "DC+ (bus)", 11, "middle", "bold")
vresistor(DX, y, y + 50, "R2", C["sig"])
flag(DX, y + 50, "GND")
text(DX + 90, y - 10, "bestaande deler (≈ 9,8 : 1, geschat uit de oude factor)", 11,
     color="#555")
text(DX + 90, y + 6, "ijken met SYSV_ADC_SCALE; max ~3,1 V op GPIO1", 11, color="#555")

y = esp["12"][0]
hline(y, EX1 + 8, MX - 8, C["sig"], True)
box(MX, y - 25, 230, 50, "toerentalsensor", "puls naar GND · interne pull-up")
line(MX - 8, y, MX, y, C["box"])

y = esp["21"][0]
hline(y, EX1 + 8, MX - 8, C["sig"], True)
box(MX, y - 25, 230, 50, "relaismodule IN", "actief laag")
line(MX - 8, y, MX, y, C["box"])
text(MX + 245, y - 2, "→ off-grid omvormer aan/uit (aan > 24 V, uit < 21,1 V)", 12,
     color="#555")
text(MX + 245, y + 14, "VCC/GND van het relais zoals in de oude opzet", 11,
     color="#555")

box(MX, 1785, 230, 85, "SSD1306 128×64", "I2C 0x3C · optioneel")
for n, k in (("SDA", "13"), ("SCL", "43")):
	y = esp[k][0]
	hline(y, EX1 + 8, MX - 8, C["sig"], True)
	pin_l(MX, y, n)
text(MX + 245, 1806, "VCC → 3V3, GND → GND", 11, color="#555")
text(MX + 245, 1822, "GPIO43 (U0TXD) wiebelt tijdens het booten:", 11, color="#555")
text(MX + 245, 1838, "onschuldig voor I2C, niet voor een CS-lijn", 11, color="#555")

text(40, H - 14, "gegenereerd door scripts/wiring.py · GPLv3 of later", 10,
     color="#999")
e("</svg>")
print("\n".join(out))
