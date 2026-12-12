// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Rik Snel
#include <Arduino.h>
#include <stdarg.h>
#include "log.h"

/* ringbuffer voor MQTT; vol = oudste tekst eruit */
#define RING	4096
static char ring[RING];
static size_t head, tail;		/* schrijven bij head, lezen bij tail */

static void ring_put(const char *s, int len)
{
	int i;

	for (i = 0; i < len; i++) {
		ring[head] = s[i];
		head = (head + 1)%RING;
		if (head == tail) tail = (tail + 1)%RING;	/* overloop */
	}
}

bool log_next_line(char *buf, size_t n)
{
	size_t i, k = 0;

	for (i = tail; i != head; i = (i + 1)%RING)
		if (ring[i] == '\n') break;
	if (i == head) return false;	/* nog geen hele regel */
	while (tail != i) {
		if (k + 1 < n) buf[k++] = ring[tail];
		tail = (tail + 1)%RING;
	}
	tail = (tail + 1)%RING;		/* de \n */
	buf[k] = 0;
	return true;
}

static void put(const char *buf, int len)
{
	if (len <= 0) return;
	ring_put(buf, len);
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
