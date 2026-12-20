#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "camera.hpp"
#include "core/pattern.hpp"
#include "core/rule.hpp"
#include "core/world.hpp"
#include "sdl_handles.hpp"

struct AppOptions {
    std::string screenshotPath;
    int screenshotFrame = 30;
    int initialSteps = 0;
};

class ImGuiSession {
public:
    ImGuiSession(SDL_Window* window, SDL_Renderer* renderer, float scale);
    ~ImGuiSession();

    ImGuiSession(const ImGuiSession&) = delete;
    ImGuiSession& operator=(const ImGuiSession&) = delete;
};

class App {
public:
    explicit App(AppOptions options);
    int run();

private:
    struct FieldArea {
        float x, y, width, height;
        bool contains(float px, float py) const {
            return px >= x && py >= y && px < x + width && py < y + height;
        }
    };

    void handleEvent(const SDL_Event& event);
    void handleKey(SDL_Scancode key, bool repeat);
    void update(double seconds);
    void drawSidebar();
    void drawHintBar();
    void drawField();
    void uploadFieldTexture();
    bool saveScreenshot(const std::string& path);

    void stepOnce();
    void clearField();
    void randomFill();
    void fitView();
    void startPlacing();
    void applyFieldSize();

    void paintLine(int x0, int y0, int x1, int y1, bool alive);
    void recordPopulation();
    void resetHistory();
    FieldArea fieldArea() const;

    AppOptions options_;

    SdlLibrary sdl_;
    float uiScale_;
    WindowPtr window_;
    RendererPtr renderer_;
    ImGuiSession imgui_;
    TexturePtr fieldTexture_;

    life::World world_;
    Camera camera_;
    std::vector<life::Rule> presetRules_;
    std::array<std::uint32_t, 256> agePalette_{};

    bool running_ = true;
    float speed_ = 15.0f;
    double stepBudget_ = 0.0;
    std::vector<float> populationHistory_;

    bool painting_ = false;
    bool paintValue_ = true;
    int lastPaintX_ = 0;
    int lastPaintY_ = 0;
    bool panning_ = false;
    float mouseX_ = -1.0f;
    float mouseY_ = -1.0f;

    int selectedPattern_ = 0;
    bool placing_ = false;
    life::Pattern placingPattern_;

    int pendingWidth_ = 0;
    int pendingHeight_ = 0;
    int densityPercent_ = 25;
    std::uint32_t seed_ = 1;
    bool showGrid_ = true;
    bool colorByAge_ = true;
    bool needFit_ = true;

    std::uint64_t uploadedRevision_ = UINT64_MAX;
    bool uploadedColorByAge_ = true;
    int textureWidth_ = 0;
    int textureHeight_ = 0;

    bool quit_ = false;
    bool vsync_ = false;
    std::uint64_t frame_ = 0;
};
