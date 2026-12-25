#include "scoring.hpp"

#include <algorithm>
#include <cmath>

namespace cscore {

namespace {
constexpr float kVanillaPreAngle = 100;
constexpr float kVanillaPostAngle = 60;
constexpr float kVanillaCenterDistance = 0.3f;

float clamp01(float v) {
    return v < 0 ? 0 : v > 1 ? 1 : v;
}
double clamp01(double v) {
    return !(v > 0) ? 0 : v > 1 ? 1 : v;
}

/// Unity's Mathf.RoundToInt: nearest, ties to even.
double roundHalfEven(double v) {
    double lower = std::floor(v);
    double diff = v - lower;
    if (diff < 0.5)
        return lower;
    if (diff > 0.5)
        return lower + 1;
    return std::fmod(lower, 2) == 0 ? lower : lower + 1;
}

/// Unity's Mathf.LerpUnclamped, in single precision like the game.
double lerpPoints(double lo, double hi, double q) {
    float a = static_cast<float>(lo);
    float b = static_cast<float>(hi);
    return a + (b - a) * static_cast<float>(q);
}

int64_t toScore(double v) {
    if (!std::isfinite(v))
        return 0;
    constexpr double cap = static_cast<double>(Engine::kHardCap);
    return static_cast<int64_t>(roundHalfEven(std::clamp(v, -cap, cap)));
}

/// Portion of a component the game gives for free: 0 for normal notes, 1 for the arc side of arc notes.
double freeShare(int min, int max) {
    return max > 0 ? clamp01(static_cast<double>(min) / max) : 0;
}
}  // namespace

double applyCurve(Curve curve, double strength, double q) {
    q = clamp01(q);
    if (q == 0 || q == 1)
        return q;
    strength = std::clamp(strength, 0.01, 50.0);
    switch (curve) {
        case Curve::Linear:
            return q;
        case Curve::Polynomial:
            return std::pow(q, strength);
        case Curve::Exponential:
            return std::expm1(strength * q) / std::expm1(strength);
        case Curve::Logarithmic:
            return std::log1p(strength * q) / std::log1p(strength);
        case Curve::Smooth: {
            // strength 1 is linear, 2 and above is a full smoothstep
            double smooth = q * q * (3 - 2 * q);
            double mix = clamp01(strength - 1);
            return q + (smooth - q) * mix;
        }
    }
    return q;
}

int applyComboRule(EventRule const& rule, int combo) {
    switch (static_cast<ComboEffect>(rule.combo)) {
        case ComboEffect::None:
            return combo;
        case ComboEffect::Reset:
            return 0;
        case ComboEffect::Subtract:
            return std::max(0, combo - static_cast<int>(rule.comboLoss));
        case ComboEffect::Halve:
            return combo / 2;
    }
    return 0;
}

Engine::Engine(Config config) : config_(std::move(config)), problems_(validate(config_)) {
    noteFormula_ = Formula::compile(config_.noteFormula, FormulaStage::Note);
    swingFormula_ = Formula::compile(config_.swingFormula, FormulaStage::Swing);
    cutFormula_ = Formula::compile(config_.cutFormula, FormulaStage::Cut);
    multiplierFormula_ = Formula::compile(config_.multiplierFormula, FormulaStage::Multiplier);
}

EventRule const& Engine::rule(Event event) const {
    switch (event) {
        case Event::BadCut:
            return config_.badCut;
        case Event::Bomb:
            return config_.bomb;
        case Event::Wall:
            return config_.wall;
        default:
            return config_.miss;
    }
}

void Engine::hit(State& state, bool climbs) const {
    state.combo++;
    state.maxCombo = std::max(state.maxCombo, state.combo);
    if (climbs && state.level < config_.levelCount - 1 && ++state.progress >= config_.levelHits[state.level]) {
        state.level++;
        state.progress = 0;
    }
}

void Engine::penalise(State& state, EventRule const& rule) const {
    state.combo = applyComboRule(rule, state.combo);
    switch (static_cast<MultiplierEffect>(rule.multiplier)) {
        case MultiplierEffect::None:
            break;
        case MultiplierEffect::LoseProgress:
            state.progress = 0;
            break;
        case MultiplierEffect::StepDown:
            state.level = std::max(0, state.level - 1);
            state.progress = 0;
            break;
        case MultiplierEffect::Reset:
            state.level = 0;
            state.progress = 0;
            break;
    }
}

int Engine::thresholdLevel(int combo, double* progress) const {
    double left = combo;
    int level = 0;
    while (level < config_.levelCount - 1 && left >= config_.levelHits[level])
        left -= config_.levelHits[level++];
    if (progress)
        *progress = level < config_.levelCount - 1 ? left / config_.levelHits[level] : 0;
    return level;
}

double Engine::multiplierFor(State const& state) const {
    double value = 1;
    switch (static_cast<MultiplierMode>(config_.multiplierMode)) {
        case MultiplierMode::Progressive:
            value = config_.levelMultiplier[state.level];
            break;
        case MultiplierMode::ComboThreshold:
            value = config_.levelMultiplier[thresholdLevel(state.combo)];
            break;
        case MultiplierMode::Formula: {
            Variables vars;
            vars[Var::Combo] = state.combo;
            vars[Var::MaxCombo] = state.maxCombo;
            vars[Var::NoteIndex] = noteIndex_;
            vars[Var::BaseScore] = config_.baseScore;
            vars[Var::P1] = config_.params[0];
            vars[Var::P2] = config_.params[1];
            vars[Var::P3] = config_.params[2];
            vars[Var::P4] = config_.params[3];
            value = std::clamp(multiplierFormula_.evaluate(vars).value, 0.0, 1000.0);
            break;
        }
        case MultiplierMode::Off:
            return 1;
    }
    return config_.maxMultiplier > 0 ? std::min(value, config_.maxMultiplier) : value;
}

double Engine::multiplierProgress() const {
    switch (static_cast<MultiplierMode>(config_.multiplierMode)) {
        case MultiplierMode::Progressive:
            return state_.level < config_.levelCount - 1 ? state_.progress / config_.levelHits[state_.level] : 0;
        case MultiplierMode::ComboThreshold: {
            double progress;
            thresholdLevel(state_.combo, &progress);
            return progress;
        }
        default:
            return 0;
    }
}

Slot Engine::assign(Event event, bool scorable, bool climbs) {
    if (scorable) {
        noteIndex_++;
        hit(ideal_, true);
    }
    if (event == Event::GoodCut)
        hit(state_, climbs);
    else
        penalise(state_, rule(event));

    Slot slot;
    slot.multiplier = multiplierFor(state_);
    slot.combo = state_.combo;
    slot.maxCombo = state_.maxCombo;
    slot.noteIndex = noteIndex_;
    slot.idealMultiplier = multiplierFor(ideal_);
    slot.idealCombo = ideal_.combo;
    return slot;
}

int Engine::vanillaPoints(NoteTraits const& t, CutInput const& cut) {
    if (t.fixed > 0)
        return t.fixed;
    double score = 0;
    if (t.maxBefore > 0)
        score += t.minBefore == t.maxBefore ? t.maxBefore : roundHalfEven(lerpPoints(t.minBefore, t.maxBefore, cut.preRating));
    if (t.maxAfter > 0)
        score += t.minAfter == t.maxAfter ? t.maxAfter : roundHalfEven(lerpPoints(t.minAfter, t.maxAfter, cut.postRating));
    score += roundHalfEven(static_cast<float>(t.maxCenter) * (1 - clamp01(cut.centerDistance / kVanillaCenterDistance)));
    return static_cast<int>(score);
}

NoteResult Engine::score(NoteTraits const& source, CutInput const& cut, double multiplier, int combo, int maxCombo, int noteIndex) const {
    NoteResult r;
    r.multiplier = multiplier;
    r.combo = combo;
    r.vanillaPoints = vanillaPoints(source, cut);

    NoteTraits t = source;
    bool measuredLink = t.fixed > 0 && static_cast<ChainLinkMode>(config_.chainLinkMode) == ChainLinkMode::Measured;
    if (measuredLink) {
        // Links have no follow-through in the game, so only the pre-swing and the centre can be judged.
        t = {.maxAfter = 0};
        t.chainLink = true;
    }
    bool fixed = t.fixed > 0;
    auto part = [&](double points) { return config_.roundComponents ? roundHalfEven(points) : points; };

    int direction = std::clamp(static_cast<int>(cut.direction), 0, kDirections - 1);
    double directionWeight = config_.directionCurves ? config_.directionWeight[direction] : 1;

    struct Swing {
        double quality = 0, points = 0, weight = 0, lo = 0, hi = 0;
        bool present = false;
    };
    auto swing = [&](SwingPart const& cfg, float rating, double angle, float vanillaAngle, int traitMin, int traitMax, int fullTrait) {
        Swing s;
        if (!cfg.enabled || fixed || traitMax <= 0)
            return s;
        s.present = true;
        double free = config_.arcAutoSwing ? freeShare(traitMin, traitMax) : 0;
        double q;
        if (cfg.minAngle == 0 && cfg.maxAngle == vanillaAngle)
            q = rating;  // the game's own number, so the vanilla settings match it bit for bit
        else if (cfg.maxAngle > cfg.minAngle)
            q = clamp01((angle - cfg.minAngle) / (cfg.maxAngle - cfg.minAngle));
        else
            q = angle >= cfg.maxAngle ? 1 : 0;
        auto curve = static_cast<Curve>(config_.directionCurves ? config_.directionCurve[direction] : cfg.curve);
        double strength = config_.directionCurves ? config_.directionStrength[direction] : cfg.curveStrength;
        q = applyCurve(curve, strength, q);
        if (free > 0)
            q = free + (1 - free) * q;
        double scale = cfg.weight * directionWeight * (static_cast<double>(traitMax) / fullTrait);
        s.lo = cfg.minPoints * scale;
        s.hi = cfg.maxPoints * scale;
        s.weight = std::max(std::abs(s.hi), std::abs(s.lo));
        if (free < 1 && angle < cfg.requiredAngle) {
            s.quality = 0;
            s.points = 0;
        } else {
            s.quality = q;
            s.points = part(lerpPoints(s.lo, s.hi, q));
        }
        return s;
    };
    Swing pre = swing(config_.pre, cut.preRating, cut.preAngle, kVanillaPreAngle, t.minBefore, t.maxBefore, 70);
    Swing post = swing(config_.post, cut.postRating, cut.postAngle, kVanillaPostAngle, t.minAfter, t.maxAfter, 30);

    auto combine = [](std::initializer_list<Swing const*> parts) {
        double total = 0, weight = 0, plain = 0;
        int count = 0;
        for (auto p : parts) {
            if (!p->present)
                continue;
            total += p->quality * p->weight;
            weight += p->weight;
            plain += p->quality;
            count++;
        }
        return weight > 0 ? total / weight : count ? plain / count : 0;
    };

    Variables vars;
    vars[Var::PreSwingAngle] = cut.preAngle;
    vars[Var::PostSwingAngle] = cut.postAngle;
    vars[Var::SwingAngle] = cut.preAngle + cut.postAngle;
    vars[Var::PreSwingRating] = cut.preRating;
    vars[Var::PostSwingRating] = cut.postRating;
    vars[Var::PreAccuracy] = pre.quality;
    vars[Var::PostAccuracy] = post.quality;
    vars[Var::CutAngle] = cut.planeAngle;
    vars[Var::CutDirection] = cut.directionDeviation;
    vars[Var::CutDistance] = cut.centerDistance;
    vars[Var::VanillaScore] = r.vanillaPoints;
    vars[Var::SaberSpeed] = cut.saberSpeed;
    vars[Var::TimeDeviation] = std::abs(cut.timeDeviation);
    vars[Var::Combo] = combo;
    vars[Var::MaxCombo] = maxCombo;
    vars[Var::Multiplier] = multiplier;
    vars[Var::NoteIndex] = noteIndex;
    vars[Var::BaseScore] = config_.baseScore;
    vars[Var::IsLeft] = cut.left;
    vars[Var::IsDot] = cut.direction == Direction::Dot;
    vars[Var::IsChainHead] = t.chainHead;
    vars[Var::IsChainLink] = t.chainLink;
    vars[Var::IsArcHead] = t.arcHead;
    vars[Var::IsArcTail] = t.arcTail;
    vars[Var::P1] = config_.params[0];
    vars[Var::P2] = config_.params[1];
    vars[Var::P3] = config_.params[2];
    vars[Var::P4] = config_.params[3];

    // swing
    r.swingAccuracy = combine({&pre, &post});
    r.prePoints = pre.points;
    r.postPoints = post.points;
    r.swingPoints = pre.points + post.points;
    if (config_.useSwingFormula && !fixed) {
        auto e = swingFormula_.evaluate(vars);
        r.mathError |= e.mathError;
        r.swingAccuracy = clamp01(e.value);
        r.swingPoints = part(lerpPoints(pre.lo + post.lo, pre.hi + post.hi, r.swingAccuracy));
    }
    if (config_.maxPointsPerSwing > 0)
        r.swingPoints = std::min(r.swingPoints, config_.maxPointsPerSwing);

    // cut accuracy
    auto accuracy = [&](CutPart const& cfg, double value, double scale) {
        Swing s;
        if (!cfg.enabled || fixed)
            return s;
        s.present = true;
        // single precision, like the game's 1 - Clamp01(distance / 0.3f)
        double q = 1 - clamp01(static_cast<float>(value) / static_cast<float>(cfg.limit));
        s.quality = applyCurve(static_cast<Curve>(cfg.curve), cfg.curveStrength, q);
        s.lo = cfg.minPoints * cfg.weight * scale;
        s.hi = cfg.maxPoints * cfg.weight * scale;
        s.weight = std::max(std::abs(s.hi), std::abs(s.lo));
        s.points = part(lerpPoints(s.lo, s.hi, s.quality));
        return s;
    };
    // Arc-only notes and other types where the game ignores the centre keep a maxCenter of 0.
    Swing center = t.maxCenter > 0 ? accuracy(config_.center, cut.centerDistance, t.maxCenter / 15.0) : Swing{};
    Swing angle = accuracy(config_.angle, cut.planeAngle, 1);
    Swing dir = accuracy(config_.direction, cut.directionDeviation, 1);
    r.centerPoints = center.points;
    r.anglePoints = angle.points;
    r.directionPoints = dir.points;
    r.cutPoints = center.points + angle.points + dir.points;
    r.cutAccuracy = combine({&center, &angle, &dir});
    vars[Var::CenterAccuracy] = center.quality;
    vars[Var::AngleAccuracy] = angle.quality;
    vars[Var::DirectionAccuracy] = dir.quality;
    vars[Var::SwingAccuracy] = r.swingAccuracy;
    if (config_.useCutFormula && !fixed) {
        auto e = cutFormula_.evaluate(vars);
        r.mathError |= e.mathError;
        r.cutAccuracy = clamp01(e.value);
        r.cutPoints = part(lerpPoints(center.lo + angle.lo + dir.lo, center.hi + angle.hi + dir.hi, r.cutAccuracy));
    }
    if (!fixed) {
        r.cutPoints = std::max(r.cutPoints, config_.minCutPoints);
        if (config_.maxCutPoints > 0)
            r.cutPoints = std::min(r.cutPoints, config_.maxCutPoints);
    }

    // note
    double points = r.swingPoints + r.cutPoints;
    if (fixed)
        points = config_.chainLinkPoints * (t.fixed / 20.0);
    if (config_.useNoteFormula && (!t.chainLink || config_.noteFormulaChainLinks)) {
        vars[Var::CutAccuracy] = r.cutAccuracy;
        vars[Var::PrePoints] = r.prePoints;
        vars[Var::PostPoints] = r.postPoints;
        vars[Var::CenterPoints] = r.centerPoints;
        vars[Var::SwingPoints] = r.swingPoints;
        vars[Var::CutPoints] = r.cutPoints;
        vars[Var::ComponentScore] = points;
        auto e = noteFormula_.evaluate(vars);
        r.mathError |= e.mathError;
        points = e.value;
    }

    double scale = config_.scoreMultiplier;
    if (t.chainLink)
        scale *= config_.chainLinkScale;
    else if (t.chainHead)
        scale *= config_.chainHeadScale;
    if (t.arcHead)
        scale *= config_.arcHeadScale;
    if (t.arcTail)
        scale *= config_.arcTailScale;
    if (!t.chainLink && !t.chainHead && !t.arcHead && !t.arcTail)
        scale *= config_.normalScale;

    if (scale == 0) {
        r.points = 0;
        return r;
    }
    // Limits apply to the size of the note; a negative scale then turns it into a penalty.
    points *= std::abs(scale);
    points = std::max(points, config_.minPointsPerNote);
    if (config_.maxPointsPerNote > 0)
        points = std::min(points, config_.maxPointsPerNote);
    r.points = toScore(scale < 0 ? -points : points);
    return r;
}

NoteResult Engine::preview(NoteTraits const& traits, CutInput const& cut, Slot const& slot) const {
    return score(traits, cut, slot.multiplier, slot.combo, slot.maxCombo, slot.noteIndex);
}

void Engine::add(NoteResult& r, double amount) {
    int64_t cap = kHardCap;
    if (config_.maxMapScore > 0)
        cap = std::min(cap, static_cast<int64_t>(config_.maxMapScore));
    int64_t before = total_;
    // The game cannot display negative scores, so the total never drops below 0.
    total_ = std::clamp<int64_t>(total_ + toScore(amount), 0, cap);
    r.added = total_ - before;
    r.total = total_;
}

void Engine::addEventPoints(NoteResult& r, EventRule const& rule) {
    double amount = rule.useMultiplier ? rule.amount * r.multiplier : rule.amount;
    switch (static_cast<PointEffect>(rule.points)) {
        case PointEffect::None:
            amount = 0;
            break;
        case PointEffect::Award:
            break;
        case PointEffect::Subtract:
            amount = -amount;
            break;
    }
    r.points = toScore(amount);
    add(r, amount);
}

NoteResult Engine::finish(Slot const& slot, Event event, NoteTraits const& traits, CutInput const& cut, bool scorable) {
    NoteResult r;
    if (event == Event::GoodCut) {
        r = score(traits, cut, slot.multiplier, slot.combo, slot.maxCombo, slot.noteIndex);
        add(r, static_cast<double>(r.points) * r.multiplier);
    } else {
        r.multiplier = slot.multiplier;
        r.combo = slot.combo;
        addEventPoints(r, rule(event));
    }
    r.event = event;

    if (scorable) {
        CutInput perfect;
        perfect.preRating = perfect.postRating = 1;
        perfect.preAngle = std::max<double>(kVanillaPreAngle, config_.pre.maxAngle);
        perfect.postAngle = std::max<double>(kVanillaPostAngle, config_.post.maxAngle);
        perfect.direction = cut.direction;
        perfect.left = cut.left;
        perfect.saberSpeed = cut.saberSpeed;
        auto best = score(traits, perfect, slot.idealMultiplier, slot.idealCombo, slot.idealCombo, slot.noteIndex);
        double gain = std::max(0.0, static_cast<double>(best.points) * slot.idealMultiplier);
        int64_t cap = config_.maxMapScore > 0 ? std::min<int64_t>(kHardCap, static_cast<int64_t>(config_.maxMapScore)) : kHardCap;
        idealTotal_ = std::min(cap, idealTotal_ + toScore(gain));
    }
    // A formula may reward something other than textbook cuts. Never report more than 100 %.
    idealTotal_ = std::max(idealTotal_, total_);
    return r;
}

NoteResult Engine::wall() {
    penalise(state_, config_.wall);
    NoteResult r;
    r.event = Event::Wall;
    r.multiplier = multiplierFor(state_);
    r.combo = state_.combo;
    addEventPoints(r, config_.wall);
    idealTotal_ = std::max(idealTotal_, total_);
    return r;
}

}  // namespace cscore
