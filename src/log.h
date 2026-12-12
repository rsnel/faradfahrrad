// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Rik Snel
#pragma once
#include <stddef.h>

/* Console-uitvoer die nooit blokkeert.  Hangt de USB aan een pc zonder
 * open terminal, dan loopt de zendbuffer van de USB-CDC vol en wachten
 * gewone Serial.print's (ook met setTxTimeoutMs(0) nog) op ruimte; het
 * bord start dan niet.  logf()/logln() schrijven alleen als de hele
 * regel in de buffer past en laten hem anders vallen.
 *
 * Alles gaat daarnaast in een ringbuffer voor MQTT (faradfahrrad/console/
 * out); ha_loop() haalt er hele regels uit met log_next_line().  Zo komt
 * ook de opstartlog van vóór de wifi nog aan. */
void logf(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
void logln(const char *s);

/* volgende hele regel (zonder \n) in buf, of false als er geen is */
bool log_next_line(char *buf, size_t n);
