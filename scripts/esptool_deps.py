# SPDX-License-Identifier: GPL-3.0-or-later
# Nieuwere tool-esptoolpy heeft de Python-module intelhex nodig, maar
# PlatformIO installeert die niet altijd in zijn eigen omgeving (penv).
# Dan stopt de build bij bootloader.bin met "No module named 'intelhex'".
Import("env")

try:
    import intelhex  # noqa: F401
except ImportError:
    print("intelhex ontbreekt in de PlatformIO-omgeving, wordt geinstalleerd")
    env.Execute("$PYTHONEXE -m pip install intelhex")
