#pragma once
// The full, plain-data description of a scoring system, plus a table describing every field.
// The table drives the in-game menu, JSON persistence, validation and the generated documentation,
// so adding an option means adding one member and one table row.

#include <array>
#include <functional>
#include <span>
#include <string>
#include <vector>

namespace cscore {

enum class Curve : int { Linear, Polynomial, Exponential, Logarithmic, Smooth };
enum class MultiplierMode : int { Progressive, ComboThreshold, Formula, Off };
enum class MultiplierEffect : int { None, LoseProgress, StepDown, Reset };
enum class ComboEffect : int { None, Reset, Subtract, Halve };
enum class PointEffect : int { None, Award, Subtract };
enum class ChainLinkMode : int { Fixed, Measured };

constexpr int kMaxLevels = 8;
/// Same order as the game's NoteCutDirection enum, with Any (dot) last.
constexpr int kDirections = 9;

struct SwingPart {
    bool enabled = true;
    double requiredAngle = 0;
    double minAngle = 0;
    double maxAngle = 100;
    double minPoints = 0;
    double maxPoints = 70;
    double weight = 1;
    int curve = 0;
    double curveStrength = 2;
};

struct CutPart {
    bool enabled = false;
    double limit = 45;  // distance (metres) or angle (degrees) at which quality reaches 0
    double minPoints = 0;
    double maxPoints = 0;
    double weight = 1;
    int curve = 0;
    double curveStrength = 2;
};

struct EventRule {
    int points = 0;  // PointEffect
    double amount = 0;
    bool useMultiplier = false;
    int combo = static_cast<int>(ComboEffect::Reset);
    double comboLoss = 10;
    int multiplier = static_cast<int>(MultiplierEffect::StepDown);
};

struct Config {
    // general
    double baseScore = 115;
    double scoreMultiplier = 1;
    bool gameModifiers = true;
    bool roundComponents = true;

    // swing
    SwingPart pre{};
    SwingPart post{.maxAngle = 60, .maxPoints = 30};
    double maxPointsPerSwing = 0;
    bool directionCurves = false;
    std::array<int, kDirections> directionCurve{};
    std::array<double, kDirections> directionStrength{2, 2, 2, 2, 2, 2, 2, 2, 2};
    std::array<double, kDirections> directionWeight{1, 1, 1, 1, 1, 1, 1, 1, 1};

    // cut accuracy
    CutPart center{.enabled = true, .limit = 0.3, .maxPoints = 15};
    CutPart angle{.limit = 45};
    CutPart direction{.limit = 60};
    double minCutPoints = 0;
    double maxCutPoints = 0;

    // limits
    double maxPointsPerNote = 0;
    double minPointsPerNote = 0;
    double maxMapScore = 0;

    // combo and multiplier
    int multiplierMode = 0;
    int levelCount = 4;
    std::array<double, kMaxLevels> levelMultiplier{1, 2, 4, 8, 16, 32, 64, 128};
    std::array<double, kMaxLevels> levelHits{2, 4, 8, 16, 32, 64, 128, 256};
    double maxMultiplier = 0;

    // special events
    EventRule miss{};
    EventRule badCut{};
    EventRule bomb{};
    EventRule wall{};
    double normalScale = 1;
    double chainHeadScale = 1;
    double chainLinkScale = 1;
    double arcHeadScale = 1;
    double arcTailScale = 1;
    int chainLinkMode = 0;
    double chainLinkPoints = 20;
    bool arcAutoSwing = true;

    // formulas
    bool useNoteFormula = false;
    std::string noteFormula = "baseScore * (0.4 * swingAccuracy + 0.6 * cutAccuracy)";
    bool noteFormulaChainLinks = false;
    bool useSwingFormula = false;
    std::string swingFormula = "0.7 * preAccuracy + 0.3 * postAccuracy";
    bool useCutFormula = false;
    std::string cutFormula = "centerAccuracy";
    std::string multiplierFormula = "min(8, 1 + floor(combo / 10))";
    std::array<double, 4> params{1, 1, 1, 1};
};

enum class Section : int { General, Swing, Cut, Combo, Events, Formulas, Advanced, Count };
char const* sectionName(Section section);

enum class FieldType { Bool, Int, Float, Enum, Text };

struct Field {
    std::string key;
    Section section;
    std::string group;  // heading shown above the first field of each group
    std::string label;
    std::string hint;
    FieldType type;
    double min = 0;
    double max = 1;
    double step = 1;
    std::vector<std::string> options;
    std::function<void*(Config&)> pointer;

    bool& asBool(Config& c) const { return *static_cast<bool*>(pointer(c)); }
    int& asInt(Config& c) const { return *static_cast<int*>(pointer(c)); }
    double& asFloat(Config& c) const { return *static_cast<double*>(pointer(c)); }
    std::string& asText(Config& c) const { return *static_cast<std::string*>(pointer(c)); }
};

std::vector<Field> const& fields();

/// Forces every value into its documented range and replaces NaN/Inf with the default.
/// Returns the keys that had to be changed.
std::vector<std::string> sanitize(Config& config);

/// Returns a message for every formula that is in use but does not compile. Empty means usable.
std::vector<std::string> validate(Config const& config);

struct Preset {
    char const* name;
    char const* description;
    Config config;
};
/// Vanilla, Precision, Swing and Balanced. These are read-only templates.
std::span<Preset const> presets();
/// Starting point for the user-editable "Custom" profile.
Config customTemplate();

}  // namespace cscore
