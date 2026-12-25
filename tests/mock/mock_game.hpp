#pragma once
// A stand-in for the parts of Beat Saber the integration touches, so src/game can run on a PC.
// ScoreController and ComboController follow the game's published behaviour: notes are taken from a sorted
// list, given a multiplier, and scored once their swing has finished. This is a model, not the game itself.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <set>
#include <string>
#include <vector>

struct Il2CppClass { int id; };
struct Il2CppObject { Il2CppClass* klass = nullptr; virtual ~Il2CppObject() = default; };
using float_t = float;

namespace i2c {
template <class T> Il2CppClass* class_of() { static Il2CppClass c{}; return &c; }
template <class T, class U> T try_cast(U* p) { return dynamic_cast<T>(p); }
}  // namespace i2c

template <class T> struct ArrayW { std::vector<T>* v = nullptr; explicit operator bool() const { return v; } size_t size() const { return v->size(); } T& operator[](int i) { return (*v)[i]; } };
namespace System::Collections::Generic { template <class T> struct List_1 { std::vector<T> v; }; }
template <class T> struct ListW {
    System::Collections::Generic::List_1<T>* l; ListW(System::Collections::Generic::List_1<T>* l) : l(l) {}
    explicit operator bool() const { return l; } auto begin() { return l->v.begin(); } auto end() { return l->v.end(); } int size() const { return int(l->v.size()); }
};
template <class T> struct by_ref { T* p; T const* operator->() const { return p; } std::remove_const_t<T>* as_mutable() const { return const_cast<std::remove_const_t<T>*>(p); } };
namespace System {
template <class A, class B> struct Action_2 { std::function<void(A, B)> f; void Invoke(A a, B b) { f(a, b); } };
template <class A> struct Action_1 { std::function<void(A)> f; void Invoke(A a) { f(a); } };
struct Action { std::function<void()> f; void Invoke() { f(); } };
}  // namespace System
namespace UnityEngine {
struct Vector3 { float x = 0, y = 0, z = 0; };
struct Quaternion { float x = 0, y = 0, z = 0, w = 1; };
struct Mesh {};
struct MeshFilter { Mesh* shared = nullptr; void set_sharedMesh(Mesh* m) { shared = m; } };
struct Application { static inline std::string version = "1.45.3_30054"; static std::string get_version() { return version; } };
struct Object { static inline bool standard = true; template <class T> static T FindObjectOfType(bool) { static std::remove_pointer_t<T> t; return standard ? &t : nullptr; } };
}  // namespace UnityEngine
namespace TMPro { struct TextMeshPro { std::string text; UnityEngine::MeshFilter filter; UnityEngine::Mesh mesh; void set_text(std::string s) { text = s; } void ForceMeshUpdate(bool, bool) {} UnityEngine::Mesh* get_mesh() { return &mesh; } template <class T> T GetComponent() { return &filter; } }; }

namespace GlobalNamespace {
struct NoteCutDirection { int value__ = 1; };
enum class SaberType { SaberA, SaberB };
struct StandardLevelGameplayManager {};
struct NoteData {
    enum class GameplayType { Normal, Bomb, BurstSliderHead, BurstSliderElement };
    enum class ScoringType { Ignore = -1, NoScore, Normal, ArcHead, ArcTail, ChainHead, ChainLink, ArcHeadArcTail, ChainHeadArcTail, ChainLinkArcHead, ChainHeadArcHead, ChainHeadArcHeadArcTail };
    GameplayType gameplayType = GameplayType::Normal; ScoringType scoringType = ScoringType::Normal; NoteCutDirection cutDirection; float time = 0;
};
struct BladeMovementDataElement { float time = 0, segmentAngle = 0; UnityEngine::Vector3 topPos, bottomPos, segmentNormal{1, 0, 0}; };
struct ISaberMovementData { virtual ~ISaberMovementData() = default; };
struct SaberMovementData : ISaberMovementData { std::vector<BladeMovementDataElement> store = std::vector<BladeMovementDataElement>(200); ArrayW<BladeMovementDataElement> _data{&store}; int _nextAddIndex = 0, _validCount = 0;
    void add(float t, float angle) { store[_nextAddIndex] = {t, angle, {}, {}, {1, 0, 0}}; _nextAddIndex = (_nextAddIndex + 1) % int(store.size()); _validCount = std::min(_validCount + 1, int(store.size())); } };
struct SaberSwingRatingCounter { float _beforeCutRating = 0, _afterCutRating = 0, _cutTime = 0; bool _rateBeforeCut = true, _rateAfterCut = true; UnityEngine::Vector3 _cutPlaneNormal{1, 0, 0}; ISaberMovementData* _saberMovementData = nullptr; };
struct NoteCutInfo { NoteData* noteData = nullptr; float saberSpeed = 5, timeDeviation = 0, cutDirDeviation = 0, cutDistanceToCenter = 0; SaberType saberType = SaberType::SaberA; UnityEngine::Vector3 cutNormal{1, 0, 0}; UnityEngine::Quaternion noteRotation; bool allIsOK = true; };
struct ScoreModel_NoteScoreDefinition { int maxCenterDistanceCutScore, minBeforeCutScore, maxBeforeCutScore, minAfterCutScore, maxAfterCutScore, fixedCutScore; };
struct IReadonlyBeatmapData {};
struct ScoreModel {
    static ScoreModel_NoteScoreDefinition* GetNoteScoreDefinition(NoteData::ScoringType t) {
        using S = NoteData::ScoringType;
        static ScoreModel_NoteScoreDefinition none{}, normal{15, 0, 70, 0, 30, 0}, head{15, 0, 70, 30, 30, 0}, tail{15, 70, 70, 0, 30, 0}, both{15, 70, 70, 30, 30, 0}, chain{15, 0, 70, 0, 0, 0}, link{0, 0, 0, 0, 0, 20}, chainTail{15, 70, 70, 0, 0, 0};
        switch (t) { case S::Normal: return &normal; case S::ArcHead: return &head; case S::ArcTail: return &tail; case S::ArcHeadArcTail: return &both; case S::ChainHead: case S::ChainHeadArcHead: return &chain; case S::ChainHeadArcTail: case S::ChainHeadArcHeadArcTail: return &chainTail; case S::ChainLink: case S::ChainLinkArcHead: return &link; default: return &none; }
    }
    static int GetModifiedScoreForGameplayModifiersScoreMultiplier(int s, float m) { return int(std::floor(s * m)); }
    static int ComputeMaxMultipliedScoreForBeatmap(IReadonlyBeatmapData*) { return 424242; }
};
struct IReadonlyCutScoreBuffer { virtual ~IReadonlyCutScoreBuffer() = default; };
struct CutScoreBuffer : IReadonlyCutScoreBuffer { SaberSwingRatingCounter counter; SaberSwingRatingCounter* _saberSwingRatingCounter = &counter; NoteCutInfo _noteCutInfo; ScoreModel_NoteScoreDefinition* _noteScoreDefinition = nullptr; };
struct ScoreMultiplierCounter {
    enum class MultiplierEventType { Positive, Neutral, Negative };
    int _multiplier = 1, progress = 0, need = 2;
    bool ProcessMultiplierEvent(MultiplierEventType t) {
        if (t == MultiplierEventType::Positive) { if (_multiplier >= 8) return false; if (++progress >= need) { _multiplier *= 2; progress = 0; need = _multiplier * 2; } return true; }
        if (t == MultiplierEventType::Negative) { bool c = false; if (progress > 0) { progress = 0; c = true; } if (_multiplier > 1) { _multiplier /= 2; need = _multiplier * 2; c = true; } return c; }
        return false;
    }
    float normalized() const { return float(progress) / need; }
};
struct ScoringElement : Il2CppObject { NoteData* noteData = nullptr; int multiplier = 1, maxMultiplier = 1, cutScore = 0, maxPossibleCutScore = 0; bool isFinished = true; float time = 0; ScoreMultiplierCounter::MultiplierEventType multiplierEventType{}; };
struct GoodCutScoringElement : ScoringElement { GoodCutScoringElement() { klass = i2c::class_of<GoodCutScoringElement*>(); } CutScoreBuffer buffer; CutScoreBuffer* _cutScoreBuffer = &buffer; };
struct BadCutScoringElement : ScoringElement { BadCutScoringElement() { klass = i2c::class_of<BadCutScoringElement*>(); } };
struct MissScoringElement : ScoringElement { MissScoringElement() { klass = i2c::class_of<MissScoringElement*>(); } };
struct NoteController {};

struct ScoreController {
    int _multipliedScore = 0, _modifiedScore = 0, _immediateMaxPossibleMultipliedScore = 0, _immediateMaxPossibleModifiedScore = 0; float _prevMultiplierFromModifiers = 0;
    System::Collections::Generic::List_1<ScoringElement*> sorted; System::Collections::Generic::List_1<ScoringElement*>* _sortedScoringElementsWithoutMultiplier = &sorted; std::vector<ScoringElement*> withMultiplier;
    System::Action_2<int, int>* scoreDidChangeEvent = nullptr; System::Action_2<int, float>* multiplierDidChangeEvent = nullptr;
    ScoreMultiplierCounter now, best; float songTime = 0, modifier = 1; std::function<void(ScoringElement*)> despawned;
    static inline std::function<void(ScoreController*, ScoringElement*)> despawnHook;
    void Start() {} void OnDestroy() {}
    void DespawnScoringElement(ScoringElement* e) { e->cutScore = -99999; if (despawned) despawned(e); }
    void HandlePlayerHeadDidEnterObstacles() { if (now.ProcessMultiplierEvent(ScoreMultiplierCounter::MultiplierEventType::Negative) && multiplierDidChangeEvent) multiplierDidChangeEvent->Invoke(now._multiplier, now.normalized()); }
    void LateUpdate() {
        using M = ScoreMultiplierCounter::MultiplierEventType; bool changed = false; size_t n = 0;
        for (auto e : sorted.v) { if (!(e->time < songTime + 0.15f)) break; changed |= now.ProcessMultiplierEvent(e->multiplierEventType); if (e->maxPossibleCutScore > 0) best.ProcessMultiplierEvent(M::Positive); e->multiplier = now._multiplier; e->maxMultiplier = best._multiplier; withMultiplier.push_back(e); n++; }
        sorted.v.erase(sorted.v.begin(), sorted.v.begin() + n);
        if (changed && multiplierDidChangeEvent) multiplierDidChangeEvent->Invoke(now._multiplier, now.normalized());
        bool scored = false; std::vector<ScoringElement*> done;
        for (auto e : withMultiplier) if (e->isFinished) { if (e->maxPossibleCutScore > 0) { scored = true; _multipliedScore += e->cutScore * e->multiplier; _immediateMaxPossibleMultipliedScore += e->maxPossibleCutScore * e->maxMultiplier; } done.push_back(e); }
        for (auto e : done) { std::erase(withMultiplier, e); despawnHook(this, e); }
        if (_prevMultiplierFromModifiers != modifier) { _prevMultiplierFromModifiers = modifier; scored = true; }
        if (scored) { _modifiedScore = ScoreModel::GetModifiedScoreForGameplayModifiersScoreMultiplier(_multipliedScore, modifier); _immediateMaxPossibleModifiedScore = ScoreModel::GetModifiedScoreForGameplayModifiersScoreMultiplier(_immediateMaxPossibleMultipliedScore, modifier); if (scoreDidChangeEvent) scoreDidChangeEvent->Invoke(_multipliedScore, _modifiedScore); }
    }
};
struct ComboController {
    int _combo = 0, _maxCombo = 0; System::Action_1<int>* comboDidChangeEvent = nullptr; System::Action* comboBreakingEventHappenedEvent = nullptr; NoteData* missed = nullptr;
    void breakCombo() { _combo = 0; if (comboDidChangeEvent) comboDidChangeEvent->Invoke(0); if (comboBreakingEventHappenedEvent) comboBreakingEventHappenedEvent->Invoke(); }
    void HandleNoteWasCut(NoteController*, by_ref<NoteCutInfo const> i) { if (i->noteData->scoringType == NoteData::ScoringType::Ignore) return; if (i->allIsOK) { _combo++; _maxCombo = std::max(_maxCombo, _combo); if (comboDidChangeEvent) comboDidChangeEvent->Invoke(_combo); } else breakCombo(); }
    void HandleNoteWasMissed(NoteController*) { if (missed->gameplayType != NoteData::GameplayType::Bomb && missed->scoringType != NoteData::ScoringType::NoScore) breakCombo(); }
    void HandlePlayerHeadDidEnterObstacles() { breakCombo(); }
};
struct FlyingScoreEffect { IReadonlyCutScoreBuffer* _cutScoreBuffer = nullptr; TMPro::TextMeshPro mesh; TMPro::TextMeshPro* _text = &mesh; void RefreshScore(int s, int) { if (s < 0 || s > 115) std::abort(); mesh.text = std::to_string(s); } };
struct LevelCompletionResults { int score, max; };
enum class LevelCompletionResultsBase_LevelEndStateType { Cleared }; enum class LevelCompletionResultsBase_LevelEndAction { None };
struct PrepareLevelCompletionResults { ScoreController* controller = nullptr; static inline int (*maxScore)(IReadonlyBeatmapData*) = nullptr;
    LevelCompletionResults* FillLevelCompletionResults(LevelCompletionResultsBase_LevelEndStateType, LevelCompletionResultsBase_LevelEndAction) { return new LevelCompletionResults{controller->_multipliedScore, maxScore(nullptr)}; } };
struct BeatmapKey {}; struct PlayerData {}; struct PlayerLevelStatsData {}; struct PlatformLeaderboardsModel {};
struct LevelCompletionResultsHelper { static inline int submitted = 0; static void ProcessScore(by_ref<BeatmapKey const>, PlayerData*, PlayerLevelStatsData*, LevelCompletionResults*, IReadonlyBeatmapData*, PlatformLeaderboardsModel*) { submitted++; } };
struct ResultsViewController { bool _newHighScore = true, fireworks = false; void DidActivate(bool, bool, bool) { fireworks = _newHighScore; } };
}  // namespace GlobalNamespace

namespace MetaCore::Game { inline std::set<std::string> disablers; inline bool broken = false; inline void SetScoreSubmission(std::string m, bool on) { if (on) disablers.erase(m); else if (!broken) disablers.insert(m); } inline bool IsScoreSubmissionDisabled() { return !disablers.empty(); } }

// ---- hooking: each hook replaces a function pointer that starts out as the original
namespace flamingo { struct HookNameMetadata { std::string name; }; struct HookInfo { void* hook; void* target; void** orig; HookNameMetadata meta; int priority; }; struct Handle {}; struct Installed { Handle returned_handle; };
struct Result { bool ok; bool has_value() const { return ok; } Installed value() const { return {}; } char const* error() const { return "refused"; } }; inline std::string refuse; inline std::vector<std::string> installed; inline std::vector<std::pair<std::string, void*>> hooks;
inline Result Install(HookInfo i) { if (i.meta.name == refuse) return {false}; installed.push_back(i.meta.name); hooks.push_back({i.meta.name, i.hook}); return {true}; } }
struct MethodInfo { void* methodPointer; };
namespace mock { inline std::string missing; template <class M> struct Caller; 
template <class R, class C, class... A> struct Caller<R (C::*)(A...)> { template <R (C::*M)(A...)> static R call(C* c, A... a) { return (c->*M)(a...); } };
template <class R, class... A> struct Caller<R (*)(A...)> { template <R (*M)(A...)> static R call(A... a) { return M(a...); } }; }
#define MAKE_HOOK_MATCH(name_, method_, ret_, ...) \
    struct hook_##name_ { using func_t = ret_ (*)(__VA_ARGS__); static inline int install_priority = 0; static inline flamingo::Handle install_handle; static char const* name() { return #name_; } \
        static MethodInfo* addr() { static MethodInfo m{(void*) 1}; return mock::missing == #name_ ? nullptr : &m; } static func_t hook() { return hooked; } static func_t* trampoline() { return &original; } \
        static ret_ hooked(__VA_ARGS__); static inline func_t original = &mock::Caller<decltype(method_)>::template call<method_>; }; \
    static auto& name_ = hook_##name_::original; ret_ hook_##name_::hooked(__VA_ARGS__)

struct Quiet { template <class... T> void info(char const*, T&&...) const {} template <class... T> void warn(char const*, T&&...) const {} template <class... T> void error(char const* f, T&&...) const { errors.push_back(f); } template <class... T> void critical(char const* f, T&&...) const { errors.push_back(f); } static inline std::vector<std::string> errors; };

constexpr Quiet logger{};
namespace modloader { inline std::string get_application_id() { return "test"; } }
