#include <cstdio>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "core/pattern.hpp"
#include "core/rule.hpp"
#include "core/world.hpp"

using life::Pattern;
using life::Rule;
using life::World;

namespace {

int failures = 0;

void check(bool condition, const char* expression, int line) {
    if (!condition) {
        std::printf("  ОШИБКА (строка %d): %s\n", line, expression);
        ++failures;
    }
}

#define CHECK(expr) check((expr), #expr, __LINE__)

Pattern rle(std::string_view text) {
    auto pattern = Pattern::fromRle(text);
    if (!pattern) {
        std::printf("  не удалось разобрать RLE: %.*s\n", static_cast<int>(text.size()), text.data());
        ++failures;
        return Pattern(1, 1);
    }
    return *pattern;
}

Pattern builtin(std::string_view name) {
    for (const auto& p : life::builtinPatterns()) {
        if (name == p.name) return rle(p.rle);
    }
    std::printf("  нет встроенного шаблона %.*s\n", static_cast<int>(name.size()), name.data());
    ++failures;
    return Pattern(1, 1);
}

World makeWorld(int width, int height, bool wrap) {
    World world(width, height);
    world.setWrap(wrap);
    return world;
}

bool matchesExactly(const World& world, const Pattern& pattern, int x, int y) {
    if (world.population() != pattern.population()) return false;
    for (int py = 0; py < pattern.height(); ++py) {
        for (int px = 0; px < pattern.width(); ++px) {
            if (pattern.alive(px, py) && !world.alive(x + px, y + py)) return false;
        }
    }
    return true;
}

bool containsPattern(const World& world, const Pattern& pattern, int x, int y) {
    for (int py = 0; py < pattern.height(); ++py) {
        for (int px = 0; px < pattern.width(); ++px) {
            if (pattern.alive(px, py) && !world.alive(x + px, y + py)) return false;
        }
    }
    return true;
}

void run(World& world, int generations) {
    for (int i = 0; i < generations; ++i) world.step();
}

void testRuleParsing() {
    CHECK(Rule::parse("B3/S23") == Rule::conway());
    CHECK(Rule::parse("b3/s23") == Rule::conway());
    CHECK(Rule::parse("S23/B3") == Rule::conway());
    CHECK(Rule::conway().toString() == "B3/S23");

    const auto highLife = Rule::parse("B36/S23");
    CHECK(highLife.has_value() && highLife->birth[6] && highLife->toString() == "B36/S23");

    const auto seeds = Rule::parse("B2/S");
    CHECK(seeds.has_value() && seeds->toString() == "B2/S");

    CHECK(!Rule::parse("B9/S23"));
    CHECK(!Rule::parse("hello"));
    CHECK(!Rule::parse(""));
    CHECK(!Rule::parse("B3"));

    for (const auto& preset : life::rulePresets()) {
        const auto rule = Rule::parse(preset.notation);
        CHECK(rule.has_value() && rule->toString() == preset.notation);
    }
}

void testRleParsing() {
    const Pattern glider = rle("bo$2bo$3o!");
    CHECK(glider.width() == 3 && glider.height() == 3);
    CHECK(glider.population() == 5);
    CHECK(glider.alive(1, 0) && glider.alive(2, 1) && glider.alive(0, 2) && !glider.alive(0, 0));

    const Pattern wide = rle("#N test\n#C comment\nx = 13, y = 2, rule = B3/S23\n12bo$\no!\n");
    CHECK(wide.width() == 13 && wide.height() == 2);
    CHECK(wide.alive(12, 0) && wide.alive(0, 1) && wide.population() == 2);

    const Pattern gap = rle("o2$o!");
    CHECK(gap.height() == 3 && gap.alive(0, 0) && !gap.alive(0, 1) && gap.alive(0, 2));

    CHECK(!Pattern::fromRle("bo$2bz!"));
    CHECK(!Pattern::fromRle(""));

    for (const auto& p : life::builtinPatterns()) {
        CHECK(Pattern::fromRle(p.rle).has_value());
    }
}

void testRotation() {
    const Pattern glider = builtin("Глайдер");
    CHECK(glider.rotatedClockwise() != glider);
    CHECK(glider.rotatedClockwise().rotatedClockwise().rotatedClockwise().rotatedClockwise() == glider);

    const Pattern ship = builtin("Лёгкий корабль");
    const Pattern turned = ship.rotatedClockwise();
    CHECK(turned.width() == ship.height() && turned.height() == ship.width());
    CHECK(turned.population() == ship.population());
}

void testBlockIsStill() {
    World world = makeWorld(10, 10, false);
    const Pattern block = rle("2o$2o!");
    world.stamp(block, 4, 4);
    run(world, 5);
    CHECK(matchesExactly(world, block, 4, 4));
    CHECK(world.generation() == 5);
    CHECK(world.age(4, 4) == 6);
}

void testBlinkerPeriod() {
    World world = makeWorld(10, 10, false);
    const Pattern blinker = builtin("Мигалка");
    world.stamp(blinker, 3, 5);
    world.step();
    CHECK(matchesExactly(world, blinker.rotatedClockwise(), 4, 4));
    world.step();
    CHECK(matchesExactly(world, blinker, 3, 5));
}

void testGliderMovesDiagonally() {
    World world = makeWorld(20, 20, false);
    const Pattern glider = builtin("Глайдер");
    world.stamp(glider, 2, 2);
    run(world, 4);
    CHECK(matchesExactly(world, glider, 3, 3));
    run(world, 8);
    CHECK(matchesExactly(world, glider, 5, 5));
}

void testGliderWrapsAroundTorus() {
    World world = makeWorld(8, 8, true);
    const Pattern glider = builtin("Глайдер");
    world.stamp(glider, 1, 1);
    run(world, 32);
    CHECK(matchesExactly(world, glider, 1, 1));
}

void testEdgesWithAndWithoutWrap() {
    World open = makeWorld(8, 8, false);
    open.stamp(builtin("Мигалка"), 1, 0);
    open.step();
    CHECK(open.population() == 2 && open.alive(2, 0) && open.alive(2, 1));

    World torus = makeWorld(8, 8, true);
    torus.stamp(builtin("Мигалка"), 1, 0);
    torus.step();
    CHECK(torus.population() == 3 && torus.alive(2, 7) && torus.alive(2, 0) && torus.alive(2, 1));
}

void testLightweightSpaceship() {
    World world = makeWorld(30, 12, false);
    const Pattern ship = builtin("Лёгкий корабль");
    world.stamp(ship, 15, 4);
    run(world, 4);
    CHECK(matchesExactly(world, ship, 13, 4) || matchesExactly(world, ship, 17, 4));
}

void testOscillatorPeriods() {
    struct Case {
        const char* name;
        int period;
    };
    for (const Case& c : {Case{"Пульсар", 3}, Case{"Пентадекатлон", 15}}) {
        World world = makeWorld(40, 40, false);
        const Pattern pattern = builtin(c.name);
        world.stamp(pattern, 12, 12);
        run(world, 1);
        CHECK(!matchesExactly(world, pattern, 12, 12));
        run(world, c.period - 1);
        CHECK(matchesExactly(world, pattern, 12, 12));
    }
}

void testDiehardDiesAt130() {
    World world = makeWorld(120, 120, false);
    world.stamp(builtin("Долгожитель"), 56, 58);
    run(world, 129);
    CHECK(world.population() > 0);
    world.step();
    CHECK(world.population() == 0);
}

void testGosperGunHasPeriod30() {
    World world = makeWorld(80, 60, false);
    const Pattern gun = builtin("Ружьё Госпера");
    world.stamp(gun, 2, 2);
    CHECK(gun.population() == 36);
    run(world, 30);
    CHECK(containsPattern(world, gun, 2, 2));
    CHECK(world.population() == gun.population() + 5);
}

void testStampWrapsOrClips() {
    const Pattern block = rle("2o$2o!");

    World torus = makeWorld(10, 10, true);
    torus.stamp(block, 9, 9);
    CHECK(torus.population() == 4 && torus.alive(9, 9) && torus.alive(0, 0) && torus.alive(0, 9));

    World open = makeWorld(10, 10, false);
    open.stamp(block, 9, 9);
    CHECK(open.population() == 1 && open.alive(9, 9));
}

void testResizeKeepsCenter() {
    World world = makeWorld(20, 20, false);
    const Pattern block = rle("2o$2o!");
    world.stamp(block, 9, 9);
    world.resize(40, 30);
    CHECK(world.width() == 40 && world.height() == 30);
    CHECK(matchesExactly(world, block, 19, 14));

    world.resize(1, 100000);
    CHECK(world.width() == World::kMinSize && world.height() == World::kMaxSize);
}

void testRandomize() {
    World world = makeWorld(50, 50, true);
    world.randomize(0.0, 1);
    CHECK(world.population() == 0);
    world.randomize(1.0, 1);
    CHECK(world.population() == 2500);

    World a = makeWorld(50, 50, true);
    World b = makeWorld(50, 50, true);
    a.randomize(0.3, 42);
    b.randomize(0.3, 42);
    bool same = true;
    for (int y = 0; y < 50; ++y)
        for (int x = 0; x < 50; ++x) same = same && a.alive(x, y) == b.alive(x, y);
    CHECK(same);
    CHECK(a.population() > 500 && a.population() < 1000);
}

void testOtherRules() {
    World world = makeWorld(10, 10, false);
    world.setRule(*Rule::parse("B2/S"));
    world.set(4, 4, true);
    world.set(5, 4, true);
    world.step();
    CHECK(!world.alive(4, 4) && !world.alive(5, 4));
    CHECK(world.population() == 4);
}

void testRevisionChanges() {
    World world = makeWorld(10, 10, false);
    const auto r0 = world.revision();
    world.set(1, 1, true);
    CHECK(world.revision() != r0);
    const auto r1 = world.revision();
    world.set(1, 1, true);
    CHECK(world.revision() == r1);
    world.set(-5, 3, true);
    CHECK(world.revision() == r1 && world.population() == 1);
}

}

int main() {
    const std::vector<std::pair<const char*, std::function<void()>>> tests = {
        {"разбор правил", testRuleParsing},
        {"разбор RLE", testRleParsing},
        {"поворот шаблона", testRotation},
        {"блок неподвижен", testBlockIsStill},
        {"мигалка, период 2", testBlinkerPeriod},
        {"глайдер летит по диагонали", testGliderMovesDiagonally},
        {"глайдер облетает тор", testGliderWrapsAroundTorus},
        {"края поля", testEdgesWithAndWithoutWrap},
        {"лёгкий корабль", testLightweightSpaceship},
        {"периоды осцилляторов", testOscillatorPeriods},
        {"долгожитель исчезает за 130 поколений", testDiehardDiesAt130},
        {"ружьё Госпера, период 30", testGosperGunHasPeriod30},
        {"шаблон у края поля", testStampWrapsOrClips},
        {"изменение размера", testResizeKeepsCenter},
        {"случайное заполнение", testRandomize},
        {"другие правила", testOtherRules},
        {"счётчик изменений", testRevisionChanges},
    };

    for (const auto& [name, test] : tests) {
        const int before = failures;
        test();
        std::printf("%s %s\n", failures == before ? "[ OK ]" : "[FAIL]", name);
    }
    std::printf("\n%s: ошибок %d\n", failures == 0 ? "Все тесты пройдены" : "Есть ошибки", failures);
    return failures == 0 ? 0 : 1;
}
