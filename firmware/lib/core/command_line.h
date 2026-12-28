#pragma once
#include <stddef.h>

#include <string>

// Commands over the USB cable, one per line: "@name\n". Anything else is ignored, so that lost or stray bytes (half a
// settings file, for example) are never taken for a command.
class CommandLine {
public:
    static constexpr size_t kMax = 240;

    // True when a line is complete: `command` is what follows the "@".
    bool feed(char c, std::string& command);

private:
    std::string line_;
    bool bad_ = false;  // until the next line
};
