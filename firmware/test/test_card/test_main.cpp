#include <unity.h>

#include "card_folder.h"

void setUp() {}
void tearDown() {}

void test_a_plain_folder_can_be_deleted() {
    TEST_ASSERT_TRUE(card_folder_deletable("mjpeg"));
    TEST_ASSERT_TRUE(card_folder_deletable("night7"));
}

void test_our_own_folder_is_never_deleted() {
    TEST_ASSERT_FALSE(card_folder_deletable("pipboy"));
    TEST_ASSERT_FALSE(card_folder_deletable("PipBoy"));  // FAT ignores case
    TEST_ASSERT_FALSE(card_folder_deletable("pipboy."));  // FAT drops trailing dots and spaces
    TEST_ASSERT_FALSE(card_folder_deletable("pipboy "));
}

void test_paths_and_empty_names_are_refused() {
    TEST_ASSERT_FALSE(card_folder_deletable(nullptr));
    TEST_ASSERT_FALSE(card_folder_deletable(""));
    TEST_ASSERT_FALSE(card_folder_deletable("/"));
    TEST_ASSERT_FALSE(card_folder_deletable("pic/a"));
    TEST_ASSERT_FALSE(card_folder_deletable("pic\\a"));
    TEST_ASSERT_FALSE(card_folder_deletable("."));
    TEST_ASSERT_FALSE(card_folder_deletable(".."));
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_a_plain_folder_can_be_deleted);
    RUN_TEST(test_our_own_folder_is_never_deleted);
    RUN_TEST(test_paths_and_empty_names_are_refused);
    return UNITY_END();
}
