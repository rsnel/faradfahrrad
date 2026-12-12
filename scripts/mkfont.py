#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Rik Snel
#
# Maakt Adafruit-GFX-fonts (1 bit, zoals de oude SSD1306) voor LovyanGFX uit
# TrueType-bestanden, in de maten van de oude ESPHome-opzet maal een schaal.
#
#   python3 scripts/mkfont.py courier Courier_New.ttf > include/font_courier.h
#   python3 scripts/mkfont.py mdi materialdesignicons-webfont.ttf > include/font_mdi.h
#
# Courier New mag niet in de repo (licentie van Microsoft), dus
# include/font_courier.h staat in .gitignore; zonder dat bestand valt de
# firmware terug op FreeMono.  De Material Design Icons zijn Apache 2.0.
#
# Twee schalen: LCD (170 breed = 128 * 1.328) en AMOLED (240 = 128 * 1.875).
# Pictogrammen krijgen de tekens 'a', 'b', ... zodat ze in een GFX-font passen
# (dat kent alleen 16-bit codes); zie de #defines IC_* in de uitvoer.

import sys
from PIL import Image, ImageDraw, ImageFont

SCALES = (("LCD", 170/128), ("AMOLED", 240/128))

# oude ESPHome-maten (pixels op de 128x64 OLED)
COURIER = (("courier", 15), ("courier_small", 10))
MDI = (("mdi", 13), ("mdi_larger", 14), ("mdi_super", 26))
# los font met alleen de fiets, groot, voor het opstartscherm
SPLASH = ("mdi_splash", 64, "BICYCLE")

# pictogrammen: naam, code, alleen in deze maat (None = in alle maten)
ICONS = (
	("WIFI_OFF", 0xF092E), ("WIFI_1", 0xF091F), ("WIFI_2", 0xF0922),
	("WIFI_3", 0xF0925), ("WIFI_4", 0xF0928),
	("BAT_0", 0xF008E), ("BAT_10", 0xF007A), ("BAT_20", 0xF007B),
	("BAT_30", 0xF007C), ("BAT_40", 0xF007D), ("BAT_50", 0xF007E),
	("BAT_60", 0xF007F), ("BAT_70", 0xF0080), ("BAT_80", 0xF0081),
	("BAT_90", 0xF0082), ("BAT_100", 0xF0079),
	("CAR_BATTERY", 0xF010C), ("SPEEDOMETER", 0xF04C5),
	("LIGHTNING", 0xF140B), ("TIMER", 0xF051B),
	("BICYCLE", 0xF109C), ("METER", 0xF1A58),
	# nieuw: tweede deel van het scherm
	("GEN", 0xF0BFD), ("CAP", 0xF0BF1),		# alpha-g/c-box-outline
	("DC", 0xF095C), ("SWITCH_OFF", 0xF0E9F), ("SWITCH_ON", 0xF10D9),
	("KNOB", 0xF1B96), ("TOWER", 0xF0D3E), ("RESISTOR", 0xF0B44),
)


def glyphs(font, chars):
	"""lijst van (bitmapbytes, w, h, xadv, xoff, yoff) per teken"""
	out = []
	for ch in chars:
		img = Image.new("1", (1, 1))
		d = ImageDraw.Draw(img)
		d.fontmode = "1"
		x0, y0, x1, y1 = d.textbbox((0, 0), ch, font=font, anchor="ls")
		adv = int(round(font.getlength(ch)))
		w, h = max(x1 - x0, 0), max(y1 - y0, 0)
		bits = []
		if w and h:
			img = Image.new("1", (w, h))
			d = ImageDraw.Draw(img)
			d.fontmode = "1"
			d.text((-x0, -y0), ch, font=font, anchor="ls", fill=1)
			px = img.load()
			bits = [1 if px[x, y] else 0 for y in range(h) for x in range(w)]
		data = bytearray()
		for i in range(0, len(bits), 8):
			b = 0
			for j, v in enumerate(bits[i:i + 8]):
				b |= v << (7 - j)
			data.append(b)
		out.append((bytes(data), w, h, adv, x0, y0))
	return out


def emit(name, gl, first, yadv):
	offs, pos = [], 0
	blob = bytearray()
	for g in gl:
		offs.append(pos)
		blob += g[0]
		pos += len(g[0])
	print(f"static const uint8_t {name}_bitmap[] = {{")
	for i in range(0, len(blob), 16):
		print("\t" + ", ".join(f"0x{b:02x}" for b in blob[i:i + 16]) + ",")
	print("\t0x00\n};")
	print(f"static const lgfx::GFXglyph {name}_glyphs[] = {{")
	for o, (_, w, h, adv, xo, yo) in zip(offs, gl):
		print(f"\t{{ {o}, {w}, {h}, {adv}, {xo}, {yo} }},")
	print("};")
	print(f"static const lgfx::GFXfont {name}((uint8_t *){name}_bitmap, "
	      f"(lgfx::GFXglyph *){name}_glyphs, 0x{first:02x}, "
	      f"0x{first + len(gl) - 1:02x}, {yadv});\n")


def main():
	kind, ttf = sys.argv[1], sys.argv[2]
	print("/* gegenereerd door scripts/mkfont.py, niet met de hand wijzigen */")
	print("#pragma once")
	if kind == "mdi":
		print("/* Material Design Icons (Pictogrammers), Apache License 2.0 */")
		for i, (n, _) in enumerate(ICONS):
			print(f'#define IC_{n} "{chr(0x61 + i)}"')
	print()
	for tag, s in SCALES:
		print(f"#if {'' if tag == 'LCD' else '!'}defined(BOARD_LCD)")
		for name, size in (COURIER if kind == "courier" else MDI):
			font = ImageFont.truetype(ttf, int(round(size*s)))
			if kind == "courier":
				chars = [chr(c) for c in range(0x20, 0x7f)]
				first = 0x20
			else:
				chars = [chr(c) for _, c in ICONS]
				first = 0x61
			gl = glyphs(font, chars)
			asc, desc = font.getmetrics()
			emit(f"font_{name}", gl, first, asc + desc)
		if kind == "mdi":
			name, size, icon = SPLASH
			i = [n for n, _ in ICONS].index(icon)
			font = ImageFont.truetype(ttf, int(round(size*s)))
			asc, desc = font.getmetrics()
			emit(f"font_{name}", glyphs(font, [chr(ICONS[i][1])]),
					0x61 + i, asc + desc)
		print("#endif\n")


main()
