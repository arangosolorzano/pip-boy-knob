# Handover

Read this first when resuming work. Keep it short: update "Where we are" and "Next steps" at the end of each session, and delete what is done.

*Last updated: 2026-12-25.*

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

- It has not come back: it stayed connected all night, and after restarting the knob the PC returned in seconds and the phone in about 2 minutes, both without a code.
- Suspect, not proven: the media remote service added for PC mode over Bluetooth.
- To compare if it comes back: `remote.py k` turns that service off (or on again) and restarts the knob. The choice is remembered. It is **on** now.
- The log shows `[ble] paired`, `data channel subscribed`, the type and length of each packet (never its contents) and `[ble] ... left, reason=`.
- The status line in the log now has `bt=` (NO, PHONE, PC or PHONE+PC).

## Next steps, in order

1. **Confirm by hand, loaded on 2026-12-25:** a Samsung reminder that goes off lands in ALERTS › REMINDERS; the old TV noise looks right and is not annoying; the PC question says VIA USB CABLE when it is the cable (VIA BLUETOOTH already seen).
2. **Pending and repeating reminders: decision needed.** Chronos only forwards a reminder when it goes off. Samsung Reminder has no public API: an [unanswered request](https://forum.developer.samsung.com/t/detail?id=12701-Samsung-Reminder-API) on its developer forum, and the data is in the app's private database. Proposed to the user: reminders of the knob's own, created on a web page it serves over Wi-Fi, with repetition.
3. **Internet radio over Wi-Fi,** requested by the user: real stations instead of the samples, through the headphone output. Ask which stations or styles they like. Encrypted streams will not fit in memory (see Traps).
4. **Steps in HEALTH.** Chronos does not send them. Idea: Life Dashboard Companion (Android, reads Health Connect) posting to a small HTTP endpoint on the knob.
5. **AI terminal.** Streaming client for any OpenAI-compatible server; see [design.md](docs/design.md#ai-terminal).
6. **AIDA64 secondary screen**, then **our own Android app** to replace Chronos, then Bluetooth audio on the second chip.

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
- **Samsung reminders arrive as a generic "Message"** with the reminder as title and only the time as body: `reminder_text()` in [alert_list.cpp](firmware/lib/core/alert_list.cpp) recognises that shape.
- **Screenshots do not show the scanlines or the noise:** both are added when sending to the panel. The CRT slider controls both; 0 turns them off.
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
