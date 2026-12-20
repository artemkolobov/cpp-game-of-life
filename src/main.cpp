#include <cstdio>
#include <exception>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include "app.hpp"

namespace {

void printUsage() {
    std::printf(
        "Игра «Жизнь»\n"
        "\n"
        "Запуск без параметров открывает окно с полем.\n"
        "\n"
        "Параметры для проверки без участия человека:\n"
        "  --steps N            прокрутить N поколений перед началом\n"
        "  --screenshot FILE    сохранить кадр в FILE (формат BMP) и выйти\n"
        "  --frame N            какой по счёту кадр сохранять (по умолчанию 30)\n");
}

int parseNumber(std::string_view option, const char* value) {
    try {
        std::size_t used = 0;
        const int number = std::stoi(value, &used);
        if (used == std::string_view(value).size() && number >= 0) {
            return number;
        }
    } catch (const std::exception&) {
    }
    throw std::invalid_argument("Параметр " + std::string(option) + " ждёт неотрицательное целое число");
}

}

int main(int argc, char* argv[]) {
    try {
        AppOptions options;
        for (int i = 1; i < argc; ++i) {
            const std::string_view arg = argv[i];
            const auto value = [&]() -> const char* {
                if (i + 1 >= argc) {
                    throw std::invalid_argument("После " + std::string(arg) + " нужно значение");
                }
                return argv[++i];
            };

            if (arg == "--help" || arg == "-h") {
                printUsage();
                return 0;
            } else if (arg == "--screenshot") {
                options.screenshotPath = value();
            } else if (arg == "--frame") {
                options.screenshotFrame = parseNumber(arg, value());
            } else if (arg == "--steps") {
                options.initialSteps = parseNumber(arg, value());
            } else {
                SDL_Log("Неизвестный параметр пропущен: %s", argv[i]);
            }
        }

        App app(std::move(options));
        return app.run();
    } catch (const std::exception& error) {
        SDL_Log("%s", error.what());
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Игра «Жизнь»", error.what(), nullptr);
        return 1;
    }
}
