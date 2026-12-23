#include "i18n.h"

#include <atomic>

namespace {

const char* const kTexts[][static_cast<int>(Lang::Count)] = {
#define X(id, en, es) {en, es},
    I18N_TEXTS(X)
#undef X
};

std::atomic<Lang> g_lang{Lang::En};

}  // namespace

Lang language() { return g_lang; }
void set_language(Lang l) { g_lang = l; }
Lang parse_language(const std::string& code) { return code == "es" || code == "ES" ? Lang::Es : Lang::En; }
const char* tr(Txt id) { return kTexts[static_cast<int>(id)][static_cast<int>(language())]; }

std::string tr_item(Txt list, int index) {
    if (index < 0) return "";
    const std::string s = tr(list);
    size_t start = 0;
    for (; index > 0; --index) {
        start = s.find('|', start);
        if (start == std::string::npos) return "";
        ++start;
    }
    return s.substr(start, s.find('|', start) - start);
}
