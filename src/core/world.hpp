#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "pattern.hpp"
#include "rule.hpp"

namespace life {

class World {
public:
    static constexpr int kMinSize = 8;
    static constexpr int kMaxSize = 1024;

    World(int width, int height);

    int width() const { return width_; }
    int height() const { return height_; }

    bool wrap() const { return wrap_; }
    void setWrap(bool wrap);

    const Rule& rule() const { return rule_; }
    void setRule(const Rule& rule) { rule_ = rule; }

    bool inside(int x, int y) const { return x >= 0 && y >= 0 && x < width_ && y < height_; }
    bool alive(int x, int y) const { return cells_[index(x, y)] != 0; }

    std::uint16_t age(int x, int y) const { return ages_[index(x, y)]; }

    void set(int x, int y, bool alive);

    void stamp(const Pattern& pattern, int x, int y);

    void clear();

    void randomize(double density, std::uint32_t seed);

    void resize(int width, int height);

    void step();

    std::uint64_t generation() const { return generation_; }
    std::size_t population() const { return population_; }

    std::uint64_t revision() const { return revision_; }

private:
    std::size_t index(int x, int y) const {
        return static_cast<std::size_t>(y) * static_cast<std::size_t>(width_) +
               static_cast<std::size_t>(x);
    }
    void touch() { ++revision_; }

    int width_;
    int height_;
    bool wrap_ = true;
    Rule rule_ = Rule::conway();

    std::vector<std::uint8_t> cells_;
    std::vector<std::uint8_t> next_;
    std::vector<std::uint16_t> ages_;

    std::uint64_t generation_ = 0;
    std::size_t population_ = 0;
    std::uint64_t revision_ = 0;
};

}
