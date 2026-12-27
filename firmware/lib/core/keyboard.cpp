#include "keyboard.h"

#include <algorithm>
#include <array>

namespace {

constexpr int kCenter = 180, kRow = 52;
// The rows follow the circle: the wide ones in the middle, OK alone at the bottom.
constexpr int kLetterW[3] = {31, 37, 35}, kLetters[3] = {10, 9, 7};
constexpr int kSideW = 42;  // shift and delete

// Slots 0-9 first row, 10-18 second, 19-25 third.
constexpr const char* kPages[3] = {
    "qwertyuiopasdfghjklzxcvbnm",
    "1234567890@#$%&-_()*+.,!?/",
    "1234567890[]{}<>=\\|\"':;^`~",
};

std::array<KeyBox, Keyboard::kKeys> make_keys() {
    std::array<KeyBox, Keyboard::kKeys> k{};
    int n = 0, slot = 0;
    for (int r = 0; r < 3; ++r) {
        const int y = Keyboard::kTop + r * kRow, width = kLetters[r] * kLetterW[r];
        int x = kCenter - width / 2;
        if (r == 2) k[n++] = {KeyKind::Shift, x - kSideW, y, kSideW, kRow, 0};
        for (int i = 0; i < kLetters[r]; ++i, x += kLetterW[r]) k[n++] = {KeyKind::Char, x, y, kLetterW[r], kRow, slot++};
        if (r == 2) k[n++] = {KeyKind::Delete, x, y, kSideW, kRow, 0};
    }
    const int y = Keyboard::kTop + 3 * kRow;
    k[n++] = {KeyKind::Page, 46, y, 68, kRow, 0};
    k[n++] = {KeyKind::Space, 114, y, 132, kRow, 0};
    k[n++] = {KeyKind::Back, 246, y, 68, kRow, 0};
    k[n++] = {KeyKind::Ok, 115, y + kRow, 130, 48, 0};
    return k;
}

const std::array<KeyBox, Keyboard::kKeys> g_keys = make_keys();

}  // namespace

const KeyBox& Keyboard::key(int i) { return g_keys[i]; }

int Keyboard::key_at(int x, int y) {
    if (y < kTop) return -1;
    int best = -1, best_distance = 0;
    for (int i = 0; i < kKeys; ++i) {
        const KeyBox& b = g_keys[i];
        const int dx = std::max({b.x - x, 0, x - (b.x + b.w - 1)}), dy = std::max({b.y - y, 0, y - (b.y + b.h - 1)});
        const int d = dx * dx + dy * dy;
        if (best < 0 || d < best_distance) best = i, best_distance = d;
    }
    return best;
}

void Keyboard::open(const std::string& text, size_t max) {
    clear();
    max_ = max;
    text_.reserve(max);  // no copies of a password left behind while typing
    text_ = text.substr(0, max);
    cursor_ = text_.size();
    page_ = 0;
    shift_ = Shift::Off;
}

void Keyboard::clear() {
    std::fill(text_.begin(), text_.end(), '\0');
    text_.clear();
    cursor_ = 0;
}

char Keyboard::character(int i) const {
    if (i < 0 || i >= kKeys || g_keys[i].kind != KeyKind::Char) return 0;
    const char c = kPages[page_][g_keys[i].slot];
    return page_ == 0 && shifted() ? static_cast<char>(c - 'a' + 'A') : c;
}

void Keyboard::type(char c) {
    if (text_.size() >= max_) return;
    text_.insert(cursor_++, 1, c);
}

KeyKind Keyboard::press(int i) {
    if (i < 0 || i >= kKeys) return KeyKind::None;
    const KeyKind kind = g_keys[i].kind;
    switch (kind) {
        case KeyKind::Char:
            type(character(i));
            if (shift_ == Shift::Once) shift_ = Shift::Off;
            break;
        case KeyKind::Space: type(' '); break;
        case KeyKind::Delete:
            if (cursor_ > 0) text_.erase(--cursor_, 1);
            break;
        case KeyKind::Shift:
            if (page_ > 0) page_ = 3 - page_;  // the other page of symbols
            else shift_ = shift_ == Shift::Off ? Shift::Once : shift_ == Shift::Once ? Shift::Locked : Shift::Off;
            break;
        case KeyKind::Page:
            page_ = page_ == 0 ? 1 : 0;
            shift_ = Shift::Off;
            break;
        default: break;
    }
    return kind;
}

void Keyboard::move(int steps) {
    const int to = static_cast<int>(cursor_) + steps;
    cursor_ = static_cast<size_t>(std::clamp(to, 0, static_cast<int>(text_.size())));
}

std::string Keyboard::visible(size_t columns, size_t& cursor_column) const {
    const size_t start = cursor_ >= columns ? cursor_ - columns + 1 : 0;
    cursor_column = cursor_ - start;
    return text_.substr(start, columns);
}
