#pragma once
// Safe arithmetic expression compiler/evaluator.
//
// Expressions are parsed once into a small stack program and then evaluated without allocating.
// There is no access to anything but the numeric variables passed in: no strings, no assignment,
// no loops, no I/O. Evaluation cannot throw, and always yields a finite number.

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace cscore {

/// Every variable a formula may reference. Order matches kVariables in formula.cpp.
enum class Var : uint8_t {
    PreSwingAngle,
    PostSwingAngle,
    SwingAngle,
    PreSwingRating,
    PostSwingRating,
    PreAccuracy,
    PostAccuracy,
    CutAngle,
    CutDirection,
    CutDistance,
    CenterAccuracy,
    AngleAccuracy,
    DirectionAccuracy,
    SwingAccuracy,
    CutAccuracy,
    PrePoints,
    PostPoints,
    CenterPoints,
    SwingPoints,
    CutPoints,
    ComponentScore,
    VanillaScore,
    SaberSpeed,
    TimeDeviation,
    Combo,
    MaxCombo,
    Multiplier,
    NoteIndex,
    BaseScore,
    IsLeft,
    IsDot,
    IsChainHead,
    IsChainLink,
    IsArcHead,
    IsArcTail,
    P1,
    P2,
    P3,
    P4,
    Count,
};
constexpr size_t kVarCount = static_cast<size_t>(Var::Count);

/// Which formula is being compiled. Later stages can see everything earlier stages computed.
enum class FormulaStage : uint8_t { Multiplier = 1, Swing = 2, Cut = 4, Note = 8 };

struct VarInfo {
    Var id;
    char const* name;
    uint8_t stages;  // bitmask of FormulaStage
    char const* description;
};
std::span<VarInfo const> variables();

struct FunctionInfo {
    char const* name;
    int args;
    char const* description;
};
std::span<FunctionInfo const> functions();

struct Variables {
    std::array<double, kVarCount> values{};
    double& operator[](Var v) { return values[static_cast<size_t>(v)]; }
    double operator[](Var v) const { return values[static_cast<size_t>(v)]; }
};

struct EvalResult {
    double value = 0;
    /// Set when a division by zero, domain error or overflow was replaced with a safe value.
    bool mathError = false;
};

class Formula {
   public:
    static constexpr size_t kMaxLength = 512;
    static constexpr size_t kMaxNodes = 256;
    static constexpr size_t kMaxDepth = 48;

    /// Compiles an expression. On failure valid() is false and error()/errorPosition() explain why.
    static Formula compile(std::string_view source, FormulaStage stage);

    bool valid() const { return valid_; }
    std::string const& error() const { return error_; }
    size_t errorPosition() const { return errorPosition_; }

    /// Never throws, never allocates. An invalid formula evaluates to 0 with mathError set.
    EvalResult evaluate(Variables const& vars) const;

    struct Instr {
        uint8_t op;
        uint8_t arg;
        double number;
    };

   private:
    friend class Parser;
    bool valid_ = false;
    std::string error_ = "No formula";
    size_t errorPosition_ = 0;
    std::vector<Instr> program_;
};

}  // namespace cscore
