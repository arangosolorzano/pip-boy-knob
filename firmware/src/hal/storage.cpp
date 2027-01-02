#include "storage.h"

#include <FS.h>
#include <SD_MMC.h>

#include "card_folder.h"
#include "pins.h"

namespace {

constexpr int kFreqKhz = SDMMC_FREQ_DEFAULT;  // 20 MHz, as in the factory firmware
bool g_ok = false;
int g_used_mb = 0, g_total_mb = 0;

const char* card_type_name(sdcard_type_t t) {
    switch (t) {
        case CARD_MMC: return "MMC";
        case CARD_SD: return "SDSC";
        case CARD_SDHC: return "SDHC/SDXC";
        case CARD_NONE: return "NONE";
        default: return "UNKNOWN";
    }
}

double to_gb(uint64_t bytes) { return static_cast<double>(bytes) / (1024.0 * 1024.0 * 1024.0); }

constexpr int kMaxDepth = 5;  // limits the stack used by the two functions below

void log_files(const String& dir, int depth, uint32_t& files, uint64_t& bytes) {
    File d = SD_MMC.open(dir.length() ? dir : String("/"));
    for (File e = d.openNextFile(); e; e = d.openNextFile()) {
        const String path = dir + "/" + e.name();
        const bool folder = e.isDirectory();
        const size_t size = folder ? 0 : e.size();
        e.close();
        if (folder) {
            Serial.printf("[sd] D %s\n", path.c_str());
            if (depth < kMaxDepth) log_files(path, depth + 1, files, bytes);
            else Serial.println("[sd] too deep, not listed");
            continue;
        }
        Serial.printf("[sd] F %u %s\n", (unsigned)size, path.c_str());
        ++files;
        bytes += size;
    }
}

bool remove_tree(const String& dir, int depth) {
    if (depth > kMaxDepth) return false;
    for (;;) {
        // Opened again each time: deleting while walking a folder can skip entries.
        File d = SD_MMC.open(dir);
        File e = d.openNextFile();
        if (!e) break;
        const String path = dir + "/" + e.name();
        const bool folder = e.isDirectory();
        e.close();
        d.close();
        if (!(folder ? remove_tree(path, depth + 1) : SD_MMC.remove(path))) return false;
    }
    return SD_MMC.rmdir(dir);
}

}  // namespace

bool storage_begin() {
    if (!SD_MMC.setPins(pins::SD_CLK, pins::SD_CMD, pins::SD_D0, pins::SD_D1, pins::SD_D2, pins::SD_D3)) {
        Serial.println("[sd] setPins failed");
        return false;
    }
    // mode1bit = false (4 bits), format_if_mount_failed = false: never touch the contents.
    g_ok = SD_MMC.begin("/sdcard", false, false, kFreqKhz);
    if (g_ok && SD_MMC.cardType() == CARD_NONE) {
        SD_MMC.end();
        g_ok = false;
    }
    if (!g_ok) Serial.println("[sd] no card or mount failed");
    return g_ok;
}

bool storage_ok() { return g_ok; }

String storage_read_text(const char* path, size_t max_bytes) {
    if (!g_ok) return "";
    File f = SD_MMC.open(path, FILE_READ);
    if (!f || f.isDirectory()) return "";
    String out;
    out.reserve(max_bytes < 512 ? max_bytes : 512);
    while (f.available() && out.length() < max_bytes) out += static_cast<char>(f.read());
    f.close();
    return out;
}

bool storage_write_text(const char* path, const char* text) {
    if (!g_ok) return false;
    const String full(path);
    for (int i = full.indexOf('/', 1); i > 0; i = full.indexOf('/', i + 1)) {
        const String dir = full.substring(0, i);
        if (!SD_MMC.exists(dir) && !SD_MMC.mkdir(dir)) return false;
    }
    File f = SD_MMC.open(path, FILE_WRITE);
    if (!f) return false;
    const size_t len = strlen(text);
    const bool ok = f.write(reinterpret_cast<const uint8_t*>(text), len) == len;
    f.close();
    return ok;
}

bool storage_remove(const char* path) { return g_ok && SD_MMC.remove(path); }

void storage_log_info() {
    if (!g_ok) {
        Serial.println("[sd] card=NONE");
        return;
    }
    g_used_mb = SD_MMC.usedBytes() >> 20;
    g_total_mb = SD_MMC.totalBytes() >> 20;
    Serial.printf("[sd] card=%s size=%.2f GB fs_total=%.2f GB fs_used=%.2f GB\n",
                  card_type_name(SD_MMC.cardType()), to_gb(SD_MMC.cardSize()), to_gb(SD_MMC.totalBytes()),
                  to_gb(SD_MMC.usedBytes()));
    File root = SD_MMC.open("/");
    if (!root) {
        Serial.println("[sd] cannot open /");
        return;
    }
    int n = 0;
    for (File e = root.openNextFile(); e; e = root.openNextFile()) {
        if (e.isDirectory()) {
            Serial.printf("[sd]   %s/\n", e.name());
        } else {
            Serial.printf("[sd]   %s  %u B\n", e.name(), (unsigned)e.size());
        }
        e.close();
        ++n;
    }
    root.close();
    Serial.printf("[sd] %d entries in /\n", n);
}

void storage_log_files() {
    if (!g_ok) {
        Serial.println("[sd] card=NONE");
        return;
    }
    uint32_t files = 0;
    uint64_t bytes = 0;
    log_files("", 0, files, bytes);
    Serial.printf("[sd] files=%u bytes=%llu used=%llu total=%llu\n", (unsigned)files, bytes, SD_MMC.usedBytes(),
                  SD_MMC.totalBytes());
}

bool storage_remove_folder(const char* name) {
    if (!g_ok || !card_folder_deletable(name)) return false;
    const String dir = String("/") + name;
    File d = SD_MMC.open(dir);
    const bool folder = d && d.isDirectory();
    d.close();
    return folder && remove_tree(dir, 0);
}

void storage_usage_mb(int& used, int& total) {
    used = g_used_mb;
    total = g_total_mb;
}

String storage_summary() {
    if (!g_ok) return "NO CARD";
    char buf[32];
    snprintf(buf, sizeof(buf), "%s %.1f GB", card_type_name(SD_MMC.cardType()), to_gb(SD_MMC.cardSize()));
    return String(buf);
}
