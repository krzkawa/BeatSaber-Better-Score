#pragma once
// Reads one cut out of the game's own objects. Never writes to them.

#include "../engine/scoring.hpp"
#include "../engine/swing_measure.hpp"
#include "GlobalNamespace/CutScoreBuffer.hpp"
#include "GlobalNamespace/NoteData.hpp"
#include "GlobalNamespace/SaberMovementData.hpp"

namespace cscore::game {

struct Capture {
    NoteTraits traits;
    CutInput cut;
    // for measuring the swing after the cut later, on notes where the game does not wait for it
    GlobalNamespace::SaberMovementData* movement = nullptr;
    double cutTime = 0;
    Vec3 planeNormal;
    bool gameRatesPost = true;
};
Capture capture(GlobalNamespace::CutScoreBuffer* buffer);
/// True once the blade history covers the whole time a swing after the cut can count.
bool postSwingComplete(Capture const& capture);
void measurePostSwing(Capture& capture);
NoteTraits traitsOf(GlobalNamespace::NoteData* note);
/// False for bombs and for notes the game itself gives no score.
bool isScorable(GlobalNamespace::NoteData* note);

}  // namespace cscore::game
