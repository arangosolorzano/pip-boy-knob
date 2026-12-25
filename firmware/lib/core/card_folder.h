#pragma once
#include <cctype>
#include <cstring>

// Whether a folder in the root of the SD card may be deleted by command: a single name, never a path
// and never ours. FAT ignores case and trailing dots and spaces, so names ending in those are refused.
inline bool card_folder_deletable(const char* name) {
    if (!name || !*name || strpbrk(name, "/\\")) return false;
    const char last = name[strlen(name) - 1];
    if (last == '.' || last == ' ') return false;
    const char* ours = "pipboy";
    while (*name && tolower(static_cast<unsigned char>(*name)) == *ours) ++name, ++ours;
    return *name || *ours;
}
