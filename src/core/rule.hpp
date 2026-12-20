#pragma once

#include <array>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace life {

struct Rule {
    std::array<bool, 9> birth{};
    std::array<bool, 9> survival{};

    static Rule conway();

    static std::optional<Rule> parse(std::string_view text);

    std::string toString() const;

    bool nextState(bool alive, int neighbours) const {
        return alive ? survival[neighbours] : birth[neighbours];
    }

    friend bool operator==(const Rule&, const Rule&) = default;
};

struct RulePreset {
    const char* name;
    const char* notation;
};

std::span<const RulePreset> rulePresets();

}
