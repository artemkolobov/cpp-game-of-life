#pragma once

#include <algorithm>
#include <cmath>

struct Camera {
    static constexpr float kMinCellSize = 0.25f;
    static constexpr float kMaxCellSize = 64.0f;

    float cellSize = 6.0f;
    float offsetX = 0.0f;
    float offsetY = 0.0f;

    void fit(float areaWidth, float areaHeight, int columns, int rows) {
        float size = std::min(areaWidth / static_cast<float>(columns), areaHeight / static_cast<float>(rows));
        if (size >= 2.0f) {
            size = std::floor(size);
        }
        cellSize = std::clamp(size, kMinCellSize, kMaxCellSize);
        offsetX = std::round((areaWidth - static_cast<float>(columns) * cellSize) / 2.0f);
        offsetY = std::round((areaHeight - static_cast<float>(rows) * cellSize) / 2.0f);
    }

    void zoomAt(float x, float y, float factor) {
        const float newSize = std::clamp(cellSize * factor, kMinCellSize, kMaxCellSize);
        const float k = newSize / cellSize;
        offsetX = x - (x - offsetX) * k;
        offsetY = y - (y - offsetY) * k;
        cellSize = newSize;
    }

    void pan(float dx, float dy) {
        offsetX += dx;
        offsetY += dy;
    }

    int columnAt(float x) const { return static_cast<int>(std::floor((x - offsetX) / cellSize)); }
    int rowAt(float y) const { return static_cast<int>(std::floor((y - offsetY) / cellSize)); }

    float screenX(int column) const { return offsetX + static_cast<float>(column) * cellSize; }
    float screenY(int row) const { return offsetY + static_cast<float>(row) * cellSize; }
};
