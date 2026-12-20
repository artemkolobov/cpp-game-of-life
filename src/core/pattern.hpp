#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace life {

class Pattern {
public:
    Pattern() = default;
    Pattern(int width, int height);

    int width() const { return width_; }
    int height() const { return height_; }

    bool alive(int x, int y) const { return cells_[index(x, y)] != 0; }
    void set(int x, int y, bool alive) { cells_[index(x, y)] = alive ? 1 : 0; }

    std::size_t population() const;

    Pattern rotatedClockwise() const;

    static std::optional<Pattern> fromRle(std::string_view text);

    friend bool operator==(const Pattern&, const Pattern&) = default;

private:
    std::size_t index(int x, int y) const {
        return static_cast<std::size_t>(y) * static_cast<std::size_t>(width_) +
               static_cast<std::size_t>(x);
    }

    int width_ = 0;
    int height_ = 0;
    std::vector<std::uint8_t> cells_;
};

struct BuiltinPattern {
    const char* name;
    const char* description;
    const char* rle;
};

std::span<const BuiltinPattern> builtinPatterns();

}
