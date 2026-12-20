#include "rule.hpp"

#include <cctype>

namespace life {

Rule Rule::conway() {
    Rule rule;
    rule.birth[3] = true;
    rule.survival[2] = true;
    rule.survival[3] = true;
    return rule;
}

std::optional<Rule> Rule::parse(std::string_view text) {
    Rule rule;
    bool seenBirth = false;
    bool seenSurvival = false;
    std::array<bool, 9>* current = nullptr;

    for (char raw : text) {
        const char c = static_cast<char>(std::toupper(static_cast<unsigned char>(raw)));
        if (c == ' ' || c == '\t') {
            continue;
        }
        if (c == 'B') {
            if (seenBirth) return std::nullopt;
            seenBirth = true;
            current = &rule.birth;
        } else if (c == 'S') {
            if (seenSurvival) return std::nullopt;
            seenSurvival = true;
            current = &rule.survival;
        } else if (c == '/') {
            current = nullptr;
        } else if (c >= '0' && c <= '8' && current != nullptr) {
            (*current)[c - '0'] = true;
        } else {
            return std::nullopt;
        }
    }

    if (!seenBirth || !seenSurvival) {
        return std::nullopt;
    }
    return rule;
}

std::string Rule::toString() const {
    std::string result = "B";
    for (int n = 0; n <= 8; ++n) {
        if (birth[n]) result += static_cast<char>('0' + n);
    }
    result += "/S";
    for (int n = 0; n <= 8; ++n) {
        if (survival[n]) result += static_cast<char>('0' + n);
    }
    return result;
}

std::span<const RulePreset> rulePresets() {
    static constexpr RulePreset presets[] = {
        {"Жизнь Конвея", "B3/S23"},
        {"HighLife (есть репликатор)", "B36/S23"},
        {"Семена (взрывной рост)", "B2/S"},
        {"День и ночь", "B3678/S34678"},
        {"Лабиринт", "B3/S12345"},
        {"Жизнь без смерти", "B3/S012345678"},
        {"Репликатор", "B1357/S1357"},
        {"Коралл", "B3/S45678"},
    };
    return presets;
}

}
