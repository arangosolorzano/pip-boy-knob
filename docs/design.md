# Design and roadmap

## Goal

A Pip-Boy style companion that works on the desk next to a PC and in a pocket next to an Android phone.

## Hardware limits that shaped the design

- 8 MB of PSRAM is plenty, but internal RAM is scarce. Wi-Fi, Bluetooth and the display buffers leave about 47 KB free.
- The ESP32-S3 has Bluetooth LE only. Bluetooth headphones need Bluetooth Classic, which the firmware does not offer. A separate test did it in software; see the [handover](../HANDOVER.md).
- There is no GPS. Sound comes out of the built-in speaker, or of the headphone jack when something is plugged in.

## Architecture

| Folder | Contents |
|---|---|
| `firmware/lib/core` | Pure logic with no hardware dependencies. Unit tested on the PC. |
| `firmware/src/hal` | Drivers: display, touch, knob, haptics, storage, power, LEDs, audio, USB |
| `firmware/src/net` | Wi-Fi and time |
| `firmware/src/phone` | Bluetooth link with the phone |
| `firmware/src/ui` | LVGL interface: shell, one view per tab, theme, fonts |
| `firmware/test` | Unity tests, one folder per topic |
| `firmware/tools` | Setup wizard, remote control, screenshots, icon generator |

LVGL runs in one task on core 1 and is the only code that touches the interface. The Wi-Fi and audio tasks run on core 0. Other tasks leave their data in a protected copy, and the interface picks it up.

CRT scanlines are applied while sending each block to the panel, so they need no extra layer.

## Interaction

| Input | Action |
|---|---|
| Turn the knob | Move the selection, change the subtab or adjust a value |
| Tap the top arc | Switch the knob between list and subtab |
| Swipe left or right | Change tab |
| Swipe up from the bottom | Settings panel |
| Long press | Back |

## Phone link

It uses the Chronos app and the ChronosESP32 library.

- The library accepts any device, so a guard sits in front of it. Nothing from the phone is accepted until it has paired with the 6-digit code on the knob's screen.
- Working: notifications, calls, music, volume, Google Maps directions, weather, time.
- Not available: step count, and the list of pending reminders. Reminders only arrive when they go off.
- An own Android app should replace it. It would also provide phone GPS, voice input and internet access through the phone.

## AI by voice

Proposed, not started. The user talks to the knob and hears the answer; the text also shows on the screen.

- The knob records and plays. A program on the PC transcribes, asks the AI and turns the answer into speech, because an encrypted connection needs more internal memory than the knob has free.
- Signing in with an account happens in the provider's own tool on the PC, never on the knob. Anthropic lets a user sign in to the unmodified Claude Code with their subscription, but [does not let](https://code.claude.com/docs/en/legal-and-compliance) other programs offer that login or handle its credentials. The equivalent for ChatGPT and Gemini is still to be checked.
- Alternative without a subscription tool: any OpenAI-compatible server, such as llama.cpp or Ollama, through `POST /v1/chat/completions`.
- Failures must show on the screen and leave the interface fluid.

## Roadmap

| Stage | Status |
|---|---|
| Display, touch, knob, SD card, battery, lights, sound | Done |
| Shell, themes, languages | Done |
| Wi-Fi and clock | Done, with network list and on-screen keyboard |
| Factory reset from SETTINGS | Done |
| Phone link through Chronos | Working |
| HEALTH, WEATHER, ALERTS | Done; steps pending |
| PC mode over USB | Done |
| PC mode over Bluetooth | Done |
| AI by voice | Proposed |
| PC statistics screen | Working: load, memory, GPU temperature, network. CPU temperature and graphs planned |
| Internet radio | Working: MP3 over plain HTTP, three stations in `lib/core/stations.h` |
| Music from the SD card | Planned |
| Own Android app | Planned |
| Bluetooth headphones | Set aside: works in a separate test, not reliably |
