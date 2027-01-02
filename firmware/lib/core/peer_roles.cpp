#include "peer_roles.h"

PeerRoles::Peer* PeerRoles::find(uint16_t handle) {
    if (handle == kNone) return nullptr;
    for (Peer& p : peers_) {
        if (p.handle == handle) return &p;
    }
    return nullptr;
}

bool PeerRoles::promote(const Peer& p) {
    if (phone_ != kNone || !p.paired || !p.chronos) return false;
    phone_ = p.handle;
    return true;
}

void PeerRoles::connected(uint16_t handle, uint32_t now_ms) {
    disconnected(handle);
    for (Peer& p : peers_) {
        if (p.handle != kNone) continue;
        p.handle = handle;
        p.since_ms = now_ms;
        return;
    }
}

void PeerRoles::disconnected(uint16_t handle) {
    if (Peer* p = find(handle)) *p = Peer();
    if (phone_ == handle) phone_ = kNone;
}

bool PeerRoles::paired(uint16_t handle, bool known_phone, bool known_pc, bool phone_exists) {
    Peer* p = find(handle);
    if (!p) return false;
    p->paired = true;
    p->known_phone = known_phone;
    if (known_pc) p->hid = true;
    p->only_pc = known_pc && !known_phone && phone_exists;
    return promote(*p);
}

bool PeerRoles::uses_chronos(uint16_t handle) {
    Peer* p = find(handle);
    if (!p || p->only_pc) return false;
    p->chronos = true;
    return promote(*p);
}

void PeerRoles::uses_hid(uint16_t handle, bool on) {
    if (Peer* p = find(handle)) p->hid = on;
}

uint16_t PeerRoles::pc() const {
    for (const Peer& p : peers_) {
        if (p.handle != kNone && p.paired && p.hid && !p.chronos && !p.known_phone) return p.handle;
    }
    return kNone;
}

uint16_t PeerRoles::expired(uint32_t now_ms) const {
    for (const Peer& p : peers_) {
        if (p.handle != kNone && !p.paired && now_ms - p.since_ms > kPairMs) return p.handle;
    }
    return kNone;
}

bool PeerRoles::pairing() const {
    for (const Peer& p : peers_) {
        if (p.handle != kNone && !p.paired) return true;
    }
    return false;
}

int PeerRoles::count() const {
    int n = 0;
    for (const Peer& p : peers_) n += p.handle != kNone;
    return n;
}
