#include "config.hpp"

#include <algorithm>
#include <cmath>

#include "formula.hpp"

namespace cscore {

char const* sectionName(Section section) {
    static constexpr char const* names[] = {"General", "Swing", "Cut accuracy", "Combo", "Events", "Formulas", "Advanced"};
    return names[static_cast<int>(section)];
}

namespace {
std::vector<std::string> const kCurves{"Linear", "Polynomial", "Exponential", "Logarithmic", "Smooth"};
std::vector<std::string> const kMultiplierModes{"Progressive", "Combo threshold", "Formula", "Off"};
std::vector<std::string> const kMultiplierEffects{"No effect", "Lose progress", "Step down", "Reset"};
std::vector<std::string> const kComboEffects{"No effect", "Reset", "Subtract", "Halve"};
std::vector<std::string> const kPointEffects{"No effect", "Award", "Subtract"};
std::vector<std::string> const kChainLinkModes{"Fixed points", "Measured cut"};
constexpr char const* kDirectionKeys[kDirections] = {"up", "down", "left", "right", "upLeft", "upRight", "downLeft", "downRight", "dot"};
constexpr char const* kDirectionNames[kDirections] = {
    "Up", "Down", "Left", "Right", "Up-left", "Up-right", "Down-left", "Down-right", "Dot"
};

struct Builder {
    std::vector<Field> out;
    Section section = Section::General;
    std::string group;

    using Ptr = std::function<void*(Config&)>;
    void at(Section s, std::string g) {
        section = s;
        group = std::move(g);
    }
    void toggle(std::string key, std::string label, std::string hint, Ptr p) {
        out.push_back({std::move(key), section, group, std::move(label), std::move(hint), FieldType::Bool, 0, 1, 1, {}, std::move(p)});
    }
    void number(std::string key, std::string label, std::string hint, double min, double max, double step, Ptr p) {
        out.push_back({std::move(key), section, group, std::move(label), std::move(hint), FieldType::Float, min, max, step, {}, std::move(p)});
    }
    void integer(std::string key, std::string label, std::string hint, double min, double max, Ptr p) {
        out.push_back({std::move(key), section, group, std::move(label), std::move(hint), FieldType::Int, min, max, 1, {}, std::move(p)});
    }
    void choice(std::string key, std::string label, std::string hint, std::vector<std::string> const& options, Ptr p) {
        out.push_back(
            {std::move(key), section, group, std::move(label), std::move(hint), FieldType::Enum, 0, double(options.size() - 1), 1, options, std::move(p)}
        );
    }
    void text(std::string key, std::string label, std::string hint, Ptr p) {
        out.push_back({std::move(key), section, group, std::move(label), std::move(hint), FieldType::Text, 0, 0, 0, {}, std::move(p)});
    }
};

#define PTR(member) [](Config& c) -> void* { return &c.member; }

std::vector<Field> build() {
    Builder b;

    b.at(Section::General, "Score");
    b.number("baseScore", "Base score", "Value of baseScore in formulas", 0, 1000, 5, PTR(baseScore));
    b.number("scoreMultiplier", "Score multiplier", "Every note is multiplied by this", 0, 10, 0.05, PTR(scoreMultiplier));
    b.number("maxPointsPerNote", "Max points per note", "Cap for one note before the combo multiplier. 0 = no cap", 0, 1000, 5, PTR(maxPointsPerNote));
    b.number("minPointsPerNote", "Min points per good cut", "A successful cut never gives less than this", 0, 1000, 5, PTR(minPointsPerNote));
    b.number("maxMapScore", "Max score per map", "The total stops here. 0 = no cap", 0, 10000000, 50000, PTR(maxMapScore));

    auto swing = [&b](std::string key, std::string name, double angleLimit, auto part) {
        b.at(Section::Swing, name);
        auto lower = name;
        lower[0] = char(lower[0] | 0x20);
        b.toggle(key + ".enabled", name + " counts", "Turn the " + lower + " component on or off", [part](Config& c) -> void* { return &part(c).enabled; });
        b.number(
            key + ".maxPoints", "Max points", "Points for a perfect " + lower, 0, 1000, 1, [part](Config& c) -> void* { return &part(c).maxPoints; }
        );
        b.number(
            key + ".minPoints", "Min points", "Points for the worst " + lower, 0, 1000, 1, [part](Config& c) -> void* { return &part(c).minPoints; }
        );
        b.number(
            key + ".maxAngle", "Full-score angle", "Degrees needed for the maximum points", 1, angleLimit, 1, [part](Config& c) -> void* { return &part(c).maxAngle; }
        );
        b.number(
            key + ".minAngle", "Zero-quality angle", "At or below this angle you get the minimum points", 0, angleLimit, 1, [part](Config& c) -> void* { return &part(c).minAngle; }
        );
        b.number(
            key + ".requiredAngle", "Required angle", "Below this angle the component gives nothing at all. 0 = off", 0, angleLimit, 1, [part](Config& c) -> void* { return &part(c).requiredAngle; }
        );
        b.choice(key + ".curve", "Curve", "How quality turns into points", kCurves, [part](Config& c) -> void* { return &part(c).curve; });
        b.number(
            key + ".curveStrength", "Curve strength", "Exponent or steepness for the non-linear curves", 0.1, 10, 0.1, [part](Config& c) -> void* { return &part(c).curveStrength; }
        );
        b.number(key + ".weight", "Weight", "Multiplies the points of this component", 0, 5, 0.05, [part](Config& c) -> void* { return &part(c).weight; });
    };
    swing("pre", "Pre-swing", 180, [](Config& c) -> SwingPart& { return c.pre; });
    swing("post", "Post-swing", 180, [](Config& c) -> SwingPart& { return c.post; });
    b.at(Section::Swing, "Whole swing");
    b.number("maxPointsPerSwing", "Max points per swing", "Cap for pre-swing + post-swing. 0 = no cap", 0, 1000, 5, PTR(maxPointsPerSwing));
    b.toggle("directionCurves", "Per-direction curves", "Use the direction curves below instead of the two curves above", PTR(directionCurves));
    for (int i = 0; i < kDirections; i++) {
        std::string key = std::string("directions.") + kDirectionKeys[i];
        std::string name = kDirectionNames[i];
        b.at(Section::Swing, name + " swings");
        b.choice(key + ".curve", name + " curve", "Curve for notes with this direction", kCurves, [i](Config& c) -> void* { return &c.directionCurve[i]; });
        b.number(
            key + ".strength", name + " strength", "Curve strength for this direction", 0.1, 10, 0.1, [i](Config& c) -> void* { return &c.directionStrength[i]; }
        );
        b.number(
            key + ".weight", name + " weight", "Multiplies swing points for this direction", 0, 5, 0.05, [i](Config& c) -> void* { return &c.directionWeight[i]; }
        );
    }

    auto cut = [&b](std::string key, std::string name, std::string limitLabel, std::string limitHint, double lo, double hi, double step, auto part) {
        b.at(Section::Cut, name);
        b.toggle(key + ".enabled", name + " counts", "Turn this component on or off", [part](Config& c) -> void* { return &part(c).enabled; });
        b.number(key + ".maxPoints", "Max points", "Points for a perfect cut", 0, 1000, 1, [part](Config& c) -> void* { return &part(c).maxPoints; });
        b.number(key + ".minPoints", "Min points", "Points for the worst cut", 0, 1000, 1, [part](Config& c) -> void* { return &part(c).minPoints; });
        b.number(key + ".limit", limitLabel, limitHint, lo, hi, step, [part](Config& c) -> void* { return &part(c).limit; });
        b.choice(key + ".curve", "Curve", "How quality turns into points", kCurves, [part](Config& c) -> void* { return &part(c).curve; });
        b.number(
            key + ".curveStrength", "Curve strength", "Exponent or steepness for the non-linear curves", 0.1, 10, 0.1, [part](Config& c) -> void* { return &part(c).curveStrength; }
        );
        b.number(
            key + ".weight", "Weight", "Multiplies the points and the share in cutAccuracy", 0, 5, 0.05, [part](Config& c) -> void* { return &part(c).weight; }
        );
    };
    cut("center", "Center of cut", "Max distance", "Metres from the centre where quality reaches 0 (vanilla 0.3)", 0.01, 0.6, 0.01, [](Config& c) -> CutPart& { return c.center; });
    cut("angle", "Cut angle", "Max tilt", "Degrees of cut-plane tilt where quality reaches 0", 1, 90, 1, [](Config& c) -> CutPart& { return c.angle; });
    cut("direction", "Cut direction", "Max deviation", "Degrees away from the arrow where quality reaches 0", 1, 90, 1, [](Config& c) -> CutPart& { return c.direction; });
    b.at(Section::Cut, "Accuracy limits");
    b.number("minCutPoints", "Min accuracy points", "Lower limit for the three components together", 0, 1000, 1, PTR(minCutPoints));
    b.number("maxCutPoints", "Max accuracy points", "Upper limit for the three components together. 0 = no cap", 0, 1000, 1, PTR(maxCutPoints));

    b.at(Section::Combo, "Multiplier");
    b.choice(
        "multiplierMode", "Mode", "Progressive: hits climb the table. Combo threshold: current combo picks the level", kMultiplierModes, PTR(multiplierMode)
    );
    b.number("maxMultiplier", "Max multiplier", "Upper limit in every mode. 0 = no cap", 0, 100, 0.5, PTR(maxMultiplier));
    b.integer("levelCount", "Number of levels", "Rows of the table that are used", 1, kMaxLevels, PTR(levelCount));
    for (int i = 0; i < kMaxLevels; i++) {
        std::string n = std::to_string(i + 1);
        b.at(Section::Combo, "Level " + n);
        b.number("levels." + n + ".multiplier", "Level " + n + " multiplier", "Multiplier at this level", 0, 1000, 0.5, [i](Config& c) -> void* { return &c.levelMultiplier[i]; });
        b.number("levels." + n + ".hits", "Level " + n + " hits", "Hits needed to reach the next level", 1, 1000, 1, [i](Config& c) -> void* { return &c.levelHits[i]; });
    }

    auto event = [&b](std::string key, std::string name, auto rule) {
        b.at(Section::Events, name);
        b.choice(key + ".points", name + " points", "Award, subtract or ignore", kPointEffects, [rule](Config& c) -> void* { return &rule(c).points; });
        b.number(key + ".amount", "Amount", "How many points", 0, 10000, 5, [rule](Config& c) -> void* { return &rule(c).amount; });
        b.toggle(key + ".useMultiplier", "Apply multiplier", "Multiply the amount by the current multiplier", [rule](Config& c) -> void* { return &rule(c).useMultiplier; });
        b.choice(key + ".combo", "Combo", "What happens to the combo", kComboEffects, [rule](Config& c) -> void* { return &rule(c).combo; });
        b.number(key + ".comboLoss", "Combo loss", "Used when Combo is set to Subtract", 0, 1000, 1, [rule](Config& c) -> void* { return &rule(c).comboLoss; });
        b.choice(
            key + ".multiplier", "Multiplier", "What happens to the multiplier (progressive mode)", kMultiplierEffects, [rule](Config& c) -> void* { return &rule(c).multiplier; }
        );
    };
    event("miss", "Miss", [](Config& c) -> EventRule& { return c.miss; });
    event("badCut", "Bad cut", [](Config& c) -> EventRule& { return c.badCut; });
    event("bomb", "Bomb", [](Config& c) -> EventRule& { return c.bomb; });
    event("wall", "Wall", [](Config& c) -> EventRule& { return c.wall; });

    b.at(Section::Events, "Note types");
    std::string scaleHint = "1 = normal, 0 = no points, negative = subtract";
    b.number("scale.normal", "Normal notes", scaleHint, -5, 5, 0.1, PTR(normalScale));
    b.number("scale.chainHead", "Chain heads", scaleHint, -5, 5, 0.1, PTR(chainHeadScale));
    b.number("scale.chainLink", "Chain links", scaleHint, -5, 5, 0.1, PTR(chainLinkScale));
    b.number("scale.arcHead", "Arc heads", scaleHint, -5, 5, 0.1, PTR(arcHeadScale));
    b.number("scale.arcTail", "Arc tails", scaleHint, -5, 5, 0.1, PTR(arcTailScale));
    b.choice("chainLinkMode", "Chain link scoring", "Fixed points, or judge pre-swing and centre like a note", kChainLinkModes, PTR(chainLinkMode));
    b.number("chainLinkPoints", "Chain link points", "Points per link in fixed mode (vanilla 20)", 0, 1000, 1, PTR(chainLinkPoints));
    b.toggle("arcAutoSwing", "Arcs give free swing", "On: the arc side of a note gets full swing points, as in vanilla. Off: it is measured", PTR(arcAutoSwing));

    b.at(Section::Formulas, "Note score");
    b.toggle("useNoteFormula", "Use note formula", "Replaces the sum of all components", PTR(useNoteFormula));
    b.text("noteFormula", "Note formula", "Result is the note's points before scaling, caps and combo multiplier", PTR(noteFormula));
    b.toggle("noteFormulaChainLinks", "Also for chain links", "Off: chain links keep their own scoring", PTR(noteFormulaChainLinks));
    b.at(Section::Formulas, "Swing accuracy");
    b.toggle("useSwingFormula", "Use swing formula", "Replaces how swingAccuracy is calculated", PTR(useSwingFormula));
    b.text("swingFormula", "Swing formula", "Result is limited to 0 - 1", PTR(swingFormula));
    b.at(Section::Formulas, "Cut accuracy");
    b.toggle("useCutFormula", "Use cut formula", "Replaces how cutAccuracy is calculated", PTR(useCutFormula));
    b.text("cutFormula", "Cut formula", "Result is limited to 0 - 1", PTR(cutFormula));
    b.at(Section::Formulas, "Multiplier");
    b.text("multiplierFormula", "Multiplier formula", "Used when the multiplier mode is Formula", PTR(multiplierFormula));
    b.at(Section::Formulas, "Parameters");
    for (int i = 0; i < 4; i++) {
        std::string n = std::to_string(i + 1);
        b.number("params.p" + n, "p" + n, "Your own number, available as p" + n + " in every formula", -100, 100, 0.05, [i](Config& c) -> void* { return &c.params[i]; });
    }

    b.at(Section::Advanced, "Calculation");
    b.toggle("roundComponents", "Round each component", "On: round every component like the vanilla game. Off: round only the final note", PTR(roundComponents));
    b.toggle("gameModifiers", "Apply game modifiers", "Keep the score bonus or penalty of modifiers such as Faster Song", PTR(gameModifiers));
    return b.out;
}
#undef PTR
}  // namespace

std::vector<Field> const& fields() {
    static std::vector<Field> const table = build();
    return table;
}

std::vector<std::string> sanitize(Config& config) {
    std::vector<std::string> changed;
    Config defaults;
    for (auto const& field : fields()) {
        switch (field.type) {
            case FieldType::Int:
            case FieldType::Enum: {
                int& value = field.asInt(config);
                int fixed = value;
                if (value < field.min || value > field.max)
                    fixed = field.type == FieldType::Enum ? field.asInt(defaults) : std::clamp(value, int(field.min), int(field.max));
                if (fixed != value)
                    changed.push_back(field.key);
                value = fixed;
                break;
            }
            case FieldType::Float: {
                double& value = field.asFloat(config);
                double fixed = std::isfinite(value) ? std::clamp(value, field.min, field.max) : field.asFloat(defaults);
                if (!(fixed == value))
                    changed.push_back(field.key);
                value = fixed;
                break;
            }
            case FieldType::Text: {
                auto& value = field.asText(config);
                if (value.size() > Formula::kMaxLength) {
                    value.resize(Formula::kMaxLength);
                    changed.push_back(field.key);
                }
                break;
            }
            case FieldType::Bool:
                break;
        }
    }
    return changed;
}

std::vector<std::string> validate(Config const& config) {
    std::vector<std::string> problems;
    auto check = [&](bool used, char const* name, std::string const& source, FormulaStage stage) {
        if (!used)
            return;
        auto formula = Formula::compile(source, stage);
        if (!formula.valid())
            problems.push_back(std::string(name) + ": " + formula.error() + " (position " + std::to_string(formula.errorPosition() + 1) + ")");
    };
    check(config.useNoteFormula, "Note formula", config.noteFormula, FormulaStage::Note);
    check(config.useSwingFormula, "Swing formula", config.swingFormula, FormulaStage::Swing);
    check(config.useCutFormula, "Cut formula", config.cutFormula, FormulaStage::Cut);
    check(
        config.multiplierMode == static_cast<int>(MultiplierMode::Formula), "Multiplier formula", config.multiplierFormula, FormulaStage::Multiplier
    );
    return problems;
}

std::span<Preset const> presets() {
    static std::array<Preset, 4> const table = [] {
        Config precision;
        precision.pre.maxPoints = 20;
        precision.post.maxPoints = 10;
        precision.center.maxPoints = 60;
        precision.center.curve = static_cast<int>(Curve::Polynomial);
        precision.center.curveStrength = 1.5;
        precision.angle.enabled = true;
        precision.angle.maxPoints = 15;
        precision.angle.limit = 30;
        precision.direction.enabled = true;
        precision.direction.maxPoints = 10;
        precision.direction.limit = 45;

        Config swing;
        swing.pre.maxPoints = 75;
        swing.pre.minAngle = 20;
        swing.pre.maxAngle = 110;
        swing.post.maxPoints = 40;
        swing.post.minAngle = 10;
        swing.post.maxAngle = 70;
        swing.center.enabled = false;
        swing.center.maxPoints = 0;

        Config balanced;
        balanced.angle.enabled = true;
        balanced.angle.maxPoints = 5;
        balanced.direction.enabled = true;
        balanced.direction.maxPoints = 5;
        balanced.useNoteFormula = true;
        balanced.noteFormula = "baseScore * (0.5 * swingAccuracy + 0.5 * cutAccuracy)";

        return std::array<Preset, 4>{
            Preset{"Vanilla", "The original Beat Saber scoring", {}},
            Preset{"Precision", "Rewards clean, centred cuts", precision},
            Preset{"Swing", "Rewards full, proper swings", swing},
            Preset{"Balanced", "Half swing, half cut accuracy", balanced},
        };
    }();
    return table;
}

Config customTemplate() {
    Config config;
    config.angle.enabled = true;
    config.angle.maxPoints = 5;
    config.direction.enabled = true;
    config.direction.maxPoints = 5;
    config.useNoteFormula = true;
    return config;
}

}  // namespace cscore
