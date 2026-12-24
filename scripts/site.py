#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Rik Snel
#
# Bouwt de website (GitHub Pages, map docs/) uit docs/site-src/:
#   python3 scripts/site.py
# Elke pagina in docs/site-src/<naam>.html begint met een regel
#   <!-- title: ... -->
# {{cells}} en {{flow}} worden vervangen door de SVG's uit _cells.svg en
# _flow.svg.  Kop en voet staan hieronder, zodat ze overal gelijk zijn.

import os
import re

SRC = "docs/site-src"
OUT = "docs"
REPO = "https://github.com/rsnel/faradfahrrad"

PAGES = [
	("index", "Overview"),
	("capacitor", "Capacitor bank"),
	("outputs", "Outputs"),
	("measurements", "Measurements"),
	("controller", "Controller"),
	("build", "Build"),
]

HEAD = """<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>{title}</title>
<meta name="description" content="FaradFahrrad: a home trainer whose three-phase dynamo charges a bank of twelve 500 F supercapacitors and feeds the grid, a 230 V socket, USB and 12 V.">
<link rel="preconnect" href="https://fonts.googleapis.com">
<link rel="preconnect" href="https://fonts.gstatic.com" crossorigin>
<link href="https://fonts.googleapis.com/css2?family=Archivo:wdth,wght@62..125,100..900&amp;display=swap" rel="stylesheet">
<link rel="stylesheet" href="site.css">
</head>
<body>
<header class="bar">
<a class="home" href="index.html">FaradFahrrad</a>
<nav aria-label="Site">
{nav}
</nav>
</header>
<main>
<div class="wrap">
"""

FOOT = """</div>
</main>
<footer>
<p>FaradFahrrad is an open project by Rik Snel. Firmware, drawings and documentation:
<a href="{repo}">github.com/rsnel/faradfahrrad</a> (GPLv3).</p>
<p>The technical documentation in the repository is written in Dutch.</p>
</footer>
</body>
</html>
"""


def main():
	with open(os.path.join(SRC, "_cells.svg")) as f:
		cells = f.read()
	with open(os.path.join(SRC, "_flow.svg")) as f:
		flow = f.read()
	for name, label in PAGES:
		with open(os.path.join(SRC, name + ".html")) as f:
			body = f.read()
		m = re.match(r"<!-- title: (.*?) -->\n", body)
		if not m:
			raise SystemExit(f"{name}: title line missing")
		title = m.group(1)
		body = body[m.end():]
		body = body.replace("{{cells}}", cells).replace("{{flow}}", flow)
		body = body.replace("{{repo}}", REPO)
		nav = "\n".join(
			f'<a href="{n}.html"' +
			(' aria-current="page"' if n == name else "") +
			f">{l}</a>" for n, l in PAGES)
		html = HEAD.format(title=title, nav=nav) + body + \
			FOOT.format(repo=REPO)
		with open(os.path.join(OUT, name + ".html"), "w") as f:
			f.write(html)
		print("written:", os.path.join(OUT, name + ".html"))


if __name__ == "__main__":
	main()
