#include "session.hpp"

#include <fmt/format.h>

#include <algorithm>
#include <cmath>

#include "../ui/overlay.hpp"
#include "GlobalNamespace/BadCutScoringElement.hpp"
#include "GlobalNamespace/GoodCutScoringElement.hpp"
#include "GlobalNamespace/NoteData.hpp"
#include "GlobalNamespace/ScoreModel.hpp"
#include "GlobalNamespace/ScoreMultiplierCounter.hpp"
#include "GlobalNamespace/StandardLevelGameplayManager.hpp"
#include "System/Action_2.hpp"
#include "System/Collections/Generic/List_1.hpp"
#include "UnityEngine/Object.hpp"
#include "beatsaber-hook/shared/listw.hpp"
#include "capture.hpp"
#include "main.hpp"
#include "metacore-bs/shared/game.hpp"
#include "scotland2/shared/modloader.h"

#ifndef DATA_ROOT
#define DATA_ROOT "/sdcard/ModData"
#endif

using namespace GlobalNamespace;

namespace cscore::game {

std::string integrationError = "The mod has not finished loading";

static std::unique_ptr<Session> active;
static std::string shownProfile;
static ScoreController* labelled = nullptr;  // map that currently shows our label

ProfileStore& store() {
    static ProfileStore instance(fmt::format(DATA_ROOT "/{}/Mods/{}", modloader::get_application_id(), MOD_ID));
    return instance;
}

static bool isA(ScoringElement* element, Il2CppClass* type) {
    return reinterpret_cast<Il2CppObject*>(element)->klass == type;
}

/// What happened to the note, and whether it matters for scoring at all.
static std::pair<Event, bool> classify(ScoringElement* element) {
    static auto const good = i2c::class_of<GoodCutScoringElement*>();
    static auto const bad = i2c::class_of<BadCutScoringElement*>();
    auto note = element->noteData;
    bool const bomb = note->gameplayType == NoteData::GameplayType::Bomb;
    bool const scorable = isScorable(note);
    if (isA(element, good))
        return {Event::GoodCut, scorable};
    if (isA(element, bad))
        return {bomb ? Event::Bomb : Event::BadCut, scorable || bomb};
    // a bomb that flies past also ends up here, and is nothing to score
    return {Event::Miss, scorable};
}

Session::Session(ScoreController* controller, std::string profile, Config config) :
    engine(std::move(config)), controller(controller), profile(std::move(profile)), checkVanilla_(store().settings.debugLog) {
    queue_.reserve(64);
    pending_.reserve(64);
}

void Session::beforeUpdate() {
    queue_.clear();
    queueDone_ = 0;
    if (ListW<ScoringElement*> sorted = controller->_sortedScoringElementsWithoutMultiplier) {
        for (auto element : sorted)
            queue_.push_back(element);
    }
    // the game keeps its own running total; ours is written over it after every update
    controller->_multipliedScore = vanilla_[0];
    controller->_modifiedScore = vanilla_[1];
    controller->_immediateMaxPossibleMultipliedScore = vanilla_[2];
    controller->_immediateMaxPossibleModifiedScore = vanilla_[3];
}

void Session::assign(ScoringElement* element) {
    auto [event, counts] = classify(element);
    Slot slot;
    if (counts) {
        bool const climbs = event != Event::GoodCut || element->multiplierEventType == ScoreMultiplierCounter::MultiplierEventType::Positive;
        slot = engine.assign(event, event != Event::Bomb, climbs);
    }
    pending_.push_back({element, slot});
    revision++;
}

void Session::assignOrdered() {
    // the game takes notes off the front of its sorted list in scoring order
    ListW<ScoringElement*> sorted = controller->_sortedScoringElementsWithoutMultiplier;
    size_t const left = sorted ? static_cast<size_t>(sorted.size()) : 0;
    size_t const taken = queue_.size() > left ? queue_.size() - left : 0;
    for (; queueDone_ < taken; queueDone_++)
        assign(queue_[queueDone_]);
}

Slot const* Session::slotFor(ScoringElement* element) const {
    auto it = std::find_if(pending_.begin(), pending_.end(), [&](auto const& p) { return p.element == element; });
    return it == pending_.end() ? nullptr : &it->slot;
}

void Session::finish(ScoringElement* element) {
    auto it = std::find_if(pending_.begin(), pending_.end(), [&](auto const& p) { return p.element == element; });
    if (it == pending_.end()) {
        logger.error("A note was finished before the game ordered it; ordering it now");
        assign(element);
        it = pending_.end() - 1;
    }
    Slot const slot = it->slot;
    *it = pending_.back();
    pending_.pop_back();

    auto [event, counts] = classify(element);
    if (!counts)
        return;
    NoteResult result;
    if (event == Event::GoodCut) {
        auto const taken = capture(reinterpret_cast<GoodCutScoringElement*>(element)->_cutScoreBuffer);
        if (needsWait(taken)) {
            waiting_.push_back({slot, taken});
            return;
        }
        auto const& cut = taken.cut;
        result = engine.finish(slot, event, taken.traits, cut, true);
        if (checkVanilla_) {
            int const real = element->cutScore;
            logger.info(
                "cut #{} pre {:.1f}deg post {:.1f}deg centre {:.3f}m plane {:.1f}deg dir {:.1f}deg", slot.noteIndex, cut.preAngle, cut.postAngle,
                cut.centerDistance, cut.planeAngle, cut.directionDeviation
            );
            if (real != result.vanillaPoints)
                logger.error("Vanilla reference mismatch on cut #{}: game says {}, engine says {}", slot.noteIndex, real, result.vanillaPoints);
        }
    } else {
        result = engine.finish(slot, event, event == Event::Bomb ? NoteTraits{} : traitsOf(element->noteData), {}, event != Event::Bomb);
    }
    record(result);
}

bool Session::needsWait(Capture const& capture) const {
    auto const& config = engine.config();
    if (capture.gameRatesPost || !config.post.enabled || postSwingComplete(capture))
        return false;
    // measured chain links are judged on what came before the cut only
    return capture.traits.arcHead && !capture.traits.chainLink && !config.arcAutoSwing;
}

void Session::finishWaiting(bool all) {
    std::erase_if(waiting_, [&](Waiting& w) {
        if (!all && !postSwingComplete(w.capture))
            return false;
        measurePostSwing(w.capture);
        record(engine.finish(w.slot, Event::GoodCut, w.capture.traits, w.capture.cut, true));
        return true;
    });
}

void Session::wall() {
    record(engine.wall());
}

void Session::record(NoteResult const& result) {
    last = result;
    hasLast = true;
    revision++;
    if (result.mathError && !warnedMath_) {
        warnedMath_ = true;
        logger.warn("A formula in \"{}\" divided by zero or left its valid range; that part counted as 0", profile);
    }
    if (checkVanilla_) {
        static constexpr char const* names[] = {"good cut", "miss", "bad cut", "bomb", "wall"};
        logger.info(
            "{}: swing {:.2f} cut {:.2f} = {} x{:.2f} -> {:+} total {} combo {} (vanilla note {})", names[static_cast<int>(result.event)],
            result.swingPoints, result.cutPoints, result.points, result.multiplier, result.added, result.total, result.combo, result.vanillaPoints
        );
    }
}

void Session::afterUpdate() {
    assignOrdered();
    finishWaiting(false);
    vanilla_ = {
        controller->_multipliedScore,
        controller->_modifiedScore,
        controller->_immediateMaxPossibleMultipliedScore,
        controller->_immediateMaxPossibleModifiedScore,
    };
}

void Session::publish() {
    int const total = static_cast<int>(engine.total());
    int const ideal = static_cast<int>(engine.idealTotal());
    auto modified = [this](int score) {
        return engine.config().gameModifiers ?
                   ScoreModel::GetModifiedScoreForGameplayModifiersScoreMultiplier(score, controller->_prevMultiplierFromModifiers) :
                   score;
    };
    int const modifiedTotal = modified(total);
    controller->_multipliedScore = total;
    controller->_modifiedScore = modifiedTotal;
    controller->_immediateMaxPossibleMultipliedScore = ideal;
    controller->_immediateMaxPossibleModifiedScore = modified(ideal);

    int const multiplier = static_cast<int>(std::lround(std::clamp(engine.multiplier(), -1e6, 1e6)));
    float const progress = static_cast<float>(engine.multiplierProgress());
    if (multiplier != sentMultiplier_ || progress != sentProgress_) {
        sentMultiplier_ = multiplier;
        sentProgress_ = progress;
        if (auto event = controller->multiplierDidChangeEvent)
            event->Invoke(multiplier, progress);
    }
    if (total != sentScore_ || modifiedTotal != sentModified_) {
        sentScore_ = total;
        sentModified_ = modifiedTotal;
        if (auto event = controller->scoreDidChangeEvent)
            event->Invoke(total, modifiedTotal);
    }
}

Session* current() {
    return active.get();
}

Session* sessionFor(ScoreController* controller) {
    return active && active->controller == controller ? active.get() : nullptr;
}

std::string const& resultsProfile() {
    return shownProfile;
}

void updateSubmission() {
    MetaCore::Game::SetScoreSubmission(MOD_ID, !store().settings.enabled);
}

std::string readiness() {
    if (!integrationError.empty())
        return integrationError;
    auto problems = validate(store().active().config);
    return problems.empty() ? "" : problems.front();
}

static std::string refusal() {
    if (auto reason = readiness(); !reason.empty())
        return reason;
    // Solo and party use this manager. Campaign and multiplayer do not, and must keep the game's own rules.
    if (!UnityEngine::Object::FindObjectOfType<StandardLevelGameplayManager*>(true))
        return "not allowed in this game mode";
    if (!MetaCore::Game::IsScoreSubmissionDisabled())
        return "score submission could not be blocked";
    return "";
}

void startSession(ScoreController* controller) {
    active.reset();
    shownProfile.clear();
    updateSubmission();
    if (!store().settings.enabled) {
        ui::overlay::hide();
        return;
    }
    labelled = controller;
    if (auto reason = refusal(); !reason.empty()) {
        logger.error("Custom scoring is enabled but did not start: {}", reason);
        ui::overlay::showRefusal(reason);
        return;
    }
    auto const& profile = store().active();
    active = std::make_unique<Session>(controller, profile.name, profile.config);
    shownProfile = profile.name;
    logger.info("Custom scoring started with profile \"{}\"; score submission is blocked", profile.name);
    ui::overlay::show(*active);
}

void endSession(ScoreController* controller) {
    // on a restart the next map may already have put up its own label
    if (labelled == controller) {
        labelled = nullptr;
        ui::overlay::hide();
    }
    if (!sessionFor(controller))
        return;
    logger.info("Custom scoring finished: {} of {}, the unmodified game had {}", active->engine.total(), active->engine.idealTotal(), active->vanillaTotal());
    active.reset();
}

}  // namespace cscore::game
