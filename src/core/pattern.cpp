#include "pattern.hpp"

#include <algorithm>
#include <utility>

namespace life {

Pattern::Pattern(int width, int height)
    : width_(width),
      height_(height),
      cells_(static_cast<std::size_t>(width) * static_cast<std::size_t>(height), 0) {}

std::size_t Pattern::population() const {
    return static_cast<std::size_t>(std::count(cells_.begin(), cells_.end(), 1));
}

Pattern Pattern::rotatedClockwise() const {
    Pattern rotated(height_, width_);
    for (int y = 0; y < height_; ++y) {
        for (int x = 0; x < width_; ++x) {
            rotated.set(height_ - 1 - y, x, alive(x, y));
        }
    }
    return rotated;
}

namespace {

bool isHeaderOrComment(std::string_view line) {
    const auto first = line.find_first_not_of(" \t\r");
    if (first == std::string_view::npos) {
        return false;
    }
    return line[first] == '#' || line[first] == 'x';
}

}

std::optional<Pattern> Pattern::fromRle(std::string_view text) {
    std::vector<std::pair<int, int>> liveCells;
    int x = 0;
    int y = 0;
    int width = 0;
    int count = 0;
    bool finished = false;

    std::size_t lineStart = 0;
    while (lineStart <= text.size() && !finished) {
        std::size_t lineEnd = text.find('\n', lineStart);
        if (lineEnd == std::string_view::npos) {
            lineEnd = text.size();
        }
        const std::string_view line = text.substr(lineStart, lineEnd - lineStart);
        lineStart = lineEnd + 1;

        if (isHeaderOrComment(line)) {
            continue;
        }

        for (char c : line) {
            if (c >= '0' && c <= '9') {
                count = count * 10 + (c - '0');
                if (count > 100000) return std::nullopt;
                continue;
            }
            const int repeat = count == 0 ? 1 : count;
            count = 0;

            if (c == 'b' || c == '.') {
                x += repeat;
            } else if (c == 'o' || c == 'A' || c == '*') {
                for (int i = 0; i < repeat; ++i) {
                    liveCells.emplace_back(x + i, y);
                }
                x += repeat;
            } else if (c == '$') {
                width = std::max(width, x);
                y += repeat;
                x = 0;
            } else if (c == '!') {
                finished = true;
                break;
            } else if (c == ' ' || c == '\t' || c == '\r') {
                continue;
            } else {
                return std::nullopt;
            }
            width = std::max(width, x);
        }
    }

    const int height = x > 0 ? y + 1 : y;
    if (width <= 0 || height <= 0) {
        return std::nullopt;
    }

    Pattern pattern(width, height);
    for (const auto& [cx, cy] : liveCells) {
        pattern.set(cx, cy, true);
    }
    return pattern;
}

std::span<const BuiltinPattern> builtinPatterns() {
    static constexpr BuiltinPattern patterns[] = {
        {"Глайдер", "Самый маленький «корабль»: каждые 4 поколения сдвигается на клетку по диагонали.",
         "bo$2bo$3o!"},
        {"Лёгкий корабль", "Летит по горизонтали: каждые 4 поколения сдвигается на 2 клетки.",
         "bo2bo$o4b$o3bo$4o!"},
        {"Мигалка", "Простейший осциллятор с периодом 2.", "3o!"},
        {"Пульсар", "Красивый симметричный осциллятор с периодом 3.",
         "2b3o3b3o2b2$o4bobo4bo$o4bobo4bo$o4bobo4bo$2b3o3b3o2b2$2b3o3b3o2b$"
         "o4bobo4bo$o4bobo4bo$o4bobo4bo2$2b3o3b3o!"},
        {"Пентадекатлон", "Осциллятор с периодом 15.", "2bo4bo2b$2ob4ob2o$2bo4bo!"},
        {"Ружьё Госпера", "Каждые 30 поколений выпускает новый глайдер. Первая найденная фигура с "
                          "бесконечным ростом населения.",
         "24bo$22bobo$12b2o6b2o12b2o$11bo3bo4b2o12b2o$2o8bo5bo3b2o$2o8bo3bob2o4bobo$10bo5bo7bo$"
         "11bo3bo$12b2o!"},
        {"R-пентамино", "Пять клеток, которые развиваются больше 1100 поколений.", "b2o$2o$bo!"},
        {"Желудь", "Семь клеток, которые развиваются больше 5000 поколений.", "bo5b$3bo3b$2o2b3o!"},
        {"Долгожитель", "Полностью исчезает ровно через 130 поколений.", "6bo$2o$bo3b3o!"},
        {"Бесконечный рост", "Одна строка из 39 клеток, население которой растёт без ограничений. "
                             "Нужно большое поле.",
         "8ob5o3b3o6b7ob5o!"},
    };
    return patterns;
}

}
