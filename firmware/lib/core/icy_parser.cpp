#include "icy_parser.h"

void IcyParser::feed(const uint8_t* data, size_t n, const Sink& audio) {
    if (interval_ == 0) {
        audio(data, n);
        return;
    }
    while (n > 0) {
        size_t used = 1;
        if (text_left_ > 0) {
            used = n < text_left_ ? n : text_left_;
            text_.append(reinterpret_cast<const char*>(data), used);
            text_left_ -= used;
            if (text_left_ == 0) read_title();
        } else if (audio_left_ > 0) {
            used = n < audio_left_ ? n : audio_left_;
            audio(data, used);
            audio_left_ -= used;
        } else {  // the length byte
            text_left_ = data[0] * 16u;
            text_.clear();
            audio_left_ = interval_;
        }
        data += used;
        n -= used;
    }
}

void IcyParser::read_title() {
    static const std::string kKey = "StreamTitle='";
    const size_t from = text_.find(kKey);
    if (from == std::string::npos) return;
    const size_t start = from + kKey.size();
    const size_t end = text_.find("';", start);  // a title may contain apostrophes
    if (end == std::string::npos) return;
    title_ = text_.substr(start, end - start);
    new_title_ = true;
}

bool IcyParser::take_title(std::string& out) {
    if (!new_title_) return false;
    new_title_ = false;
    out = title_;
    return true;
}
