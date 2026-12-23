#include "storage.h"

#include <FS.h>
#include <SD_MMC.h>

#include "pins.h"

namespace {

constexpr int kFreqKhz = SDMMC_FREQ_DEFAULT;  // 20 MHz, as in the factory firmware
bool g_ok = false;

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

String storage_summary() {
    if (!g_ok) return "NO CARD";
    char buf[32];
    snprintf(buf, sizeof(buf), "%s %.1f GB", card_type_name(SD_MMC.cardType()), to_gb(SD_MMC.cardSize()));
    return String(buf);
}
