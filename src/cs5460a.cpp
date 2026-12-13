/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Rik Snel */
#include "log.h"
#include "cs5460a.h"
#include "config.h"

/* commando's */
#define CMD_SYNC0	0xFE
#define CMD_SYNC1	0xFF
#define CMD_START_CONT	0xE8
#define CMD_POWER_UP	0xA0	/* staat hij aan, dan stopt hij de metingen */
/* kalibratie: 110 CAL4..CAL0; CAL4/CAL3 = spanning/stroom, CAL2 = AC,
 * CAL1 = versterking, CAL0 = offset (zoals de CS5461A-tabel; de eerdere
 * 0xCA was een DC-versterkingskalibratie van de stroom) */
#define CMD_CAL		0xC0
#define CAL_V		0x10
#define CAL_I		0x08
#define CAL_OFFSET	0x01
#define CMD_READ	0x00
#define CMD_WRITE	0x40

/* registers */
#define REG_CONFIG	0x00
#define REG_IDCOFF	0x01	/* DC-offset stroom, 2-complement, -1..1 */
#define REG_VDCOFF	0x03	/* DC-offset spanning, 2-complement, -1..1 */
#define REG_CYCLE_COUNT	0x05
#define REG_E		0x0A
#define REG_IRMS	0x0B
#define REG_VRMS	0x0C
#define REG_STATUS	0x0F

/* config-bits */
#define CFG_K1		(1UL << 0)	/* klokdeler 1 bij 4.096 MHz kristal */
#define CFG_IHPF	(1UL << 5)	/* niet gezet: DC meten */
#define CFG_VHPF	(1UL << 6)	/* niet gezet: DC meten */
#define CFG_RESET	(1UL << 7)
#define CFG_GI_50X	(1UL << 16)

/* status-bits */
#define ST_DRDY		(1UL << 23)	/* meetcyclus klaar */
#define ST_CRDY		(1UL << 20)	/* conversie klaar */
#define ST_IOR		(1UL << 17)	/* stroomkanaal buiten bereik */
#define ST_VOR		(1UL << 16)	/* spanningskanaal buiten bereik */
#define ST_IOD		(1UL << 3)	/* modulator stroomkanaal oscilleert */
#define ST_VOD		(1UL << 4)	/* modulator spanningskanaal oscilleert */
#define ST_LSD		(1UL << 2)	/* lage voeding (PFMON-pin) */
#define ST_IC		(1UL << 0)	/* 0 = ongeldig commando ontvangen */

/* zonder meetcyclus na deze tijd: chip opnieuw initialiseren; een cyclus
 * duurt CS5460_CYCLE_COUNT/4000 s */
#define CYCLE_TIMEOUT_MS	(3000UL + CS5460_CYCLE_COUNT/4UL)

static const SPISettings cs_spi(1000000, MSBFIRST, SPI_MODE0);

CS5460A::CS5460A(SPIClass &spi, int cs, float vgain, float igain, bool gain50)
	: ok(false), valid(false), vrms(NAN), irms(NAN), power(NAN),
	  current(NAN), status(0), cycles(0), restarts(0), spi(spi), cs(cs),
	  gain50(gain50)
{
	set_gain(vgain, igain);
}

/* schaal: spanning resp. stroom op de ingang per volt resp. ampère */
void CS5460A::set_gain(float vg, float ig)
{
	float ifs = gain50 ? 0.10f : 0.25f;	/* zoals de ESPHome-component */
	float vfs = 0.25f;

	vgain = vg;
	igain = ig;
	vmul = vfs/(vgain*16777216.f);
	imul = ifs/(fabsf(igain)*16777216.f);
	pmul = ifs*vfs*4096.f/(igain*vgain*CS5460_CYCLE_COUNT*8388608.f);
}

int32_t CS5460A::sext24(uint32_t v)
{
	return (v & 0x800000) ? (int32_t)(v | 0xFF000000) : (int32_t)v;
}

void CS5460A::cmd(uint8_t c)
{
	spi.beginTransaction(cs_spi);
	digitalWrite(cs, LOW);
	spi.transfer(c);
	digitalWrite(cs, HIGH);
	spi.endTransaction();
}

uint32_t CS5460A::read(uint8_t reg)
{
	uint32_t v;

	spi.beginTransaction(cs_spi);
	digitalWrite(cs, LOW);
	spi.transfer(CMD_READ | (reg << 1));
	v = (uint32_t)spi.transfer(CMD_SYNC0) << 16;
	v |= (uint32_t)spi.transfer(CMD_SYNC0) << 8;
	v |= spi.transfer(CMD_SYNC0);
	digitalWrite(cs, HIGH);
	spi.endTransaction();
	return v;
}

void CS5460A::write(uint8_t reg, uint32_t val)
{
	spi.beginTransaction(cs_spi);
	digitalWrite(cs, LOW);
	spi.transfer(CMD_WRITE | (reg << 1));
	spi.transfer(val >> 16);
	spi.transfer(val >> 8);
	spi.transfer(val);
	digitalWrite(cs, HIGH);
	spi.endTransaction();
}

bool CS5460A::begin()
{
	int i;
	uint32_t v = 0;

	pinMode(cs, OUTPUT);
	digitalWrite(cs, HIGH);

	/* seriële poort hersynchroniseren */
	spi.beginTransaction(cs_spi);
	digitalWrite(cs, LOW);
	spi.transfer(CMD_SYNC1);
	spi.transfer(CMD_SYNC1);
	spi.transfer(CMD_SYNC1);
	spi.transfer(CMD_SYNC0);
	digitalWrite(cs, HIGH);
	spi.endTransaction();

	/* software reset; daarna moet config 0x000001 zijn */
	write(REG_CONFIG, CFG_RESET);
	delay(10);
	for (i = 0; i < 50; i++) {
		v = read(REG_CONFIG);
		if ((v & 0x81) == 0x000001) break;
		delay(2);
	}
	if (i == 50) {
		logf("cs5460a cs=%d: geen antwoord (config=%06lx)\n",
				cs, (unsigned long)v);
		ok = false;
		return false;
	}

	write(REG_CONFIG, CFG_K1 | (gain50 ? CFG_GI_50X : 0));
	write(REG_CYCLE_COUNT, CS5460_CYCLE_COUNT);
	write(REG_STATUS, 0xFFFFFF);	/* alle vlaggen wissen */
	write(REG_IDCOFF, ioff & 0xFFFFFF);
	if (isnan(vforce)) write(REG_VDCOFF, voff & 0xFFFFFF);
	else {
		int32_t off = (int32_t)(vforce*8388608.f);

		if (off > 0x7FFFFF) off = 0x7FFFFF;
		if (off < -0x800000) off = -0x800000;
		write(REG_VDCOFF, (uint32_t)off & 0xFFFFFF);
		logf("cs5460a cs=%d: spanning geforceerd op %.3f FS "
				"(VDCoff schrijven %06lx, terug %06lx)\n", cs, vforce,
				(unsigned long)((uint32_t)off & 0xFFFFFF),
				(unsigned long)read(REG_VDCOFF));
	}
	cmd(CMD_POWER_UP);
	cmd(CMD_START_CONT);

	logf("cs5460a cs=%d: ok, versie %lu\n", cs,
			(unsigned long)((read(REG_STATUS) >> 6) & 7));
	t_cycle = millis();
	ok = true;
	return true;
}

bool CS5460A::poll()
{
	if (!ok) return false;

	status = read(REG_STATUS);
	if (!(status & ST_DRDY)) {
		/* Blijven de meetcycli uit, dan is de chip waarschijnlijk
		 * gereset (zwevende RESET-pin, voedingsdip) en staat hij stil:
		 * melden en opnieuw starten. */
		if (millis() - t_cycle > CYCLE_TIMEOUT_MS) {
			logf("cs5460a cs=%d: geen meetcyclus in %lu ms, "
					"opnieuw starten\n", cs,
					(unsigned long)(millis() - t_cycle));
			report();
			restarts++;
			valid = false;
			vrms = irms = power = current = NAN;
			begin();
			t_cycle = millis();
		}
		return false;
	}
	t_cycle = millis();

	irms = read(REG_IRMS)*imul;
	vrms = read(REG_VRMS)*vmul;
	power = sext24(read(REG_E))*pmul;
	current = power < 0 ? -irms : irms;
	valid = true;
	cycles++;

	write(REG_STATUS, status);	/* gezette vlaggen wissen (write-1-to-clear) */
	return true;
}

void CS5460A::report()
{
	uint32_t c = read(REG_CONFIG), n = read(REG_CYCLE_COUNT);
	uint32_t s = read(REG_STATUS);

	/* config moet K1 (+ GI) zijn en de cyclus CS5460_CYCLE_COUNT; staat
	 * er 000001 / 000fa0, dan is de chip gereset */
	logf("cs5460a cs=%d: status %06lx %s versie %lu, "
			"config %06lx, cyclus %lu, cycli %lu, herstarts %lu\n",
			cs, (unsigned long)s,
			flags(s),
			(unsigned long)((s >> 6) & 7), (unsigned long)c,
			(unsigned long)n, (unsigned long)cycles,
			(unsigned long)restarts);
}

/* statusbits als tekst tussen haken, bijv. "[DRDY CRDY]" */
const char *CS5460A::flags(uint32_t s)
{
	static char buf[112];
	int n;

	n = snprintf(buf, sizeof(buf), "[%s%s%s%s%s%s%s%s",
			s & ST_DRDY ? "DRDY " : "", s & ST_CRDY ? "CRDY " : "",
			s & ST_IOR ? "I-buiten-bereik " : "",
			s & ST_VOR ? "V-buiten-bereik " : "",
			s & ST_IOD ? "I-oscilleert " : "",
			s & ST_VOD ? "V-oscilleert " : "",
			s & ST_LSD ? "LSD(lage voeding) " : "",
			s & ST_IC ? "" : "IC(ongeldig commando) ");
	if (n > 1 && n < (int)sizeof(buf) && buf[n - 1] == ' ') n--;
	snprintf(buf + n, sizeof(buf) - n, "]");
	return buf;
}

/* DC-offsetkalibratie volgens de datasheet: metingen stoppen, het
 * offsetregister op 0, het kalibratiecommando, wachten op DRDY (één
 * meetcyclus), het resultaat uitlezen en weer starten. */
bool CS5460A::calibrate_offset(bool v, bool i)
{
	uint32_t t0;

	if (!ok || (!v && !i)) return false;
	if (v && !isnan(vforce)) {
		logf("cs5460a cs=%d: spanning is geforceerd (AH_TEST), niet "
				"kalibreren\n", cs);
		return false;
	}

	/* eerst een schone chip (software-reset, opgeslagen offsets terug):
	 * zet ook een door een fout commando veranderd versterkingsregister
	 * weer op 1 */
	if (!begin()) return false;
	cmd(CMD_POWER_UP);		/* stoppen */
	delay(10);
	if (v) write(REG_VDCOFF, 0);
	if (i) write(REG_IDCOFF, 0);
	write(REG_STATUS, 0xFFFFFF);
	cmd(CMD_CAL | (v ? CAL_V : 0) | (i ? CAL_I : 0) | CAL_OFFSET);

	t0 = millis();
	while (!(read(REG_STATUS) & ST_DRDY)) {
		if (millis() - t0 > CYCLE_TIMEOUT_MS) {
			logf("cs5460a cs=%d: kalibratie niet klaar binnen %lu ms\n",
					cs, (unsigned long)CYCLE_TIMEOUT_MS);
			cmd(CMD_START_CONT);
			t_cycle = millis();
			return false;
		}
		delay(20);
	}
	if (v) voff = read(REG_VDCOFF);
	if (i) ioff = read(REG_IDCOFF);
	if (v) logf("cs5460a cs=%d: offset spanning %.5f FS (%06lx)\n", cs,
			off_frac(voff), (unsigned long)voff);
	if (i) logf("cs5460a cs=%d: offset stroom %.5f FS (%06lx)\n", cs,
			off_frac(ioff), (unsigned long)ioff);

	write(REG_STATUS, 0xFFFFFF);
	cmd(CMD_START_CONT);
	t_cycle = millis();
	valid = false;			/* oude waarden niet meer gebruiken */
	return true;
}
