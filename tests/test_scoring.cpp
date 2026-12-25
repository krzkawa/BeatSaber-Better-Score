#include "check.hpp"
#include "../src/engine/scoring.hpp"
#include <cfenv>
#include <chrono>
#include <limits>
#include <random>
using namespace cscore;

// ---- independent model of the vanilla game, written from the published rules rather than from the engine ----
namespace vanilla {
struct Def { int center, minB, maxB, minA, maxA, fixed; bool head, link, ah, at; };
Def const normal{15, 0, 70, 0, 30, 0, 0, 0, 0, 0}, arcHead{15, 0, 70, 30, 30, 0, 0, 0, 1, 0}, arcTail{15, 70, 70, 0, 30, 0, 0, 0, 0, 1},
    arcBoth{15, 70, 70, 30, 30, 0, 0, 0, 1, 1}, chainHead{15, 0, 70, 0, 0, 0, 1, 0, 0, 0}, chainLink{0, 0, 0, 0, 0, 20, 0, 1, 0, 0};
Def const all[] = {normal, arcHead, arcTail, arcBoth, chainHead, chainLink};
int roundToInt(float f) { std::fesetround(FE_TONEAREST); return int(std::nearbyint(double(f))); }
int cut(Def const& d, float b, float a, float dist) {
    if (d.fixed) return d.fixed;
    float c = dist / 0.3f; c = c < 0 ? 0 : c > 1 ? 1 : c;
    return roundToInt(d.minB + float(d.maxB - d.minB) * b) + roundToInt(d.minA + float(d.maxA - d.minA) * a) + roundToInt(d.center * (1 - c));
}
struct Counter {
    int m = 1, p = 0, need = 2;
    void good() { if (m < 8 && ++p >= need) { m *= 2; p = 0; need = m * 2; } }
    void bad() { p = 0; if (m > 1) { m /= 2; need = m * 2; } }
};
}
static NoteTraits traits(vanilla::Def const& d) { return {d.center, d.minB, d.maxB, d.minA, d.maxA, d.fixed, bool(d.head), bool(d.link), bool(d.ah), bool(d.at)}; }
static CutInput cut(float b, float a, float dist, Direction dir = Direction::Down) {
    CutInput c; c.preRating = b; c.postRating = a; c.preAngle = b * 100.0; c.postAngle = a * 60.0; c.centerDistance = dist; c.direction = dir; return c;
}
static NoteResult one(Config cfg, CutInput const& c, vanilla::Def const& d = vanilla::normal) {
    Engine e(cfg); auto s = e.assign(Event::GoodCut, true); return e.finish(s, Event::GoodCut, traits(d), c, true);
}
static CutInput const perfect = cut(1, 1, 0);

TEST("vanilla: every note type, 600k random cuts, exact match") {
    std::mt19937 rng(7); std::uniform_real_distribution<float> u(0, 1), far(0, 0.6f);
    Engine e{Config{}}; Slot slot;
    for (auto const& d : vanilla::all)
        for (int i = 0; i < 100000; i++) {
            auto c = cut(u(rng), u(rng), far(rng));
            int want = vanilla::cut(d, c.preRating, c.postRating, c.centerDistance);
            auto r = e.preview(traits(d), c, slot);
            if (r.points != want || r.vanillaPoints != want) CHECK_EQ(r.points, int64_t(want)); else checks++;
        }
}
TEST("vanilla: ties round to even like Unity") {
    // 70 * 0.05 = 3.5 -> 4, 30 * 0.05 = 1.5 -> 2, 30 * 0.15 = 4.5 -> 4
    for (int i = 0; i <= 2000; i++) {
        float x = i / 2000.f;
        CHECK_EQ(one({}, cut(x, x, x * 0.3f)).points, int64_t(vanilla::cut(vanilla::normal, x, x, x * 0.3f)));
    }
}
TEST("vanilla: known values") {
    CHECK_EQ(one({}, perfect).points, int64_t(115));
    CHECK_EQ(one({}, cut(0, 0, 1)).points, int64_t(0));
    CHECK_EQ(one({}, cut(0, 0, 0)).points, int64_t(15));
    CHECK_EQ(one({}, perfect, vanilla::chainHead).points, int64_t(85));
    CHECK_EQ(one({}, cut(0, 0, 1), vanilla::chainLink).points, int64_t(20));
    CHECK_EQ(one({}, cut(1, 0, 0), vanilla::arcHead).points, int64_t(115));
    CHECK_EQ(one({}, cut(0, 1, 0), vanilla::arcTail).points, int64_t(115));
}
TEST("vanilla: whole maps with misses, bad cuts, bombs and walls match note for note") {
    std::mt19937 rng(3); std::uniform_real_distribution<float> u(0, 1);
    for (int map = 0; map < 200; map++) {
        Engine e{Config{}}; vanilla::Counter now, best; int64_t total = 0, max = 0; int combo = 0, maxCombo = 0;
        for (int i = 0; i < 1000; i++) {
            auto const& d = vanilla::all[rng() % 6]; int roll = rng() % 100;
            if (roll == 0) { now.bad(); combo = 0; e.wall(); continue; }
            if (roll == 1) { now.bad(); combo = 0; auto s = e.assign(Event::Bomb, false); e.finish(s, Event::Bomb, {}, {}, false); continue; }
            best.good(); max += int64_t(vanilla::cut(d, 1, 1, 0)) * best.m;
            if (roll < 6) {
                auto ev = roll < 4 ? Event::Miss : Event::BadCut; now.bad(); combo = 0;
                auto s = e.assign(ev, true); CHECK_EQ(s.multiplier, double(now.m)); e.finish(s, ev, traits(d), {}, true);
            } else {
                auto c = cut(u(rng), u(rng), u(rng) * 0.4f); now.good(); combo++; maxCombo = std::max(maxCombo, combo);
                total += int64_t(vanilla::cut(d, c.preRating, c.postRating, c.centerDistance)) * now.m;
                auto s = e.assign(Event::GoodCut, true); CHECK_EQ(s.multiplier, double(now.m)); e.finish(s, Event::GoodCut, traits(d), c, true);
            }
            CHECK_EQ(e.total(), total); CHECK_EQ(e.idealTotal(), max); CHECK_EQ(e.combo(), combo); CHECK_EQ(e.maxCombo(), maxCombo);
        }
    }
}
TEST("vanilla: full combo maximum for 100 notes") {
    Engine e{Config{}};
    for (int i = 0; i < 100; i++) { auto s = e.assign(Event::GoodCut, true); e.finish(s, Event::GoodCut, {}, perfect, true); }
    // (n - 13) * 920 + 4715 is the community formula for the maximum score
    CHECK_EQ(e.total(), int64_t(87 * 920 + 4715)); CHECK_EQ(e.total(), e.idealTotal());
}
TEST("notes finish later than they are ordered") {
    Engine e{Config{}};
    Slot s[3]; for (auto& x : s) x = e.assign(Event::GoodCut, true);
    e.finish(s[2], Event::GoodCut, {}, perfect, true); e.finish(s[0], Event::GoodCut, {}, perfect, true); e.finish(s[1], Event::GoodCut, {}, perfect, true);
    CHECK_EQ(e.total(), int64_t(115 + 230 + 230));
}
TEST("swing angles: minimum, maximum, required, beyond vanilla") {
    Config c; c.pre.minAngle = 50; c.pre.maxAngle = 150;
    auto pre = [&](double angle) { auto x = cut(1, 0, 1); x.preRating = float(std::min(1.0, angle / 100)); x.preAngle = angle; return one(c, x).prePoints; };
    CHECK_EQ(pre(0), 0.0); CHECK_EQ(pre(50), 0.0); CHECK_EQ(pre(100), 35.0); CHECK_EQ(pre(150), 70.0); CHECK_EQ(pre(400), 70.0);
    c.pre.requiredAngle = 90; c.pre.minPoints = 10;
    CHECK_EQ(pre(89), 0.0); CHECK(pre(90) > 10);
    c = {}; c.pre.minAngle = 80; c.pre.maxAngle = 40; CHECK(std::isfinite(pre(60)));
}
TEST("curves hit both ends and never decrease") {
    for (int k = 0; k < 5; k++) for (double s : {0.1, 0.5, 1.0, 2.0, 10.0}) {
        CHECK_EQ(applyCurve(Curve(k), s, 0), 0.0); CHECK_EQ(applyCurve(Curve(k), s, 1), 1.0);
        double last = 0; for (int i = 0; i <= 100; i++) { double v = applyCurve(Curve(k), s, i / 100.0); CHECK(v >= last - 1e-12 && v <= 1 + 1e-12); last = v; }
    }
    CHECK_NEAR(applyCurve(Curve::Polynomial, 2, 0.5), 0.25, 1e-12); CHECK(applyCurve(Curve::Logarithmic, 5, 0.5) > 0.5); CHECK(applyCurve(Curve::Exponential, 5, 0.5) < 0.5);
}
TEST("each cut direction can have its own curve and weight") {
    Config c; c.directionCurves = true; c.center.enabled = false;
    c.directionCurve[int(Direction::Up)] = int(Curve::Polynomial); c.directionWeight[int(Direction::Left)] = 0.5;
    CHECK_EQ(one(c, cut(.5f, .5f, 0, Direction::Down)).points, int64_t(50));
    CHECK(one(c, cut(.5f, .5f, 0, Direction::Up)).points < 30);
    CHECK_EQ(one(c, cut(1, 1, 0, Direction::Left)).points, int64_t(50));
    for (int d = 0; d < 9; d++) CHECK(one(c, cut(1, 1, 0, Direction(d))).points > 0);
}
TEST("cut accuracy: centre, edge, angle, direction, limits") {
    Config c; c.pre.enabled = c.post.enabled = false; c.center.maxPoints = 100; c.angle = {.enabled = true, .limit = 45, .maxPoints = 50}; c.direction = {.enabled = true, .limit = 60, .maxPoints = 20};
    auto x = perfect; CHECK_EQ(one(c, x).points, int64_t(170)); CHECK_EQ(one(c, x).cutAccuracy, 1.0);
    x.centerDistance = 0.15f; x.planeAngle = 22.5; x.directionDeviation = 30; CHECK_EQ(one(c, x).points, int64_t(85)); CHECK_NEAR(one(c, x).cutAccuracy, 0.5, 1e-6);
    x.centerDistance = 5; x.planeAngle = 90; x.directionDeviation = 180; CHECK_EQ(one(c, x).points, int64_t(0));
    c.minCutPoints = 12; CHECK_EQ(one(c, x).points, int64_t(12)); c.maxCutPoints = 60; CHECK_EQ(one(c, perfect).points, int64_t(60));
}
TEST("caps") {
    Config c; c.maxPointsPerNote = 80; CHECK_EQ(one(c, perfect).points, int64_t(80));
    c = {}; c.minPointsPerNote = 30; CHECK_EQ(one(c, cut(0, 0, 1)).points, int64_t(30));
    c = {}; c.maxPointsPerSwing = 50; CHECK_EQ(one(c, perfect).points, int64_t(65));
    c = {}; c.scoreMultiplier = 2; CHECK_EQ(one(c, perfect).points, int64_t(230));
    c = {}; c.maxMapScore = 1000; Engine e(c);
    for (int i = 0; i < 100; i++) e.finish(e.assign(Event::GoodCut, true), Event::GoodCut, {}, perfect, true);
    CHECK_EQ(e.total(), int64_t(1000)); CHECK_EQ(e.idealTotal(), int64_t(1000));
}
TEST("multiplier modes") {
    Config c; c.multiplierMode = int(MultiplierMode::ComboThreshold); c.badCut.combo = int(ComboEffect::Subtract); c.badCut.comboLoss = 5; Engine e(c);
    for (int i = 0; i < 14; i++) e.assign(Event::GoodCut, true);
    CHECK_EQ(e.multiplier(), 8.0); e.assign(Event::BadCut, true); CHECK_EQ(e.combo(), 9); CHECK_EQ(e.multiplier(), 4.0); CHECK_NEAR(e.multiplierProgress(), 3 / 8.0, 1e-12);
    c = {}; c.multiplierMode = int(MultiplierMode::Formula); c.multiplierFormula = "1 + combo / 10"; Engine f(c);
    for (int i = 0; i < 25; i++) f.assign(Event::GoodCut, true);
    CHECK_NEAR(f.multiplier(), 3.5, 1e-12);
    c = {}; c.multiplierMode = int(MultiplierMode::Off); Engine g(c); for (int i = 0; i < 50; i++) g.assign(Event::GoodCut, true); CHECK_EQ(g.multiplier(), 1.0);
    c = {}; c.maxMultiplier = 3; Engine h(c); for (int i = 0; i < 50; i++) h.assign(Event::GoodCut, true); CHECK_EQ(h.multiplier(), 3.0);
    c = {}; c.levelCount = 8; for (auto& n : c.levelHits) n = 1; Engine k(c); for (int i = 0; i < 50; i++) k.assign(Event::GoodCut, true); CHECK_EQ(k.multiplier(), 128.0);
    c = {}; c.levelCount = 1; Engine m(c); m.assign(Event::GoodCut, true); CHECK_EQ(m.multiplier(), 1.0);
}
TEST("combo and multiplier penalties per event") {
    auto after = [](ComboEffect ce, MultiplierEffect me) { Config c; c.miss.combo = int(ce); c.miss.multiplier = int(me); c.miss.comboLoss = 6; Engine e(c);
        for (int i = 0; i < 20; i++) e.assign(Event::GoodCut, true); e.assign(Event::Miss, true); return std::pair{e.combo(), e.multiplier()}; };
    CHECK((after(ComboEffect::None, MultiplierEffect::None) == std::pair{20, 8.0})); CHECK((after(ComboEffect::Reset, MultiplierEffect::StepDown) == std::pair{0, 4.0}));
    CHECK((after(ComboEffect::Subtract, MultiplierEffect::Reset) == std::pair{14, 1.0})); CHECK((after(ComboEffect::Halve, MultiplierEffect::LoseProgress) == std::pair{10, 8.0}));
    Config c; c.bomb.combo = int(ComboEffect::None); c.bomb.multiplier = int(MultiplierEffect::None); Engine e(c); e.assign(Event::GoodCut, true); e.assign(Event::Bomb, false); CHECK_EQ(e.combo(), 1);
}
TEST("events award, subtract or do nothing; total never below zero") {
    for (auto ev : {Event::Miss, Event::BadCut, Event::Bomb, Event::Wall}) {
        Config c; EventRule rule{int(PointEffect::Award), 50, true, 0, 0, 0}; c.miss = c.badCut = c.bomb = c.wall = rule; auto fire = [&](Engine& e) { return ev == Event::Wall ? e.wall() : e.finish(e.assign(ev, ev != Event::Bomb), ev, {}, {}, ev != Event::Bomb); };
        Engine e(c); for (int i = 0; i < 2; i++) e.assign(Event::GoodCut, true); CHECK_EQ(fire(e).added, int64_t(100)); CHECK(e.idealTotal() >= e.total());
        rule.points = int(PointEffect::Subtract); c.miss = c.badCut = c.bomb = c.wall = rule; Engine f(c); auto r = fire(f); CHECK_EQ(r.points, int64_t(-50)); CHECK_EQ(f.total(), int64_t(0)); CHECK_EQ(r.added, int64_t(0));
        rule.points = 0; c.miss = c.badCut = c.bomb = c.wall = rule; Engine g(c); CHECK_EQ(fire(g).added, int64_t(0));
    }
}
TEST("note types: scale, measured links, measured arcs") {
    Config c; c.chainLinkScale = 0; CHECK_EQ(one(c, perfect, vanilla::chainLink).points, int64_t(0)); c.minPointsPerNote = 10; CHECK_EQ(one(c, perfect, vanilla::chainLink).points, int64_t(0));
    c = {}; c.chainLinkScale = -1; CHECK_EQ(one(c, perfect, vanilla::chainLink).points, int64_t(-20)); c = {}; c.chainLinkPoints = 50; CHECK_EQ(one(c, perfect, vanilla::chainLink).points, int64_t(50));
    c = {}; c.chainLinkMode = int(ChainLinkMode::Measured); CHECK_EQ(one(c, perfect, vanilla::chainLink).points, int64_t(85)); CHECK_EQ(one(c, cut(0, 0, 0), vanilla::chainLink).points, int64_t(15));
    c = {}; c.arcAutoSwing = false; CHECK_EQ(one(c, cut(1, 0, 0), vanilla::arcHead).points, int64_t(85)); c = {}; c.arcHeadScale = 2; CHECK_EQ(one(c, perfect, vanilla::arcHead).points, int64_t(230)); CHECK_EQ(one(c, perfect).points, int64_t(115));
}
TEST("formulas drive the score") {
    Config c; c.useNoteFormula = true; CHECK_EQ(one(c, perfect).points, int64_t(115)); CHECK_EQ(one(c, cut(0, 0, 0)).points, int64_t(69)); CHECK_EQ(one(c, perfect, vanilla::chainLink).points, int64_t(20));
    c.noteFormula = "vanillaScore"; CHECK_EQ(one(c, cut(.33f, .77f, .1f)).points, int64_t(vanilla::cut(vanilla::normal, .33f, .77f, .1f)));
    c.noteFormula = "100 / cutDistance"; auto r = one(c, perfect); CHECK_EQ(r.points, int64_t(0)); CHECK(r.mathError);
    c = {}; c.useSwingFormula = true; c.swingFormula = "min(preAccuracy, postAccuracy)"; CHECK_EQ(one(c, cut(1, .5f, 1)).points, int64_t(50));
    c = {}; c.useCutFormula = true; c.cutFormula = "centerAccuracy ^ 2"; CHECK_EQ(one(c, cut(0, 0, .15f)).points, int64_t(4));
    c = {}; c.useNoteFormula = true; c.noteFormula = "oops("; Engine e(c); CHECK(!e.usable()); CHECK(e.problems().size() == 1);
}
TEST("perfect play never exceeds the reported maximum") {
    std::vector<Config> all; for (auto const& p : presets()) all.push_back(p.config); all.push_back(customTemplate());
    for (auto const& c : all) { CHECK(validate(c).empty()); auto copy = c; CHECK(sanitize(copy).empty()); Engine e(c); CutInput x = perfect; x.preAngle = 180; x.postAngle = 180;
        for (int i = 0; i < 300; i++) { auto const& d = vanilla::all[i % 6]; e.finish(e.assign(Event::GoodCut, true), Event::GoodCut, traits(d), x, true); }
        CHECK_EQ(e.total(), e.idealTotal()); CHECK(e.total() > 0); }
}
TEST("presets favour what they promise") {
    auto const& p = presets(); auto clean = cut(.4f, .4f, 0), big = cut(1, 1, .28f);
    CHECK(one(p[1].config, clean).points > one(p[1].config, big).points); CHECK(one(p[2].config, big).points > one(p[2].config, clean).points);
}
TEST("extreme settings: random configs stay finite and in range") {
    std::mt19937 rng(11); auto pick = [&](double lo, double hi) { int r = rng() % 4; return r == 0 ? lo : r == 1 ? hi : std::uniform_real_distribution<double>(lo, hi)(rng); };
    float bad[] = {0, 1, -1, 1e30f, -1e30f, NAN, INFINITY};
    for (int i = 0; i < 3000; i++) {
        Config c; for (auto const& f : fields()) switch (f.type) { case FieldType::Bool: f.asBool(c) = rng() & 1; break; case FieldType::Int: case FieldType::Enum: f.asInt(c) = int(pick(f.min, f.max)); break; case FieldType::Float: f.asFloat(c) = pick(f.min, f.max); break; default: break; }
        CHECK(sanitize(c).empty()); Engine e(c);
        for (int k = 0; k < 60; k++) { CutInput x; x.preRating = bad[rng() % 7]; x.postRating = bad[rng() % 7]; x.preAngle = bad[rng() % 7]; x.postAngle = bad[rng() % 7]; x.centerDistance = bad[rng() % 7]; x.planeAngle = bad[rng() % 7]; x.directionDeviation = bad[rng() % 7]; x.direction = Direction(int(rng() % 12) - 1);
            auto ev = Event(rng() % 4); auto r = e.finish(e.assign(ev, rng() & 1), ev, traits(vanilla::all[rng() % 6]), x, rng() & 1); if (rng() % 10 == 0) e.wall();
            CHECK(e.total() >= 0 && e.total() <= Engine::kHardCap && e.idealTotal() >= e.total() && e.idealTotal() <= Engine::kHardCap); CHECK(std::isfinite(r.multiplier) && std::abs(r.points) <= Engine::kHardCap); CHECK(e.combo() >= 0); }
    }
}
TEST("sanitize repairs values") {
    Config c; c.pre.maxPoints = NAN; c.levelCount = 99; c.multiplierMode = -4; c.center.limit = 0; c.scoreMultiplier = INFINITY; auto fixed = sanitize(c);
    CHECK_EQ(fixed.size(), size_t(5)); CHECK_EQ(c.pre.maxPoints, 70.0); CHECK_EQ(c.levelCount, 8); CHECK_EQ(c.multiplierMode, 0); CHECK(c.center.limit > 0); CHECK_EQ(c.scoreMultiplier, 1.0);
}
TEST("preview changes nothing") { Engine e{Config{}}; auto s = e.assign(Event::GoodCut, true); auto t = e.total(); auto p = e.preview({}, perfect, s); CHECK_EQ(e.total(), t); CHECK_EQ(p.points, e.finish(s, Event::GoodCut, {}, perfect, true).points); }
TEST("speed: a 100k note map with formulas") {
    Config c = customTemplate(); c.useSwingFormula = c.useCutFormula = true; c.multiplierMode = 2; Engine e(c); auto t = std::chrono::steady_clock::now();
    for (int i = 0; i < 100000; i++) e.finish(e.assign(Event::GoodCut, true), Event::GoodCut, {}, perfect, true);
    double us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t).count() / 1e5; std::printf("  %.2f us per note\n", us); CHECK(us < 100);
}
