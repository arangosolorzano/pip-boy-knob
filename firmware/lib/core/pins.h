// ESP32-S3R8 pinout on the JC3636K518C / Waveshare ESP32-S3-Knob-Touch-LCD-1.8.
//
// SOURCE: factory firmware of the real unit (PROJECT_N7_IDF, IDF v5.5.1, 13 Jan 2026),
// recovered by disassembling a full flash backup.
// The unit is a hardware revision NEWER than the V1.0/V2.0 schematics in the
// documentation: do NOT use those schematics or the demo's pincfg.h (with them the screen
// stays black).
//
// A value of -1 means the signal is not assigned on the S3 (the factory firmware does not use it).
#pragma once

namespace pins {

// ST77916 LCD over QSPI (360x360) — scr_lvgl_init(): spi_bus_config_t + panel_io_spi_config_t
constexpr int LCD_SCK = 11;
constexpr int LCD_CS  = 12;
constexpr int LCD_D0  = 13;
constexpr int LCD_D1  = 14;
constexpr int LCD_D2  = 15;
constexpr int LCD_D3  = 16;
constexpr int LCD_RST = 17;
constexpr int LCD_BL  = 21;   // LEDC 25 kHz, 10 bits, active high

// I2C bus 0 (internal pull-up): shared by the CST816 touch (0x15) and the DRV2605 haptics (0x5A).
constexpr int TP_SDA = 9;
constexpr int TP_SCL = 10;
constexpr int TP_INT = 7;
constexpr int TP_RST = 8;

// Knob — iot_knob_create({gpio_encoder_a = 1, gpio_encoder_b = 2}). It is NOT quadrature: it is two
// active-low switches with pull-up; each clockwise click gives a pulse on ENC_A and each
// counterclockwise one on ENC_B (see switch_knob.h and docs/hardware-notes.md).
constexpr int ENC_A = 1;
constexpr int ENC_B = 2;

// microSD over 4-bit SDMMC — SD_MMC.setPins(clk, cmd, d0, d1, d2, d3), 20 MHz
constexpr int SD_CLK = 39;
constexpr int SD_CMD = 38;
constexpr int SD_D0  = 40;
constexpr int SD_D1  = 41;
constexpr int SD_D2  = 48;
constexpr int SD_D3  = 47;

// PCM5100A DAC over standard I2S (TX, 48 kHz, no MCLK) — i2s_std_gpio_config_t at 0x4200ed50
constexpr int I2S_BCK  = 3;
constexpr int I2S_WS   = 45;
constexpr int I2S_DOUT = 42;
// I2S bus selector of the DAC (S3 ↔ classic ESP32): output, level set by the active audio source.
constexpr int I2S_SWITCH = 46;

// PDM microphone (mono RX) — i2s_channel_init_pdm_rx_mode at 0x42028a90
constexpr int MIC_CLK  = 5;
constexpr int MIC_DATA = 4;

// Battery — adc_oneshot_io_to_channel(6) + adc_battery_estimation; 1:2 divider (mV read × 2)
constexpr int BAT_ADC = 6;

// WS2812 LED strip (12 LEDs, led_strip over RMT); may not be fitted on every unit.
constexpr int LED_DATA = 0;

// The S3 factory firmware opens no UART to the classic ESP32 (there is no uart_set_pin).
constexpr int COPROC_TX = -1;
constexpr int COPROC_RX = -1;

// CAREFUL: 0, 3, 45 and 46 are S3 strapping pins. Do not force their level during reset.

// Verified pins with exclusive use (none may be repeated).
constexpr int ALL_EXCLUSIVE[] = {
    LCD_SCK, LCD_CS, LCD_D0, LCD_D1, LCD_D2, LCD_D3, LCD_RST, LCD_BL,
    TP_SDA, TP_SCL, TP_INT, TP_RST,
    ENC_A, ENC_B,
    SD_CLK, SD_CMD, SD_D0, SD_D1, SD_D2, SD_D3,
    I2S_BCK, I2S_WS, I2S_DOUT, I2S_SWITCH,
    MIC_CLK, MIC_DATA,
    BAT_ADC,
    LED_DATA,
};

// LCD QSPI bus signals.
constexpr int LCD_BUS[] = {LCD_SCK, LCD_CS, LCD_D0, LCD_D1, LCD_D2, LCD_D3};

}  // namespace pins
