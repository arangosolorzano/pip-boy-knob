#pragma once
#include <stddef.h>

#include <string>

// On-screen keyboard for the round 360x360 screen: the top quarter shows the text, the other three hold the keys.
// Pure logic: where the keys are, what they type and the text being edited. ASCII only.
enum class KeyKind { None, Char, Shift, Delete, Page, Space, Back, Ok };

struct KeyBox {
    KeyKind kind;
    int x, y, w, h;
    int slot;  // position within the 26 characters of the page (Char only)
};

class Keyboard {
public:
    static constexpr int kTop = 90;  // the keys start here
    static constexpr int kKeys = 26 + 6;
    static const KeyBox& key(int index);
    static int key_at(int x, int y);  // the closest key, so there are no dead gaps; -1 above the keys

    void open(const std::string& text, size_t max);
    KeyKind press(int index);  // types, deletes or changes page; Back and Ok are up to the caller
    void move(int steps);      // cursor

    char character(int index) const;  // what that key types now
    bool letters() const { return page_ == 0; }
    bool shifted() const { return shift_ != Shift::Off; }
    bool locked() const { return shift_ == Shift::Locked; }
    int page() const { return page_; }  // 0 letters, 1 and 2 numbers and symbols

    const std::string& text() const { return text_; }
    size_t cursor() const { return cursor_; }
    void clear();  // overwrites the text: it may be a password
    // The part of the text that fits in that many columns, always with the cursor in sight.
    std::string visible(size_t columns, size_t& cursor_column) const;

private:
    enum class Shift { Off, Once, Locked };
    void type(char c);

    std::string text_;
    size_t cursor_ = 0, max_ = 0;
    int page_ = 0;
    Shift shift_ = Shift::Off;
};
