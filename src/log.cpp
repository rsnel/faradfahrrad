// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Rik Snel
#include <Arduino.h>
#include <stdarg.h>
#include "log.h"

static void put(const char *buf, int len)
{
	if (len <= 0) return;
	/* past de regel niet in de zendbuffer: weggooien, niet wachten */
	if (Serial.availableForWrite() < len) return;
	Serial.write((const uint8_t *)buf, len);
}

void logf(const char *fmt, ...)
{
	char buf[256];
	va_list ap;
	int len;

	va_start(ap, fmt);
	len = vsnprintf(buf, sizeof(buf), fmt, ap);
	va_end(ap);
	if (len >= (int)sizeof(buf)) len = sizeof(buf) - 1;
	put(buf, len);
}

void logln(const char *s)
{
	logf("%s\n", s);
}
