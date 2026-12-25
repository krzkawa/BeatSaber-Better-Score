#include "hooks.hpp"

#include <fmt/format.h>

#include <vector>

#include "../ui/overlay.hpp"
#include "../ui/results.hpp"
#include "GlobalNamespace/BeatmapKey.hpp"
#include "GlobalNamespace/ComboController.hpp"
#include "GlobalNamespace/FlyingScoreEffect.hpp"
#include "GlobalNamespace/GameplayModifiers.hpp"
#include "GlobalNamespace/IReadonlyBeatmapData.hpp"
#include "GlobalNamespace/IReadonlyCutScoreBuffer.hpp"
#include "GlobalNamespace/LevelCompletionResults.hpp"
#include "GlobalNamespace/LevelCompletionResultsHelper.hpp"
#include "GlobalNamespace/NoteController.hpp"
#include "GlobalNamespace/NoteCutInfo.hpp"
#include "GlobalNamespace/NoteData.hpp"
#include "GlobalNamespace/PlatformLeaderboardsModel.hpp"
#include "GlobalNamespace/PlayerData.hpp"
#include "GlobalNamespace/PlayerLevelStatsData.hpp"
#include "GlobalNamespace/PrepareLevelCompletionResults.hpp"
#include "GlobalNamespace/ResultsViewController.hpp"
#include "GlobalNamespace/ScoreModel.hpp"
#include "System/Action.hpp"
#include "System/Action_1.hpp"
#include "System/Action_2.hpp"
#include "TMPro/TextMeshPro.hpp"
#include "UnityEngine/Application.hpp"
#include "UnityEngine/Mesh.hpp"
#include "UnityEngine/MeshFilter.hpp"
#include "beatsaber-hook/shared/hooking.hpp"
#include "capture.hpp"
#include "main.hpp"
#include "session.hpp"

using namespace GlobalNamespace;
using namespace cscore;
using namespace cscore::game;

namespace {

/// Takes the controller's events away while the game computes its own score, and always puts them back.
class MutedEvents {
   public:
    explicit MutedEvents(ScoreController* controller) :
        controller_(controller), score_(controller->scoreDidChangeEvent), multiplier_(controller->multiplierDidChangeEvent) {
        controller->scoreDidChangeEvent = nullptr;
        controller->multiplierDidChangeEvent = nullptr;
    }
    ~MutedEvents() {
        controller_->scoreDidChangeEvent = score_;
        controller_->multiplierDidChangeEvent = multiplier_;
    }
    MutedEvents(MutedEvents const&) = delete;

   private:
    ScoreController* controller_;
    System::Action_2<int32_t, int32_t>* score_;
    System::Action_2<int32_t, float_t>* multiplier_;
};

/// Lets the game's combo code run on a marker value so we can see what it decided, then applies our own rule.
class ComboProbe {
   public:
    enum class Outcome { Nothing, Hit, Break };

    explicit ComboProbe(ComboController* controller) :
        controller_(controller), combo_(controller->_combo), maxCombo_(controller->_maxCombo), changed_(controller->comboDidChangeEvent),
        broken_(controller->comboBreakingEventHappenedEvent) {
        controller->comboDidChangeEvent = nullptr;
        controller->comboBreakingEventHappenedEvent = nullptr;
        controller->_combo = kMarker;
    }
    ~ComboProbe() { restore(); }
    ComboProbe(ComboProbe const&) = delete;

    void apply(EventRule const& breakRule) {
        int const seen = controller_->_combo;
        restore();
        if (seen == kMarker)
            return;
        bool const hit = seen > kMarker;
        int const next = hit ? combo_ + 1 : applyComboRule(breakRule, combo_);
        controller_->_combo = next;
        controller_->_maxCombo = std::max(maxCombo_, next);
        if (next != combo_ && changed_)
            changed_->Invoke(next);
        if (!hit && breakRule.combo != static_cast<int>(ComboEffect::None) && broken_)
            broken_->Invoke();
    }

   private:
    static constexpr int kMarker = 1'000'000;

    void restore() {
        if (restored_)
            return;
        restored_ = true;
        controller_->_combo = combo_;
        controller_->_maxCombo = maxCombo_;
        controller_->comboDidChangeEvent = changed_;
        controller_->comboBreakingEventHappenedEvent = broken_;
    }

    ComboController* controller_;
    int combo_, maxCombo_;
    System::Action_1<int32_t>* changed_;
    System::Action* broken_;
    bool restored_ = false;
};

// True only while the game is filling in the results of a custom-scored map.
bool fillingCustomResults = false;

}  // namespace

// ---------------------------------------------------------------- score

MAKE_HOOK_MATCH(ScoreController_Start, &ScoreController::Start, void, ScoreController* self) {
    ScoreController_Start(self);
    startSession(self);
}

MAKE_HOOK_MATCH(ScoreController_OnDestroy, &ScoreController::OnDestroy, void, ScoreController* self) {
    endSession(self);
    ScoreController_OnDestroy(self);
}

MAKE_HOOK_MATCH(ScoreController_LateUpdate, &ScoreController::LateUpdate, void, ScoreController* self) {
    auto session = sessionFor(self);
    if (!session) {
        ScoreController_LateUpdate(self);
        return;
    }
    session->beforeUpdate();
    {
        MutedEvents muted(self);
        ScoreController_LateUpdate(self);
        session->afterUpdate();
    }
    session->publish();
    ui::overlay::update(*session);
}

MAKE_HOOK_MATCH(
    ScoreController_DespawnScoringElement, &ScoreController::DespawnScoringElement, void, ScoreController* self, ScoringElement* scoringElement
) {
    // the element goes back to its pool in the original, so read it first
    if (auto session = sessionFor(self)) {
        session->assignOrdered();
        session->finish(scoringElement);
    }
    ScoreController_DespawnScoringElement(self, scoringElement);
}

MAKE_HOOK_MATCH(
    ScoreController_HandlePlayerHeadDidEnterObstacles, &ScoreController::HandlePlayerHeadDidEnterObstacles, void, ScoreController* self
) {
    auto session = sessionFor(self);
    if (!session) {
        ScoreController_HandlePlayerHeadDidEnterObstacles(self);
        return;
    }
    {
        MutedEvents muted(self);
        ScoreController_HandlePlayerHeadDidEnterObstacles(self);
    }
    session->wall();
}

// ---------------------------------------------------------------- combo

MAKE_HOOK_MATCH(
    ComboController_HandleNoteWasCut,
    &ComboController::HandleNoteWasCut,
    void,
    ComboController* self,
    NoteController* noteController,
    by_ref<NoteCutInfo const> noteCutInfo
) {
    auto session = current();
    if (!session) {
        ComboController_HandleNoteWasCut(self, noteController, noteCutInfo);
        return;
    }
    auto note = noteCutInfo.as_mutable()->noteData;
    bool const bomb = note && note->gameplayType == NoteData::GameplayType::Bomb;
    ComboProbe probe(self);
    ComboController_HandleNoteWasCut(self, noteController, noteCutInfo);
    probe.apply(bomb ? session->engine.config().bomb : session->engine.config().badCut);
}

MAKE_HOOK_MATCH(
    ComboController_HandleNoteWasMissed, &ComboController::HandleNoteWasMissed, void, ComboController* self, NoteController* noteController
) {
    auto session = current();
    if (!session) {
        ComboController_HandleNoteWasMissed(self, noteController);
        return;
    }
    ComboProbe probe(self);
    ComboController_HandleNoteWasMissed(self, noteController);
    probe.apply(session->engine.config().miss);
}

MAKE_HOOK_MATCH(
    ComboController_HandlePlayerHeadDidEnterObstacles, &ComboController::HandlePlayerHeadDidEnterObstacles, void, ComboController* self
) {
    auto session = current();
    if (!session) {
        ComboController_HandlePlayerHeadDidEnterObstacles(self);
        return;
    }
    ComboProbe probe(self);
    ComboController_HandlePlayerHeadDidEnterObstacles(self);
    probe.apply(session->engine.config().wall);
}

// ---------------------------------------------------------------- number shown at each cut

MAKE_HOOK_MATCH(
    FlyingScoreEffect_RefreshScore, &FlyingScoreEffect::RefreshScore, void, FlyingScoreEffect* self, int score, int maxPossibleCutScore
) {
    // The original looks the number up in a table that ends at 115, so it must never see ours.
    FlyingScoreEffect_RefreshScore(self, score, maxPossibleCutScore);
    auto session = current();
    if (!session || !store().settings.customCutNumbers || !self->_cutScoreBuffer || !self->_text)
        return;
    auto buffer = i2c::try_cast<CutScoreBuffer*>(self->_cutScoreBuffer);
    if (!buffer || !buffer->_saberSwingRatingCounter || !buffer->_noteCutInfo.noteData)
        return;
    auto const taken = capture(buffer);
    // the number is per note, so the live combo is close enough for formulas that use it
    Slot slot;
    slot.multiplier = slot.idealMultiplier = session->engine.multiplier();
    slot.combo = slot.idealCombo = session->engine.combo();
    slot.maxCombo = session->engine.maxCombo();
    auto const points = session->engine.preview(taken.traits, taken.cut, slot).points;
    if (points == score)
        return;
    self->_text->set_text(std::to_string(points));
    self->_text->ForceMeshUpdate(true, true);
    if (auto filter = self->_text->GetComponent<UnityEngine::MeshFilter*>())
        filter->set_sharedMesh(self->_text->get_mesh());
}

// ---------------------------------------------------------------- results and score submission

MAKE_HOOK_MATCH(
    PrepareLevelCompletionResults_FillLevelCompletionResults,
    &PrepareLevelCompletionResults::FillLevelCompletionResults,
    LevelCompletionResults*,
    PrepareLevelCompletionResults* self,
    LevelCompletionResultsBase_LevelEndStateType levelEndStateType,
    LevelCompletionResultsBase_LevelEndAction levelEndAction
) {
    auto session = current();
    if (session) {
        // the map is over; score what is still waiting so the results are complete
        session->finishWaiting(true);
        session->publish();
    }
    fillingCustomResults = session != nullptr;
    struct Reset {
        ~Reset() { fillingCustomResults = false; }
    } reset;
    return PrepareLevelCompletionResults_FillLevelCompletionResults(self, levelEndStateType, levelEndAction);
}

MAKE_HOOK_MATCH(
    ScoreModel_ComputeMaxMultipliedScoreForBeatmap, &ScoreModel::ComputeMaxMultipliedScoreForBeatmap, int, IReadonlyBeatmapData* beatmapData
) {
    // the rank compares the score with this, so it has to be the best possible score under the custom rules
    if (auto session = current(); session && fillingCustomResults)
        return std::max(1, static_cast<int>(session->engine.idealTotal()));
    return ScoreModel_ComputeMaxMultipliedScoreForBeatmap(beatmapData);
}

// MetaCore already blocks this while our disabler is set. This is a second lock on the same door.
MAKE_HOOK_MATCH(
    LevelCompletionResultsHelper_ProcessScore,
    &LevelCompletionResultsHelper::ProcessScore,
    void,
    by_ref<BeatmapKey const> beatmapKey,
    PlayerData* playerData,
    PlayerLevelStatsData* playerLevelStats,
    LevelCompletionResults* levelCompletionResults,
    IReadonlyBeatmapData* transformedBeatmapData,
    PlatformLeaderboardsModel* platformLeaderboardsModel
) {
    if (!resultsProfile().empty()) {
        logger.info("Not saving or submitting a custom score");
        return;
    }
    LevelCompletionResultsHelper_ProcessScore(
        beatmapKey, playerData, playerLevelStats, levelCompletionResults, transformedBeatmapData, platformLeaderboardsModel
    );
}

MAKE_HOOK_MATCH(
    ResultsViewController_DidActivate,
    &ResultsViewController::DidActivate,
    void,
    ResultsViewController* self,
    bool firstActivation,
    bool addedToHierarchy,
    bool screenSystemEnabling
) {
    bool const custom = !resultsProfile().empty();
    if (custom)
        self->_newHighScore = false;
    ResultsViewController_DidActivate(self, firstActivation, addedToHierarchy, screenSystemEnabling);
    ui::results::label(self, resultsProfile());
}

// ---------------------------------------------------------------- installation

namespace {

struct HookEntry {
    char const* name;
    bool (*available)();
    bool (*install)();
};

template <typename T>
HookEntry entry() {
    return {
        T::name(),
        [] {
            try {
                auto method = T::addr();
                return method && method->methodPointer;
            } catch (std::exception const& e) {
                logger.critical("Looking for {} failed: {}", T::name(), e.what());
                return false;
            }
        },
        [] {
            auto priority = T::install_priority;
            auto result = flamingo::Install(flamingo::HookInfo{
                reinterpret_cast<void*>(T::hook()),
                reinterpret_cast<void*>(T::addr()->methodPointer),
                reinterpret_cast<void**>(T::trampoline()),
                flamingo::HookNameMetadata{.name = T::name()},
                std::move(priority),
            });
            if (!result.has_value()) {
                logger.critical("Could not hook {}: {}", T::name(), result.error());
                return false;
            }
            T::install_handle = result.value().returned_handle;
            return true;
        },
    };
}

}  // namespace

std::string cscore::game::installHooks() {
    std::string const version = UnityEngine::Application::get_version();
    logger.info("Game version {}", version);
    if (!version.starts_with(SUPPORTED_GAME_VERSION))
        return fmt::format("this build supports Beat Saber {}, not {}", SUPPORTED_GAME_VERSION, version);

    HookEntry const hooks[] = {
        entry<hook_ScoreController_Start>(),
        entry<hook_ScoreController_OnDestroy>(),
        entry<hook_ScoreController_LateUpdate>(),
        entry<hook_ScoreController_DespawnScoringElement>(),
        entry<hook_ScoreController_HandlePlayerHeadDidEnterObstacles>(),
        entry<hook_ComboController_HandleNoteWasCut>(),
        entry<hook_ComboController_HandleNoteWasMissed>(),
        entry<hook_ComboController_HandlePlayerHeadDidEnterObstacles>(),
        entry<hook_FlyingScoreEffect_RefreshScore>(),
        entry<hook_PrepareLevelCompletionResults_FillLevelCompletionResults>(),
        entry<hook_ScoreModel_ComputeMaxMultipliedScoreForBeatmap>(),
        entry<hook_LevelCompletionResultsHelper_ProcessScore>(),
        entry<hook_ResultsViewController_DidActivate>(),
    };
    // look for all of them before changing anything
    for (auto const& hook : hooks)
        if (!hook.available())
            return fmt::format("the game no longer has {}", hook.name);
    std::string error;
    for (auto const& hook : hooks)
        if (!hook.install())
            error = fmt::format("could not hook {}", hook.name);
    if (error.empty())
        logger.info("All {} hooks installed", std::size(hooks));
    return error;
}
