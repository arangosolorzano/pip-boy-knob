# Knob Manager, the Android app, and its link with the knob

Our own app replaces Chronos: one app, no accounts, no cloud. Decided by the user on 2026-12-28, who also asked for the night of the 28th to be spent on it without questions: the choices marked *(mine)* were made then and can be changed.

The app is called **Knob Manager** (`app.knobmanager`): a neutral name for Google Play, asked for by the user on 2026-12-29. The identifier can never change once it has been uploaded.

![Pages with a knob connected, with example data](images/app.png)

## What it does

| Part | How |
|---|---|
| Notifications and calls | Android notification access, with a switch per app. Contents go only to the knob |
| Music and volume | Title, artist and state of what is playing; the knob's keys and turns come back |
| Google Maps directions | Read from its notification, with the arrow |
| Weather | Open-Meteo for the phone's approximate place. The knob's own Wi-Fi forecast wins on the knob; the app gives it the place |
| Steps and health | Health Connect: steps of 14 days, and today's distance, energy, heart rate and sleep. No Google Cloud project |
| AI | The key goes from the app to the knob over the encrypted link |
| Wi-Fi | Name and password of a network, the same way. Once it works, the app says so and offers another one |
| State and controls | STATS: battery, memory, card, signal and uptime of the knob; brightness, TV effect, theme, lights, language and restart from the phone |
| Do not disturb | Hours in which notices go straight to the knob's HISTORY. Calls still show |
| Drinks | Water, coffee and beer of today, changed on either side, and a chart of 7 days |
| AI chats | What was said on the knob, kept on the phone only |
| Radio | Play the knob's stations, and change the list |
| Find | The knob makes the phone ring; the phone makes the knob beep |
| Updates | The knob installs its own new versions over Wi-Fi |

Six pages, changed with a tap or by moving a finger sideways: KNOB, STATS, HEALTH, WEATHER, RADIO, AI. Asked for by the user on 2027-01-02, after the first test on a real phone. RADIO as a page of its own is *(mine)*.

**The chats** are in one file of the app, in a folder that Android leaves out of its backups, 300 at most. They can be deleted, or not kept at all. The knob holds the last 8 in memory until the phone says it has stored them; they are lost if the knob is switched off before.

**Android only.** Apple Health can only be read on an iPhone, by an iPhone app or a Shortcut. That is a separate piece of work.

## Build and install

It needs a JDK 21 and nothing else: no Android Studio and no Android SDK. It compiles against the open source classes of Android that Robolectric publishes, and packs with `aapt2`, `d8` and `apksig` from Maven, all of them Apache or BSD licensed.

```sh
cd android
./gradlew test     # the tests, and pictures of every page in app/build/shots
./gradlew apk      # app/build/knob-manager.apk
./gradlew bundle   # app/build/knob-manager.aab, for Google Play
```

The first build makes a signing key in `~/.pipboy-build/android/signing`. Keep a copy: Android only updates an app that carries the same signature.

Install it from Google Play (below), or over the USB cable with `adb install knob-manager.apk`. Opened on the phone from a browser, a messaging app or a file manager, Play Protect [blocks it](https://developers.google.com/android/play-protect/warning-dev-guidance#app-blocked), because it can read notifications.

Then, in the app:

1. **KNOB**: connect the knob. One already paired with Chronos is found at once.
2. **STATS**: allow notification access. For an app that does not come from a store, Android may first ask for "Allow restricted settings" in the app's information.
3. **HEALTH** and **WEATHER**: allow what you want.

## Google Play

Read in Google's help on 2026-12-29:

1. **Developer account:** [one payment of US$25](https://support.google.com/googleplay/android-developer/answer/6112435), identity check, and access to an Android phone. A personal account [shows the legal name, the country and the developer email](https://support.google.com/googleplay/android-developer/answer/13628312) in the store.
2. **Internal test:** [up to 100 people by email](https://support.google.com/googleplay/android-developer/answer/9845334), possible before the store page is complete. Testers install from a Play link. This is the first goal. Raise `versionCode` in the manifest for every upload.
3. **Closed test, then everyone:** a new personal account needs [12 testers during 14 days in a row](https://support.google.com/googleplay/android-developer/answer/14151465). From here on Google also asks for the store page, a privacy policy, the data safety form and the [health declaration](https://support.google.com/googleplay/android-developer/answer/14738291), and reviews the app. Reading notifications and health data are what it may question.

The pictures in `app/build/shots` are 720x1440, within the store's limit of 2:1.

## Updating the knob

On KNOB › LOOK FOR UPDATES, the knob reads `knob.txt` from the latest release of this repository. If there is a later version, INSTALL downloads `knob.bin`, checks it and restarts with it.

- **Only our firmware is accepted.** `knob.txt` carries an ECDSA P-256 signature over the version, the size and the SHA-256 of `knob.bin`. The public key is in [update_key.h](../firmware/src/net/update_key.h); the private one is never in the repository.
- **A bad one goes back.** The new firmware goes to the other program slot. It has to run for 30 seconds before the knob keeps it; if it restarts earlier, the previous one returns.
- Nothing is looked up or installed without a tap.

To prepare a release, raise `kFirmwareVersion` in [fw_update.h](../firmware/lib/core/fw_update.h), build, and sign:

```sh
python firmware/tools/release.py firmware.bin private-key.pem OUT_FOLDER
```

Attach `knob.bin` and `knob.txt` to the release. To try one before publishing it, build the knob with `PLATFORMIO_BUILD_SRC_FLAGS='-DKNOB_UPDATE_URL=\"http://<PC>:8000/\"'` and serve the folder from the PC.

## State

- **Tested:** the messages on both sides, with the same bytes; the pages, drawn on a PC with the classes of Android 16; the knob, with messages sent over USB as if they came from the app; the Bluetooth service, seen from a PC.
- **Seen on a real phone** (Android 16, version 0.1, 2027-01-02): installation from Google Play, the connection and its return after a loss, Health Connect, weather, settings and a test notice.
- **Not tested:** real notices, calls, music and the Google Maps notification; what is new in version 0.2; and installing an update over Wi-Fi.
- **Known limit:** if Android stops our app while Chronos keeps the Bluetooth connection open, the knob goes on ignoring Chronos until it reconnects.

## Approaches

1. **Native app without libraries, own Bluetooth service** *(mine, chosen)*. Small, and each part can be tested on a PC. Health Connect is part of Android since version 14; on older ones the app works without health.
2. Speak the Chronos protocol. No changes on the knob, but it has no place for keys, health or answers, and its rules are someone else's.
3. Flutter or a web view. Would also cover the iPhone screens, but Bluetooth, notifications and health would still have to be written for each system.

Chronos keeps working. While our app is connected, what comes from Chronos is ignored, so nothing arrives twice.

## Link

Service `50697042-6f79-4b6e-6f62-000000000001`. The phone writes to `...0002` and gets notifications from `...0003`. Both need the pairing with the 6-digit code, and only the phone may use them.

A message is cut into pieces that fit the connection. Each piece is one byte, the type of the message, with the high bit set if more follow, and then the contents. A complete message is a list of fields: tag (1 byte), length (2 bytes, low first), value (UTF-8 text; numbers in decimal). At most 4096 bytes. Unknown types and tags are ignored, so either side can be newer.

| Phone to knob | Fields |
|---|---|
| 1 HELLO | 1 protocol version |
| 2 TIME | 1 seconds since 1970, 2 seconds east of UTC |
| 3 ALERT | 1 app, 2 title, 3 text, 4 `1` if it is a call ringing |
| 4 CALL OVER | |
| 5 MUSIC | 1 title, 2 artist, 3 app, 4 `1` if playing |
| 6 ROUTE | 1 `1` if there is one, 2 distance to the turn, 3 directions, 4 arrival, 5 distance left, 6 time left, 7 arrow (48x48, 1 bit per pixel, 288 bytes) |
| 7 WEATHER | 1 place, 2 days as `weekday,icon,now,high,low` separated by `;` |
| 8 PLACE | 1 latitude, 2 longitude, 3 name |
| 9 HEALTH | 1 steps as `day,steps` separated by `;`, 2 day of the rest, 3 metres, 4 kcal, 5 heart rate, 6 minutes asleep |
| 10 SETTING | 1 name, 2 value. See below |
| 11 ASK | 1 what: `state` or `stations` |
| 12 CHAT KEPT | 1 number of the chat |

| Knob to phone | Fields |
|---|---|
| 1 STATUS | 1 protocol version, 2 battery in %, 3 `1` if on USB, 4 `1` with Wi-Fi, 5 `1` with an AI key |
| 2 KEY | 1 `previous`, `toggle` or `next` |
| 3 VOLUME | 1 steps, negative to lower it |
| 4 RESULT | 1 setting, 2 `1` if stored |
| 5 FIND | 1 `1` to ring, `0` to stop |
| 6 STATE | 1 version, 2 seconds on, 3 and 4 internal memory free and total in KB, 5 and 6 the same of PSRAM, 7 and 8 program and its room in KB, 9 and 10 card used and total in MB, 11 network, 12 signal in dBm, 13 `1` with a PC, 14 brightness, 15 TV effect, 16 `1` if amber, 17 lights, 18 language, 19 do not disturb |
| 7 STATIONS | 1 a line per station: name, tab, detail, tab, address; 2 which one plays, -1 for none |
| 8 CHAT | 1 number, 2 seconds since 1970, 3 question, 4 answer |
| 9 UPDATE | 1 phase (idle, checking, latest, available, downloading, installing, restarting, failed), 2 percent, 3 version |
| 10 WEEK | 1 seven days ending today as `day,water,coffee,beer,steps` separated by `;`, empty while the day is not known |

Messages 5 to 9 of the knob, and 11 and 12 of the phone, are of protocol 2 (version 0.2). WEEK and the drinks are of protocol 3 (version 0.3).

| Setting | Value |
|---|---|
| `wifi` | name, newline, password |
| `ai_key` | the key |
| `brightness` | 5 to 100 |
| `crt` | TV effect, 0 to 128 |
| `theme` | `0` green, `1` amber |
| `lights` | `0` off, `1` solid, `2` pulse, `3` sweep |
| `language` | `0` English, `1` Spanish |
| `quiet` | `on,from,to`, in minutes of the day |
| `stations` | the same lines as STATIONS, 8 at most, `http://` only; empty brings the original ones back |
| `water`, `coffee`, `beer` | -20 to 20, added to the count of today |
| `play` | position of a station, -1 to stop |
| `find` | `1` beeps for 15 seconds, `0` stops |
| `restart` | `1` |
| `update` | `check` or `install` |

Days are counted from 1970-01-01. `weekday` 0 is Sunday and `icon` is the position in `Txt::Conditions`.
