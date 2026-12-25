// Runs the real integration code (src/game) against the model in tests/mock/mock_game.hpp.
#include "check.hpp"
#include "mock_game.hpp"
#include "../src/game/hooks.hpp"
#include "../src/game/session.hpp"
#include "../src/ui/overlay.hpp"
#include <filesystem>
#include <memory>
#include <random>
using namespace cscore; using namespace GlobalNamespace;
using S = NoteData::ScoringType; using G = NoteData::GameplayType; using M = ScoreMultiplierCounter::MultiplierEventType;

static std::string label;  // what the player would see during the map
static std::string resultsLabel;
namespace cscore::ui::overlay { void show(game::Session const& s) { label = "custom " + s.profile; } void showRefusal(std::string const& r) { label = "refused " + r; } void update(game::Session const&) {} void hide() { label = ""; } }
namespace cscore::ui::results { void label(ResultsViewController*, std::string const& p) { resultsLabel = p; } }

// the hooks are looked up through these, the way the game's own code would reach them
struct Hook { void (*start)(ScoreController*); void (*destroy)(ScoreController*); void (*late)(ScoreController*); void (*despawn)(ScoreController*, ScoringElement*); void (*wall)(ScoreController*);
    void (*comboCut)(ComboController*, NoteController*, by_ref<NoteCutInfo const>); void (*comboMiss)(ComboController*, NoteController*); void (*comboWall)(ComboController*); void (*flying)(FlyingScoreEffect*, int, int);
    LevelCompletionResults* (*fill)(PrepareLevelCompletionResults*, LevelCompletionResultsBase_LevelEndStateType, LevelCompletionResultsBase_LevelEndAction); int (*maxScore)(IReadonlyBeatmapData*);
    void (*process)(by_ref<BeatmapKey const>, PlayerData*, PlayerLevelStatsData*, LevelCompletionResults*, IReadonlyBeatmapData*, PlatformLeaderboardsModel*); void (*results)(ResultsViewController*, bool, bool, bool); };
static Hook hook;
static void* flamingoHook(std::string const& name) { for (auto& [n, h] : flamingo::hooks) if (n == name) return h; return nullptr; }

struct Map {
    ScoreController c; ComboController combo; SaberMovementData saber; std::vector<std::unique_ptr<ScoringElement>> elements; std::vector<std::unique_ptr<NoteData>> notes; std::vector<std::pair<int, int>> scores; std::vector<std::pair<int, float>> mults;
    System::Action_2<int, int> onScore{[this](int a, int b) { scores.push_back({a, b}); }}; System::Action_2<int, float> onMult{[this](int a, float b) { mults.push_back({a, b}); }};
    std::vector<int> combos; int breaks = 0; System::Action_1<int> onCombo{[this](int v) { combos.push_back(v); }}; System::Action onBreak{[this] { breaks++; }};
    int64_t want = 0; ScoreMultiplierCounter ref; float t = 0;
    Map() { c.scoreDidChangeEvent = &onScore; c.multiplierDidChangeEvent = &onMult; combo.comboDidChangeEvent = &onCombo; combo.comboBreakingEventHappenedEvent = &onBreak; hook.start(&c); }
    ~Map() { hook.destroy(&c); }
    NoteData* note(S type, G kind = G::Normal) { notes.push_back(std::make_unique<NoteData>()); auto n = notes.back().get(); n->scoringType = type; n->gameplayType = kind; n->time = t; return n; }
    void insert(ScoringElement* e) { auto& v = c.sorted.v; v.insert(std::upper_bound(v.begin(), v.end(), e, [](auto a, auto b) { return a->time < b->time; }), e); }
    void swing(double cutTime, int before, int after, float angle) { for (int i = before; i > 0; i--) saber.add(float(cutTime - (i - 1) * 0.01), angle); for (int i = 1; i <= after; i++) saber.add(float(cutTime + i * 0.01), angle); }
    GoodCutScoringElement* good(S type, float pre, float post, float dist, bool finished = true) {
        auto n = note(type); auto e = new GoodCutScoringElement; elements.emplace_back(e); auto d = ScoreModel::GetNoteScoreDefinition(type); auto& b = e->buffer; b._noteScoreDefinition = d; b._noteCutInfo.noteData = n; b._noteCutInfo.cutDistanceToCenter = dist;
        b.counter._beforeCutRating = pre; b.counter._afterCutRating = post; b.counter._rateBeforeCut = d->maxBeforeCutScore > 0 && d->minBeforeCutScore != d->maxBeforeCutScore; b.counter._rateAfterCut = d->maxAfterCutScore > 0 && d->minAfterCutScore != d->maxAfterCutScore; b.counter._cutTime = t; b.counter._saberMovementData = &saber;
        auto r = [](float v) { return int(std::nearbyint(double(v))); }; float q = std::clamp(dist / 0.3f, 0.f, 1.f);
        e->cutScore = d->fixedCutScore ? d->fixedCutScore : r(d->minBeforeCutScore + float(d->maxBeforeCutScore - d->minBeforeCutScore) * pre) + r(d->minAfterCutScore + float(d->maxAfterCutScore - d->minAfterCutScore) * post) + r(d->maxCenterDistanceCutScore * (1 - q));
        e->maxPossibleCutScore = d->fixedCutScore ? d->fixedCutScore : d->maxBeforeCutScore + d->maxAfterCutScore + d->maxCenterDistanceCutScore; e->multiplierEventType = type == S::NoScore ? M::Neutral : M::Positive; e->noteData = n; e->time = t; e->isFinished = finished; insert(e); hook.comboCut(&combo, nullptr, {&b._noteCutInfo}); return e; }
    void bad(G kind = G::Normal) { auto n = note(kind == G::Bomb ? S::NoScore : S::Normal, kind); auto e = new BadCutScoringElement; elements.emplace_back(e); e->noteData = n; e->time = t; e->multiplierEventType = M::Negative; e->maxPossibleCutScore = kind == G::Bomb ? 0 : 115; insert(e); NoteCutInfo i; i.noteData = n; i.allIsOK = false; hook.comboCut(&combo, nullptr, {&i}); }
    void miss(S type = S::Normal, G kind = G::Normal) { auto n = note(type, kind); auto e = new MissScoringElement; elements.emplace_back(e); e->noteData = n; e->time = t; bool real = game::isScorable(n); e->multiplierEventType = real ? M::Negative : M::Neutral; e->maxPossibleCutScore = real ? 115 : 0; insert(e); combo.missed = n; hook.comboMiss(&combo, nullptr); }
    void wall() { hook.wall(&c); hook.comboWall(&combo); }
    void frame(float dt = 0.02f) { t += dt; c.songTime = t; hook.late(&c); }
};
static void use(std::string const& name, bool on = true) { auto& s = game::store(); s.settings.enabled = on; CHECK(bool(s.setActive(name))); game::updateSubmission(); }
static void with(Config c) { auto r = game::store().save("Custom", c); if (!r) std::printf("  %s\n", r.error.c_str()); CHECK(bool(r)); use("Custom"); }
static void play(Map& m, unsigned seed, int count) {
    std::mt19937 rng(seed); std::uniform_real_distribution<float> u(0, 1); S const types[] = {S::Normal, S::Normal, S::ArcHead, S::ArcTail, S::ArcHeadArcTail, S::ChainHead, S::ChainLink, S::ChainLinkArcHead, S::ChainHeadArcTail}; std::vector<ScoringElement*> open;
    for (int i = 0; i < count; i++) { int k = rng() % 40; if (k == 0) m.bad(); else if (k == 1) m.bad(G::Bomb); else if (k == 2) m.miss(); else if (k == 3) m.miss(S::NoScore, G::Bomb); else if (k == 4) m.wall(); else if (k == 5) m.good(S::NoScore, 1, 1, 0); else { auto e = m.good(types[rng() % 9], u(rng), u(rng), u(rng) * .4f, rng() % 3 == 0); if (!e->isFinished) open.push_back(e); }
        if (rng() % 4) m.frame(); if (!open.empty() && rng() % 2) { size_t x = rng() % open.size(); open[x]->isFinished = true; open.erase(open.begin() + x); } }
    for (auto e : open) e->isFinished = true; m.frame(1); m.frame(1);
}

TEST("install: all hooks go in, unsupported versions and missing methods are refused with a reason") {
    UnityEngine::Application::version = "1.47.0_1"; CHECK(game::installHooks().find("1.47.0") != std::string::npos); UnityEngine::Application::version = "1.45.3_30054";
    mock::missing = "ScoreController_LateUpdate"; CHECK(!game::installHooks().empty()); CHECK(flamingo::installed.empty()); mock::missing = "";
    flamingo::refuse = "ScoreController_Start"; CHECK(!game::installHooks().empty()); flamingo::refuse = ""; flamingo::installed.clear(); game::integrationError = game::installHooks(); CHECK(game::integrationError.empty()); CHECK_EQ(flamingo::installed.size(), size_t(13));
    std::filesystem::remove_all("build-tests/data"); game::store().load();
#define GET(member, name) hook.member = reinterpret_cast<decltype(hook.member)>(flamingoHook(#name)); CHECK(hook.member != nullptr)
    GET(start, ScoreController_Start); GET(destroy, ScoreController_OnDestroy); GET(late, ScoreController_LateUpdate); GET(despawn, ScoreController_DespawnScoringElement); GET(wall, ScoreController_HandlePlayerHeadDidEnterObstacles); GET(comboCut, ComboController_HandleNoteWasCut); GET(comboMiss, ComboController_HandleNoteWasMissed); GET(comboWall, ComboController_HandlePlayerHeadDidEnterObstacles); GET(flying, FlyingScoreEffect_RefreshScore); GET(fill, PrepareLevelCompletionResults_FillLevelCompletionResults); GET(maxScore, ScoreModel_ComputeMaxMultipliedScoreForBeatmap); GET(process, LevelCompletionResultsHelper_ProcessScore); GET(results, ResultsViewController_DidActivate);
    ScoreController::despawnHook = hook.despawn; PrepareLevelCompletionResults::maxScore = hook.maxScore;
}
TEST("vanilla profile: 100 random maps end with exactly the game's own score, combo and multiplier") {
    for (unsigned seed = 0; seed < 100; seed++) {
        use("Vanilla", false); Map plain; play(plain, seed, 400); CHECK(!game::current()); CHECK(label.empty());
        use("Vanilla"); Map ours; CHECK(game::current()); play(ours, seed, 400);
        CHECK_EQ(ours.c._multipliedScore, plain.c._multipliedScore); CHECK_EQ(ours.c._modifiedScore, plain.c._modifiedScore); CHECK_EQ(ours.c._immediateMaxPossibleMultipliedScore, plain.c._immediateMaxPossibleMultipliedScore); CHECK_EQ(game::current()->vanillaTotal(), plain.c._multipliedScore);
        CHECK_EQ(ours.combo._combo, plain.combo._combo); CHECK_EQ(ours.combo._maxCombo, plain.combo._maxCombo); CHECK_EQ(ours.breaks, plain.breaks); CHECK_EQ(ours.scores.back().first, plain.scores.back().first); if (!plain.mults.empty()) { CHECK_EQ(ours.mults.back().first, plain.mults.back().first); CHECK_NEAR(ours.mults.back().second, plain.mults.back().second, 1e-6); }
    }
    CHECK(Quiet::errors.empty() || Quiet::errors[0].find("mismatch") == std::string::npos);
}
TEST("the game's running total never sees ours, and its events come back") { Config c; c.scoreMultiplier = 3; with(c); Map m; m.good(S::Normal, 1, 1, 0); m.frame(); CHECK_EQ(m.c._multipliedScore, 345); CHECK_EQ(game::current()->vanillaTotal(), 115); m.good(S::Normal, 1, 1, 0); m.frame(); CHECK_EQ(m.c._multipliedScore, 1035); CHECK_EQ(game::current()->vanillaTotal(), 345); CHECK(m.c.scoreDidChangeEvent == &m.onScore); CHECK(m.c.multiplierDidChangeEvent == &m.onMult); for (auto [a, b] : m.scores) CHECK(a % 345 == 0); }
TEST("game modifiers apply or not") { Config c; with(c); { Map m; m.c.modifier = .5f; m.good(S::Normal, 1, 1, 0); m.frame(); CHECK_EQ(m.c._modifiedScore, 57); CHECK_EQ(m.c._multipliedScore, 115); } c.gameModifiers = false; with(c); Map m; m.c.modifier = .5f; m.good(S::Normal, 1, 1, 0); m.frame(); CHECK_EQ(m.c._modifiedScore, 115); }
TEST("score submission is blocked whenever custom scoring is on") {
    LevelCompletionResultsHelper::submitted = 0; auto finish = [] { hook.process({nullptr}, nullptr, nullptr, nullptr, nullptr, nullptr); };
    use("Vanilla"); CHECK(MetaCore::Game::IsScoreSubmissionDisabled()); { Map m; } finish(); CHECK_EQ(LevelCompletionResultsHelper::submitted, 0);
    use("Vanilla", false); CHECK(!MetaCore::Game::IsScoreSubmissionDisabled()); finish(); CHECK_EQ(LevelCompletionResultsHelper::submitted, 0); /* results of the last map are still custom */ { Map m; } finish(); CHECK_EQ(LevelCompletionResultsHelper::submitted, 1);
    MetaCore::Game::broken = true; { use("Vanilla"); Map m; CHECK(!game::current()); CHECK(label.starts_with("refused")); } MetaCore::Game::broken = false;
}
TEST("other game modes keep the normal rules and say so") { use("Precision"); UnityEngine::Object::standard = false; { Map m; CHECK(!game::current()); CHECK(label.find("game mode") != std::string::npos); m.good(S::Normal, 1, 1, 0); m.frame(); CHECK_EQ(m.c._multipliedScore, 115); CHECK(MetaCore::Game::IsScoreSubmissionDisabled()); } CHECK(label.empty()); UnityEngine::Object::standard = true; }
TEST("a failed integration is shown, not hidden") { use("Precision"); game::integrationError = "the game no longer has X"; { Map m; CHECK(!game::current()); CHECK(label.find("no longer has X") != std::string::npos); } game::integrationError = ""; }
TEST("restart: the old map's end does not touch the new one") { use("Precision"); auto a = std::make_unique<Map>(); Map b; CHECK(label == "custom Precision"); a.reset(); CHECK(label == "custom Precision"); CHECK(game::sessionFor(&b.c)); CHECK_EQ(game::current()->engine.total(), int64_t(0)); }
TEST("arc heads wait for the swing when the profile scores it, chain links do not") {
    Config c; c.arcAutoSwing = false; c.chainLinkMode = int(ChainLinkMode::Measured); with(c);
    for (auto type : {S::ArcHead, S::ChainLink}) { Map m; m.t = 1; m.swing(1, 20, 0, 6); m.good(type, 1, 1, 0); m.frame(.01f); CHECK_EQ(m.c._multipliedScore, type == S::ArcHead ? 0 : 85); for (int i = 1; i <= 10; i++) { m.saber.add(1 + i * .02f, 3); m.frame(); } m.saber.add(1.41f, 0); m.frame(.3f); CHECK_EQ(game::current()->last.prePoints, 70.0); CHECK_EQ(game::current()->last.postPoints, type == S::ArcHead ? 15.0 : 0.0); CHECK_EQ(m.c._multipliedScore, type == S::ArcHead ? 100 : 85); CHECK_EQ(game::current()->vanillaTotal(), type == S::ArcHead ? 115 : 20); }
    Map m; m.t = 1; m.swing(1, 20, 0, 6); m.good(S::ArcHead, 1, 1, 0); m.frame(.01f); PrepareLevelCompletionResults p{&m.c}; std::unique_ptr<LevelCompletionResults> r(hook.fill(&p, {}, {})); CHECK_EQ(r->score, 85); CHECK_EQ(r->max, 115);
}
TEST("angles beyond the vanilla limit are measured") { Config c; c.pre.maxAngle = 180; with(c); Map m; m.t = 1; m.swing(1, 30, 20, 5); m.good(S::Normal, 1, 1, 0); m.frame(); CHECK_EQ(game::current()->last.prePoints, 58.0); CHECK_EQ(game::current()->last.postPoints, 30.0); }
TEST("combo rules reach the combo counter") { Config c; c.miss.combo = 0; c.badCut.combo = int(ComboEffect::Halve); c.wall.combo = int(ComboEffect::Subtract); c.wall.comboLoss = 3; with(c); Map m; for (int i = 0; i < 20; i++) m.good(S::Normal, 1, 1, 0); m.miss(); CHECK_EQ(m.combo._combo, 20); CHECK_EQ(m.breaks, 0); m.wall(); CHECK_EQ(m.combo._combo, 17); m.bad(); CHECK_EQ(m.combo._combo, 8); CHECK_EQ(m.combo._maxCombo, 20); CHECK_EQ(m.breaks, 2); m.miss(S::NoScore, G::Bomb); CHECK_EQ(m.combo._combo, 8); CHECK(m.combo.comboDidChangeEvent == &m.onCombo); }
TEST("cut numbers: large values never reach the game's table of 116 numbers") { Config c; c.scoreMultiplier = 10; with(c); Map m; auto e = m.good(S::Normal, 1, 1, 0, false); FlyingScoreEffect f; f._cutScoreBuffer = &e->buffer; hook.flying(&f, 115, 115); CHECK(f.mesh.text == "1150"); CHECK(f.mesh.filter.shared == &f.mesh.mesh); game::store().settings.customCutNumbers = false; hook.flying(&f, 115, 115); CHECK(f.mesh.text == "115"); game::store().settings.customCutNumbers = true; }
TEST("results: labelled, no high score, rank uses the custom maximum") { use("Swing"); { Map m; m.t = 1; m.swing(1, 30, 30, 6); m.good(S::Normal, 1, 1, 0); m.frame(); PrepareLevelCompletionResults p{&m.c}; std::unique_ptr<LevelCompletionResults> r(hook.fill(&p, {}, {})); CHECK_EQ(r->score, r->max); CHECK_EQ(hook.maxScore(nullptr), 424242); } ResultsViewController v; hook.results(&v, true, true, true); CHECK(resultsLabel == "Swing"); CHECK(!v.fireworks); use("Vanilla", false); { Map m; } ResultsViewController w; hook.results(&w, true, true, true); CHECK(resultsLabel.empty()); CHECK(w.fireworks); }
TEST("fuzz: extreme profiles through the whole integration") { std::mt19937 rng(2); for (int i = 0; i < 40; i++) { Config c; for (auto const& f : fields()) switch (f.type) { case FieldType::Bool: f.asBool(c) = rng() & 1; break; case FieldType::Int: case FieldType::Enum: f.asInt(c) = int(f.min + rng() % int(f.max - f.min + 1)); break; case FieldType::Float: f.asFloat(c) = (rng() % 3 == 0) ? f.max : f.min; break; default: break; } with(c); Map m; play(m, i, 200); CHECK(m.c._multipliedScore >= 0 && m.c._multipliedScore <= m.c._immediateMaxPossibleMultipliedScore); } }
