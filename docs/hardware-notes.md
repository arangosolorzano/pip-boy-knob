# Hardware notes measured on the board

Unit: Waveshare ESP32-S3-Knob-Touch-LCD-1.8, the same board as the Guition JC3636K518C. This is a newer revision than the V1/V2 schematics. With the schematic pins the screen stays black, so the pinout was recovered by disassembling the factory firmware. It lives in [pins.h](../firmware/lib/core/pins.h).

## Pinout (ESP32-S3)

| Function | GPIO | Details |
|---|---|---|
| ST77916 LCD, QSPI, 360×360 | SCK 11, CS 12, D0–D3 13–16, RST 17 | 80 MHz |
| Backlight | 21 | PWM 25 kHz, active high |
| CST816 touch, I2C 0x15 | SDA 9, SCL 10, INT 7, RST 8 | 400 kHz |
| DRV2605 haptics, I2C 0x5A | same bus as touch | |
| Knob | 1 clockwise, 2 counterclockwise | two switches, active low |
| microSD, 4-bit SDMMC | CLK 39, CMD 38, D0 40, D1 41, D2 48, D3 47 | 20 MHz |
| PCM5100A DAC, I2S | BCK 3, WS 45, DOUT 42 | no MCLK |
| Speaker amplifier NS4150B, enable | 46 | high turns it on; the speaker is fitted and sounds clear |
| PDM microphone | CLK 5, DATA 4 | |
| Battery ADC | 6 | 1:2 divider |
| WS2812 strip | 0 | 13 LEDs in the schematic |

GPIO 0, 3, 45 and 46 are strapping pins. Do not force their level during reset.

## Which board this is

The pinout matches the Guition **JC3636K718** schematic (October 2025), not the JC3636K518C that the seller's documentation describes. The K718 has **one chip**, the ESP32-S3. The older boards add a classic ESP32 for Bluetooth Classic, reached by flipping the USB-C connector. Here both sides of the connector go to the S3, checked by flipping the plug twice.

The ESP32-S3 only has Bluetooth LE, so sound to Bluetooth headphones needs Bluetooth Classic done in software. A separate test managed it, not reliably; see the [handover](../HANDOVER.md).

A copy of the schematic is in [Sandjab/Waveshare-ESP32](https://github.com/Sandjab/Waveshare-ESP32/tree/master/devices/guition_knob/docs/schematics). The identification comes from the pins and the USB test; the case has not been opened.

## Knob

It is **not a quadrature encoder**. It is two switches:

| Signal | GPIO | At rest | When turning |
|---|---|---|---|
| `ENC_A` | 1 | high (pull-up) | one low pulse per **clockwise** click |
| `ENC_B` | 2 | high (pull-up) | one low pulse per **counterclockwise** click |

The pulse counter peripheral does not help here. In quadrature mode each pulse adds +1 and then −1, and its glitch filter reaches about 12.8 µs while the mechanical bounce lasts milliseconds.

- 29–30 clicks per turn, one pulse per click. A slow turn and a fast turn give the same count.
- There is no push button: selecting means tapping the screen.
- The firmware samples both pins every 1 ms. A level change counts after 3 equal readings, and the click counts on release.

## Vibration

DRV2605 with an ERM motor, library 1. Effect 24 ("Sharp Tick 1") is preloaded, so each click only writes GO.

## SD card

4-bit SDMMC at 20 MHz mounts reliably. The supplied card is an SDSC of 512 MB and comes almost full.

## Battery

- Cell: 800 mAh, 3.7 V nominal, 4.2 V full.
- On battery only: 4.14 V, shown as 94 %. Not checked against a multimeter.
- With USB connected the reading was 4418–4444 mV, above a full cell, so the percentage is only valid without USB. Later readings with USB were also as low as 4.06 V.

## Sound and lights

- Headphone output through I2S1 to the 3.5 mm jack: clear.
- The jack plays with GPIO 46 at either level, because that pin only enables the speaker amplifier. The firmware raises it only while something plays.
- The PDM microphone at 16 kHz records intelligible voice. It has a DC offset of about 1700 that must be removed.
- The WS2812 strip shows green and amber correctly.

## Not measured yet

- Battery reading with USB and no battery.
- Boot without an SD card.
- The exact number of LEDs.
