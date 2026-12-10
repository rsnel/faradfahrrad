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
text(40, 42, "Fa(hr)rad — aansluitschema controller (T-Display-S3 AMOLED Touch)",
     22, weight="bold")
text(40, 66, "rij = rijnummer op de breadboard (USB-C wijst naar rij 1); "
     "P5 zit op helft A-E (3V3-rail), P6 op helft F-J (5V-rail)", 13,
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
box(EX0, 100, EX1 - EX0, 1780, "T-Display-S3 AMOLED Touch",
    "ESP32-S3R8 · RM67162 240×536 QSPI · CST816")

# naam: (y, pinnaam, header/rij, functie)
esp = {
	"5V": (150, "VBUS", "P6 r4/5", "voeding in (5V DC/DC)"),
	"GND": (180, "GND", "P6 r6, P5 r6/7", ""),
	"3V3": (210, "3V3", "P5 r5", "voedt de 3V3-rail"),
	"14": (260, "GPIO14", "P6 r8", "SPI SCK"),
	"10": (290, "GPIO10", "P6 r12", "SPI MOSI"),
	"13": (320, "GPIO13", "P6 r9", "SPI MISO"),
	"11": (370, "GPIO11", "P6 r11", "CS CS5460A #1"),
	"44": (400, "GPIO44", "P5 r13", "CS CS5460A #2"),
	"45": (430, "GPIO45", "P5 r14", "CS TPL0501 (geen pull-up)"),
	"43": (1345, "GPIO43", "P5 r12", "PZEM TX (U0TXD)"),
	"42": (1375, "GPIO42", "P5 r11", "PZEM RX"),
	"1": (1580, "GPIO1", "P6 r15", "systeemspanning (ADC1)"),
	"40": (1680, "GPIO40", "P5 r9", "toerental-puls"),
	"41": (1740, "GPIO41", "P5 r10", "relais off-grid"),
	"3": (1810, "GPIO3", "JST CN2", "SDA touch-I2C"),
	"2": (1840, "GPIO2", "JST CN2", "SCL touch-I2C"),
}
for k, (y, name, hdr, fn) in esp.items():
	pin_r(EX1, y, name)
	text(EX0 + 12, y + 4, hdr, 11, color="#666", mono=True)
	if fn:
		text(EX1 - 6, y + 18, fn, 10, "end", color="#777", italic=True)

text(EX0 + 12, 500, "intern: display QSPI 5, 6, 7, 18, 47, 48,", 11, color="#777")
text(EX0 + 12, 516, "RST 17; TE 9 (nooit aansturen);", 11, color="#777")
text(EX0 + 12, 532, "touch-INT 21; accu 4; BOOT 0", 11, color="#777")
text(EX0 + 12, 560, "GPIO38 = display-voeding: P5 r8", 11, color="#b00")
text(EX0 + 12, 576, "(rij 8 A-E) vrijlaten; P5 r4 = VBAT", 11, color="#b00")
text(EX0 + 12, 604, "gewijzigd t.o.v. de foto's: SCK 2 → 14,", 11, color="#b00")
text(EX0 + 12, 620, "MISO 3 → 13 (2/3 zijn de touch-I2C)", 11, color="#b00")
text(EX0 + 12, 648, "rode draad GPIO1 → rij 2 (A-E) weg", 11, color="#b00")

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
	  ("csp", "45", mp["CS"], False))
for net, pin in (("sck", "14"), ("mosi", "10"), ("miso", "13")):
	V.append((XS[net], esp[pin][0], max(branches[net])))
for net, pin, ty, new in cslist:
	V.append((XS[net], esp[pin][0], ty))
V.append((BX1, LV1Y, PZ2 + 50))
V.append((BX2, LV2Y, PZ2 + 80))

for net, pin, new in (("sck", "14", True), ("mosi", "10", False),
		("miso", "13", True)):
	y0 = esp[pin][0]
	hline(y0, EX1 + 8, XS[net], C[net], new)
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

# ------------------------------------------------------------------ levelshifter + PZEM
LT = 1290
lv = {"LV": 1315, "LV4": LV1Y, "LV3": LV2Y, "LV1": 1405, "LV2": 1435, "GND": 1465}
box(MX, LT, 230, 200, "levelshifter 4×", "BSS138 · rij 20-25")
for n, y in lv.items():
	pin_l(MX, y, n)
	pin_r(MX + 230, y, n.replace("LV", "HV"))
text(MX + 115, 1424, "kanaal 1/2 vrij", 11, "middle", color="#777")
for n, net in (("LV", "3V3"), ("GND", "GND")):
	line(MX - 8, lv[n], 712, lv[n], PWRC[net], True)
	flag(712, lv[n], net, side="l")
flag(MX + 238, lv["LV"], "5V")
flag(MX + 238, lv["GND"], "GND")
hline(LV1Y, EX1 + 8, MX - 8, C["sig"], True)
hline(LV2Y, EX1 + 8, MX - 8, C["sig"], True)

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

# HV4 (van GPIO43) -> RX van beide, TX van beide -> HV3 (naar GPIO42)
hline(LV1Y, MX + 238, PX - 8, C["sig"], True)
line(BX1, LV1Y, BX1, pz[1]["RX"], C["sig"], True)
dot(BX1, LV1Y, C["sig"])
hline(LV2Y, MX + 238, PX - 8, C["sig"], True)
line(BX2, LV2Y, BX2, pz[1]["TX"], C["sig"], True)
dot(BX2, LV2Y, C["sig"])
hline(pz[1]["RX"], BX1, PX - 8, C["sig"], True)
hline(pz[1]["TX"], BX2, PX - 8, C["sig"], True)
text(PX, 1600, "TTL-kant op 5V; beide meters parallel op één bus,", 11, color="#555")
text(PX, 1616, "adres 1 en 2 (TX is open-collector via optocoupler)", 11,
     color="#555")

# ------------------------------------------------------------------ overig
# systeemspanning: GPIO1 naar het knooppunt van de deler
y = esp["1"][0]
DX = 800
hline(y, EX1 + 8, DX, C["sig"], True)
dot(DX, y, C["sig"])
vresistor(DX, y - 60, y, "R1 120k", C["sig"])
line(DX, y - 60, DX, y - 66, C["sig"], True)
text(DX, y - 72, "DC+ (bus)", 11, "middle", "bold")
vresistor(DX, y, y + 50, "R2 10k", C["sig"])
flag(DX, y + 50, "GND")
text(DX + 90, y - 10, "deler 13 : 1, 100 nF over R2, in de dupontdraad;", 11,
     color="#555")
text(DX + 90, y + 6, "40 V → 3,08 V op GPIO1; ijken met SYSV_ADC_SCALE", 11, color="#555")

y = esp["40"][0]
hline(y, EX1 + 8, MX - 8, C["sig"], True)
box(MX, y - 25, 230, 50, "toerentalsensor", "puls naar GND · interne pull-up")
line(MX - 8, y, MX, y, C["box"])

y = esp["41"][0]
hline(y, EX1 + 8, MX - 8, C["sig"], True)
box(MX, y - 25, 230, 50, "relaismodule IN", "actief laag")
line(MX - 8, y, MX, y, C["box"])
text(MX + 245, y - 2, "→ off-grid omvormer aan/uit (aan > 24 V, uit < 21,1 V)", 12,
     color="#555")
text(MX + 245, y + 14, "VCC/GND van het relais zoals in de oude opzet", 11,
     color="#555")

box(MX, 1785, 230, 85, "SSD1306 128×64", "I2C 0x3C · optioneel")
for n, k in (("SDA", "3"), ("SCL", "2")):
	y = esp[k][0]
	hline(y, EX1 + 8, MX - 8, C["sig"], True)
	pin_l(MX, y, n)
text(MX + 245, 1806, "VCC → 3V3, GND → GND", 11, color="#555")
text(MX + 245, 1822, "via JST CN2, samen met de touch (CST816, 0x15)", 11, color="#555")
text(MX + 245, 1838, "op dezelfde I2C-bus", 11, color="#555")

text(40, H - 14, "gegenereerd door scripts/wiring.py · GPLv3 of later", 10,
     color="#999")
e("</svg>")
print("\n".join(out))
