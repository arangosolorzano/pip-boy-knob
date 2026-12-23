#include <unity.h>
#include "pins.h"

void setUp() {}
void tearDown() {}

// No exclusive pin may be repeated.
void test_no_duplicate_exclusive_pins() {
    const int n = sizeof(pins::ALL_EXCLUSIVE) / sizeof(pins::ALL_EXCLUSIVE[0]);
    for (int i = 0; i < n; ++i)
        for (int j = i + 1; j < n; ++j)
            TEST_ASSERT_NOT_EQUAL_MESSAGE(pins::ALL_EXCLUSIVE[i], pins::ALL_EXCLUSIVE[j], "duplicate pin");
}

// No SD pin may fall on the LCD QSPI bus.
void test_sd_not_on_lcd_bus() {
    const int sd[] = {pins::SD_CLK, pins::SD_CMD, pins::SD_D0, pins::SD_D1, pins::SD_D2, pins::SD_D3};
    for (int p : sd)
        for (int l : pins::LCD_BUS)
            TEST_ASSERT_NOT_EQUAL_MESSAGE(l, p, "SD on the LCD bus");
}

// Values taken from the factory firmware of the real unit (not from the V1.0/V2.0 schematics).
void test_display_pins_match_factory_firmware() {
    TEST_ASSERT_EQUAL(11, pins::LCD_SCK);
    TEST_ASSERT_EQUAL(12, pins::LCD_CS);
    TEST_ASSERT_EQUAL(13, pins::LCD_D0);
    TEST_ASSERT_EQUAL(14, pins::LCD_D1);
    TEST_ASSERT_EQUAL(15, pins::LCD_D2);
    TEST_ASSERT_EQUAL(16, pins::LCD_D3);
    TEST_ASSERT_EQUAL(17, pins::LCD_RST);
    TEST_ASSERT_EQUAL(21, pins::LCD_BL);
}

void test_input_pins_match_factory_firmware() {
    TEST_ASSERT_EQUAL(9, pins::TP_SDA);
    TEST_ASSERT_EQUAL(10, pins::TP_SCL);
    TEST_ASSERT_EQUAL(7, pins::TP_INT);
    TEST_ASSERT_EQUAL(8, pins::TP_RST);
    TEST_ASSERT_EQUAL(1, pins::ENC_A);
    TEST_ASSERT_EQUAL(2, pins::ENC_B);
}

void test_sd_pins_match_factory_firmware() {
    TEST_ASSERT_EQUAL(39, pins::SD_CLK);
    TEST_ASSERT_EQUAL(38, pins::SD_CMD);
    TEST_ASSERT_EQUAL(40, pins::SD_D0);
    TEST_ASSERT_EQUAL(41, pins::SD_D1);
    TEST_ASSERT_EQUAL(48, pins::SD_D2);
    TEST_ASSERT_EQUAL(47, pins::SD_D3);
}

void test_audio_power_led_pins_match_factory_firmware() {
    TEST_ASSERT_EQUAL(3, pins::I2S_BCK);
    TEST_ASSERT_EQUAL(45, pins::I2S_WS);
    TEST_ASSERT_EQUAL(42, pins::I2S_DOUT);
    TEST_ASSERT_EQUAL(46, pins::I2S_SWITCH);
    TEST_ASSERT_EQUAL(5, pins::MIC_CLK);
    TEST_ASSERT_EQUAL(4, pins::MIC_DATA);
    TEST_ASSERT_EQUAL(6, pins::BAT_ADC);
    TEST_ASSERT_EQUAL(0, pins::LED_DATA);
}

// The S3 factory firmware uses no UART to the classic ESP32: no pins assigned.
void test_coprocessor_uart_unassigned() {
    TEST_ASSERT_EQUAL(-1, pins::COPROC_TX);
    TEST_ASSERT_EQUAL(-1, pins::COPROC_RX);
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_no_duplicate_exclusive_pins);
    RUN_TEST(test_sd_not_on_lcd_bus);
    RUN_TEST(test_display_pins_match_factory_firmware);
    RUN_TEST(test_input_pins_match_factory_firmware);
    RUN_TEST(test_sd_pins_match_factory_firmware);
    RUN_TEST(test_audio_power_led_pins_match_factory_firmware);
    RUN_TEST(test_coprocessor_uart_unassigned);
    return UNITY_END();
}
