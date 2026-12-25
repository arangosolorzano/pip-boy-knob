#include "pc_link.h"

#include <Arduino.h>
#include <lwip/sockets.h>

#include "wifi_manager.h"

namespace {

int g_socket = -1;

bool open_socket() {
    static uint32_t last_try = 0;
    if (last_try && millis() - last_try < 5000) return false;
    last_try = millis();
    const int s = socket(AF_INET, SOCK_DGRAM, 0);
    if (s < 0) return false;
    sockaddr_in here = {};
    here.sin_family = AF_INET;
    here.sin_port = htons(kPcStatsPort);
    here.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(s, reinterpret_cast<sockaddr*>(&here), sizeof(here)) != 0) {
        close(s);
        Serial.println("[pc] figures port FAILED");
        return false;
    }
    g_socket = s;
    return true;
}

}  // namespace

bool pc_link_poll(PcStats& out) {
    if (!wifi_connected()) return false;  // the network stack may not have started yet
    if (g_socket < 0 && !open_socket()) return false;
    bool fresh = false;
    for (int i = 0; i < 8; ++i) {  // whatever piled up; the last one wins
        char buf[256];
        sockaddr_in from = {};
        socklen_t from_len = sizeof(from);
        const int n = recvfrom(g_socket, buf, sizeof(buf), MSG_DONTWAIT, reinterpret_cast<sockaddr*>(&from), &from_len);
        if (n < 0) break;
        if (!parse_pc_stats(buf, n, out)) continue;
        fresh = true;
        sendto(g_socket, kPcStatsAnswer, sizeof(kPcStatsAnswer) - 1, MSG_DONTWAIT, reinterpret_cast<sockaddr*>(&from),
               from_len);
    }
    return fresh;
}
