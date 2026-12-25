#include "pc_stats.h"

#include <stdio.h>

#include <algorithm>

namespace {

constexpr char kMagic[] = "PIPPC1 ";

struct Field {
    const char* name;
    int PcStats::*value;
    int max;
};
constexpr int kMaxMb = 16 * 1024 * 1024;
constexpr Field kFields[] = {
    {"cpu", &PcStats::cpu, 100},          {"cput", &PcStats::cpu_temp, 150},
    {"ram", &PcStats::ram_mb, kMaxMb},    {"ramt", &PcStats::ram_total_mb, kMaxMb},
    {"gpu", &PcStats::gpu, 100},          {"gput", &PcStats::gpu_temp, 150},
    {"vram", &PcStats::vram_mb, kMaxMb},  {"vramt", &PcStats::vram_total_mb, kMaxMb},
    {"down", &PcStats::down_kb, 10000000}, {"up", &PcStats::up_kb, 10000000},
};

int number(const std::string& s, int max) {
    if (s.empty() || s.size() > 9) return -1;
    int v = 0;
    for (char c : s) {
        if (c < '0' || c > '9') return -1;
        v = v * 10 + (c - '0');
    }
    return v <= max ? v : -1;
}

}  // namespace

bool parse_pc_stats(const char* data, size_t len, PcStats& out) {
    const std::string s(data, len);
    if (s.rfind(kMagic, 0) != 0) return false;
    PcStats p;
    bool any = false;
    for (size_t at = sizeof(kMagic) - 1; at < s.size();) {
        size_t end = s.find_first_of(" \r\n", at);
        if (end == std::string::npos) end = s.size();
        const std::string item = s.substr(at, end - at);
        at = end + 1;
        const size_t eq = item.find('=');
        if (eq == std::string::npos) continue;
        for (const Field& f : kFields) {
            if (item.compare(0, eq, f.name) != 0) continue;
            p.*f.value = number(item.substr(eq + 1), f.max);
            any = true;
        }
    }
    if (any) out = p;
    return any;
}

int pc_percent(int used, int total) {
    if (used < 0 || total <= 0) return 0;
    return static_cast<int>(std::min<long long>(100, 100LL * used / total));
}

std::string pc_load_text(int percent, int temp) {
    std::string s = percent < 0 ? "--" : std::to_string(percent) + "%";
    if (temp >= 0) s += "  " + std::to_string(temp) + "°";
    return s;
}

std::string pc_memory_text(int used_mb, int total_mb) {
    if (used_mb < 0 || total_mb <= 0) return "--";
    char buf[32];
    snprintf(buf, sizeof(buf), "%.1f/%d GB", used_mb / 1024.0, (total_mb + 512) / 1024);
    return buf;
}

std::string pc_rate_text(int kb) {
    if (kb < 0) return "--";
    char buf[24];
    if (kb < 1000) snprintf(buf, sizeof(buf), "%d K", kb);
    else if (kb < 100000) snprintf(buf, sizeof(buf), "%d.%d M", kb / 1000, kb % 1000 / 100);
    else snprintf(buf, sizeof(buf), "%d M", kb / 1000);
    return buf;
}
