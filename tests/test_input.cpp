#include "check.hpp"
#include "../src/engine/formula.hpp"
#include "../src/engine/formula_edit.hpp"
#include "../src/engine/swing_measure.hpp"
#include <random>
using namespace cscore;

static Vec3 const X{1, 0, 0};
static Vec3 tilted(double deg) { double r = deg * 3.14159265358979 / 180; return {std::cos(r), std::sin(r), 0}; }

TEST("swing: adds the whole movement, beyond the game's limit") {
    SwingMeter m(10, X);
    for (int i = 0; i < 30; i++) CHECK(m.add({10 - i / 90.0, 6, X}));
    CHECK_NEAR(m.degrees(), 180, 1e-9);
    CHECK_EQ(swingAngle(1, 100, m.degrees(), true), m.degrees());
}
TEST("swing: 0.4 second window in both directions") {
    SwingMeter m(10, X); CHECK(!m.add({9.5, 5, X})); CHECK(!m.add({10.5, 5, X})); CHECK(m.add({10.39, 5, X})); CHECK(m.add({9.61, 5, X})); CHECK_EQ(m.degrees(), 10.0);
}
TEST("swing: movement in another plane fades out from 75 to 90 degrees") {
    for (auto [deg, part] : {std::pair{0., 1.}, {75., 1.}, {82.5, .5}, {89.999, 0.}}) { SwingMeter m(0, X); CHECK(m.add({0, 10, tilted(deg)})); CHECK_NEAR(m.degrees(), 10 * part, 1e-2); }
    SwingMeter m(0, X); CHECK(!m.add({0, 10, tilted(120)})); CHECK_EQ(m.degrees(), 0.0);
}
TEST("swing: agrees with the game below its maximum, ignores garbage") {
    CHECK_EQ(swingAngle(0.5, 100, 77, true), 50.0); CHECK_EQ(swingAngle(1, 60, 20, true), 60.0); CHECK_EQ(swingAngle(1, 60, 20, false), 20.0); CHECK_EQ(swingAngle(-1, 60, 0, true), 0.0);
    SwingMeter m(0, X); m.add({0, NAN, X}); m.add({0, -4, X}); m.add({0, INFINITY, X}); CHECK(!m.add({NAN, 1, X})); CHECK_EQ(m.degrees(), 0.0); CHECK_EQ(angleBetween({}, X), 0.0);
}
static std::string typed(std::initializer_list<char const*> keys) { FormulaEdit e; for (auto k : keys) e.insert(k); return e.text(); }
TEST("keypad: spacing") {
    CHECK(typed({"baseScore", "*", "(", "0", ".", "4", "+", "swingAccuracy", ")"}) == "baseScore * (0.4 + swingAccuracy)");
    CHECK(typed({"min(", "combo", ",", "-", "3", ")"}) == "min(combo, - 3)"); CHECK(typed({"-", "1"}) == "-1"); CHECK(typed({"1", "2", "3"}) == "123"); CHECK(typed({"combo", "combo"}) == "combo combo");
}
TEST("keypad: whole words move and delete together") {
    FormulaEdit e; e.set("combo >= 12"); e.backspace(); CHECK(e.text() == "combo >= 1"); e.backspace(); e.backspace(); CHECK(e.text() == "combo "); e.backspace(); CHECK(e.text().empty()); e.backspace(); e.left(); e.right(); CHECK_EQ(e.cursor(), size_t(0));
    e.set("p1 + combo"); e.left(); CHECK(e.display() == "p1 + |combo"); e.left(); e.left(); CHECK_EQ(e.cursor(), size_t(0)); e.right(); CHECK(e.display() == "p1| + combo"); e.right(); e.right(); CHECK_EQ(e.cursor(), e.text().size()); e.home(); e.insert("2"); e.insert("*"); CHECK(e.text() == "2 * p1 + combo");
}
TEST("keypad: length limit") { FormulaEdit e; e.set(std::string(Formula::kMaxLength, '1')); CHECK(!e.insert("1")); CHECK_EQ(e.text().size(), Formula::kMaxLength); }
TEST("keypad: random use never breaks") {
    std::mt19937 rng(4); char const* k[] = {"1", ".", "combo", "min(", "+", "<=", "&&", "(", ")", ",", "!"}; FormulaEdit e;
    for (int i = 0; i < 50000; i++) { switch (rng() % 7) { case 0: e.backspace(); break; case 1: e.left(); break; case 2: e.right(); break; case 3: if (rng() % 50 == 0) e.set("a ++  b"); break; default: e.insert(k[rng() % std::size(k)]); } CHECK(e.cursor() <= e.text().size()); Formula::compile(e.text(), FormulaStage::Note); }
}
