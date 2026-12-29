# Handover

Read this first when resuming work. Keep it short: update "Where we are" and "Next steps" at the end of each session, and delete what is done.

*Last updated: 2026-12-29.*

## Night of 2026-12-28: start here

The user asked for a night of work on the Android app without questions, to review it in the morning. The choices made alone are marked *(mine)* in [android-app.md](docs/android-app.md).

**Done**

- **The app exists and builds:** `%USERPROFILE%\.pipboy-build\android\build\knob-manager.apk` (0.7 MB, Android 8 and later; health needs 14). Notices with a switch per app, calls, music and volume, Google Maps, weather, steps and other health figures from Health Connect, the AI key and a Wi-Fi network for the knob. English, and Spanish on phones in Spanish.
- **The knob understands it:** its own Bluetooth service, a new HEALTH › BODY page (distance, energy, heart, sleep), and notices of a call that go away when it stops ringing. Chronos keeps working and is ignored while our app is connected. This firmware is on the board.
- **COMPUTER fixed:** the PC program was not running, and it also could take long to find the knob. See the COMPUTER line below.
- **Checked:** 239 native tests, 35 of the app (on classes of Android 9, 13 and 16) and those of the PC pass; 536 messages in a row taken by the board without losing any; the new service seen over Bluetooth from the PC.

**2026-12-29: Play Protect blocked the installation** ("App blocked to protect your device"). The APK had been opened from a messaging app. [Google's guidance](https://developers.google.com/android/play-protect/warning-dev-guidance#app-blocked) says apps that arrive through a browser, a messaging app or a file manager are blocked when they can read notifications, and ours has to. The same page accepts passing notifications to a wearable device as a use. The user does not want to install over the cable: **the way is Google Play**, starting with an internal test, and under a neutral name. The app is now **Knob Manager** (`app.knobmanager`), and `knob-manager.aab`, next to the APK, is the file to upload; Google's `bundletool` accepts it. Steps and requirements: [android-app.md](docs/android-app.md#google-play). Waiting for the user to open the developer account.

**Not checked: the app has never run on a phone.** The first test is the user's:

1. Upload the bundle to an internal test and install it from its Play link. Leave Chronos installed.
2. KNOB › CONNECT THE KNOB. It should find the one already paired and say CONNECTED.
3. ALERTS: allow access, then SEND A TEST NOTICE.
4. HEALTH and WEATHER: allow, and look at HEALTH › BODY on the knob.
5. Then a real notice, a call, music, a route, and the next day whether it is still connected.

If it does not connect, the knob's log tells how far it got: `[app] subscribed=1` and `[app] message 1`.

**What went wrong**

- **The microphone was open for about a minute** (22:20 to 22:22): a test key landed on the AI tab and started a conversation, so what was heard in the room went to Google. *Fixed:* a simulated tap can no longer open it, only a finger. Checked on the board.
- **A test sent raw bytes and the knob took some as keys:** it switched off the PC's media remote and restarted. Settings, counters and SD card were checked: unchanged. *Fixed:* the knob now obeys only whole lines that start with `@` ([command_line.h](firmware/lib/core/command_line.h)), and what lasts needs its full name. 6,000 random bytes on the board did nothing.
- **After that, Windows did not come back by itself** until its list of services was read again. Probably, with the media remote gone it had no reason to connect. That needs the remote to be switched off, which can no longer happen by accident; if it ever does, remove PIPBOY-KNOB in Windows and pair again. After normal restarts and uploads it returns by itself.
- **The phone (Chronos) was away from about 22:48**, after several restarts of the knob. It came back by itself before 23:16 with the same firmware, so the new Bluetooth service does not keep it out. Measured after the next restart: back in about 5 minutes, without a code. The knob announces itself all that time and Chronos or Android decides when to return, so nothing was changed in the firmware. Our app asks Android to wait for the knob all the time; whether that is quicker is still to be measured on the phone.
- Installing the Android SDK was blocked, because it meant accepting its licences for the user. It turned out not to be needed.

**Nothing was pushed to GitHub**, and Pip-Boy PC was not added to the start of Windows: both are for the user to decide.

**Next:** fix what the phone test shows; then stop using Chronos and remove it from the firmware, which would also free memory. An iPhone needs something separate.

## Where we are

The knob boots into the shell and works with the phone. Confirmed by hand on the real board:

- Screen, touch, knob with vibration, SD card, battery level, RGB strip (13 LEDs), speaker, headphone output and microphone.
- Wi-Fi from `wifi.txt`, clock over NTP, settings kept after power-off.
- Bluetooth pairing with a 6-digit code and reconnection without it.
- Phone notifications, Google Maps directions, music title and controls, volume with the knob.
- Weather over Wi-Fi from Open-Meteo, with the place name from `settings.txt` and CLEAR instead of SUNNY at night. It wins over the forecast from the phone.
- Internet radio in RADIO › STATIONS: [three stations](firmware/lib/core/stations.h), song title and volume with the knob. The user listened to all three: clear. Megaton went silent for a second every 11; its port 80 address fixed it (100 s measured with a full buffer), still to be confirmed by ear.
- STAT › COMPUTER: figures sent once per second by [pipboy_pc.py](pc/pipboy_pc.py) over UDP. It broadcasts until the knob answers, then talks only to it. The format is in [pc_stats.h](firmware/lib/core/pc_stats.h). `Start with Windows.bat` adds it to the user's startup (registry `Run`), hidden and one copy at a time. Checked on the board on 2026-12-28 with a screenshot of the figures. The user has not opened it yet. Wi-Fi lost 38 of 77 broadcasts to the knob, up to ten in a row, and 2 of 70 direct messages, so the program also calls the last known address: found in 1 to 8 s in six starts out of six (before, one in four was not found in 15 s).
- SD card emptied of the manufacturer's files on 2026-12-25: about 499 MB free, only `/pipboy` and a Windows folder left. The PC keeps most of the originals in `JC3636K518CN_knob_EN/TF Card` (not in Git).
- HEALTH counters and weekly chart; interface in English and Spanish.
- Steps from the Google Health API ([steps_client.cpp](firmware/src/net/steps_client.cpp)): the last 14 days, every 15 minutes or on tapping STEPS, never during an AI conversation. [google_steps.py](pc/google_steps.py) signs in on the PC and sends the permission over USB. Working with the user's real account since 2026-12-28: two days compared with Samsung Health were equal, and it asks again after a restart. The guide is [steps.md](docs/steps.md).
- STAT › SYSTEM › WI-FI: list of networks, [keyboard](firmware/lib/core/keyboard.h) (keys in three quarters of the screen, text in the top one, as the user asked; the knob moves the cursor), CONNECT and FORGET. A network is stored only once it has connected, and goes first. The keyboard is a separate piece, ready for messages. While a password is typed the log leaves out where the screen is touched, and screenshots show asterisks.
- SETTINGS › RESET: holding the button erases Wi-Fi, the AI key, pairings and settings and keeps the SD card and HEALTH. Tested on 2026-12-27 by reading the settings memory before and after: no password, network name or pairing was left. The PC keeps retrying with its old pairing until PIPBOY-KNOB is removed in Windows.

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
- To compare if it comes back: `remote.py pcservice:off` turns that service off (`pcservice:on`, on again) and restarts the knob. The choice is remembered. It is **on** now.
- The log shows `[ble] paired`, `data channel subscribed`, the type and length of each packet (never its contents) and `[ble] ... left, reason=`.
- The status line in the log now has `bt=` (NO, PHONE, PC or PHONE+PC).

## Set aside: Beats Solo 4 connected straight to the knob

Internet radio over Wi-Fi **does play** on the headphones with no cable and no PC. On 2026-12-26 the user heard it: poor for about the first minute, then good, with a cut of about one second every few minutes. The user chose to leave it there. It is a separate test program in the second slot, not part of the Pip-Boy.

- **What made it work:** Wi-Fi first and alone, 100 KB stored, `pti_prio` 4, connect the headphones, then coexistence off, Wi-Fi always awake, and 20 to 40 ms of every 80 kept silent for Wi-Fi.
- **Connecting is unreliable.** In the bad attempts the headphones answered only 18 to 35% of the slots (about 70% in an earlier good one) and the library's 12 s ran out, even with Wi-Fi switched off. Suspect, not proven: they were also linked to another device, such as the phone. Turn Bluetooth off everywhere else.
- **Sound quality varies by session:** `bitpool` 25 in one run with 52 packets lost, all at the start; 11 in the one the user listened to, with 317 lost. Only lost packets lower it now.
- Reconnecting after a drop now puts Wi-Fi back in power saving and pauses the stream. Recovery after a real drop has not been checked.
- Also open: a crash now and then while connecting (it restarts by itself).
- **If it is taken up again:** it needs a separate mode without phone or PC, because the library takes the whole Bluetooth radio. It is AGPL-3.0, which matters because this repo is public. The fix for reconnecting (short messages in DM1 packets) is worth reporting to the author.
- **Simpler ways:** music files from the SD card, or a small Bluetooth transmitter on the 3.5 mm output.

## Next steps, in order

The Android app goes first (see above). After it:

1. **AI by voice: the other providers.** The conversation with Gemini works: on 2026-12-28 the user confirmed it understands and answers fast. Next, ChatGPT and the rest, in [design.md](docs/design.md#ai-by-voice). ChatGPT login needs an open-source licence for this repo, still to be chosen.
   - "No free use left for now" came from the 20 free requests a day of `gemini-live-1`. The knob now uses `gemini-4-live`, without a daily limit published on 2026-12-28. The user confirmed it answers well. Check the limits again if the message returns.
   - The AI tab was redone the same day at the user's request: the title is the button and shows the state, a tap on the question or the answer gives the knob to that text, and a tap on either side gives it to the volume. Each question needs a tap: listening again by itself, the knob took noise for a question and replaced the answer the user was reading. Confirmed by the user. `remote.py q` puts a long made-up text on screen to test it.
   - Untested: whether the phone's Bluetooth link holds during a conversation (the PC's does). Wi-Fi has the radio to itself while listening and speaking, and shares it between questions (`WifiAwake` in [ai_talk.cpp](firmware/src/net/ai_talk.cpp)).
   - The `[ai]` log lines give the time to connect, the microphone peak, the pace (`5000 ms in` should stay at 5000) and why it ended, never what is said.
2. **Confirm by eye the glitch** loaded on 2026-12-27 (`Kind::Glitch` in [crt.h](firmware/lib/core/crt.h)): two or three strips jump sideways for 0.1 to 0.3 s, about twice a minute. The CRT slider at 0 turns it off. TV noise, keyboard and Wi-Fi setup are already confirmed by the user.
3. **Easier steps for other people.** The user finds the Google Cloud setup too complicated for an end user, and wants it to work without Google or with an iPhone. On Android, our app reads Health Connect and needs none of it, once tried. For the iPhone, an idea not decided: a local address on the knob that an iPhone Shortcut can post to. The local branch `steps-life-dashboard` has a signed receiver to start from. The user rejected Life Dashboard because it is one more app.
4. **PC figures, next parts:** CPU temperature (Windows does not give it; try MSI Afterburner's shared memory), graphs. No AIDA64: it is paid. The user rejected playing the radio on the PC for the headphones.
5. **Smaller:** one battery reading failed on 2026-12-27 (16 `adc oneshot read fail` lines in 0.2 s, then normal; cause unknown), phone reconnection time (13 s to over 5 minutes on 2026-12-25), and a rescue copy of the Pip-Boy in the second program slot (it holds the headphones test now).
6. **Android app:** see the top of this page.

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
- `backup\nvs-before-reset-a.bin`: the settings memory before the RESET test, to write back at 0x9000. **It holds the Wi-Fi password too.**
- `backup\nvs-before-ai-test.bin`: the same memory before the AI key test. **It holds the Wi-Fi password too.**
- `beats\`: the tone test, with `slot-app1.ps1` and `slot-app0.ps1` to choose which program starts. The radio test is in the second slot now.
- `beats-radio\`: the radio test. `src/main.cpp` is the player; `main.cpp.connect-test` compares ways of connecting.
- `android\`: JDK 21, Gradle and the app's build, downloaded on 2026-12-28 (`dl\` and `jdk-17` can be deleted).
- `softbr-a2dp\`: copy of github.com/pcider/softbr-a2dp with our changes, also saved in `softbr-a2dp-beats-fix.patch` (up to date on 2026-12-26). The lines marked PIPBOY DEBUG are only for measuring.

The tests are built with `python -m platformio run` in their folder, with `PLATFORMIO_CORE_DIR` set to `%USERPROFILE%\.pio-idf` so its tools never mix with ours. `platform_packages` pins ESP-IDF 5.5.5; without it PlatformIO brings 6.1, which the library is not tested with.

## Traps

- **Boot mark:** the program that starts is chosen by `otadata`, at 0xF000 in [our table](firmware/partitions_16mb.csv). PlatformIO writes it at 0xE000 by default, over the last page of `nvs`; `board_upload.arduino.boot_app0` in `platformio.ini` corrects it. Every upload now makes the Pip-Boy start. `slot-app0.ps1` does the same without uploading.
- **Look at a screenshot before sending keys with `remote.py`:** the user may have moved the knob, or a question may be open and take the taps. In SETTINGS, `+` and `-` change the brightness.
- **After changing the knob's Bluetooth services, new ones go last** (`add_app()` in [chronos_link.cpp](firmware/src/phone/chronos_link.cpp)), so that what the phone and Windows remember stays valid.
- **The app compiles against all of Android, internal parts included.** Before using something new, check that it is in the [public API](https://developer.android.com/reference).
- **Bluetooth events on Android need `RECEIVER_EXPORTED`:** they do not come from the system itself.
- **The app's signing key** is in `%USERPROFILE%\.pipboy-build\android\signing`. Without it, an update does not install over the app. Never publish it.
- **Pins:** the only valid source is [pins.h](firmware/lib/core/pins.h). The published V1/V2 schematics do not match this board.
- **Upload from PowerShell, not Git Bash.** From Git Bash it hung halfway and left a black screen; uploading again fixes it.
- **Keep the two build folders separate** (native tests and firmware), or every upload rebuilds from scratch.
- **Only the LVGL task touches LVGL.** Other tasks leave data for it to pick up.
- **Internal memory is tight** (about 42 KB free, 23 KB at the lowest). TinyUSB comes prebuilt with every class enabled; [usb_unused_classes.c](firmware/src/hal/usb_unused_classes.c) keeps the unused ones out. The LVGL task has a static stack because a dynamic one failed at boot and left the screen frozen.
- **ChronosESP32:** its constructor needs about 12 KB of stack, and `setNotifyBattery()` must come after `begin()` or the board reboots in a loop.
- **Radio:** [radio_player.cpp](firmware/src/net/radio_player.cpp) logs `[radio] ... buffer= decode= underruns=` every 5 s. Decoding takes 6 to 15% of core 0 and playing takes about 11 KB of internal memory. Only plain HTTP MP3 works. The volume never goes above half scale, to protect the ears.
- **A far radio server runs dry:** the prebuilt network stack keeps 5760 bytes in flight, so 265 ms away gives about 14 KB/s and 128 kbps needs 16. `underruns=` in the log goes up. Look for the same station on port 80.
- The radio and the sound tests share the headphone output: the tests stop the radio.
- **TLS needs its memory in PSRAM.** By default it asks for over 32 KB of internal memory, which is not there. `mbedtls_platform_set_calloc_free` moves it; the test is in `.pipboy-build\tls_spike.cpp`. The weather still uses plain HTTP with the location rounded to about 1 km.
- **Sound buffers must be internal memory**, and an AI conversation leaves about 20 KB. Keep them small: the microphone has 40 ms there and a task moves it to 1 s in PSRAM.
- **`xStreamBufferCreateWithCaps(n)` holds n - 1 bytes.** Ask for one more, or a full buffer cuts samples in half and everything after is noise.
- **Wi-Fi shared with Bluetooth waits up to 160 ms per message.** During a conversation `WifiAwake` turns sharing off and keeps Wi-Fi awake: 12 ms. `ESP_COEX_PREFER_WIFI` made no difference.
- **File names in `lib/core` can hide the framework's:** a `base64.h` there broke HTTPClient.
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

`remote.py go:1,2` opens a page (tab, subtab) and `remote.py "app:3|1=Mail|2=Ana|3=Hello"` sends a message as the Android app would.

The app, from Git Bash. `PIPBOY_BUILD` keeps the build out of OneDrive:

```sh
export JAVA_HOME="$USERPROFILE/.pipboy-build/android/jdk/jdk-21.0.13.1+2" PIPBOY_BUILD="$USERPROFILE/.pipboy-build/android/build"
cd android && ./gradlew test apk bundle
```

`remote.py f` lists every file on the SD card. The line `@D<folder>` deletes a folder of its root, except `/pipboy`.

Read the log without resetting the board. A healthy line looks like `display=OK touch=OK ... fps=62 heap int=47000`:

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\python.exe" firmware\tools\serial_read.py 15
```
