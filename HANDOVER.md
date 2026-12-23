# Handover

Read this first when resuming work. Keep it short: update "Where we are" and "Next steps" at the end of each session, and delete what is done.

*Last updated: 2026-12-23.*

## Where we are

The knob boots into the shell and works with the phone. Confirmed by hand on the real board:

- Screen, touch, knob with vibration, SD card, battery level, RGB strip, headphone output and microphone.
- Wi-Fi from `wifi.txt`, clock over NTP, settings kept after power-off.
- Bluetooth pairing with a 6-digit code and reconnection without it.
- Phone notifications, Google Maps directions, music title and controls, volume with the knob, weather.
- HEALTH counters and weekly chart; interface in English and Spanish.

Not working yet:

- **PC mode is switched off** (`PIPBOY_PC_MODE` in [usb_pc.h](firmware/src/hal/usb_pc.h)). With it on, the UI stopped refreshing on the board (0 FPS, screenshots failed) and free internal memory fell from about 57 KB to 29 KB (minimum 8 KB).

## Next steps, in order

1. **Fix PC mode over USB.**
   - Suspected cause, not proven: TinyUSB links static buffers for classes we do not use. `nm` shows `_mscd_epbuf`, `_transfer_buf`, `ncm_epbuf` and the `ep_*_sw_buf` arrays, close to 20 KB in total.
   - Find where the LVGL task stops, then free memory: build TinyUSB with HID only, or shrink the display buffers (about 58 KB now) while measuring FPS.
   - Turn the flag on and test: the prompt on connecting, volume, mute, media keys, and EXIT back to mobile mode.
   - While PC mode is active the serial port is closed, so firmware cannot be uploaded until EXIT or a power cycle.
2. **PC mode over Bluetooth.** Add a HID-over-GATT consumer control service to the NimBLE server that ChronosESP32 creates. Check that the PC and the phone can stay connected together. If they cannot, the fallback is the second chip (classic ESP32).
3. **Reminders.** A Samsung Reminder created on the phone had not shown up on the knob. Chronos only forwards a reminder when it goes off, so test with one that has a time, with Reminder enabled in Chronos. `is_reminder()` in [alert_list.cpp](firmware/lib/core/alert_list.cpp) matches on the app name; check how that name really arrives.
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
- **ChronosESP32:** its constructor needs about 12 KB of stack, and `setNotifyBattery()` must come after `begin()` or the board reboots in a loop.
- **GPIO 0, 3, 45 and 46** are strapping pins: do not force them during reset.
- **LVGL 9.6:** use `lv_obj_set_hidden/clickable/scrollable`; the flag functions are deprecated.

## Commands

Build, test and upload commands are in the [README](README.md#build). On this board the port has been `COM8`.

Drive the UI and take screenshots over USB (keys are listed in [debug_remote.cpp](firmware/src/debug_remote.cpp)):

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\python.exe" firmware\tools\remote.py l "shot:capture.png" fps:16
```

Read the log without resetting the board. A healthy line looks like `display=OK touch=OK ... fps=62 heap int=57000`:

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\python.exe" firmware\tools\serial_read.py 15
```
