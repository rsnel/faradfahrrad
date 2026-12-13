#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Rik Snel
#
# Console van de Fa(hr)rad via MQTT: commando's gaan naar
# <node>/console/in, de uitvoer komt van <node>/console/out.
#
#   python3 scripts/console.py                  # interactief
#   python3 scripts/console.py -c "cal toon"    # één commando, dan stoppen
#   python3 scripts/console.py -c "trip wis" -c modus -w 3
#   echo "cal toon" | python3 scripts/console.py   # commando's van stdin
#
# Broker, poort, gebruiker, wachtwoord en nodenaam komen standaard uit
# include/config.h en include/secrets.h; opties en de omgevingsvariabele
# FARADFAHRRAD_MQTT_PASSWORD gaan voor.  Nodig: paho-mqtt (1.x of 2.x);
# aanbevolen: prompt_toolkit, dan verstoort binnenkomende uitvoer de
# invoerregel niet.

import argparse
import os
import re
import sys
import threading
import time

try:
	import paho.mqtt.client as mqtt
except ImportError:
	sys.exit("paho-mqtt ontbreekt: pip install paho-mqtt")

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def defines(*names):
	"""#define NAAM "waarde" of #define NAAM 123 uit de headers lezen"""
	out = {}
	for n in names:
		p = os.path.join(REPO, "include", n)
		try:
			text = open(p, encoding="utf-8").read()
		except OSError:
			continue
		for m in re.finditer(r'^\s*#define\s+(\w+)\s+("(?:[^"\\]|\\.)*"|\d+)',
				text, re.M):
			v = m.group(2)
			out[m.group(1)] = v[1:-1] if v.startswith('"') else int(v)
	return out


def main():
	d = defines("config.h", "secrets.h")
	ap = argparse.ArgumentParser(description="MQTT-console van de Fa(hr)rad")
	ap.add_argument("--host", default=d.get("MQTT_BROKER", "localhost"))
	ap.add_argument("--port", type=int, default=d.get("MQTT_PORT", 1883))
	ap.add_argument("--user", default=d.get("MQTT_USER", ""))
	ap.add_argument("--password", default=os.environ.get(
			"FARADFAHRRAD_MQTT_PASSWORD", d.get("MQTT_PASSWORD", "")))
	ap.add_argument("--node", default=d.get("NODE_NAME", "faradfahrrad"))
	ap.add_argument("-c", "--cmd", action="append", default=[],
			help="commando sturen en daarna stoppen (mag vaker)")
	ap.add_argument("-w", "--wait", type=float, default=2.0,
			help="met -c: zoveel seconden uitvoer afwachten (standaard 2)")
	a = ap.parse_args()

	t_in = a.node + "/console/in"
	t_out = a.node + "/console/out"
	t_avail = a.node + "/status"
	interactive = not a.cmd
	tty = interactive and sys.stdin.isatty()
	connected = threading.Event()
	stopping = threading.Event()
	lock = threading.Lock()

	# interactief bij voorkeur prompt_toolkit: binnenkomende regels komen
	# dan netjes boven de invoerregel, die blijft staan zoals hij was
	# (cursorpositie, regels die afbreken).  Anders readline: werkt, maar
	# een binnenkomende regel kan de invoerregel even verstoren.
	readline = None
	ptk = None
	if tty:
		try:
			import prompt_toolkit as ptk
			from prompt_toolkit.history import FileHistory
			from prompt_toolkit.patch_stdout import patch_stdout
		except ImportError:
			ptk = None
			try:
				import readline
			except ImportError:
				pass
	prompt = "> " if tty else ""

	def show(line):
		"""regel tonen zonder de invoerregel kapot te maken"""
		if ptk is not None:
			print(line)	# patch_stdout zet het boven de prompt
			return
		with lock:
			if readline is not None:
				buf = readline.get_line_buffer()
				sys.stdout.write("\r\x1b[K" + line + "\n" + prompt + buf)
			else:
				sys.stdout.write(line + "\n")
			sys.stdout.flush()

	def on_connect(c, userdata, flags, rc, *rest):
		rc = getattr(rc, "value", rc)
		if rc != 0:
			show(f"# mqtt: verbinden geweigerd ({rc})")
			return
		c.subscribe([(t_out, 0), (t_avail, 0)])
		connected.set()

	def on_message(c, userdata, msg):
		text = msg.payload.decode("utf-8", "replace").rstrip("\r\n")
		if msg.topic == t_avail:
			show(f"# {a.node} is {text}")
		else:
			for line in text.split("\n"):
				show(line)

	def on_disconnect(c, userdata, *rest):
		connected.clear()
		if not stopping.is_set():
			show("# mqtt: verbinding weg, opnieuw proberen…")

	if hasattr(mqtt, "CallbackAPIVersion"):	# paho-mqtt 2.x
		c = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2)
	else:
		c = mqtt.Client()
	if a.user:
		c.username_pw_set(a.user, a.password or None)
	c.on_connect = on_connect
	c.on_message = on_message
	c.on_disconnect = on_disconnect
	try:
		c.connect(a.host, a.port, keepalive=30)
	except OSError as e:
		sys.exit(f"mqtt: kan {a.host}:{a.port} niet bereiken: {e}")
	c.loop_start()
	if not connected.wait(5):
		c.loop_stop()
		sys.exit(f"mqtt: geen verbinding met {a.host}:{a.port}")

	if not interactive:
		time.sleep(0.3)		# eerst de abonnementen
		for cmd in a.cmd:
			show("> " + cmd)
			c.publish(t_in, cmd)
		time.sleep(a.wait)
		stopping.set()
		c.disconnect()
		c.loop_stop()
		return

	hist = os.path.expanduser("~/.faradfahrrad_history")
	if ptk is not None:
		from prompt_toolkit.key_binding import KeyBindings
		kb = KeyBindings()

		@kb.add("c-c")
		def _(event):
			# Ctrl-C: regel leegmaken; op een lege regel stoppen
			b = event.app.current_buffer
			if b.text:
				b.reset()
			else:
				event.app.exit(exception=EOFError)

		session = ptk.PromptSession(history=FileHistory(hist + "_ptk"),
				key_bindings=kb, enable_suspend=True)
	elif readline is not None:
		try:
			readline.read_history_file(hist)
		except OSError:
			pass

	def read_line():
		if ptk is None:
			return input(prompt)
		return session.prompt(prompt)

	def run():
		if tty:
			show(f"# verbonden met {a.host}:{a.port}, node {a.node}; "
					"'?' toont de commando's; stoppen met quit, "
					"Ctrl-D of Ctrl-C op een lege regel")
			if ptk is None:
				show("# tip: pip install prompt_toolkit, dan verstoort "
						"binnenkomende uitvoer de invoerregel niet")
		while True:
			try:
				line = read_line().strip()
			except EOFError:
				if not tty:
					time.sleep(a.wait)	# uitvoer afwachten
				break
			if not line:
				continue
			if tty and line in ("quit", "exit", "q"):
				break
			if not connected.is_set():
				show("# niet verbonden, commando niet verstuurd")
				continue
			if not tty:
				show("> " + line)	# zichtbaar in een log
			c.publish(t_in, line)

	try:
		if ptk is not None:
			with patch_stdout():
				run()
		else:
			run()
	except KeyboardInterrupt:
		pass
	finally:
		if tty:
			print()
		if readline is not None:
			try:
				readline.write_history_file(hist)
			except OSError:
				pass
		stopping.set()
		c.disconnect()
		c.loop_stop()


if __name__ == "__main__":
	main()
