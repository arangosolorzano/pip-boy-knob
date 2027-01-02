#pragma once
#include <stdint.h>

// Which Bluetooth connection is the phone and which one is a PC. Both look the same when they connect: the phone
// is the one that talks to the Chronos service, a PC only uses the media remote (HID). Android can use the
// remote too, so a known phone never counts as a PC.
class PeerRoles {
public:
    static constexpr uint16_t kNone = 0xFFFF;
    static constexpr uint32_t kPairMs = 45000;

    void connected(uint16_t handle, uint32_t now_ms);
    void disconnected(uint16_t handle);
    // phone_exists: the knob has a phone, which may be away. Then a known PC can never take its place, so that no
    // program there can read what is for the phone or change the knob.
    // True if it has just become the phone. A known PC counts as using the remote: it does not subscribe again.
    bool paired(uint16_t handle, bool known_phone, bool known_pc = false, bool phone_exists = false);
    bool uses_chronos(uint16_t handle);              // same
    void uses_hid(uint16_t handle, bool on);

    uint16_t phone() const { return phone_; }
    uint16_t pc() const;
    uint16_t expired(uint32_t now_ms) const;  // connected without pairing for too long
    bool pairing() const;                     // someone is connected and not paired yet
    int count() const;

private:
    struct Peer {
        uint16_t handle = kNone;
        uint32_t since_ms = 0;
        bool paired = false, chronos = false, hid = false, known_phone = false, only_pc = false;
    };
    static constexpr int kMax = 4;
    Peer* find(uint16_t handle);
    bool promote(const Peer& p);
    Peer peers_[kMax];
    uint16_t phone_ = kNone;
};
