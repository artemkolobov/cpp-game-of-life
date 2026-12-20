#include "world.hpp"

#include <algorithm>
#include <random>
#include <utility>

namespace life {

namespace {

int clampSize(int size) {
    return std::clamp(size, World::kMinSize, World::kMaxSize);
}

int wrapIndex(int value, int size) {
    const int r = value % size;
    return r < 0 ? r + size : r;
}

}

World::World(int width, int height)
    : width_(clampSize(width)),
      height_(clampSize(height)),
      cells_(static_cast<std::size_t>(width_) * static_cast<std::size_t>(height_), 0),
      next_(cells_.size(), 0),
      ages_(cells_.size(), 0) {}

void World::setWrap(bool wrap) {
    wrap_ = wrap;
}

void World::set(int x, int y, bool alive) {
    if (!inside(x, y)) {
        return;
    }
    const std::size_t i = index(x, y);
    const bool wasAlive = cells_[i] != 0;
    if (wasAlive == alive) {
        return;
    }
    cells_[i] = alive ? 1 : 0;
    ages_[i] = alive ? 1 : 0;
    if (alive) {
        ++population_;
    } else {
        --population_;
    }
    touch();
}

void World::stamp(const Pattern& pattern, int x, int y) {
    for (int py = 0; py < pattern.height(); ++py) {
        for (int px = 0; px < pattern.width(); ++px) {
            int tx = x + px;
            int ty = y + py;
            if (wrap_) {
                tx = wrapIndex(tx, width_);
                ty = wrapIndex(ty, height_);
            }
            set(tx, ty, pattern.alive(px, py));
        }
    }
}

void World::clear() {
    std::fill(cells_.begin(), cells_.end(), 0);
    std::fill(ages_.begin(), ages_.end(), 0);
    population_ = 0;
    generation_ = 0;
    touch();
}

void World::randomize(double density, std::uint32_t seed) {
    std::mt19937 rng(seed);
    std::bernoulli_distribution isAlive(std::clamp(density, 0.0, 1.0));
    population_ = 0;
    for (std::size_t i = 0; i < cells_.size(); ++i) {
        const bool alive = isAlive(rng);
        cells_[i] = alive ? 1 : 0;
        ages_[i] = alive ? 1 : 0;
        population_ += alive ? 1 : 0;
    }
    generation_ = 0;
    touch();
}

void World::resize(int width, int height) {
    width = clampSize(width);
    height = clampSize(height);
    if (width == width_ && height == height_) {
        return;
    }

    std::vector<std::uint8_t> cells(static_cast<std::size_t>(width) * static_cast<std::size_t>(height), 0);
    std::vector<std::uint16_t> ages(cells.size(), 0);

    const int dx = (width - width_) / 2;
    const int dy = (height - height_) / 2;
    population_ = 0;
    for (int y = 0; y < height_; ++y) {
        for (int x = 0; x < width_; ++x) {
            const int nx = x + dx;
            const int ny = y + dy;
            if (nx < 0 || ny < 0 || nx >= width || ny >= height || !alive(x, y)) {
                continue;
            }
            const std::size_t ni = static_cast<std::size_t>(ny) * static_cast<std::size_t>(width) +
                                   static_cast<std::size_t>(nx);
            cells[ni] = 1;
            ages[ni] = age(x, y);
            ++population_;
        }
    }

    width_ = width;
    height_ = height;
    cells_ = std::move(cells);
    ages_ = std::move(ages);
    next_.assign(cells_.size(), 0);
    touch();
}

void World::step() {
    std::vector<int> left(width_), right(width_), up(height_), down(height_);
    for (int x = 0; x < width_; ++x) {
        left[x] = x > 0 ? x - 1 : (wrap_ ? width_ - 1 : -1);
        right[x] = x + 1 < width_ ? x + 1 : (wrap_ ? 0 : -1);
    }
    for (int y = 0; y < height_; ++y) {
        up[y] = y > 0 ? y - 1 : (wrap_ ? height_ - 1 : -1);
        down[y] = y + 1 < height_ ? y + 1 : (wrap_ ? 0 : -1);
    }

    const auto cell = [this](int x, int y) -> int {
        return (x < 0 || y < 0) ? 0 : cells_[index(x, y)];
    };

    population_ = 0;
    for (int y = 0; y < height_; ++y) {
        for (int x = 0; x < width_; ++x) {
            const int neighbours = cell(left[x], up[y]) + cell(x, up[y]) + cell(right[x], up[y]) +
                                   cell(left[x], y) + cell(right[x], y) +
                                   cell(left[x], down[y]) + cell(x, down[y]) + cell(right[x], down[y]);
            const std::size_t i = index(x, y);
            const bool wasAlive = cells_[i] != 0;
            const bool isAlive = rule_.nextState(wasAlive, neighbours);

            next_[i] = isAlive ? 1 : 0;
            if (!isAlive) {
                ages_[i] = 0;
            } else if (!wasAlive) {
                ages_[i] = 1;
            } else if (ages_[i] < UINT16_MAX) {
                ++ages_[i];
            }
            population_ += isAlive ? 1 : 0;
        }
    }

    cells_.swap(next_);
    ++generation_;
    touch();
}

}
