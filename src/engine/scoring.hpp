#pragma once
// Stateful scoring engine for one play-through. No game types, no allocation per note.

#include <array>
#include <cstdint>
#include <string>

#include "config.hpp"
#include "formula.hpp"

namespace cscore {

/// Same values as the game's NoteCutDirection for 0-8.
enum class Direction : int { Up, Down, Left, Right, UpLeft, UpRight, DownLeft, DownRight, Dot };

/// What the game itself says a note is worth (ScoreModel.NoteScoreDefinition), plus its role.
/// min == max > 0 means the game gives that part for free (arcs); max == 0 means the part is absent (chain heads).
struct NoteTraits {
    int maxCenter = 15;
    int minBefore = 0, maxBefore = 70;
    int minAfter = 0, maxAfter = 30;
    int fixed = 0;
    bool chainHead = false, chainLink = false, arcHead = false, arcTail = false;
};

struct CutInput {
    float preRating = 0;   // game value, 0-1
    float postRating = 0;  // game value, 0-1
    double preAngle = 0;   // degrees, may exceed the vanilla maximum
    double postAngle = 0;
    float centerDistance = 0;
    double planeAngle = 0;          // degrees, 0-90
    double directionDeviation = 0;  // degrees, >= 0
    double saberSpeed = 0;
    double timeDeviation = 0;
    Direction direction = Direction::Dot;
    bool left = false;
};

enum class Event : int { GoodCut, Miss, BadCut, Bomb, Wall };

/// Combo and multiplier captured when the game puts a note in scoring order.
struct Slot {
    double multiplier = 1;
    int combo = 0;
    int maxCombo = 0;
    int noteIndex = 0;
    double idealMultiplier = 1;
    int idealCombo = 0;
};

struct NoteResult {
    Event event = Event::GoodCut;
    double prePoints = 0, postPoints = 0, centerPoints = 0, anglePoints = 0, directionPoints = 0;
    double swingPoints = 0, cutPoints = 0;
    double swingAccuracy = 0, cutAccuracy = 0;
    int vanillaPoints = 0;
    int64_t points = 0;  // before the combo multiplier
    double multiplier = 1;
    int combo = 0;
    int64_t added = 0;  // change of the total
    int64_t total = 0;
    bool mathError = false;
};

/// Combo rule shared by the engine and the in-game combo counter.
int applyComboRule(EventRule const& rule, int combo);

class Engine {
   public:
    /// The configuration should already have passed sanitize(); problems() lists unusable formulas.
    explicit Engine(Config config);

    Config const& config() const { return config_; }
    bool usable() const { return problems_.empty(); }
    std::vector<std::string> const& problems() const { return problems_; }

    /// Call once per note, in scoring order. `scorable` is false for bombs and fake notes.
    /// `climbs` is false for the rare good cuts the game itself treats as neutral for the multiplier.
    Slot assign(Event event, bool scorable, bool climbs = true);
    /// Call when the note's score is final. `cut` is only used for good cuts.
    NoteResult finish(Slot const& slot, Event event, NoteTraits const& traits, CutInput const& cut, bool scorable);
    /// Head entered a wall.
    NoteResult wall();
    /// Score a cut would get right now. Changes nothing.
    NoteResult preview(NoteTraits const& traits, CutInput const& cut, Slot const& slot) const;

    int64_t total() const { return total_; }
    int64_t idealTotal() const { return idealTotal_; }
    double multiplier() const { return multiplierFor(state_); }
    double multiplierProgress() const;
    int combo() const { return state_.combo; }
    int maxCombo() const { return state_.maxCombo; }

    /// Largest total: leaves headroom below the game's 32-bit scores for modifier bonuses.
    static constexpr int64_t kHardCap = 1'000'000'000;

    /// Exactly what the unmodified game awards.
    static int vanillaPoints(NoteTraits const& traits, CutInput const& cut);

   private:
    struct State {
        int level = 0;
        double progress = 0;
        int combo = 0;
        int maxCombo = 0;
    };

    void hit(State& state, bool climbs) const;
    void penalise(State& state, EventRule const& rule) const;
    int thresholdLevel(int combo, double* progress = nullptr) const;
    double multiplierFor(State const& state) const;
    EventRule const& rule(Event event) const;
    NoteResult score(NoteTraits const& traits, CutInput const& cut, double multiplier, int combo, int maxCombo, int noteIndex) const;
    void add(NoteResult& result, double amount);
    void addEventPoints(NoteResult& result, EventRule const& rule);

    Config config_;
    std::vector<std::string> problems_;
    Formula noteFormula_, swingFormula_, cutFormula_, multiplierFormula_;
    State state_, ideal_;
    int noteIndex_ = 0;
    int64_t total_ = 0;
    int64_t idealTotal_ = 0;
};

/// Quality 0-1 to quality 0-1 through a curve. Always 0 at 0 and 1 at 1.
double applyCurve(Curve curve, double strength, double quality);

}  // namespace cscore
