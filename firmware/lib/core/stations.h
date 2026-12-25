#pragma once

struct Station {
    const char *name, *detail, *url;
};
// MP3 over plain HTTP: TLS does not fit in memory. Use port 80 when there is a choice: the network stack only keeps
// 5.7 KB in flight, too little for a far server, and on port 80 something closer answers. Megaton on its own port
// (8443, 265 ms away) went silent for a second every 11.
constexpr Station kStations[] = {
    {"MEGATON CAFE", "20s-50s", "http://us2.internet-radio.com/proxy/megatoncafe/stream"},
    {"SWISS JAZZ", "JAZZ", "http://stream.srg-ssr.ch/srgssr/rsj/mp3/128"},
    {"DEEP SPACE ONE", "SPACE", "http://ice1.somafm.com/deepspaceone-128-mp3"},
};
constexpr int kStationCount = sizeof(kStations) / sizeof(kStations[0]);

constexpr int kRadioMaxVolume = 20;
constexpr int kRadioDefaultVolume = 8;
// Gain (256 = x1) of each volume step: quadratic, as the ear expects, and never above half scale, because the DAC
// outputs 2.1 V at full scale and that is too much for headphones.
constexpr int radio_gain_q8(int volume) {
    if (volume <= 0) return 0;
    if (volume > kRadioMaxVolume) volume = kRadioMaxVolume;
    return volume + volume * volume * (128 - kRadioMaxVolume) / (kRadioMaxVolume * kRadioMaxVolume);
}
