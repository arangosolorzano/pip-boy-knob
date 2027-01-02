#pragma once
#include <Arduino.h>

// microSD card over 4-bit SDMMC (pins::SD_*), mounted at /sdcard at 20 MHz like the factory
// firmware. Never formats: if mounting fails, storage_ok() stays false and boot continues.
bool storage_begin();
bool storage_ok();

// Reads a whole text file, up to max_bytes. Returns "" if there is no card or the file is missing.
String storage_read_text(const char* path, size_t max_bytes);

// Writes the whole file, creating missing folders. false if there is no card or it failed.
bool storage_write_text(const char* path, const char* text);
bool storage_remove(const char* path);

// Writes the card type, capacity, used space and root listing to Serial.
void storage_log_info();

// Writes every file on the card to Serial, with its size, and the total.
void storage_log_files();

// Deletes a folder of the root with everything in it. Refuses /pipboy (see card_folder.h).
bool storage_remove_folder(const char* name);

// Used and total space, measured at start: on a large card it takes a while. Zeros without a card.
void storage_usage_mb(int& used, int& total);

// Short summary for the screen, e.g. "SDHC 29.7 GB" or "NO CARD".
String storage_summary();
