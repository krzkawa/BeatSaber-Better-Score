#pragma once
// Everything the mod knows while running: settings, the active play-through, and why scoring is off if it is.

#include <memory>
#include <string>
#include <vector>

#include "../engine/scoring.hpp"
#include "../storage/profile_store.hpp"
#include "GlobalNamespace/ScoreController.hpp"
#include "GlobalNamespace/ScoringElement.hpp"
#include "capture.hpp"

namespace cscore::game {

ProfileStore& store();

/// Set once at load. Empty means every hook is in place.
extern std::string integrationError;

/// One play-through scored by the engine.
class Session {
   public:
    Session(GlobalNamespace::ScoreController* controller, std::string profile, Config config);

    Engine engine;
    GlobalNamespace::ScoreController* const controller;
    std::string const profile;

    /// Last finished event, for the overlay.
    NoteResult last;
    bool hasLast = false;
    /// What the unmodified game would show right now.
    int vanillaTotal() const { return vanilla_[0]; }
    /// Bumped whenever something shown on the overlay changes.
    int revision = 0;

    void beforeUpdate();
    void afterUpdate();
    /// Writes our score into the controller and tells the HUD. Needs the controller's events back in place.
    void publish();
    /// Gives newly ordered notes their combo and multiplier.
    void assignOrdered();
    void finish(GlobalNamespace::ScoringElement* element);
    void wall();
    /// Scores cuts that are still waiting for the end of their swing. `all` stops waiting.
    void finishWaiting(bool all);
    /// Combo and multiplier a note was given, or null if it has not been ordered yet.
    Slot const* slotFor(GlobalNamespace::ScoringElement* element) const;

   private:
    struct Pending {
        GlobalNamespace::ScoringElement* element;
        Slot slot;
    };
    struct Waiting {
        Slot slot;
        Capture capture;
    };
    /// The game ends arc heads at the cut. If the profile scores their swing, we have to wait ourselves.
    bool needsWait(Capture const& capture) const;
    void record(NoteResult const& result);
    void assign(GlobalNamespace::ScoringElement* element);

    std::vector<GlobalNamespace::ScoringElement*> queue_;  // the game's sorted list as it was before this update
    size_t queueDone_ = 0;
    std::vector<Pending> pending_;
    std::vector<Waiting> waiting_;
    std::array<int, 4> vanilla_{};  // multiplied, modified, max multiplied, max modified
    int sentScore_ = -1, sentModified_ = -1, sentMultiplier_ = -1;
    float sentProgress_ = -1;
    bool checkVanilla_;
    bool warnedMath_ = false;
};

/// The session that owns this controller, or null when the game should score by itself.
Session* sessionFor(GlobalNamespace::ScoreController* controller);
Session* current();

/// Called from ScoreController.Start. Decides whether custom scoring may run and says why if not.
void startSession(GlobalNamespace::ScoreController* controller);
void endSession(GlobalNamespace::ScoreController* controller);

/// Profile that scored the current or most recent map, empty if the game scored it itself.
std::string const& resultsProfile();

/// Blocks or allows score submission to match the enabled setting. Call after changing it.
void updateSubmission();

/// Why custom scoring would not run right now, or empty. Does not look at the game mode.
std::string readiness();

}  // namespace cscore::game
