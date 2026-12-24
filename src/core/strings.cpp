#include "strings.hpp"

namespace {

const char* const kStrings[][kLanguageCount] = {
#define X(name, en, fr, es) {en, fr, es},
    PORT_STRINGS(X)
#undef X
};

Language current = Language::English;

} // namespace

void setLanguage(Language language) { current = language; }
Language language() { return current; }

const char* languageCode(Language language) {
    switch (language) {
    case Language::French: return "fr";
    case Language::Spanish: return "es";
    default: return "en";
    }
}

const char* rawString(Str id, Language language) { return kStrings[static_cast<int>(id)][static_cast<int>(language)]; }

std::string tr(Str id, std::initializer_list<std::string> args) {
    std::string out;
    for (const char* p = rawString(id, current); *p; ++p) {
        const size_t index = p[0] == '{' && p[1] >= '0' && p[1] <= '9' && p[2] == '}' ? p[1] - '0' : args.size();
        if (index < args.size()) {
            out += args.begin()[index];
            p += 2;
        } else {
            out += *p;
        }
    }
    return out;
}
