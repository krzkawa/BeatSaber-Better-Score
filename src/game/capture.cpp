#include "capture.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "GlobalNamespace/BladeMovementDataElement.hpp"
#include "GlobalNamespace/NoteCutDirection.hpp"
#include "GlobalNamespace/NoteCutInfo.hpp"
#include "GlobalNamespace/SaberSwingRatingCounter.hpp"
#include "GlobalNamespace/SaberType.hpp"
#include "GlobalNamespace/ScoreModel.hpp"
#include "UnityEngine/Quaternion.hpp"
#include "UnityEngine/Vector3.hpp"

using namespace GlobalNamespace;

namespace cscore::game {

static Vec3 vec(UnityEngine::Vector3 v) {
    return {v.x, v.y, v.z};
}

/// Rotates a unit axis by the note's rotation.
static Vec3 rotate(UnityEngine::Quaternion q, Vec3 v) {
    Vec3 t{2 * (q.y * v.z - q.z * v.y), 2 * (q.z * v.x - q.x * v.z), 2 * (q.x * v.y - q.y * v.x)};
    return {v.x + q.w * t.x + q.y * t.z - q.z * t.y, v.y + q.w * t.y + q.z * t.x - q.x * t.z, v.z + q.w * t.z + q.x * t.y - q.y * t.x};
}

static BladeSample sampleAt(ArrayW<BladeMovementDataElement> data, int index) {
    auto element = data[index];
    return {element.time, element.segmentAngle, vec(element.segmentNormal)};
}

/// Calls visit(sample) from the newest sample to the oldest until it returns false.
template <class F>
static void walkBack(SaberMovementData* movement, F&& visit) {
    if (!movement || !movement->_data)
        return;
    auto data = movement->_data;
    int const length = static_cast<int>(data.size());
    int const count = std::min(movement->_validCount, length);
    for (int back = 0; back < count; back++)
        if (!visit(sampleAt(data, ((movement->_nextAddIndex - 1 - back) % length + length) % length)))
            return;
}

/// Raw degrees before and after the cut from the saber's movement history.
static std::pair<double, double> measure(Capture const& c) {
    SwingMeter before(c.cutTime, c.planeNormal), after(c.cutTime, c.planeNormal);
    // the part after the cut has to be added oldest first; 0.4 s is at most a few dozen frames
    std::array<BladeSample, 128> later;
    size_t laterCount = 0;
    walkBack(c.movement, [&](BladeSample const& sample) {
        if (sample.time <= c.cutTime)
            return before.add(sample);
        if (sample.time <= c.cutTime + kSwingWindow && laterCount < later.size())
            later[laterCount++] = sample;
        return true;
    });
    while (laterCount > 0 && after.add(later[laterCount - 1]))
        laterCount--;
    return {before.degrees(), after.degrees()};
}

bool postSwingComplete(Capture const& c) {
    bool complete = true;
    walkBack(c.movement, [&](BladeSample const& newest) {
        complete = newest.time > c.cutTime + kSwingWindow;
        return false;
    });
    return complete;
}

void measurePostSwing(Capture& c) {
    c.cut.postAngle = measure(c).second;
    c.cut.postRating = static_cast<float>(std::min(1.0, c.cut.postAngle / 60));
}

static void fillRoles(NoteTraits& traits, NoteData* note) {
    using Type = NoteData::ScoringType;
    auto const type = note->scoringType;
    auto is = [type](auto... types) { return ((type == types) || ...); };
    traits.chainHead = is(Type::ChainHead, Type::ChainHeadArcTail, Type::ChainHeadArcHead, Type::ChainHeadArcHeadArcTail);
    traits.chainLink = is(Type::ChainLink, Type::ChainLinkArcHead);
    traits.arcHead = is(Type::ArcHead, Type::ArcHeadArcTail, Type::ChainLinkArcHead, Type::ChainHeadArcHead, Type::ChainHeadArcHeadArcTail);
    traits.arcTail = is(Type::ArcTail, Type::ArcHeadArcTail, Type::ChainHeadArcTail, Type::ChainHeadArcHeadArcTail);
}

static NoteTraits fromDefinition(ScoreModel_NoteScoreDefinition* d, NoteData* note) {
    NoteTraits traits;
    if (d) {
        traits.maxCenter = d->maxCenterDistanceCutScore;
        traits.minBefore = d->minBeforeCutScore;
        traits.maxBefore = d->maxBeforeCutScore;
        traits.minAfter = d->minAfterCutScore;
        traits.maxAfter = d->maxAfterCutScore;
        traits.fixed = d->fixedCutScore;
    }
    fillRoles(traits, note);
    return traits;
}

bool isScorable(NoteData* note) {
    return note->gameplayType != NoteData::GameplayType::Bomb && note->scoringType != NoteData::ScoringType::Ignore &&
           note->scoringType != NoteData::ScoringType::NoScore;
}

NoteTraits traitsOf(NoteData* note) {
    return isScorable(note) ? fromDefinition(ScoreModel::GetNoteScoreDefinition(note->scoringType), note) : NoteTraits{};
}

Capture capture(CutScoreBuffer* buffer) {
    Capture out;
    NoteCutInfo info = buffer->_noteCutInfo;
    auto note = info.noteData;
    out.traits = fromDefinition(buffer->_noteScoreDefinition, note);

    auto counter = buffer->_saberSwingRatingCounter;
    auto& cut = out.cut;
    cut.preRating = counter->_beforeCutRating;
    cut.postRating = counter->_afterCutRating;

    out.movement = i2c::try_cast<SaberMovementData*>(counter->_saberMovementData);
    out.cutTime = counter->_cutTime;
    out.planeNormal = vec(counter->_cutPlaneNormal);
    out.gameRatesPost = counter->_rateAfterCut;
    auto const [measuredPre, measuredPost] = measure(out);
    cut.preAngle = swingAngle(cut.preRating, 100, measuredPre, counter->_rateBeforeCut);
    cut.postAngle = swingAngle(cut.postRating, 60, measuredPost, counter->_rateAfterCut);
    // the game skips rating a side it gives away for free; fill in what the player really did
    if (!counter->_rateBeforeCut)
        cut.preRating = static_cast<float>(std::min(1.0, measuredPre / 100));
    if (!counter->_rateAfterCut)
        cut.postRating = static_cast<float>(std::min(1.0, measuredPost / 60));

    cut.centerDistance = info.cutDistanceToCenter;
    cut.saberSpeed = info.saberSpeed;
    cut.timeDeviation = info.timeDeviation;
    cut.left = info.saberType == SaberType::SaberA;

    int const direction = note->cutDirection.value__;
    cut.direction = direction >= 0 && direction < kDirections ? static_cast<Direction>(direction) : Direction::Dot;
    // The perfect cut plane contains the note's forward axis, and for arrows its up axis too, so its normal is the right axis.
    if (cut.direction == Direction::Dot) {
        cut.planeAngle = std::abs(90 - angleBetween(vec(info.cutNormal), rotate(info.noteRotation, {0, 0, 1})));
        cut.directionDeviation = 0;
    } else {
        double const angle = angleBetween(vec(info.cutNormal), rotate(info.noteRotation, {1, 0, 0}));
        cut.planeAngle = std::min(angle, 180 - angle);
        double const deviation = std::fmod(std::abs(double(info.cutDirDeviation)), 360);
        cut.directionDeviation = std::min(deviation, 360 - deviation);
    }
    return out;
}

}  // namespace cscore::game
