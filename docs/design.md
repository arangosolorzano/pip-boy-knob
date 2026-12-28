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
| Tap the top arc | Switch the knob between list and subtab; in AI, start or stop talking |
| Swipe left or right | Change tab |
| Swipe up from the bottom | Settings panel |
| Long press | Back |

## Phone link

It uses the Chronos app and the ChronosESP32 library.

- The library accepts any device, so a guard sits in front of it. Nothing from the phone is accepted until it has paired with the 6-digit code on the knob's screen.
- Working: notifications, calls, music, volume, Google Maps directions, weather, time.
- Not available: step count (see [Steps](#steps)), and the list of pending reminders. Reminders only arrive when they go off.
- An own Android app should replace it. It would also provide phone GPS, voice input and internet access through the phone.

## Steps

The knob asks the [Google Health API](https://developers.google.com/health) by itself. Samsung Health and others reach it through Health Connect and the Google Health app.

- **Why this source:** Samsung Health has no web access that we found, Google Fit takes no new projects, and reading Health Connect directly needs an app on the phone. Our own Android app could do it later.
- **Sign-in:** Google does not allow its sign-in for devices without a keyboard with health data, so a PC does it once. The permission goes to the knob over USB, not Wi-Fi.
- **Each owner has their own Google Cloud project.** Sharing one would mean a security review by Google beyond 100 users.
- **Daily totals** come from `dailyRollUp`, already merged by Google. It has admitted that they [may differ from its app](https://support.google.com/googlehealth/thread/468336291/google-health-api-step-count-clarification-and-enhancement-inquiry?hl=en).

## AI by voice

Gemini works; the other providers are planned. The user talks to the knob and hears the answer, which also shows on the screen. **The knob talks to the AI by itself.** The PC or the phone is only used once, to sign in or enter a key.

- **Encrypted connections work** with the mbedTLS memory moved to PSRAM (`mbedtls_platform_set_calloc_free`). Measured on 2026-12-27 against Google, OpenAI, OpenRouter and Anthropic: 1.4 to 2 s to connect, 0.2 s for the next request on the same connection (Google), and 2.5 KB of internal memory while it is open. Not measured yet with the radio playing or while sending audio.
- **Away from home** the phone's hotspot is one more saved Wi-Fi network.
- **A conversation** is one WebSocket to [Gemini Live](https://ai.google.dev/gemini-api/docs/live-api) (`gemini-4-live`, which has no daily limit on the [free tier](https://ai.google.dev/gemini-api/docs/rate-limits), only one per minute; the newer `gemini-live-1` allows 20 requests a day): 16 kHz audio goes up, the service decides when the user has finished, and a 24 kHz voice comes back with the text of both sides. The microphone is off while the answer plays, so the knob does not hear itself. Each question needs a tap: after the answer the microphone goes off, because in a room with noise it took the noise for a question and replaced the answer. The connection stays open for 5 minutes, so the next question still has the context; leaving the tab ends it. Wi-Fi has priority over Bluetooth while listening and speaking.
- **The tab:** the title is the button to talk and shows the state. The page holds the question and the answer. A tap on either gives the knob to that text, whose box turns amber, and another tap, or one on either side of the page, gives the knob to the volume. The arcs on the sides light up when the knob is the volume. Once the answer is over the knob scrolls it without a tap. A tap on the title stops an answer; its text can still be read.
- **Setup:** SET UP in the AI tab, or STAT › SYSTEM › AI once there is a key, shows a QR, an address and a six-digit code. The knob serves a small page only while that screen is open, and five wrong codes close it. The page is plain HTTP, so the key relies on the Wi-Fi's own encryption: use a network you trust. Keys are kept in the knob unencrypted, never in Git or the log, and RESET erases them.
- Each owner chooses a provider:

| Provider | How it connects | Cost | Notes |
|---|---|---|---|
| Gemini | API key from Google AI Studio | Free tier on several models | Covers audio input. On the free tier Google may use the content to improve its products. Google account login is for Google's own tools; people have reported blocks after using it elsewhere |
| ChatGPT | [Sign in with ChatGPT](https://developers.openai.com/cookbook/articles/sign-in-with-chatgpt), or an API key | The user's Plus or Pro plan | Open to open-source projects and personal ones that run locally. The login returns to `127.0.0.1`, so it needs a small program on a PC. Whether it covers transcription is not known |
| Claude | API key | Pay per use | [No subscription login](https://code.claude.com/docs/en/legal-and-compliance) in other programs |
| OpenRouter | [Login](https://openrouter.ai/docs/guides/overview/auth/oauth) or API key | Has free models | Many models with one key |
| Groq | API key | Has a free plan | Open models and Whisper transcription; [the published limits](https://console.groq.com/docs/rate-limits) are low |
| Own server | Address | Free | llama.cpp, Ollama or any OpenAI-compatible one |

## Roadmap

| Stage | Status |
|---|---|
| Display, touch, knob, SD card, battery, lights, sound | Done |
| Shell, themes, languages | Done |
| Wi-Fi and clock | Done, with network list and on-screen keyboard |
| Factory reset from SETTINGS | Done |
| Phone link through Chronos | Working |
| HEALTH, WEATHER, ALERTS | Done; steps need a Google account, an easier way is planned |
| PC mode over USB | Done |
| PC mode over Bluetooth | Done |
| AI by voice | Gemini works; other providers planned |
| PC statistics screen | Working: load, memory, GPU temperature, network. CPU temperature and graphs planned |
| Internet radio | Working: MP3 over plain HTTP, three stations in `lib/core/stations.h` |
| Music from the SD card | Planned |
| Own Android app | Planned |
| Bluetooth headphones | Set aside: works in a separate test, not reliably |
