# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Rik Snel
#
# Nieuwere tool-esptoolpy (4.11) heeft de Python-module intelhex nodig, maar
# PlatformIO installeert die niet altijd mee.  Dan stopt de build bij
# bootloader.bin met "No module named 'intelhex'".
#
# Dit script test met precies de interpreter waarmee esptool straks draait
# ($PYTHONEXE).  Ontbreekt intelhex, dan wordt het in .pio/pydeps van dit
# project geïnstalleerd (pure Python, dus --target werkt) en via PYTHONPATH
# aan esptool meegegeven.  Zo hoeft er niets in de penv of het systeem te
# veranderen.
Import("env")

import os
import subprocess


def has_intelhex(py, extra_path=None):
	e = dict(os.environ)
	if extra_path:
		e["PYTHONPATH"] = extra_path + os.pathsep + e.get("PYTHONPATH", "")
	return subprocess.call([py, "-c", "import intelhex"], env=e,
			stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL) == 0


def add_pythonpath(path):
	for e in (os.environ, env["ENV"]):
		old = e.get("PYTHONPATH", "")
		if path not in old.split(os.pathsep):
			e["PYTHONPATH"] = path + (os.pathsep + old if old else "")


py = env.subst("$PYTHONEXE")
deps = os.path.join(env.subst("$PROJECT_DIR"), ".pio", "pydeps")

if not has_intelhex(py):
	if not has_intelhex(py, deps):
		print("esptool_deps: intelhex ontbreekt voor %s, installeren in %s"
				% (py, deps))
		rc = subprocess.call([py, "-m", "pip", "install", "--quiet",
				"--disable-pip-version-check", "--target", deps, "intelhex"])
		if rc != 0 or not has_intelhex(py, deps):
			print("esptool_deps: installeren mislukt; doe handmatig:\n"
					"    %s -m pip install intelhex" % py)
	add_pythonpath(deps)
