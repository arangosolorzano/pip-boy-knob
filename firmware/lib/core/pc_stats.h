#pragma once
#include <stddef.h>

#include <string>

constexpr int kPcStatsPort = 45818;           // UDP, on the knob
constexpr char kPcStatsAnswer[] = "PIPKNOB1";  // sent back for every valid packet, so the PC finds the knob

// Computer figures, sent once per second by pc/pipboy_pc.py. -1 = unknown.
struct PcStats {
    int cpu = -1, cpu_temp = -1;  // % and °C
    int ram_mb = -1, ram_total_mb = -1;
    int gpu = -1, gpu_temp = -1;
    int vram_mb = -1, vram_total_mb = -1;
    int down_kb = -1, up_kb = -1;  // kB/s
};

// "PIPPC1 cpu=23 ram=9830 ...": unknown names are skipped. false, without touching out, if it is something else.
bool parse_pc_stats(const char* data, size_t len, PcStats& out);

int pc_percent(int used, int total);              // 0..100
std::string pc_load_text(int percent, int temp);  // "23%  54°"
std::string pc_memory_text(int used_mb, int total_mb);  // "9.6/16 GB"
std::string pc_rate_text(int kb);                 // "80 K", "12.5 M" (bytes per second)
