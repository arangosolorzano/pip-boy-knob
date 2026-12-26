# Handover

Read this first when resuming work. Keep it short: update "Where we are" and "Next steps" at the end of each session, and delete what is done.

*Last updated: 2026-12-26.*

## Where we are

The knob boots into the shell and works with the phone. Confirmed by hand on the real board:

- Screen, touch, knob with vibration, SD card, battery level, RGB strip (13 LEDs), speaker, headphone output and microphone.
- Wi-Fi from `wifi.txt`, clock over NTP, settings kept after power-off.
- Bluetooth pairing with a 6-digit code and reconnection without it.
- Phone notifications, Google Maps directions, music title and controls, volume with the knob.
- Weather over Wi-Fi from Open-Meteo, with the place name from `settings.txt` and CLEAR instead of SUNNY at night. It wins over the forecast from the phone.
- Internet radio in RADIO › STATIONS: [three stations](firmware/lib/core/stations.h), song title and volume with the knob. The user listened to all three: clear. Megaton went silent for a second every 11; its port 80 address fixed it (100 s measured with a full buffer), still to be confirmed by ear.
- STAT › COMPUTER: figures sent once per second by [pipboy_pc.py](pc/pipboy_pc.py) over UDP. It broadcasts until the knob answers, then talks only to it. The format is in [pc_stats.h](firmware/lib/core/pc_stats.h).
- SD card emptied of the manufacturer's files on 2026-12-25: about 499 MB free, only `/pipboy` and a Windows folder left. The PC keeps most of the originals in `JC3636K518CN_knob_EN/TF Card` (not in Git).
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

1. **Beats Solo 4 connected straight to the knob (in progress).** They work: the user heard a clean tone from the knob with no cable and no PC. Radio over Wi-Fi at the same time is **not solved yet**. The library is softbr-a2dp (Bluetooth Classic in software) and runs from the second program slot.
   - **Reconnecting is fixed** in our local copy. The headphones ask for faster packets and, until answered, refuse normal ones, while our answer waited behind one of those. Short control messages now go in DM1 packets. Worth reporting to the author.
   - **Wi-Fi and headphones share one antenna.** With the library's radio priority (`pti_prio` 15) the headphones are never heard while Wi-Fi is on. With 0, 4 or 7 they connect. With 11 or more they did not, in one try each. With 9 the program crashed once.
   - **With a low value Wi-Fi starves:** 0 to 8 KB/s arrive and 128 kbps radio needs 16. The stored 100 KB played for a few seconds and ran out.
   - Order that works: Wi-Fi first and alone (3 s), fill the buffer, then the headphones. Wi-Fi does not find the router once Bluetooth is streaming.
   - **Next:** repeat the last comparison (Wi-Fi always awake, coexistence off, Wi-Fi preferred). It was void: the headphones were off. Then try giving Wi-Fi regular windows between audio packets, and a station of 64 kbps or less.
   - **If it cannot be solved:** play music files from the SD card, which has 499 MB free and needs no Wi-Fi, or use a small Bluetooth transmitter on the 3.5 mm output for the radio.
   - The first 2 seconds of each stream lose packets, always about 88. Not looked into.
   - The headphones must be free: turn Bluetooth off on the phone and the PC. The library takes the whole Bluetooth radio, so this would be a separate mode without phone or PC. It is AGPL-3.0, which matters because this repo is public.
2. **Fix the upload address of the boot mark** (see Traps), before the RESET option and any use of the second slot in the real firmware. The usual layout is `nvs` 0x9000 size 0x5000 and `otadata` 0xE000; moving it may lose the saved Wi-Fi and pairings, so warn the user first.
3. **RESET in SETTINGS**, so a factory reset gives our program: clear Wi-Fi, pairings and preferences. Proposed with it: a rescue copy of the Pip-Boy in the second program slot, which the headphones test is using now. Decide after step 1.
4. **Confirm by hand, loaded on 2026-12-25:** the old TV noise and the irregular bright line look right and are not annoying; the PC question says VIA USB CABLE when it is the cable (VIA BLUETOOTH already seen).
5. **Phone reconnection time.** It always came back on its own on 2026-12-25, but it varied: 13 s, about 2 minutes, and once more than 5. The knob was advertising normally meanwhile, with the radio on or off. Only worth a look if it bothers the user.
6. **Steps in HEALTH.** Chronos does not send them. Idea: Life Dashboard Companion (Android, reads Health Connect) posting to a small HTTP endpoint on the knob.
7. **AI terminal.** Streaming client for any OpenAI-compatible server; see [design.md](docs/design.md#ai-terminal).
8. **PC figures, next parts:** CPU temperature (Windows does not give it; try MSI Afterburner's shared memory), graphs. No AIDA64: it is paid. The user rejected playing the radio on the PC for the headphones.
9. **Our own Android app** to replace Chronos.

Never tested: booting without an SD card, USB power without a battery, falling back to the second Wi-Fi network.

## Decisions already taken

- English is the default language; Spanish is selectable on the knob. Every UI text lives in [i18n.h](firmware/lib/core/i18n.h) in both languages. Everything else in the project is in English.
- Amber selection in both themes and no blue anywhere. Colours come only from [theme.cpp](firmware/src/ui/theme.cpp).
- ALERTS only has HISTORY. No reminders of the knob's own, and pending Samsung reminders cannot be read: there is no public API and the data is in the app's private database. They reach HISTORY when they go off.
- MOBILE MODE always opens WEATHER, with the clock.
- HEALTH replaced INV and ALERTS replaced DATA. SPECIAL and MAP › LOCAL were removed (the knob has no GPS).
- No Google Tasks, Google Keep or Microsoft sync.
- On connecting to a PC, the knob asks for mobile or PC mode.
- Notification contents never go to the serial log, only their length. Wi-Fi passwords are typed into the setup tool, never shared elsewhere.

## Local files, not in Git

In `%USERPROFILE%\.pipboy-build`, outside OneDrive:

- `backup\knob-pipboy-flash-2026-12-25.bin`: the knob's whole 16 MB flash. **It holds the Wi-Fi password: never publish it.**
- `beats\`: the tone test, with `slot-app1.ps1` and `slot-app0.ps1` to choose which program starts. The tone is in the second slot now.
- `beats-radio\`: the radio test. `src/main.cpp` restarts by itself to compare settings; `main.cpp.before-matrix` is the plain player.
- `softbr-a2dp\`: copy of github.com/pcider/softbr-a2dp with our changes, also saved in `softbr-a2dp-beats-fix.patch`. The lines marked PIPBOY DEBUG are only for measuring.

The tests are built with `python -m platformio run` in their folder, with `PLATFORMIO_CORE_DIR` set to `%USERPROFILE%\.pio-idf` so its tools never mix with ours. `platform_packages` pins ESP-IDF 5.5.5; without it PlatformIO brings 6.1, which the library is not tested with.

## Traps

- **Boot mark:** the program that starts is chosen at 0xF000. Restoring the bytes that were there before the test did not bring the Pip-Boy back; `slot-app0.ps1` writes a clear mark. If the knob starts dark after a test, run it.
- **Every firmware upload writes `boot_app0.bin` (8 KB) at 0xE000, but [our table](firmware/partitions_16mb.csv) has `otadata` at 0xF000.** So it overwrites the last page of `nvs` (settings, Wi-Fi, pairings) and spoils the boot mark. While the headphones test is in the second slot, expect the knob to start the test after an upload: run `slot-app0.ps1`.

- **Pins:** the only valid source is [pins.h](firmware/lib/core/pins.h). The published V1/V2 schematics do not match this board.
- **Upload from PowerShell, not Git Bash.** From Git Bash it hung halfway and left a black screen; uploading again fixes it.
- **Keep the two build folders separate** (native tests and firmware), or every upload rebuilds from scratch.
- **Only the LVGL task touches LVGL.** Other tasks leave data for it to pick up.
- **Internal memory is tight** (about 42 KB free, 23 KB at the lowest). TinyUSB comes prebuilt with every class enabled; [usb_unused_classes.c](firmware/src/hal/usb_unused_classes.c) keeps the unused ones out. The LVGL task has a static stack because a dynamic one failed at boot and left the screen frozen.
- **ChronosESP32:** its constructor needs about 12 KB of stack, and `setNotifyBattery()` must come after `begin()` or the board reboots in a loop.
- **Radio:** [radio_player.cpp](firmware/src/net/radio_player.cpp) logs `[radio] ... buffer= decode= underruns=` every 5 s. Decoding takes 6 to 15% of core 0 and playing takes about 11 KB of internal memory. Only plain HTTP MP3 works. The volume never goes above half scale, to protect the ears.
- **A far radio server runs dry:** the prebuilt network stack keeps 5760 bytes in flight, so 265 ms away gives about 14 KB/s and 128 kbps needs 16. `underruns=` in the log goes up. Look for the same station on port 80.
- The radio and the sound tests share the headphone output: the tests stop the radio.
- **No room for TLS.** It needs over 32 KB of internal memory, so the weather uses plain HTTP with the location rounded to about 1 km.
- **The log's `fps` drops when nothing moves:** the bright line now rests 4 to 20 seconds between passes. Measure with `remote.py fps:16`.
- **Screenshots do not show the scanlines or the noise:** both are added when sending to the panel. The CRT slider controls both; 0 turns them off.
- **No port?** Try another data cable or USB port and check that the USB icon is not struck through. Flipping the connector changes nothing on this board. PC mode over USB also hides the port.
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

`remote.py f` lists every file on the SD card. `D<folder>` plus a newline deletes a folder of its root, except `/pipboy`.

Read the log without resetting the board. A healthy line looks like `display=OK touch=OK ... fps=62 heap int=47000`:

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\python.exe" firmware\tools\serial_read.py 15
```
