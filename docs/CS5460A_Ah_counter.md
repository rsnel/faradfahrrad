# CS5460A as an Ah counter for a battery tap

Plan for a small coulomb counter in a tap from the LiFePO4 battery bank (16s,
10 batteries in parallel, three Sunny Island 6.0 inverters). The Sunny Islands
measure their own Ah and the SoC estimator uses those values. Anything taken
from the bank outside the inverters is invisible to them, so the tap needs its
own Ah counter, which feeds the estimator as an extra term.

Only Ah is needed, not energy.

## Principle: energy register with a fixed voltage

The CS5460A has no Ah counter of its own. It does have an energy register:
per computation cycle (N samples, 1 s with N = 4000), the average of v·i.

* The voltage channel gets a **fixed, stable voltage** instead of the
  battery voltage (preferably a digital one, see below).
* Then E = V_fixed · mean(i): the energy register is directly proportional to
  the **true average current, with sign**.
* Ah = K · Σ E·Δt, with K determined once by calibrating against a known
  current.

### Why not the RMS current register (Irms)?

With the high-pass filter off, Irms is |I| for clean DC. But Irms =
sqrt(mean(i²)) ≥ |mean(i)|. Any load with an inverter or switching converter
draws ripple (100 Hz or the switching frequency), so Irms overcounts. Irms
also loses the sign.

## The fixed voltage

Its exact value does not matter, because calibration absorbs it. Its
**stability** does: drift goes straight into the Ah count. Three options,
best first.

### 1. Preferred: a digital voltage via the DC offset register

* Short VIN+ to VIN− and tie both to GND, so the voltage channel sees 0 V.
  Do not leave the inputs open: they pick up noise.
* At boot, write a fixed value into the voltage channel's **DC offset
  register** (VDCoff, register 0x03, two's complement, −1..1 of full scale),
  for example 0.5. That register is meant to cancel the converter's own
  offset, so it is added to the voltage signal digitally.
* The chip then sees a perfectly constant voltage: E = constant · mean(i).
* No drift (it is a number in a register), no reference hardware, and the
  EOUT pulses are exactly proportional to the charge, so hardware counting
  with PCNT needs no correction.
* What remains is the real offset of the voltage channel at 0 V: µV against
  a forced 125 mV, negligible.

Points to watch:

* The **high-pass filter of the voltage channel must be off**, or it removes
  the constant.
* The registers are volatile: **rewrite VDCoff after every power-up or reset
  of the chip**, before the first computation cycle.
* **Never run the voltage DC offset calibration** afterwards: it overwrites
  VDCoff with the measured offset. The current channel's offset calibration
  (at zero current) is still needed and does not touch VDCoff.
* Keep the forced value well below full scale (about 0.5), so voltage gain ×
  offset does not saturate.
* **To be verified on the hardware** that the offset is applied before the RMS
  and energy computation (as the datasheet's purpose suggests). The
  Fa(hr)rad firmware has a test mode for this (`AH_TEST` in
  `include/config.h`):
  1. VIN shorted, offset written: Vrms equals the forced value and stays put.
  2. A known DC current through the shunt: E (and the EOUT pulse rate) is
     proportional to it and does not depend on anything at the voltage input.
  3. Reversed current: the sign of E and EDIR flip.

### 2. Fallback: the ESP32 board's 3V3, divided by the measured voltage

The 3V3 from the board's LDO sags with load (WiFi bursts) and drifts with
temperature: tens of mV, so up to about 0.6 % error as a fixed reference. But
the voltage channel measures it against the CS5460A's own reference, so per
cycle:

    I_avg = E / V_rms

Slow drift then drops out completely, and fast noise averages away (it is
unrelated to the tap current). Divider: 3.3 V · 62k / (1M + 62k) ≈ 0.19 V,
100 nF on VIN+; 1 % resistors suffice. With EOUT pulse counting: average
V_rms over the counting interval and use ΔAh = Δpulses · K / V_avg.

### 3. Analog fixed references

* **VREFOUT (2.5 V) of the chip itself, divided down:** ratiometric, so drift
  of the reference cancels in the voltage channel. The Fa(hr)rad breakout does
  not seem to bring VREFOUT out, so this needs a wire soldered to the chip pin.
* **A separate precision reference,** for example an LM4040-2.5 (0.1 %), with
  a divider.
* Not from VA+ (5 V) without dividing by the measurement: the supply drifts.

Level: about 0.15–0.2 V on VIN+ (full scale is ±250 mV). For example, from
2.5 V:

```
2.5 V ──[1 MΩ]──┬──── VIN+
                │
             [82 kΩ]  ‖ 100 nF
                │
GND ────────────┴──── VIN−       → 0.19 V, 2 µA load
```

Use 0.1 % low-TC resistors so the ratio does not drift.

## Current measurement

* Shunt in the tap's own line, **on the minus side (low-side)**. The
  CS5460A's GND is then the battery minus and nothing floats at 50–58 V.
* IIN− on the GND side of the shunt, IIN+ on the load side.
* Choose the shunt and gain for the maximum tap current:
  * gain 50: range ±50 mV, e.g. a 75 mV/50 A shunt (1.5 mΩ) gives about 33 A;
  * gain 10: range ±250 mV, for a smaller shunt or larger currents.
* Supply: a 51 V → 5 V DC-DC for the CS5460A (5 V analog, VA+) and the ESP32
  (3.3 V digital, VD+). The ESP's GND is then the battery minus; keep that in
  mind if a PC is also connected via USB or the CAN bus.

## Settings and calibration

* **High-pass filters off** on both channels (CONFIG), or the DC disappears.
* **DC offset calibration of the current channel at zero current** (built-in
  calibration command). This decides the long-term accuracy: 20 mA of residual
  offset is already 0.48 Ah per day.
* The voltage channel's offset only shifts K and is absorbed by calibration.
* **Gain calibration once** against a known current (a reference meter), to
  set K.
* Optional: treat very small currents as zero (a threshold) to suppress
  drift.
* Temperature drift remains a limitation, as with any shunt-based coulomb
  counter.

## Counting without losses: EOUT/EDIR to the ESP32 pulse counter

Reading the registers per cycle means a missed computation cycle (1 s) is
lost. Better is to count in hardware:

* The CS5460A outputs energy as pulses on **EOUT** ("EUT" on the breakout),
  with the direction on **EDIR** ("EIR"). The pulse rate is set in the
  PulseRateE register.
* EOUT goes to the ESP32's **PCNT** (pulse counter) input, and EDIR to its
  control input: PCNT then counts up or down depending on the direction.
* The count runs on during an OTA update, a busy WiFi stack or slow
  software. The firmware only reads the counter now and then and adds it to
  the total.
* Watch for overflow of the 16-bit PCNT: read often enough, or use the
  overflow interrupt.

## Towards the SoC estimator

* Publish a **running total in Ah** (and optionally the current) over MQTT,
  with a timestamp. Do not send increments.
* Store the total in NVS from time to time so it survives a reboot.
* The estimator (PHP/MariaDB) works with differences between messages. If the
  total drops, it treats that as a reset (reboot without NVS) and takes the
  new value as the difference. A lost message then loses nothing.
* The tap's Ah becomes a separate discharge term, next to the Ah reported by
  the Sunny Islands.
* For Home Assistant: an MQTT discovery sensor with state_class
  `total_increasing` (or `total` if current can also flow back).

## Firmware (to do)

A lean variant of the Fa(hr)rad firmware:

* one CS5460A on SPI, CONFIG with HPF off and the right current gain;
* VIN shorted, VDCoff written after every reset (method 1);
* PCNT on EOUT with EDIR as the direction, total in NVS;
* zero calibration via a button or an MQTT command, with the result stored in
  NVS;
* calibration constant K in NVS, settable via MQTT;
* MQTT: Ah total, average current per period, status; HA discovery.

## Still to decide

* Maximum tap current and the type of load: determines the shunt and gain.
* Whether the tap is upstream or downstream of the JK-BMS current sensor. In
  the second case the BMS sees the current, but its SoC is not usable.
* Whether method 1 (VDCoff) works as expected; test with `AH_TEST` in the
  Fa(hr)rad firmware. Otherwise method 2 (3V3 with division).
