#pragma once
#include <stdint.h>

#include <string>

// Page on which the owner enters the AI key from a phone or a computer. The code on the knob's screen proves that
// whoever sends it is in front of it.
class SetupCode {
public:
    explicit SetupCode(uint32_t random);
    const std::string& text() const { return text_; }  // six digits
    bool check(const std::string& s);                  // after 5 wrong ones it only answers no
    bool locked() const { return wrong_ >= 5; }

private:
    std::string text_;
    int wrong_ = 0;
};

std::string form_field(const std::string& body, const std::string& name);  // of a submitted web form; "" if missing
std::string clean_ai_key(const std::string& s);  // without spaces around; "" if it cannot be a key
