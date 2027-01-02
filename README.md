<div align="center">

# Pip-Boy Knob

**A retro-futuristic companion for your desk and pocket, running on a 1.8" round touch screen with a rotary knob.**

![ESP32-S3](https://img.shields.io/badge/ESP32--S3-240%20MHz-ff9f1c?style=flat-square&labelColor=1f1002)
![LVGL](https://img.shields.io/badge/LVGL-9.6-ff9f1c?style=flat-square&labelColor=1f1002)
![Arduino](https://img.shields.io/badge/Arduino--ESP32-3.3-ff9f1c?style=flat-square&labelColor=1f1002)
![PlatformIO](https://img.shields.io/badge/PlatformIO-pioarduino-ff9f1c?style=flat-square&labelColor=1f1002)

<img src="docs/images/hero.png" alt="Three knob screens: weather clock, health counters and system status" width="860">

</div>

Custom firmware for the [Waveshare ESP32-S3-Knob-Touch-LCD-1.8](https://www.waveshare.com/wiki/ESP32-S3-Knob-Touch-LCD-1.8). It shows notifications, music and directions from an Android phone over Bluetooth, and gets the weather, internet radio and a voice AI by itself over Wi-Fi, all on a CRT-style screen. Every click of the knob gives a short vibration.

> **Status:** work in progress, tested on a single board. See [what works](#features) and the [roadmap](docs/design.md#roadmap).

## Screens

All images are real screenshots taken from the device over USB.

<img src="docs/images/screens.png" alt="Grid of knob screens" width="860">

## Features

| Tab | What it does |
|---|---|
| **STAT** | Status of every part of the board, with microphone and sound tests; load, memory, temperature and network of your PC |
| **HEALTH** | Water, coffee and beer counters, and your steps from the phone or from [Google Health](docs/steps.md), with a chart of the last 7 days; distance, energy, heart rate and sleep from the phone |
| **WEATHER** | Large clock, today's weather and forecast, over Wi-Fi from [Open-Meteo](https://open-meteo.com/) |
| **ALERTS** | History of phone notifications, including reminders when they go off |
| **MAP** | Turn-by-turn directions from Google Maps on the phone |
| **RADIO** | Phone music with title, media keys and volume; and up to eight internet stations over Wi-Fi, three of them already there, through the speaker or the headphone output |
| **AI** | Ask Gemini out loud, over Wi-Fi and without a PC. It answers with a voice and with [text you can scroll](#talking-with-the-ai) |

It also has:

- Green and amber themes, with adjustable brightness, scanlines and occasional old TV noise.
- An RGB side strip that follows the theme: solid, pulse or sweep.
- English and Spanish interface, English by default.
- PC mode over USB or Bluetooth: the knob becomes a volume and media remote for the computer. Over Bluetooth the phone stays connected too.
- Bluetooth pairing protected by a 6-digit code shown on the knob.
- Updates over Wi-Fi, started from the app and accepted only with our signature. No version has been published yet.
- Wi-Fi setup on the knob (STAT › SYSTEM › WI-FI: network list and on-screen keyboard), over the USB cable or from the SD card, and automatic time.

**Not working yet:** MAP needs the phone, because the board has no GPS.

### On the phone

**Knob Manager**, our Android app, shows and changes the knob from the phone:

<img src="docs/images/app.png" alt="The six pages of Knob Manager with example data" width="860">

- Battery, memory, signal and the other figures of the knob; brightness, theme, lights and language.
- Water, coffee and beer, counted on either side.
- Notifications with a switch per app, and hours without them.
- The radio stations, the AI chats, the Wi-Fi network and the AI key.
- The phone rings from the knob, and the knob beeps from the phone.

It is in an internal test on Google Play, so for now [you have to build it](docs/android-app.md).

## Controls

| Gesture | Action |
|---|---|
| Turn the knob | Move the selection or change a value |
| Swipe left or right | Change tab |
| Tap the top arc | Switch the knob between list and subtab; in AI, ask a question or stop it |
| Swipe up from the bottom edge | Settings |
| Long press | Back |

### Talking with the AI

<img src="docs/images/ai.png" alt="AI tab with a question in Spanish and its answer" width="328">

First [set it up](#build) with your own key (step 6).

| Tap | What happens |
|---|---|
| The top arc | Asks a question: speak when it says LISTENING. While it listens or speaks, stops it |
| The question or the answer | The knob scrolls that text |
| Either side | The knob changes the volume |

- **One question per tap.** The microphone is off the rest of the time.
- **It remembers the conversation** for 5 minutes, while you stay in the tab.
- **"No free use left for now"** means Google's free limit was reached. Wait a minute and try again.

## Hardware

- ESP32-S3R8: two cores at 240 MHz, 8 MB PSRAM, 16 MB flash, Wi-Fi and Bluetooth LE
- 360×360 round LCD (ST77916) with capacitive touch (CST816)
- Rotary knob, vibration motor (DRV2605), microphone, speaker, 3.5 mm headphone output
- microSD slot, LiPo battery connector, RGB LED strip

> [!IMPORTANT]
> The board used here does not match the published V1/V2 schematics. Its pinout was recovered from the factory firmware. Yours may be a different revision, so check the [hardware notes](docs/hardware-notes.md) first.

## Build

You need [PlatformIO](https://platformio.org/install) and a USB-C data cable. If no port appears, try another data cable or USB port. Some knobs sold under the same name carry a second chip on one side of the connector; on those, flip the cable.

**1. Back up the factory firmware.** Do this first: it is the only way back.

```sh
esptool --port COM8 read-flash 0 0x1000000 factory-backup.bin
```

**2. Build and upload.** Replace `COM8` with your port.

```sh
cd firmware
pio run -e knob -t upload --upload-port COM8
```

On Windows, upload from PowerShell and set `$env:PYTHONIOENCODING="utf-8"` first.

**3. Set up Wi-Fi and time** over the same cable. The wizard asks for the password without showing it, and needs an SD card in the knob. It uses the `pyserial` package.

```sh
python tools/setup_knob.py
```

You can also copy the files in [docs/templates](docs/templates) to `/pipboy/config/` on the SD card and fill them in. Only 2.4 GHz networks work.

**4. Connect the phone.** [Build and install Knob Manager](docs/android-app.md#build-and-install), open it and type the code shown on the knob. Without building anything, the [Chronos](https://chronos.ke/) app also brings notifications, music and directions: look for `PIPBOY-KNOB` in it.

**5. Show your PC's figures (optional).** On Windows with Python 3, open `pc/Pip-Boy PC.bat` and look at STAT › COMPUTER on the knob. There is nothing to install. To have it always, without a window, open `pc/Start with Windows.bat` once; `Do not start with Windows.bat` undoes it. Both must be on the same local network; the program finds the knob by itself and stops when you close its window. GPU figures need an NVIDIA card, and the CPU temperature is not available yet.

**6. Set up the AI (optional).** Get a free [Gemini key](https://aistudio.google.com/apikey). On the knob open AI, tap SET UP and scan the QR with a phone on the same Wi-Fi, or open the address on a computer. Later, change the key from STAT › SYSTEM › AI. See [Privacy](#privacy) for what happens with the key and with what you say.

**7. Show your steps without the app (optional).** Knob Manager brings them from Health Connect, with nothing to set up. Without it, the knob can ask Google Health for them over Wi-Fi, without the phone nearby. For that you need a Google account and a free Google Cloud project of your own, which takes a while: follow [the guide](docs/steps.md).

### Tests

The logic that does not depend on hardware is tested on the PC. This needs a C++ compiler such as GCC.

```sh
cd firmware
pio test -e native
python -m unittest discover ../pc
```

Use different build folders for tests and firmware (`PLATFORMIO_BUILD_DIR`) to avoid full rebuilds.

## Privacy

- Phone data is only accepted after pairing with the code.
- The PC's figures are sent unencrypted, and only inside the local network.
- What you ask the AI, as sound, goes to Google over an encrypted connection. With a free key, Google may use it to improve its products. The knob keeps the last chats in memory until the app has them or it is switched off; the app keeps them only on the phone, and can delete them or not keep them.
- The knob can only read your Google Health activity, not change it. It asks for the daily steps and nothing else. They stay on the knob, and SETTINGS › RESET does not erase them, like the other HEALTH counters.
- The Google permission for the steps is kept in the knob **unencrypted**. RESET erases it from the knob; you can also withdraw it in [your Google account](https://myaccount.google.com/connections).
- The AI key is kept in the knob **unencrypted**, like the Wi-Fi passwords. SETTINGS › RESET erases both.
- The figures and notices of the app go only to the knob. For the forecast, the place goes to Open-Meteo rounded to about 1 km.
- To look for an update, the knob asks GitHub for the latest release, only when you tap the button.
- Notification texts never go to the serial log. The history lives in memory and is lost on power-off.
- A PC paired for the media remote can only receive volume and media keys. It cannot type, and it cannot take the place of the phone.
- **The USB cable is trusted.** Any program on the computer it is plugged into can take screenshots of the knob and change its settings. Plug it only into computers you trust.
- The page that takes the AI key (AI › SET UP) is not encrypted: use it on your own Wi-Fi, or send the key from the app, which is.
- Before giving the knob away, use SETTINGS › RESET.
- After the setup wizard, Wi-Fi passwords are removed from the SD card and kept in the knob's internal memory, **unencrypted**. Anyone with physical access to the board could read them.

## Project layout

```
firmware/lib/core   logic without hardware, unit tested
firmware/src/hal    drivers for the board
firmware/src/net    Wi-Fi, time, weather, radio, AI and steps
firmware/src/phone  Bluetooth link with the phone
firmware/src/ui     interface, themes and fonts
firmware/tools      setup wizard, remote control, screenshots
android             Android app, Knob Manager
pc                  Windows programs: the PC's figures, and the sign-in for the steps
docs                design, hardware notes, configuration templates
```

[HANDOVER.md](HANDOVER.md) has the current state and the next steps.

## Credits and legal

- [LVGL](https://lvgl.io/), [ESP32_Display_Panel](https://github.com/esp-arduino-libs/ESP32_Display_Panel), [ChronosESP32](https://github.com/fbiego/chronos-esp32), [NimBLE-Arduino](https://github.com/h2zero/NimBLE-Arduino) and [microMP3](https://github.com/esphome-libs/micro-mp3).
- Radio stations: [Megaton Cafe Radio](http://www.megatoncaferadio.com/), [Radio Swiss Jazz](https://www.radioswissjazz.ch/) and [SomaFM Deep Space One](https://somafm.com/deepspaceone/). They belong to their owners; SomaFM lives on listener donations.
- Roboto Mono and Roboto Condensed under the SIL Open Font License 1.1, included in [firmware/src/ui/fonts](firmware/src/ui/fonts).
- The screen's initialisation sequence comes from the manufacturer's demo.

This is a non-commercial fan project, not affiliated with or endorsed by Bethesda Softworks or ZeniMax Media. Pip-Boy, Vault-Tec and Fallout are their trademarks. It contains no artwork, sounds or other assets from the games.
