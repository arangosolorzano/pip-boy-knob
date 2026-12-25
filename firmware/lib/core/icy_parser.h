#pragma once
#include <stddef.h>
#include <stdint.h>

#include <functional>
#include <string>

// Internet radio streams carry the song title inside the audio: every `interval` bytes there is one byte with
// the length of a text block, in units of 16. This separates the two. interval 0 = the stream has no titles.
class IcyParser {
public:
    using Sink = std::function<void(const uint8_t* data, size_t n)>;
    explicit IcyParser(size_t interval) : interval_(interval), audio_left_(interval) {}
    void feed(const uint8_t* data, size_t n, const Sink& audio);
    bool take_title(std::string& out);  // true once per title received

private:
    void read_title();
    size_t interval_, audio_left_, text_left_ = 0;
    std::string text_, title_;
    bool new_title_ = false;
};
