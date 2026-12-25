#include "check.hpp"
#include "../src/engine/formula.hpp"
#include <chrono>
#include <random>
#include <string>
using namespace cscore;

static Variables vars() {
    Variables v;
    v[Var::BaseScore] = 100;
    v[Var::SwingAccuracy] = 0.5;
    v[Var::CutAccuracy] = 1;
    v[Var::Combo] = 25;
    v[Var::CutDistance] = 0;
    return v;
}
static double run(std::string_view s) {
    auto f = Formula::compile(s, FormulaStage::Note);
    if (!f.valid()) std::printf("  '%.*s' -> %s\n", int(s.size()), s.data(), f.error().c_str());
    CHECK(f.valid());
    return f.evaluate(vars()).value;
}
static std::string err(std::string_view s, FormulaStage stage = FormulaStage::Note) {
    auto f = Formula::compile(s, stage);
    CHECK(!f.valid());
    CHECK(!f.error().empty());
    auto r = f.evaluate(vars());
    CHECK(r.value == 0 && r.mathError);
    return f.error();
}

TEST("operators and precedence") {
    CHECK_EQ(run("1 + 2 * 3"), 7.0);
    CHECK_EQ(run("(1 + 2) * 3"), 9.0);
    CHECK_EQ(run("10 - 4 - 3"), 3.0);
    CHECK_EQ(run("2 ^ 3 ^ 2"), 512.0);
    CHECK_EQ(run("-2 ^ 2"), -4.0);
    CHECK_EQ(run("2 ^ -1"), 0.5);
    CHECK_EQ(run("7 % 4"), 3.0);
    CHECK_EQ(run("--3"), 3.0);
    CHECK_EQ(run("12 / 3 / 2"), 2.0);
    CHECK_EQ(run(".5 + 1."), 1.5);
    CHECK_EQ(run("1 < 2 && 3 >= 3 || 0"), 1.0);
    CHECK_EQ(run("!(1 == 2)"), 1.0);
    CHECK_EQ(run("1 != 1"), 0.0);
}
TEST("functions") {
    CHECK_EQ(run("min(3, max(1, 2))"), 2.0);
    CHECK_EQ(run("clamp(5, 0, 1)"), 1.0);
    CHECK_EQ(run("lerp(10, 20, 0.25)"), 12.5);
    CHECK_EQ(run("if(combo > 20, 1, 2)"), 1.0);
    CHECK_EQ(run("step(0.5, 0.5)"), 1.0);
    CHECK_NEAR(run("exp(ln(5))"), 5, 1e-12);
    CHECK_NEAR(run("log10(1000)"), 3, 1e-12);
    CHECK_NEAR(run("sin(90)"), 1, 1e-12);
    CHECK_NEAR(run("pi + e"), 5.859874482048838, 1e-12);
    CHECK_EQ(run("abs(-2) + sqrt(9) + round(2.6) + floor(2.6) + ceil(2.1) + sign(-4)"), 12.0);
}
TEST("example formulas from the request") {
    CHECK_NEAR(run("baseScore * (0.4 * swingAccuracy + 0.6 * cutAccuracy)"), 80, 1e-9);
    CHECK_NEAR(run("baseScore * exp(-3 * (1 - swingAccuracy))"), 100 * std::exp(-1.5), 1e-9);
    CHECK_NEAR(run("baseScore * ln(1 + 9 * swingAccuracy) / ln(10)"), 100 * std::log(5.5) / std::log(10), 1e-9);
    CHECK_NEAR(run("baseScore * (0.2*swingAccuracy + 0.3*swingAccuracy^2 + 0.5*swingAccuracy^3)"), 100 * (0.1 + 0.075 + 0.0625), 1e-9);
}
TEST("names ignore case") { CHECK_EQ(run("BASESCORE + MIN(1,2)"), 101.0); }
TEST("invalid input is rejected with a message") {
    for (auto s : {"", "   ", "1 +", "* 2", "(1", "1)", "1 2", "foo", "foo(1)", "min(1)", "min(1,2,3)", "min", "2x", "1..2", "1.2.3", "@", "1;2", "a=1",
                   "system(1)", "\"ls\"", "$(ls)", "`id`", "combo combo", "()", "min(,1)", "if(1,2)", "1 = 1", "1 & 1", "\xff\xfe", "3e5"})
        err(s);
    CHECK(err("(1 + 2").find("Missing") != std::string::npos);
    CHECK(err("bogus * 2").find("bogus") != std::string::npos);
    CHECK_EQ(Formula::compile("1 + bogus", FormulaStage::Note).errorPosition(), size_t(4));
}
TEST("variables are limited to the stage that knows them") {
    err("cutAccuracy", FormulaStage::Swing);
    err("swingAccuracy", FormulaStage::Multiplier);
    err("cutAccuracy", FormulaStage::Cut);
    CHECK(Formula::compile("combo", FormulaStage::Multiplier).valid());
    for (auto const& v : variables())
        CHECK(Formula::compile(v.name, FormulaStage::Note).valid());
}
TEST("limits on size and nesting") {
    err(std::string(600, '1'));
    err(std::string(400, '('));
    err(std::string(400, '-') + "1");
    std::string many = "1";
    while (many.size() < 500) many += "+1";
    CHECK(!Formula::compile(many, FormulaStage::Note).valid() || run(many) > 0);
}
TEST("math errors never escape") {
    for (auto s : {"1 / 0", "1 % 0", "0 / 0", "sqrt(-1)", "ln(0)", "ln(-1)", "log10(0)", "exp(10000)", "10 ^ 10000", "(-8) ^ 0.5", "0 ^ -1", "baseScore / cutDistance", "tan(90) * exp(700) * exp(700)"}) {
        auto r = Formula::compile(s, FormulaStage::Note).evaluate(vars());
        CHECK(std::isfinite(r.value));
        CHECK(r.mathError);
    }
    CHECK(std::isfinite(run("clamp(1, 5, 2)")));
}
TEST("non-finite variables are neutralised") {
    Variables v;
    v[Var::Combo] = NAN;
    v[Var::BaseScore] = INFINITY;
    auto r = Formula::compile("combo + baseScore", FormulaStage::Note).evaluate(v);
    CHECK(r.value == 0 && r.mathError);
}
TEST("fuzz: random text never crashes and always gives a finite number") {
    std::mt19937 rng(1);
    char const* tokens[] = {"1", "0", ".5", "combo", "baseScore", "+", "-", "*", "/", "%", "^", "(", ")", ",", "min(", "if(", "ln(", "sqrt(", "<", "==", "&&", "||", "!", " ", "9999999", "exp(", "clamp(", "#", "\x80"};
    int valid = 0;
    for (int i = 0; i < 300000; i++) {
        std::string s;
        int n = rng() % 14 + 1;
        for (int k = 0; k < n; k++) s += tokens[rng() % std::size(tokens)];
        auto f = Formula::compile(s, FormulaStage::Note);
        valid += f.valid();
        if (!std::isfinite(f.evaluate(vars()).value)) CHECK(false);
    }
    CHECK(valid > 1000);
}
TEST("speed") {
    auto f = Formula::compile("baseScore * (0.4 * swingAccuracy + 0.6 * cutAccuracy)", FormulaStage::Note);
    auto v = vars();
    double sum = 0;
    auto t = std::chrono::steady_clock::now();
    for (int i = 0; i < 1000000; i++) { v[Var::Combo] = i; sum += f.evaluate(v).value; }
    double ns = std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - t).count() / 1e6;
    std::printf("  %.0f ns per evaluation (%g)\n", ns, sum);
    CHECK(ns < 20000);
}
