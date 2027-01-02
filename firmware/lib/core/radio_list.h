#pragma once
#include <string>
#include <vector>

// The stations of the radio: the ones in stations.h until the phone sends others.
struct RadioStation {
    std::string name, detail, url;
};
constexpr size_t kMaxStations = 8;
constexpr size_t kMaxStationUrl = 160;

// One per line: name, detail and address separated by tabs. The ones that could not play are left out.
std::vector<RadioStation> parse_stations(const std::string& text);
std::string stations_text(const std::vector<RadioStation>& stations);
std::vector<RadioStation> default_stations();
