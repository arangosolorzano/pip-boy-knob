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
| Wi-Fi | Name and password of a network, the same way |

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
2. **ALERTS**: allow notification access. For an app that does not come from a store, Android may first ask for "Allow restricted settings" in the app's information.
3. **HEALTH** and **WEATHER**: allow what you want.

## Google Play

Read in Google's help on 2026-12-29:

1. **Developer account:** [one payment of US$25](https://support.google.com/googleplay/android-developer/answer/6112435), identity check, and access to an Android phone. A personal account [shows the legal name, the country and the developer email](https://support.google.com/googleplay/android-developer/answer/13628312) in the store.
2. **Internal test:** [up to 100 people by email](https://support.google.com/googleplay/android-developer/answer/9845334), possible before the store page is complete. Testers install from a Play link. This is the first goal. Raise `versionCode` in the manifest for every upload.
3. **Closed test, then everyone:** a new personal account needs [12 testers during 14 days in a row](https://support.google.com/googleplay/android-developer/answer/14151465). From here on Google also asks for the store page, a privacy policy, the data safety form and the [health declaration](https://support.google.com/googleplay/android-developer/answer/14738291), and reviews the app. Reading notifications and health data are what it may question.

The pictures in `app/build/shots` are 720x1440, within the store's limit of 2:1.

## State

- **Tested:** the messages on both sides, with the same bytes; the pages, drawn on a PC with the classes of Android 16; the knob, with messages sent over USB as if they came from the app; the Bluetooth service, seen from a PC.
- **Not tested:** everything that needs a real phone. That is the connection itself, the notices of each app, calls, music, the Google Maps notification, Health Connect, the permissions, and how long Samsung lets it run in the background.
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
| 10 SETTING | 1 name (`ai_key`, `wifi`), 2 value (for `wifi`: name, newline, password) |

| Knob to phone | Fields |
|---|---|
| 1 STATUS | 1 protocol version, 2 battery in %, 3 `1` if on USB, 4 `1` with Wi-Fi, 5 `1` with an AI key |
| 2 KEY | 1 `previous`, `toggle` or `next` |
| 3 VOLUME | 1 steps, negative to lower it |
| 4 RESULT | 1 setting, 2 `1` if stored |

Days are counted from 1970-01-01. `weekday` 0 is Sunday and `icon` is the position in `Txt::Conditions`.
