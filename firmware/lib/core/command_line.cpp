#include "command_line.h"

bool CommandLine::feed(char c, std::string& command) {
    if (c == '\n') {
        const bool ok = !bad_ && line_.size() > 1;
        if (ok) command = line_.substr(1);
        line_.clear();
        bad_ = false;
        return ok;
    }
    if (c == '\r' || bad_) return false;
    bad_ = c < ' ' || c > '~' || line_.size() > kMax || (line_.empty() && c != '@');
    if (!bad_) line_ += c;
    return false;
}
