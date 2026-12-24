# Handover

Read this first when resuming work. Keep it short: update "Where we are" and "Next steps" at the end of each session, and delete what is done.

*Last updated: 2026-12-24.*

## Where we are

The knob boots into the shell and works with the phone. Confirmed by hand on the real board:

- Screen, touch, knob with vibration, SD card, battery level, RGB strip, headphone output and microphone.
- Wi-Fi from `wifi.txt`, clock over NTP, settings kept after power-off.
- Bluetooth pairing with a 6-digit code and reconnection without it.
- Phone notifications, Google Maps directions, music title and controls, volume with the knob.
- Weather over Wi-Fi from Open-Meteo, with the place name from `settings.txt` and CLEAR instead of SUNNY at night. It wins over the forecast from the phone.
- HEALTH counters and weekly chart; interface in English and Spanish.

- PC mode over USB and over Bluetooth: volume, mute, media keys and EXIT. Over Bluetooth the phone and the PC stay connected together.

How PC mode behaves:

- The question waits until it is answered. Tapping the bottom status arc, or BLUETOOTH in STAT › SYSTEM, brings it back.
- That BLUETOOTH row shows PHONE, PC or PHONE+PC. The icon is struck through only when nobody is connected.
- The play/pause key always shows the combined icon: a PC does not report whether something is playing.
- [peer_roles.h](firmware/lib/core/peer_roles.h) tells the phone (uses the Chronos service) from the PC (uses only the media remote).
- Over USB the serial port is closed while PC mode is active, so firmware cannot be uploaded until EXIT or a power cycle. Over Bluetooth it stays open.

## Open problem: the phone link

On the evening of 2026-12-24 the phone connected 11 times and closed the link itself each time within seconds (`reason=531`), without sending any data, while Chronos closed by itself on the phone. It stopped after a restart of the knob, **before** any fix was loaded, so the cause is unknown. With the current firmware it then stayed connected for over 6 minutes, sending data, until logging stopped.

- Suspect, not proven: the media remote service added for PC mode over Bluetooth.
- To compare if it comes back: `remote.py k` turns that service off (or on again) and restarts the knob. The choice is remembered. It is **on** now.
- The log shows `[ble] paired`, `data channel subscribed`, the type and length of each packet (never its contents) and `[ble] ... left, reason=`.
- Loaded but not confirmed: the knob now remembers the PC, because after a restart it showed no connection while Windows said it was connected. The PC may need to be paired once more. The memory for subscriptions went from 8 to 16.

## Next steps, in order

1. **Check the phone link** after a night: is Chronos still connected, and does STAT › SYSTEM show PHONE+PC after restarting the knob?
2. **Reminders, not tested on a stable link.** With the cable in and the log running, first send a control notification from another app enabled in Chronos, then a Samsung reminder that goes off in 2 minutes. No `[phone] notice` line means Chronos did not send it. A state other than 2 means the library dropped it. Chronos gives unknown apps the name "Message", so `is_reminder()` in [alert_list.cpp](firmware/lib/core/alert_list.cpp) may not recognise it, and it would only appear in HISTORY.
3. **Internet radio over Wi-Fi,** requested by the user: real stations instead of the samples, through the headphone output. Ask which stations or styles they like. Encrypted streams will not fit in memory (see Traps).
4. **Say USB or BLUETOOTH in the PC question.** Both look the same, and that made it seem the cable was working when it was not.
5. **Steps in HEALTH.** Chronos does not send them. Idea: Life Dashboard Companion (Android, reads Health Connect) posting to a small HTTP endpoint on the knob.
6. **AI terminal.** Streaming client for any OpenAI-compatible server; see [design.md](docs/design.md#ai-terminal).
7. **AIDA64 secondary screen**, then **our own Android app** to replace Chronos, then Bluetooth audio on the second chip.

Never tested: booting without an SD card, USB power without a battery, falling back to the second Wi-Fi network, the exact number of LEDs (12 assumed).

## Decisions already taken

- English is the default language; Spanish is selectable on the knob. Every UI text lives in [i18n.h](firmware/lib/core/i18n.h) in both languages. Everything else in the project is in English.
- Amber selection in both themes and no blue anywhere. Colours come only from [theme.cpp](firmware/src/ui/theme.cpp).
- HEALTH replaced INV and ALERTS replaced DATA. SPECIAL and MAP › LOCAL were removed (the knob has no GPS).
- No Google Tasks, Google Keep or Microsoft sync.
- On connecting to a PC, the knob asks for mobile or PC mode.
- Notification contents never go to the serial log, only their length. Wi-Fi passwords are typed into the setup tool, never shared elsewhere.

## Traps

- **Pins:** the only valid source is [pins.h](firmware/lib/core/pins.h). The published V1/V2 schematics do not match this board.
- **Upload from PowerShell, not Git Bash.** From Git Bash it hung halfway and left a black screen; uploading again fixes it.
- **Keep the two build folders separate** (native tests and firmware), or every upload rebuilds from scratch.
- **Only the LVGL task touches LVGL.** Other tasks leave data for it to pick up.
- **Internal memory is tight** (about 42 KB free, 23 KB at the lowest). TinyUSB comes prebuilt with every class enabled; [usb_unused_classes.c](firmware/src/hal/usb_unused_classes.c) keeps the unused ones out. The LVGL task has a static stack because a dynamic one failed at boot and left the screen frozen.
- **ChronosESP32:** its constructor needs about 12 KB of stack, and `setNotifyBattery()` must come after `begin()` or the board reboots in a loop.
- **No room for TLS.** It needs over 32 KB of internal memory, so the weather uses plain HTTP with the location rounded to about 1 km.
- **No port?** Flip the USB-C connector and check that the USB icon is not struck through. PC mode over USB also hides the port.
- **Do not upload with `-t nobuild`:** it fails. Use the normal upload.
- **Windows remembers the Bluetooth services.** After changing them, remove PIPBOY-KNOB in Windows and pair again.
- **GPIO 0, 3, 45 and 46** are strapping pins: do not force them during reset.
- **LVGL 9.6:** use `lv_obj_set_hidden/clickable/scrollable`; the flag functions are deprecated.

## Commands

Build, test and upload commands are in the [README](README.md#build). On this board the port has been `COM8`.

Drive the UI and take screenshots over USB (keys are listed in [debug_remote.cpp](firmware/src/debug_remote.cpp)):

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\python.exe" firmware\tools\remote.py l "shot:capture.png" fps:16
```

Read the log without resetting the board. A healthy line looks like `display=OK touch=OK ... fps=62 heap int=47000`:

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\python.exe" firmware\tools\serial_read.py 15
```
