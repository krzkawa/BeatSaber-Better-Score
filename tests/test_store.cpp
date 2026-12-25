#include "check.hpp"
#include "../src/storage/profile_store.hpp"
#include "../src/storage/json.hpp"
#include <fstream>
#include <random>
#include <unistd.h>
using namespace cscore; namespace fs = std::filesystem;
struct Dir { fs::path p; Dir() { static int n = 0; p = fs::temp_directory_path() / ("cscore-test-" + std::to_string(getpid()) + "-" + std::to_string(n++)); fs::create_directories(p); } ~Dir() { fs::remove_all(p); } };
static void put(fs::path p, std::string s) { std::ofstream(p) << s; }
static std::string get(fs::path p) { std::ifstream f(p); return {std::istreambuf_iterator<char>(f), {}}; }
#define OK(x) do { auto r_ = (x); if (!r_) std::printf("  %s\n", r_.error.c_str()); CHECK(bool(r_)); } while (0)
#define NO(x) CHECK(!(x).error.empty())

TEST("first run creates the five profiles, disabled") { Dir d; ProfileStore s(d.p); s.load(); CHECK_EQ(s.profiles().size(), size_t(5)); CHECK(s.loadWarnings().empty()); CHECK(!s.settings.enabled); CHECK(s.find("Custom") && !s.find("Custom")->builtin); CHECK(s.find("Vanilla")->builtin); CHECK(s.active().name == "Vanilla"); }
TEST("every field survives save and restart") {
    Dir d; std::mt19937 rng(5); Config c;
    for (auto const& f : fields()) switch (f.type) { case FieldType::Bool: f.asBool(c) = !f.asBool(c); break; case FieldType::Int: case FieldType::Enum: f.asInt(c) = int(f.min) + (f.asInt(c) + 1) % int(f.max - f.min + 1); break; case FieldType::Float: f.asFloat(c) = std::uniform_real_distribution<double>(f.min, f.max)(rng); break; case FieldType::Text: f.asText(c) = "combo + 1 /* \"q\" */"; break; }
    c.noteFormula = c.multiplierFormula = c.cutFormula = c.swingFormula = "combo + 0.125";
    { ProfileStore s(d.p); s.load(); OK(s.save("Custom", c)); OK(s.setActive("custom")); s.settings.enabled = s.settings.showOverlay = s.settings.debugLog = true; s.settings.overlayX = -1.25; OK(s.saveSettings()); }
    ProfileStore s(d.p); s.load(); CHECK(s.loadWarnings().empty()); CHECK(s.settings.enabled && s.settings.showOverlay && s.settings.debugLog); CHECK_EQ(s.settings.overlayX, -1.25); CHECK(s.active().name == "Custom"); Config r = s.active().config;
    for (auto const& f : fields()) switch (f.type) { case FieldType::Bool: CHECK_EQ(f.asBool(r), f.asBool(c)); break; case FieldType::Int: case FieldType::Enum: CHECK_EQ(f.asInt(r), f.asInt(c)); break; case FieldType::Float: CHECK_EQ(f.asFloat(r), f.asFloat(c)); break; case FieldType::Text: CHECK(f.asText(r) == f.asText(c)); break; }
}
TEST("field keys are unique and defaults are in range") { for (size_t i = 0; i < fields().size(); i++) for (size_t k = 0; k < i; k++) CHECK(fields()[i].key != fields()[k].key); Config c; CHECK(sanitize(c).empty()); std::printf("  %zu settings per profile\n", fields().size()); }
TEST("create, rename, duplicate, delete") {
    Dir d; ProfileStore s(d.p); s.load(); OK(s.create("  Mine ", {})); NO(s.create("mine", {})); NO(s.create("", {})); NO(s.create("a<b>", {})); NO(s.create(std::string(41, 'x'), {})); NO(s.create("Vanilla", {}));
    OK(s.setActive("Mine")); OK(s.rename("Mine", "Zażółć ../😀")); CHECK(s.active().name == "Zażółć ../😀"); OK(s.rename("Zażółć ../😀", "abc")); OK(s.rename("abc", "ABC")); CHECK(s.active().name == "ABC"); NO(s.rename("ABC", "Swing")); NO(s.rename("Vanilla", "x")); NO(s.rename("nope", "x"));
    std::string n; OK(s.duplicate("Vanilla", &n)); CHECK(n == "Vanilla copy"); OK(s.duplicate("Vanilla", &n)); CHECK(n == "Vanilla copy 2"); CHECK(!s.find(n)->builtin);
    { ProfileStore t(d.p); t.load(); CHECK(t.loadWarnings().empty()); CHECK_EQ(t.profiles().size(), size_t(8)); CHECK(t.active().name == "ABC"); }
    NO(s.remove("Vanilla")); OK(s.remove("ABC")); CHECK(s.active().name == "Vanilla"); ProfileStore t(d.p); t.load(); CHECK_EQ(t.profiles().size(), size_t(7)); CHECK(!t.find("ABC"));
}
TEST("built-ins and broken formulas cannot be saved") { Dir d; ProfileStore s(d.p); s.load(); NO(s.save("Vanilla", {})); Config c; c.useNoteFormula = true; c.noteFormula = "1 +"; NO(s.save("Custom", c)); CHECK(s.find("Custom")->config.noteFormula != "1 +"); c.useNoteFormula = false; OK(s.save("Custom", c)); }
TEST("export and import") {
    Dir d; ProfileStore s(d.p); s.load(); std::string path, n; OK(s.exportProfile("Precision", &path)); CHECK(fs::exists(path)); fs::copy(path, s.importDir() / "p.json"); CHECK_EQ(s.importable().size(), size_t(1)); std::vector<std::string> w; OK(s.importProfile("p.json", &n, &w)); CHECK(n == "Precision 2"); CHECK(w.empty()); CHECK_EQ(s.find(n)->config.center.maxPoints, 60.0);
    NO(s.importProfile("../settings.json")); NO(s.importProfile("missing.json")); NO(s.importProfile(""));
    put(s.importDir() / "bad.json", "{ nope"); NO(s.importProfile("bad.json")); put(s.importDir() / "other.json", "{\"a\":1}"); NO(s.importProfile("other.json")); put(s.importDir() / "arr.json", "[1]"); NO(s.importProfile("arr.json")); put(s.importDir() / "empty.json", ""); NO(s.importProfile("empty.json"));
    put(s.importDir() / "new.json", R"J({"format":"customscoring-profile","version":99,"values":{}})J"); NO(s.importProfile("new.json"));
    put(s.importDir() / "formula.json", R"J({"format":"customscoring-profile","version":1,"name":"x","values":{"useNoteFormula":true,"noteFormula":"system(1)"}})J"); NO(s.importProfile("formula.json"));
    put(s.importDir() / "range.json", R"J({"format":"customscoring-profile","version":1,"name":"<b>","values":{"baseScore":1e99,"levelCount":1e300,"pre.enabled":"yes","multiplierMode":"??","future":1}})J"); OK(s.importProfile("range.json", &n, &w)); CHECK(n == "Imported"); CHECK_EQ(w.size(), size_t(4)); CHECK_EQ(s.find(n)->config.levelCount, 8);
    put(s.importDir() / "huge.json", std::string(300000, ' ')); NO(s.importProfile("huge.json")); put(s.importDir() / "deep.json", std::string(200000, '[')); NO(s.importProfile("deep.json"));
}
TEST("damaged files are reported and kept") {
    Dir d; { ProfileStore s(d.p); s.load(); s.settings.enabled = true; OK(s.saveSettings()); } put(d.p / "profiles" / "broken.json", "{{{"); put(d.p / "settings.json", "garbage"); ProfileStore s(d.p); s.load(); CHECK_EQ(s.loadWarnings().size(), size_t(2)); CHECK(!s.settings.enabled); CHECK(get(d.p / "profiles" / "broken.json") == "{{{"); CHECK(get(d.p / "settings.damaged.json") == "garbage");
}
TEST("missing active profile turns the mod off and says so") { Dir d; { ProfileStore s(d.p); s.load(); s.settings.enabled = true; OK(s.setActive("Custom")); fs::remove(d.p / "profiles" / "Custom.json"); } ProfileStore s(d.p); s.load(); CHECK(!s.settings.enabled); CHECK_EQ(s.loadWarnings().size(), size_t(1)); CHECK(!s.find("Custom")); }
TEST("unwritable storage gives an error, not a crash") { ProfileStore s("/proc/nope"); s.load(); CHECK(!s.loadWarnings().empty()); NO(s.saveSettings()); NO(s.create("x", {})); CHECK(!s.find("x")); }
TEST("fuzz: mutated profiles never crash the reader") {
    std::mt19937 rng(9); auto base = profileToJson("x", customTemplate()); int ok = 0;
    for (int i = 0; i < 4000; i++) { auto s = base; for (int k = rng() % 6 + 1; k--;) { size_t at = rng() % s.size(); if (rng() & 1) s[at] = char(rng()); else s.erase(at, rng() % 20); } std::string e; auto p = profileFromJson(s, e); if (p) { ok++; auto c = p->config; CHECK(sanitize(c).empty()); } else CHECK(!e.empty()); }
    CHECK(ok > 0);
}
