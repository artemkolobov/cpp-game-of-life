#include "app.hpp"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>

#include "font_data.hpp"
#include "imgui.h"
#include "imgui_impl_sdl3.h"
#include "imgui_impl_sdlrenderer3.h"

namespace {

constexpr float kSidebarWidth = 340.0f;
constexpr std::size_t kHistoryLength = 500;
constexpr int kMaxStepsPerFrame = 64;
constexpr std::uint64_t kStepTimeBudgetNs = 12'000'000;

const ImVec4 kAccent(0.30f, 0.66f, 0.46f, 1.0f);

constexpr std::uint32_t argb(int r, int g, int b) {
    return 0xFF000000u | (static_cast<std::uint32_t>(r) << 16) | (static_cast<std::uint32_t>(g) << 8) |
           static_cast<std::uint32_t>(b);
}

constexpr std::uint32_t kAliveColor = argb(120, 220, 140);

std::array<std::uint32_t, 256> makeAgePalette() {
    struct Stop {
        int age;
        int r, g, b;
    };
    constexpr Stop stops[] = {
        {1, 255, 244, 170},
        {6, 120, 228, 150},
        {40, 60, 160, 235},
        {255, 60, 160, 235},
    };

    std::array<std::uint32_t, 256> palette{};
    palette[0] = argb(stops[0].r, stops[0].g, stops[0].b);
    for (int age = 1; age < 256; ++age) {
        std::size_t i = 0;
        while (stops[i + 1].age < age) ++i;
        const Stop& a = stops[i];
        const Stop& b = stops[i + 1];
        const float t = static_cast<float>(age - a.age) / static_cast<float>(b.age - a.age);
        const auto mix = [t](int from, int to) { return static_cast<int>(std::lround(from + (to - from) * t)); };
        palette[static_cast<std::size_t>(age)] = argb(mix(a.r, b.r), mix(a.g, b.g), mix(a.b, b.b));
    }
    return palette;
}

float displayScale() {
    const float scale = SDL_GetDisplayContentScale(SDL_GetPrimaryDisplay());
    return scale > 0.0f ? scale : 1.0f;
}

WindowPtr createWindow(float scale) {
    int width = static_cast<int>(1280 * scale);
    int height = static_cast<int>(800 * scale);

    SDL_Rect usable{};
    if (SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &usable)) {
        width = std::min(width, usable.w * 9 / 10);
        height = std::min(height, usable.h * 9 / 10);
    }

    const SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIDDEN | SDL_WINDOW_HIGH_PIXEL_DENSITY;
    WindowPtr window(SDL_CreateWindow("Игра «Жизнь»", width, height, flags));
    if (!window) {
        throw sdlError("Не удалось создать окно");
    }
    return window;
}

RendererPtr createRenderer(SDL_Window* window) {
    RendererPtr renderer(SDL_CreateRenderer(window, nullptr));
    if (!renderer) {
        throw sdlError("Не удалось создать рендерер");
    }
    return renderer;
}

bool ruleRow(const char* title, const char* id, std::array<bool, 9>& flags, float width) {
    ImGui::TextUnformatted(title);
    ImGui::PushID(id);
    const float spacing = ImGui::GetStyle().ItemSpacing.x * 0.5f;
    const float buttonWidth = (width - spacing * 8.0f) / 9.0f;
    bool changed = false;
    for (int n = 0; n <= 8; ++n) {
        if (n > 0) ImGui::SameLine(0.0f, spacing);
        const bool on = flags[n];
        if (on) {
            ImGui::PushStyleColor(ImGuiCol_Button, kAccent);
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.36f, 0.74f, 0.53f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.24f, 0.56f, 0.38f, 1.0f));
        }
        const char label[2] = {static_cast<char>('0' + n), '\0'};
        if (ImGui::Button(label, ImVec2(buttonWidth, 0.0f))) {
            flags[n] = !flags[n];
            changed = true;
        }
        if (on) ImGui::PopStyleColor(3);
    }
    ImGui::PopID();
    return changed;
}

}

ImGuiSession::ImGuiSession(SDL_Window* window, SDL_Renderer* renderer, float scale) {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();

    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;

    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowPadding = ImVec2(14.0f, 14.0f);
    style.FramePadding = ImVec2(8.0f, 5.0f);
    style.ItemSpacing = ImVec2(8.0f, 6.0f);
    style.FrameRounding = 4.0f;
    style.GrabRounding = 4.0f;
    style.WindowRounding = 0.0f;
    style.WindowBorderSize = 0.0f;
    style.Colors[ImGuiCol_WindowBg] = ImVec4(0.095f, 0.105f, 0.125f, 1.0f);
    style.Colors[ImGuiCol_SliderGrab] = kAccent;
    style.Colors[ImGuiCol_CheckMark] = kAccent;
    style.Colors[ImGuiCol_PlotLines] = kAccent;
    style.ScaleAllSizes(scale);
    style.FontScaleDpi = scale;

    ImFontConfig config;
    config.FontDataOwnedByAtlas = false;
    io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(kRobotoMediumTtf),
                                   static_cast<int>(kRobotoMediumTtf_size), 17.0f, &config);
    style.FontSizeBase = 17.0f;

    if (!ImGui_ImplSDL3_InitForSDLRenderer(window, renderer) || !ImGui_ImplSDLRenderer3_Init(renderer)) {
        ImGui::DestroyContext();
        throw std::runtime_error("Не удалось подключить Dear ImGui к SDL");
    }
}

ImGuiSession::~ImGuiSession() {
    ImGui_ImplSDLRenderer3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
}

App::App(AppOptions options)
    : options_(std::move(options)),
      sdl_(SDL_INIT_VIDEO),
      uiScale_(displayScale()),
      window_(createWindow(uiScale_)),
      renderer_(createRenderer(window_.get())),
      imgui_(window_.get(), renderer_.get(), uiScale_),
      world_(160, 100),
      agePalette_(makeAgePalette()),
      seed_(static_cast<std::uint32_t>(SDL_GetPerformanceCounter())) {
    vsync_ = SDL_SetRenderVSync(renderer_.get(), 1);
    SDL_SetWindowMinimumSize(window_.get(), static_cast<int>(720 * uiScale_), static_cast<int>(480 * uiScale_));
    SDL_SetWindowPosition(window_.get(), SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
    SDL_ShowWindow(window_.get());

    for (const auto& preset : life::rulePresets()) {
        presetRules_.push_back(life::Rule::parse(preset.notation).value_or(life::Rule::conway()));
    }

    for (const auto& pattern : life::builtinPatterns()) {
        if (std::string(pattern.name) == "Ружьё Госпера") {
            if (auto gun = life::Pattern::fromRle(pattern.rle)) {
                world_.stamp(*gun, 8, 8);
            }
        }
    }
    pendingWidth_ = world_.width();
    pendingHeight_ = world_.height();

    recordPopulation();
    for (int i = 0; i < options_.initialSteps; ++i) {
        world_.step();
        recordPopulation();
    }
    if (!options_.screenshotPath.empty()) {
        running_ = false;
    }
}

int App::run() {
    int exitCode = 0;
    std::uint64_t lastTime = SDL_GetTicksNS();

    while (!quit_) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            ImGui_ImplSDL3_ProcessEvent(&event);
            handleEvent(event);
        }

        if (SDL_GetWindowFlags(window_.get()) & SDL_WINDOW_MINIMIZED) {
            SDL_Delay(10);
            lastTime = SDL_GetTicksNS();
            continue;
        }

        const std::uint64_t now = SDL_GetTicksNS();
        const double seconds = std::min(static_cast<double>(now - lastTime) / 1e9, 0.1);
        lastTime = now;

        ImGui_ImplSDLRenderer3_NewFrame();
        ImGui_ImplSDL3_NewFrame();
        ImGui::NewFrame();

        if (needFit_) {
            fitView();
            needFit_ = false;
        }
        update(seconds);
        drawSidebar();
        ImGui::Render();

        SDL_Renderer* renderer = renderer_.get();
        const ImGuiIO& io = ImGui::GetIO();
        SDL_SetRenderScale(renderer, io.DisplayFramebufferScale.x, io.DisplayFramebufferScale.y);
        SDL_SetRenderDrawColor(renderer, 16, 18, 22, 255);
        SDL_RenderClear(renderer);
        drawField();
        ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), renderer);

        ++frame_;
        if (!options_.screenshotPath.empty() && frame_ >= static_cast<std::uint64_t>(options_.screenshotFrame)) {
            exitCode = saveScreenshot(options_.screenshotPath) ? 0 : 1;
            quit_ = true;
        }
        SDL_RenderPresent(renderer);

        if (!vsync_) {
            SDL_DelayNS(4'000'000);
        }
    }
    return exitCode;
}

App::FieldArea App::fieldArea() const {
    int width = 0;
    int height = 0;
    SDL_GetWindowSize(window_.get(), &width, &height);
    const float sidebar = std::round(kSidebarWidth * uiScale_);
    return {sidebar, 0.0f, std::max(1.0f, static_cast<float>(width) - sidebar), static_cast<float>(height)};
}

void App::handleEvent(const SDL_Event& event) {
    const ImGuiIO& io = ImGui::GetIO();
    const FieldArea area = fieldArea();

    switch (event.type) {
        case SDL_EVENT_QUIT:
        case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
            quit_ = true;
            break;

        case SDL_EVENT_KEY_DOWN:
            if (!io.WantCaptureKeyboard) {
                handleKey(event.key.scancode, event.key.repeat);
            }
            break;

        case SDL_EVENT_MOUSE_MOTION: {
            mouseX_ = event.motion.x;
            mouseY_ = event.motion.y;
            if (panning_) {
                camera_.pan(event.motion.xrel, event.motion.yrel);
            } else if (painting_) {
                const int x = camera_.columnAt(mouseX_ - area.x);
                const int y = camera_.rowAt(mouseY_ - area.y);
                paintLine(lastPaintX_, lastPaintY_, x, y, paintValue_);
                lastPaintX_ = x;
                lastPaintY_ = y;
            }
            break;
        }

        case SDL_EVENT_MOUSE_BUTTON_DOWN: {
            mouseX_ = event.button.x;
            mouseY_ = event.button.y;
            if (io.WantCaptureMouse || !area.contains(mouseX_, mouseY_)) {
                break;
            }
            const bool shift = (SDL_GetModState() & SDL_KMOD_SHIFT) != 0;
            const int x = camera_.columnAt(mouseX_ - area.x);
            const int y = camera_.rowAt(mouseY_ - area.y);
            const Uint8 button = event.button.button;

            if (button == SDL_BUTTON_MIDDLE || (button == SDL_BUTTON_LEFT && shift)) {
                panning_ = true;
            } else if (placing_) {
                if (button == SDL_BUTTON_LEFT) {
                    world_.stamp(placingPattern_, x - placingPattern_.width() / 2,
                                 y - placingPattern_.height() / 2);
                } else if (button == SDL_BUTTON_RIGHT) {
                    placing_ = false;
                }
            } else if (button == SDL_BUTTON_LEFT || button == SDL_BUTTON_RIGHT) {
                painting_ = true;
                paintValue_ = button == SDL_BUTTON_LEFT;
                lastPaintX_ = x;
                lastPaintY_ = y;
                world_.set(x, y, paintValue_);
            }
            break;
        }

        case SDL_EVENT_MOUSE_BUTTON_UP:
            painting_ = false;
            panning_ = false;
            break;

        case SDL_EVENT_MOUSE_WHEEL:
            if (!io.WantCaptureMouse && area.contains(event.wheel.mouse_x, event.wheel.mouse_y)) {
                camera_.zoomAt(event.wheel.mouse_x - area.x, event.wheel.mouse_y - area.y,
                               std::pow(1.15f, event.wheel.y));
            }
            break;

        case SDL_EVENT_WINDOW_MOUSE_LEAVE:
            mouseX_ = -1.0f;
            mouseY_ = -1.0f;
            break;

        default:
            break;
    }
}

void App::handleKey(SDL_Scancode key, bool repeat) {
    const FieldArea area = fieldArea();
    switch (key) {
        case SDL_SCANCODE_SPACE:
            if (!repeat) running_ = !running_;
            break;
        case SDL_SCANCODE_N:
            stepOnce();
            break;
        case SDL_SCANCODE_C:
            if (!repeat) clearField();
            break;
        case SDL_SCANCODE_G:
            if (!repeat) randomFill();
            break;
        case SDL_SCANCODE_F:
            fitView();
            break;
        case SDL_SCANCODE_R:
            if (placing_) placingPattern_ = placingPattern_.rotatedClockwise();
            break;
        case SDL_SCANCODE_ESCAPE:
            placing_ = false;
            break;
        case SDL_SCANCODE_EQUALS:
        case SDL_SCANCODE_KP_PLUS:
            camera_.zoomAt(area.width / 2.0f, area.height / 2.0f, 1.25f);
            break;
        case SDL_SCANCODE_MINUS:
        case SDL_SCANCODE_KP_MINUS:
            camera_.zoomAt(area.width / 2.0f, area.height / 2.0f, 0.8f);
            break;
        default:
            break;
    }
}

void App::paintLine(int x0, int y0, int x1, int y1, bool alive) {
    const int dx = std::abs(x1 - x0);
    const int dy = -std::abs(y1 - y0);
    const int sx = x0 < x1 ? 1 : -1;
    const int sy = y0 < y1 ? 1 : -1;
    int error = dx + dy;
    while (true) {
        world_.set(x0, y0, alive);
        if (x0 == x1 && y0 == y1) break;
        const int e2 = 2 * error;
        if (e2 >= dy) {
            error += dy;
            x0 += sx;
        }
        if (e2 <= dx) {
            error += dx;
            y0 += sy;
        }
    }
}

void App::update(double seconds) {
    const ImGuiIO& io = ImGui::GetIO();
    if (!io.WantCaptureKeyboard) {
        const bool* keys = SDL_GetKeyboardState(nullptr);
        const float distance = static_cast<float>(700.0 * seconds);
        if (keys[SDL_SCANCODE_LEFT]) camera_.pan(distance, 0.0f);
        if (keys[SDL_SCANCODE_RIGHT]) camera_.pan(-distance, 0.0f);
        if (keys[SDL_SCANCODE_UP]) camera_.pan(0.0f, distance);
        if (keys[SDL_SCANCODE_DOWN]) camera_.pan(0.0f, -distance);
    }

    if (!running_) {
        stepBudget_ = 0.0;
        return;
    }

    stepBudget_ += seconds * speed_;
    const std::uint64_t start = SDL_GetTicksNS();
    int steps = 0;
    while (stepBudget_ >= 1.0) {
        world_.step();
        recordPopulation();
        stepBudget_ -= 1.0;
        if (++steps >= kMaxStepsPerFrame || SDL_GetTicksNS() - start > kStepTimeBudgetNs) {
            stepBudget_ = 0.0;
            break;
        }
    }
}

void App::stepOnce() {
    running_ = false;
    world_.step();
    recordPopulation();
}

void App::clearField() {
    world_.clear();
    resetHistory();
    recordPopulation();
}

void App::randomFill() {
    seed_ = seed_ * 1664525u + 1013904223u;
    world_.randomize(densityPercent_ / 100.0, seed_);
    resetHistory();
    recordPopulation();
}

void App::fitView() {
    const FieldArea area = fieldArea();
    camera_.fit(area.width, area.height, world_.width(), world_.height());
}

void App::startPlacing() {
    const auto patterns = life::builtinPatterns();
    if (auto pattern = life::Pattern::fromRle(patterns[static_cast<std::size_t>(selectedPattern_)].rle)) {
        placingPattern_ = std::move(*pattern);
        placing_ = true;
    }
}

void App::applyFieldSize() {
    world_.resize(pendingWidth_, pendingHeight_);
    pendingWidth_ = world_.width();
    pendingHeight_ = world_.height();
    fitView();
    resetHistory();
    recordPopulation();
}

void App::recordPopulation() {
    if (populationHistory_.size() >= kHistoryLength) {
        populationHistory_.erase(populationHistory_.begin());
    }
    populationHistory_.push_back(static_cast<float>(world_.population()));
}

void App::resetHistory() {
    populationHistory_.clear();
}

void App::drawSidebar() {
    const ImGuiIO& io = ImGui::GetIO();
    const FieldArea area = fieldArea();

    ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f));
    ImGui::SetNextWindowSize(ImVec2(area.x, io.DisplaySize.y));
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                                   ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse |
                                   ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus;
    ImGui::Begin("Панель", nullptr, flags);

    const ImGuiStyle& style = ImGui::GetStyle();
    const float fullWidth = ImGui::GetContentRegionAvail().x;
    const float third = (fullWidth - 2.0f * style.ItemSpacing.x) / 3.0f;
    const float half = (fullWidth - style.ItemSpacing.x) / 2.0f;

    ImGui::PushFont(nullptr, style.FontSizeBase * 1.45f);
    ImGui::TextUnformatted("Игра «Жизнь»");
    ImGui::PopFont();
    ImGui::TextDisabled("Клеточный автомат Джона Конвея");

    ImGui::SeparatorText("Симуляция");
    if (ImGui::Button(running_ ? "Пауза" : "Пуск", ImVec2(third, 0.0f))) running_ = !running_;
    ImGui::SameLine();
    if (ImGui::Button("Шаг", ImVec2(third, 0.0f))) stepOnce();
    ImGui::SameLine();
    if (ImGui::Button("Очистить", ImVec2(third, 0.0f))) clearField();

    ImGui::SetNextItemWidth(fullWidth);
    ImGui::SliderFloat("##speed", &speed_, 1.0f, 500.0f, "Скорость: %.0f пок./с",
                       ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_AlwaysClamp);

    ImGui::Text("Поколение: %llu", static_cast<unsigned long long>(world_.generation()));
    ImGui::SameLine(half + style.WindowPadding.x);
    ImGui::Text("Живых: %llu", static_cast<unsigned long long>(world_.population()));
    ImGui::PlotLines("##history", populationHistory_.data(), static_cast<int>(populationHistory_.size()), 0,
                     "население", 0.0f, FLT_MAX, ImVec2(fullWidth, 52.0f * uiScale_));

    ImGui::SeparatorText("Поле");
    ImGui::Text("Размер: %d × %d клеток", world_.width(), world_.height());
    struct SizePreset {
        const char* label;
        int width, height;
    };
    constexpr SizePreset sizes[] = {{"80 × 50", 80, 50}, {"160 × 100", 160, 100}, {"400 × 250", 400, 250}};
    for (std::size_t i = 0; i < std::size(sizes); ++i) {
        if (i > 0) ImGui::SameLine();
        if (ImGui::Button(sizes[i].label, ImVec2(third, 0.0f))) {
            pendingWidth_ = sizes[i].width;
            pendingHeight_ = sizes[i].height;
            applyFieldSize();
        }
    }
    const float inputWidth = (fullWidth - ImGui::CalcTextSize("×").x - third - 3.0f * style.ItemSpacing.x) / 2.0f;
    ImGui::SetNextItemWidth(inputWidth);
    ImGui::InputInt("##width", &pendingWidth_, 0, 0);
    ImGui::SameLine();
    ImGui::TextUnformatted("×");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(inputWidth);
    ImGui::InputInt("##height", &pendingHeight_, 0, 0);
    ImGui::SameLine();
    if (ImGui::Button("Задать", ImVec2(ImGui::GetContentRegionAvail().x, 0.0f))) applyFieldSize();
    pendingWidth_ = std::clamp(pendingWidth_, 0, life::World::kMaxSize);
    pendingHeight_ = std::clamp(pendingHeight_, 0, life::World::kMaxSize);

    bool wrap = world_.wrap();
    if (ImGui::Checkbox("Замкнуть края (поле-тор)", &wrap)) world_.setWrap(wrap);

    ImGui::SetNextItemWidth(half);
    ImGui::SliderInt("##density", &densityPercent_, 5, 80, "Плотность %d%%");
    ImGui::SameLine();
    if (ImGui::Button("Заполнить (G)", ImVec2(ImGui::GetContentRegionAvail().x, 0.0f))) randomFill();

    ImGui::SeparatorText("Шаблоны");
    const auto patterns = life::builtinPatterns();
    ImGui::SetNextItemWidth(fullWidth);
    if (ImGui::BeginCombo("##pattern", patterns[static_cast<std::size_t>(selectedPattern_)].name)) {
        for (int i = 0; i < static_cast<int>(patterns.size()); ++i) {
            const bool selected = i == selectedPattern_;
            if (ImGui::Selectable(patterns[static_cast<std::size_t>(i)].name, selected)) {
                selectedPattern_ = i;
                if (placing_) startPlacing();
            }
            if (selected) ImGui::SetItemDefaultFocus();
        }
        ImGui::EndCombo();
    }
    ImGui::PushStyleColor(ImGuiCol_Text, style.Colors[ImGuiCol_TextDisabled]);
    ImGui::TextWrapped("%s", patterns[static_cast<std::size_t>(selectedPattern_)].description);
    ImGui::PopStyleColor();
    if (!placing_) {
        if (ImGui::Button("Поставить на поле", ImVec2(fullWidth, 0.0f))) startPlacing();
    } else {
        if (ImGui::Button("Повернуть (R)", ImVec2(half, 0.0f))) {
            placingPattern_ = placingPattern_.rotatedClockwise();
        }
        ImGui::SameLine();
        if (ImGui::Button("Готово (Esc)", ImVec2(half, 0.0f))) placing_ = false;
        ImGui::PushStyleColor(ImGuiCol_Text, kAccent);
        ImGui::TextWrapped("Щёлкните по полю, чтобы поставить шаблон. Можно ставить несколько раз.");
        ImGui::PopStyleColor();
    }

    ImGui::SeparatorText("Правило");
    life::Rule rule = world_.rule();
    const auto presets = life::rulePresets();
    int presetIndex = -1;
    for (std::size_t i = 0; i < presetRules_.size(); ++i) {
        if (presetRules_[i] == rule) presetIndex = static_cast<int>(i);
    }
    const std::string preview = (presetIndex >= 0 ? std::string(presets[static_cast<std::size_t>(presetIndex)].name)
                                                  : std::string("Своё правило")) +
                                "   " + rule.toString();
    ImGui::SetNextItemWidth(fullWidth);
    if (ImGui::BeginCombo("##rule", preview.c_str())) {
        for (std::size_t i = 0; i < presets.size(); ++i) {
            const std::string label = std::string(presets[i].name) + "   " + presets[i].notation;
            if (ImGui::Selectable(label.c_str(), static_cast<int>(i) == presetIndex)) {
                world_.setRule(presetRules_[i]);
            }
        }
        ImGui::EndCombo();
    }
    bool ruleChanged = false;
    ruleChanged |= ruleRow("Рождение при числе соседей:", "birth", rule.birth, fullWidth);
    ruleChanged |= ruleRow("Выживание при числе соседей:", "survival", rule.survival, fullWidth);
    if (ruleChanged) world_.setRule(rule);

    ImGui::SeparatorText("Вид");
    ImGui::Checkbox("Сетка", &showGrid_);
    ImGui::SameLine(half + style.WindowPadding.x);
    ImGui::Checkbox("Цвет по возрасту", &colorByAge_);
    if (ImGui::Button("Вписать поле в окно (F)", ImVec2(fullWidth, 0.0f))) fitView();
    ImGui::TextDisabled("Клетка: %.1f пикс.   Кадров в секунду: %.0f", camera_.cellSize, io.Framerate);

    if (ImGui::CollapsingHeader("Управление", ImGuiTreeNodeFlags_DefaultOpen)) {
        static constexpr std::pair<const char*, const char*> keys[] = {
            {"ЛКМ", "рисовать клетки"},
            {"ПКМ", "стирать"},
            {"Колесо, + / -", "масштаб"},
            {"СКМ, Shift + ЛКМ", "двигать поле"},
            {"Стрелки", "двигать поле"},
            {"Пробел", "пуск / пауза"},
            {"N", "один шаг"},
            {"C", "очистить поле"},
            {"G", "заполнить случайно"},
            {"F", "вписать поле в окно"},
            {"R / Esc", "повернуть / убрать шаблон"},
        };
        if (ImGui::BeginTable("keys", 2, ImGuiTableFlags_SizingFixedFit)) {
            for (const auto& [shortcut, action] : keys) {
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::TextColored(kAccent, "%s", shortcut);
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(action);
            }
            ImGui::EndTable();
        }
    }

    const int version = SDL_GetVersion();
    ImGui::Spacing();
    ImGui::TextDisabled("SDL %d.%d.%d, Dear ImGui %s", SDL_VERSIONNUM_MAJOR(version),
                        SDL_VERSIONNUM_MINOR(version), SDL_VERSIONNUM_MICRO(version), IMGUI_VERSION);

    ImGui::End();

    drawHintBar();
}

void App::drawHintBar() {
    const FieldArea area = fieldArea();
    const float margin = 10.0f * uiScale_;
    ImGui::SetNextWindowPos(ImVec2(area.x + margin, area.y + area.height - margin), ImGuiCond_Always,
                            ImVec2(0.0f, 1.0f));
    ImGui::SetNextWindowBgAlpha(0.72f);
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs |
                                   ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing |
                                   ImGuiWindowFlags_NoNav | ImGuiWindowFlags_AlwaysAutoResize;
    const float maxWidth = std::max(1.0f, area.width - 2.0f * margin);
    ImGui::SetNextWindowSizeConstraints(ImVec2(0.0f, 0.0f), ImVec2(maxWidth, FLT_MAX));
    ImGui::Begin("Подсказка", nullptr, flags);

    const ImVec4 status = placing_ ? kAccent : running_ ? kAccent : ImVec4(0.95f, 0.75f, 0.35f, 1.0f);
    std::vector<const char*> items;
    if (placing_) {
        items = {"Шаблон", "ЛКМ — поставить", "R — повернуть", "Esc или ПКМ — готово"};
    } else {
        items = {running_ ? "Идёт" : "Пауза", "Пробел — пуск/пауза", "ЛКМ — рисовать", "ПКМ — стирать",
                 "Колесо — масштаб"};
    }
    const float limit = maxWidth - 2.0f * ImGui::GetStyle().WindowPadding.x;
    const float spacing = ImGui::CalcTextSize("    ").x;
    float lineWidth = 0.0f;
    for (std::size_t i = 0; i < items.size(); ++i) {
        const float width = ImGui::CalcTextSize(items[i]).x;
        if (i > 0 && lineWidth + spacing + width <= limit) {
            ImGui::SameLine(0.0f, spacing);
            lineWidth += spacing + width;
        } else {
            lineWidth = width;
        }
        if (i == 0) {
            ImGui::TextColored(status, "%s", items[i]);
        } else {
            ImGui::TextUnformatted(items[i]);
        }
    }
    ImGui::End();
}

void App::uploadFieldTexture() {
    if (!fieldTexture_ || textureWidth_ != world_.width() || textureHeight_ != world_.height()) {
        fieldTexture_.reset(SDL_CreateTexture(renderer_.get(), SDL_PIXELFORMAT_ARGB8888,
                                              SDL_TEXTUREACCESS_STREAMING, world_.width(), world_.height()));
        if (!fieldTexture_) {
            throw sdlError("Не удалось создать текстуру поля");
        }
        SDL_SetTextureBlendMode(fieldTexture_.get(), SDL_BLENDMODE_BLEND);
        SDL_SetTextureScaleMode(fieldTexture_.get(), SDL_SCALEMODE_NEAREST);
        textureWidth_ = world_.width();
        textureHeight_ = world_.height();
        uploadedRevision_ = UINT64_MAX;
    }
    if (uploadedRevision_ == world_.revision() && uploadedColorByAge_ == colorByAge_) {
        return;
    }

    void* pixels = nullptr;
    int pitch = 0;
    if (!SDL_LockTexture(fieldTexture_.get(), nullptr, &pixels, &pitch)) {
        return;
    }
    for (int y = 0; y < world_.height(); ++y) {
        auto* row = reinterpret_cast<std::uint32_t*>(static_cast<std::uint8_t*>(pixels) +
                                                     static_cast<std::ptrdiff_t>(y) * pitch);
        for (int x = 0; x < world_.width(); ++x) {
            if (!world_.alive(x, y)) {
                row[x] = 0;
            } else if (colorByAge_) {
                row[x] = agePalette_[std::min<std::size_t>(world_.age(x, y), 255)];
            } else {
                row[x] = kAliveColor;
            }
        }
    }
    SDL_UnlockTexture(fieldTexture_.get());
    uploadedRevision_ = world_.revision();
    uploadedColorByAge_ = colorByAge_;
}

void App::drawField() {
    SDL_Renderer* renderer = renderer_.get();
    const FieldArea area = fieldArea();
    const float cell = camera_.cellSize;

    const SDL_Rect clip{static_cast<int>(area.x), static_cast<int>(area.y), static_cast<int>(std::ceil(area.width)),
                        static_cast<int>(std::ceil(area.height))};
    SDL_SetRenderClipRect(renderer, &clip);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);

    const SDL_FRect field{area.x + camera_.offsetX, area.y + camera_.offsetY,
                          static_cast<float>(world_.width()) * cell, static_cast<float>(world_.height()) * cell};
    SDL_SetRenderDrawColor(renderer, 26, 29, 36, 255);
    SDL_RenderFillRect(renderer, &field);

    uploadFieldTexture();
    SDL_RenderTexture(renderer, fieldTexture_.get(), nullptr, &field);

    if (showGrid_ && cell >= 5.0f) {
        SDL_SetRenderDrawColor(renderer, 255, 255, 255, 18);
        const float top = std::max(field.y, area.y);
        const float bottom = std::min(field.y + field.h, area.y + area.height);
        const float left = std::max(field.x, area.x);
        const float right = std::min(field.x + field.w, area.x + area.width);
        const int firstColumn = std::max(1, camera_.columnAt(0.0f));
        const int lastColumn = std::min(world_.width() - 1, camera_.columnAt(area.width) + 1);
        for (int c = firstColumn; c <= lastColumn; ++c) {
            const float x = area.x + camera_.screenX(c);
            SDL_RenderLine(renderer, x, top, x, bottom);
        }
        const int firstRow = std::max(1, camera_.rowAt(0.0f));
        const int lastRow = std::min(world_.height() - 1, camera_.rowAt(area.height) + 1);
        for (int r = firstRow; r <= lastRow; ++r) {
            const float y = area.y + camera_.screenY(r);
            SDL_RenderLine(renderer, left, y, right, y);
        }
    }

    SDL_SetRenderDrawColor(renderer, 72, 80, 96, 255);
    SDL_RenderRect(renderer, &field);

    const bool mouseOverField = options_.screenshotPath.empty() && area.contains(mouseX_, mouseY_) &&
                                !ImGui::GetIO().WantCaptureMouse;
    if (mouseOverField) {
        const int cx = camera_.columnAt(mouseX_ - area.x);
        const int cy = camera_.rowAt(mouseY_ - area.y);
        if (placing_) {
            const int ox = cx - placingPattern_.width() / 2;
            const int oy = cy - placingPattern_.height() / 2;
            const SDL_FRect box{area.x + camera_.screenX(ox), area.y + camera_.screenY(oy),
                                static_cast<float>(placingPattern_.width()) * cell,
                                static_cast<float>(placingPattern_.height()) * cell};
            SDL_SetRenderDrawColor(renderer, 120, 190, 255, 36);
            SDL_RenderFillRect(renderer, &box);

            std::vector<SDL_FRect> ghost;
            for (int y = 0; y < placingPattern_.height(); ++y) {
                for (int x = 0; x < placingPattern_.width(); ++x) {
                    if (placingPattern_.alive(x, y)) {
                        ghost.push_back({area.x + camera_.screenX(ox + x), area.y + camera_.screenY(oy + y), cell, cell});
                    }
                }
            }
            SDL_SetRenderDrawColor(renderer, 150, 205, 255, 200);
            SDL_RenderFillRects(renderer, ghost.data(), static_cast<int>(ghost.size()));
        } else if (world_.inside(cx, cy) && cell >= 4.0f) {
            const SDL_FRect hover{area.x + camera_.screenX(cx), area.y + camera_.screenY(cy), cell, cell};
            SDL_SetRenderDrawColor(renderer, 255, 255, 255, 120);
            SDL_RenderRect(renderer, &hover);
        }
    }

    SDL_SetRenderClipRect(renderer, nullptr);
}

bool App::saveScreenshot(const std::string& path) {
    SurfacePtr surface(SDL_RenderReadPixels(renderer_.get(), nullptr));
    if (!surface) {
        SDL_Log("Не удалось прочитать кадр: %s", SDL_GetError());
        return false;
    }
    if (!SDL_SaveBMP(surface.get(), path.c_str())) {
        SDL_Log("Не удалось сохранить %s: %s", path.c_str(), SDL_GetError());
        return false;
    }
    SDL_Log("Снимок экрана сохранён: %s", path.c_str());
    return true;
}
