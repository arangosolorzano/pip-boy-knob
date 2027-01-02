#pragma once

// Who may sign the firmware this knob installs by itself. The private half is outside the project: whoever publishes
// their own firmware makes another pair (firmware/tools/release.py) and changes this and the address in update_client.cpp.
constexpr char kUpdateKey[] =
    "-----BEGIN PUBLIC KEY-----\n"
    "MFkwEwYHKoZIzj0CAQYIKoZIzj0DAQcDQgAEYCOLAinjPAKG8xGctSe4cc+aXEHc\n"
    "7SdXnTZaCYnemgIW8Rxr3GB4UU9XfHOqngfxnW12s88CUj9IH29lC17lVA==\n"
    "-----END PUBLIC KEY-----\n";
