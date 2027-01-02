// Tests for telling the phone and the PC apart among the Bluetooth connections (lib/core/peer_roles).
#include <unity.h>

#include "peer_roles.h"

constexpr uint16_t kNone = PeerRoles::kNone;

void setUp() {}
void tearDown() {}

void test_phone_needs_pairing_and_chronos() {
    PeerRoles r;
    r.connected(1, 0);
    TEST_ASSERT_FALSE(r.uses_chronos(1));  // subscribed before pairing
    TEST_ASSERT_EQUAL(kNone, r.phone());
    TEST_ASSERT_TRUE(r.paired(1, false));
    TEST_ASSERT_EQUAL(1, r.phone());
    TEST_ASSERT_FALSE(r.uses_chronos(1));  // already the phone: announced only once
}
void test_pc_first_does_not_take_the_phone_role() {
    PeerRoles r;
    r.connected(1, 0);
    TEST_ASSERT_FALSE(r.paired(1, false));
    r.uses_hid(1, true);
    r.connected(2, 0);
    r.paired(2, false);
    TEST_ASSERT_TRUE(r.uses_chronos(2));
    TEST_ASSERT_EQUAL(2, r.phone());
    TEST_ASSERT_EQUAL(1, r.pc());
}
void test_unpaired_pc_gets_nothing() {
    PeerRoles r;
    r.connected(1, 0);
    r.uses_hid(1, true);
    TEST_ASSERT_EQUAL(kNone, r.pc());
    r.paired(1, false);
    TEST_ASSERT_EQUAL(1, r.pc());
    r.uses_hid(1, false);
    TEST_ASSERT_EQUAL(kNone, r.pc());
}
void test_phone_is_never_a_pc() {
    PeerRoles r;
    r.connected(1, 0);  // Android also subscribes to the media remote
    r.uses_hid(1, true);
    r.paired(1, false);
    r.uses_chronos(1);
    TEST_ASSERT_EQUAL(kNone, r.pc());
    PeerRoles known;  // the known phone with the Chronos app closed
    known.connected(1, 0);
    known.uses_hid(1, true);
    known.paired(1, true);
    TEST_ASSERT_EQUAL(kNone, known.pc());
}
void test_known_pc_needs_no_new_subscription() {
    PeerRoles r;
    r.connected(1, 0);  // on reconnecting, Windows does not subscribe again
    r.paired(1, false, true);
    TEST_ASSERT_EQUAL(1, r.pc());
    r.uses_chronos(1);  // it was the phone after all
    TEST_ASSERT_EQUAL(kNone, r.pc());
    TEST_ASSERT_EQUAL(1, r.phone());
}
void test_a_known_pc_cannot_pass_for_the_phone() {
    PeerRoles r;
    r.connected(1, 0);
    r.paired(1, false, true, true);  // the phone is another device, and is away
    TEST_ASSERT_FALSE(r.uses_chronos(1));
    TEST_ASSERT_EQUAL(PeerRoles::kNone, r.phone());
    TEST_ASSERT_EQUAL(1, r.pc());  // it is still the PC
    r.connected(2, 0);
    r.paired(2, true, false, true);
    TEST_ASSERT_TRUE(r.uses_chronos(2));
}

void test_disconnecting_frees_the_role() {
    PeerRoles r;
    r.connected(1, 0);
    r.paired(1, false);
    r.uses_chronos(1);
    r.disconnected(1);
    TEST_ASSERT_EQUAL(kNone, r.phone());
    TEST_ASSERT_EQUAL(0, r.count());
    r.connected(1, 0);  // handles are reused: nothing may be left over
    TEST_ASSERT_FALSE(r.paired(1, false));
    TEST_ASSERT_EQUAL(kNone, r.phone());
}
void test_expires_only_without_pairing() {
    PeerRoles r;
    r.connected(1, 1000);
    TEST_ASSERT_TRUE(r.pairing());
    TEST_ASSERT_EQUAL(kNone, r.expired(1000 + PeerRoles::kPairMs));
    TEST_ASSERT_EQUAL(1, r.expired(1001 + PeerRoles::kPairMs));
    r.paired(1, false);
    TEST_ASSERT_FALSE(r.pairing());
    TEST_ASSERT_EQUAL(kNone, r.expired(1001 + PeerRoles::kPairMs));
}
void test_unknown_handle_is_ignored() {
    PeerRoles r;
    TEST_ASSERT_FALSE(r.paired(9, false));
    TEST_ASSERT_FALSE(r.uses_chronos(9));
    r.uses_hid(9, true);
    r.disconnected(9);
    TEST_ASSERT_EQUAL(0, r.count());
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_phone_needs_pairing_and_chronos);
    RUN_TEST(test_pc_first_does_not_take_the_phone_role);
    RUN_TEST(test_unpaired_pc_gets_nothing);
    RUN_TEST(test_phone_is_never_a_pc);
    RUN_TEST(test_known_pc_needs_no_new_subscription);
    RUN_TEST(test_a_known_pc_cannot_pass_for_the_phone);
    RUN_TEST(test_disconnecting_frees_the_role);
    RUN_TEST(test_expires_only_without_pairing);
    RUN_TEST(test_unknown_handle_is_ignored);
    return UNITY_END();
}
