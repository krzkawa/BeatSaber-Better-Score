#include "formula.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <numbers>

namespace cscore {

namespace {
constexpr uint8_t M = static_cast<uint8_t>(FormulaStage::Multiplier);
constexpr uint8_t S = static_cast<uint8_t>(FormulaStage::Swing);
constexpr uint8_t C = static_cast<uint8_t>(FormulaStage::Cut);
constexpr uint8_t N = static_cast<uint8_t>(FormulaStage::Note);

constexpr VarInfo kVariables[] = {
    {Var::PreSwingAngle, "preSwingAngle", S | C | N, "Degrees swung before the cut (vanilla full score: 100)"},
    {Var::PostSwingAngle, "postSwingAngle", S | C | N, "Degrees swung after the cut (vanilla full score: 60)"},
    {Var::SwingAngle, "swingAngle", S | C | N, "preSwingAngle + postSwingAngle"},
    {Var::PreSwingRating, "preSwingRating", S | C | N, "The game's own pre-swing rating, 0 to 1"},
    {Var::PostSwingRating, "postSwingRating", S | C | N, "The game's own post-swing rating, 0 to 1"},
    {Var::PreAccuracy, "preAccuracy", S | C | N, "Pre-swing quality after your angles and curve, 0 to 1"},
    {Var::PostAccuracy, "postAccuracy", S | C | N, "Post-swing quality after your angles and curve, 0 to 1"},
    {Var::CutAngle, "cutAngle", S | C | N, "Tilt of the cut plane away from the note's ideal plane, degrees, 0 to 90"},
    {Var::CutDirection, "cutDirection", S | C | N, "Deviation of the swing from the arrow, degrees, 0 or more (0 for dots)"},
    {Var::CutDistance, "cutDistance", S | C | N, "Distance of the cut from the note centre, metres"},
    {Var::CenterAccuracy, "centerAccuracy", C | N, "Centre-of-cut quality, 0 to 1"},
    {Var::AngleAccuracy, "angleAccuracy", C | N, "Cut-angle quality, 0 to 1"},
    {Var::DirectionAccuracy, "directionAccuracy", C | N, "Cut-direction quality, 0 to 1"},
    {Var::SwingAccuracy, "swingAccuracy", C | N, "Combined swing quality, 0 to 1"},
    {Var::CutAccuracy, "cutAccuracy", N, "Combined cut quality, 0 to 1"},
    {Var::PrePoints, "prePoints", N, "Points from the pre-swing component"},
    {Var::PostPoints, "postPoints", N, "Points from the post-swing component"},
    {Var::CenterPoints, "centerPoints", N, "Points from the centre-of-cut component"},
    {Var::SwingPoints, "swingPoints", N, "Swing points after the per-swing cap"},
    {Var::CutPoints, "cutPoints", N, "Cut accuracy points after the accuracy limits"},
    {Var::ComponentScore, "componentScore", N, "swingPoints + cutPoints, i.e. the score without a formula"},
    {Var::VanillaScore, "vanillaScore", N, "What the unmodified game awards for this cut"},
    {Var::SaberSpeed, "saberSpeed", S | C | N, "Saber speed at the cut, metres per second"},
    {Var::TimeDeviation, "timeDeviation", S | C | N, "Seconds early or late (absolute value)"},
    {Var::Combo, "combo", M | S | C | N, "Combo including this note"},
    {Var::MaxCombo, "maxCombo", M | S | C | N, "Highest combo so far"},
    {Var::Multiplier, "multiplier", S | C | N, "Combo multiplier that will be applied to this note"},
    {Var::NoteIndex, "noteIndex", M | S | C | N, "Number of scoring notes so far, starting at 1"},
    {Var::BaseScore, "baseScore", M | S | C | N, "The Base score setting (default 115)"},
    {Var::IsLeft, "isLeft", S | C | N, "1 for the left saber, otherwise 0"},
    {Var::IsDot, "isDot", S | C | N, "1 for a dot note, otherwise 0"},
    {Var::IsChainHead, "isChainHead", S | C | N, "1 for a chain head, otherwise 0"},
    {Var::IsChainLink, "isChainLink", S | C | N, "1 for a chain link, otherwise 0"},
    {Var::IsArcHead, "isArcHead", S | C | N, "1 for a note starting an arc, otherwise 0"},
    {Var::IsArcTail, "isArcTail", S | C | N, "1 for a note ending an arc, otherwise 0"},
    {Var::P1, "p1", M | S | C | N, "Custom parameter 1"},
    {Var::P2, "p2", M | S | C | N, "Custom parameter 2"},
    {Var::P3, "p3", M | S | C | N, "Custom parameter 3"},
    {Var::P4, "p4", M | S | C | N, "Custom parameter 4"},
};
static_assert(std::size(kVariables) == kVarCount);

enum Fn : uint8_t { Abs, Sqrt, Exp, Ln, Log10, Log2, Sin, Cos, Tan, Floor, Ceil, Round, Sign, Saturate, Smooth, Min, Max, Pow, Step, Clamp, Lerp, If };
constexpr FunctionInfo kFunctions[] = {
    {"abs", 1, "Absolute value"},
    {"sqrt", 1, "Square root (0 for negative input)"},
    {"exp", 1, "e raised to x"},
    {"ln", 1, "Natural logarithm (0 for input of 0 or less)"},
    {"log10", 1, "Base-10 logarithm (0 for input of 0 or less)"},
    {"log2", 1, "Base-2 logarithm (0 for input of 0 or less)"},
    {"sin", 1, "Sine of x in degrees"},
    {"cos", 1, "Cosine of x in degrees"},
    {"tan", 1, "Tangent of x in degrees"},
    {"floor", 1, "Round down"},
    {"ceil", 1, "Round up"},
    {"round", 1, "Round to nearest"},
    {"sign", 1, "-1, 0 or 1"},
    {"clamp01", 1, "Limit to the range 0 to 1"},
    {"smooth", 1, "Smoothstep of x limited to 0 to 1"},
    {"min", 2, "Smaller of two values"},
    {"max", 2, "Larger of two values"},
    {"pow", 2, "x raised to y, same as x ^ y"},
    {"step", 2, "step(edge, x): 1 when x >= edge, otherwise 0"},
    {"clamp", 3, "clamp(x, low, high)"},
    {"lerp", 3, "lerp(a, b, t): a when t is 0, b when t is 1"},
    {"if", 3, "if(condition, a, b): a when condition is not 0, otherwise b"},
};

enum Op : uint8_t { PushNum, PushVar, Neg, Not, Add, Sub, Mul, Div, Mod, PowOp, Lt, Le, Gt, Ge, Eq, Ne, And, Or, Call };

bool equalsIgnoreCase(std::string_view a, std::string_view b) {
    return std::ranges::equal(a, b, [](char x, char y) { return (x | 0x20) == (y | 0x20) || x == y; });
}
bool isDigit(char c) {
    return c >= '0' && c <= '9';
}
bool isAlpha(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}
}  // namespace

std::span<VarInfo const> variables() {
    return kVariables;
}
std::span<FunctionInfo const> functions() {
    return kFunctions;
}

// Recursive descent; precedence low to high: || && == != < <= > >= + - * / % unary ^
class Parser {
   public:
    Parser(std::string_view src, FormulaStage stage, Formula& out) : src(src), stage(static_cast<uint8_t>(stage)), out(out) {}

    bool run() {
        if (src.size() > Formula::kMaxLength)
            return fail("Formula is too long (max 512 characters)", Formula::kMaxLength);
        skip();
        if (pos == src.size())
            return fail("Formula is empty", 0);
        if (!expr(0))
            return false;
        skip();
        if (pos != src.size())
            return fail(src[pos] == ')' ? "Unexpected ')'" : "Unexpected text, is an operator missing?", pos);
        return true;
    }

   private:
    std::string_view src;
    uint8_t stage;
    Formula& out;
    size_t pos = 0;
    size_t depth = 0;

    bool fail(std::string message, size_t at) {
        if (!failed) {
            out.error_ = std::move(message);
            out.errorPosition_ = at;
            failed = true;
        }
        return false;
    }
    bool failed = false;

    void skip() {
        while (pos < src.size() && (src[pos] == ' ' || src[pos] == '\t' || src[pos] == '\n' || src[pos] == '\r'))
            pos++;
    }
    bool take(std::string_view token) {
        skip();
        if (src.substr(pos, token.size()) != token)
            return false;
        pos += token.size();
        return true;
    }
    bool emit(uint8_t op, uint8_t arg = 0, double number = 0) {
        if (out.program_.size() >= Formula::kMaxNodes)
            return fail("Formula is too complex", pos);
        out.program_.push_back({op, arg, number});
        return true;
    }

    struct BinOp {
        std::string_view token;
        uint8_t op;
        int level;
    };
    static constexpr int kLevels = 6;
    static constexpr BinOp kBinary[] = {
        {"||", Or, 0}, {"&&", And, 1}, {"==", Eq, 2}, {"!=", Ne, 2}, {"<=", Le, 3}, {">=", Ge, 3}, {"<", Lt, 3},
        {">", Gt, 3},  {"+", Add, 4},  {"-", Sub, 4}, {"*", Mul, 5}, {"/", Div, 5}, {"%", Mod, 5},
    };

    bool expr(int level) {
        if (level == kLevels)
            return unary();
        if (!expr(level + 1))
            return false;
        while (true) {
            BinOp const* found = nullptr;
            for (auto const& candidate : kBinary)
                if (candidate.level == level && take(candidate.token)) {
                    found = &candidate;
                    break;
                }
            if (!found)
                return true;
            if (!expr(level + 1) || !emit(found->op))
                return false;
        }
    }

    struct DepthGuard {
        size_t& d;
        explicit DepthGuard(size_t& d) : d(d) { d++; }
        ~DepthGuard() { d--; }
    };

    bool unary() {
        DepthGuard guard(depth);
        if (depth > Formula::kMaxDepth)
            return fail("Formula is nested too deeply", pos);
        if (take("-"))
            return unary() && emit(Neg);
        if (take("+"))
            return unary();
        skip();
        if (src.substr(pos, 2) != "!=" && take("!"))
            return unary() && emit(Not);
        return power();
    }

    bool power() {
        if (!primary())
            return false;
        // right associative, and binds tighter than unary minus on the left: -2^2 == -4
        if (take("^"))
            return unary() && emit(PowOp);
        return true;
    }

    bool primary() {
        skip();
        if (pos == src.size())
            return fail("Formula ends unexpectedly", pos);
        size_t start = pos;
        char c = src[pos];
        if (take("(")) {
            if (!expr(0))
                return false;
            return take(")") || fail("Missing ')'", start);
        }
        if (isDigit(c) || c == '.')
            return number();
        if (isAlpha(c))
            return identifier();
        return fail(std::string("Unexpected character '") + c + "'", pos);
    }

    bool number() {
        // Parsed by hand: floating point from_chars is unavailable in some libc++ versions.
        size_t start = pos;
        double value = 0;
        int digits = 0;
        while (pos < src.size() && isDigit(src[pos]))
            value = value * 10 + (src[pos++] - '0'), digits++;
        if (pos < src.size() && src[pos] == '.') {
            pos++;
            double scale = 1;
            double fraction = 0;
            while (pos < src.size() && isDigit(src[pos])) {
                if (scale < 1e15) {
                    fraction = fraction * 10 + (src[pos] - '0');
                    scale *= 10;
                }
                pos++;
                digits++;
            }
            value += fraction / scale;
        }
        if (digits == 0)
            return fail("Expected a number", start);
        if (pos < src.size() && (isAlpha(src[pos]) || src[pos] == '.'))
            return fail("Invalid number, use * to multiply", pos);
        if (!std::isfinite(value))
            return fail("Number is too large", start);
        return emit(PushNum, 0, value);
    }

    bool identifier() {
        size_t start = pos;
        while (pos < src.size() && (isAlpha(src[pos]) || isDigit(src[pos])))
            pos++;
        auto name = src.substr(start, pos - start);
        if (take("("))
            return call(name, start);
        if (equalsIgnoreCase(name, "pi"))
            return emit(PushNum, 0, std::numbers::pi);
        if (equalsIgnoreCase(name, "e"))
            return emit(PushNum, 0, std::numbers::e);
        for (auto const& var : kVariables) {
            if (!equalsIgnoreCase(name, var.name))
                continue;
            if (!(var.stages & stage))
                return fail(std::string("'") + var.name + "' is not available in this formula", start);
            return emit(PushVar, static_cast<uint8_t>(var.id));
        }
        for (auto const& fn : kFunctions)
            if (equalsIgnoreCase(name, fn.name))
                return fail(std::string("Function '") + fn.name + "' needs parentheses", start);
        return fail("Unknown variable '" + std::string(name) + "'", start);
    }

    bool call(std::string_view name, size_t start) {
        for (size_t i = 0; i < std::size(kFunctions); i++) {
            if (!equalsIgnoreCase(name, kFunctions[i].name))
                continue;
            int count = 0;
            if (!take(")")) {
                do {
                    if (!expr(0))
                        return false;
                    count++;
                } while (take(","));
                if (!take(")"))
                    return fail("Missing ')' after function arguments", start);
            }
            if (count != kFunctions[i].args)
                return fail(
                    std::string(kFunctions[i].name) + " needs " + std::to_string(kFunctions[i].args) + " argument(s), got " + std::to_string(count), start
                );
            return emit(Call, static_cast<uint8_t>(i));
        }
        return fail("Unknown function '" + std::string(name) + "'", start);
    }
};

Formula Formula::compile(std::string_view source, FormulaStage stage) {
    Formula formula;
    formula.error_.clear();
    Parser parser(source, stage, formula);
    formula.valid_ = parser.run();
    if (!formula.valid_)
        formula.program_.clear();
    return formula;
}

EvalResult Formula::evaluate(Variables const& vars) const {
    EvalResult result;
    if (!valid_)
        return {0, true};

    // A program of n instructions can never push more than n values.
    std::array<double, kMaxNodes> stack;
    size_t top = 0;
    auto push = [&](double v) {
        if (!std::isfinite(v)) {
            v = 0;
            result.mathError = true;
        }
        stack[top++] = v;
    };
    auto pop = [&] { return stack[--top]; };
    auto domain = [&](bool ok, auto&& fn) {
        if (!ok)
            result.mathError = true;
        return ok ? fn() : 0.0;
    };
    constexpr double deg = std::numbers::pi / 180;

    for (auto const& in : program_) {
        switch (in.op) {
            case PushNum:
                push(in.number);
                continue;
            case PushVar:
                push(vars.values[in.arg]);
                continue;
            case Neg:
                push(-pop());
                continue;
            case Not:
                push(pop() == 0);
                continue;
            case Call: {
                double c = 0, b = 0;
                int args = kFunctions[in.arg].args;
                if (args == 3)
                    c = pop();
                if (args >= 2)
                    b = pop();
                double a = pop();
                switch (in.arg) {
                    case Abs: push(std::abs(a)); break;
                    case Sqrt: push(domain(a >= 0, [&] { return std::sqrt(a); })); break;
                    case Exp: push(std::exp(a)); break;
                    case Ln: push(domain(a > 0, [&] { return std::log(a); })); break;
                    case Log10: push(domain(a > 0, [&] { return std::log10(a); })); break;
                    case Log2: push(domain(a > 0, [&] { return std::log2(a); })); break;
                    case Sin: push(std::sin(a * deg)); break;
                    case Cos: push(std::cos(a * deg)); break;
                    case Tan: push(std::tan(a * deg)); break;
                    case Floor: push(std::floor(a)); break;
                    case Ceil: push(std::ceil(a)); break;
                    case Round: push(std::round(a)); break;
                    case Sign: push(a > 0 ? 1 : a < 0 ? -1 : 0); break;
                    case Saturate: push(std::clamp(a, 0.0, 1.0)); break;
                    case Smooth: {
                        double t = std::clamp(a, 0.0, 1.0);
                        push(t * t * (3 - 2 * t));
                        break;
                    }
                    case Min: push(std::min(a, b)); break;
                    case Max: push(std::max(a, b)); break;
                    case Pow: push(std::pow(a, b)); break;
                    case Step: push(b >= a ? 1 : 0); break;
                    // written out because std::clamp is undefined when low > high
                    case Clamp: push(std::max(b, std::min(a, c))); break;
                    case Lerp: push(a + (b - a) * c); break;
                    case If: push(a != 0 ? b : c); break;
                }
                continue;
            }
            default:
                break;
        }
        double b = pop();
        double a = pop();
        switch (in.op) {
            case Add: push(a + b); break;
            case Sub: push(a - b); break;
            case Mul: push(a * b); break;
            case Div: push(domain(b != 0, [&] { return a / b; })); break;
            case Mod: push(domain(b != 0, [&] { return std::fmod(a, b); })); break;
            case PowOp: push(std::pow(a, b)); break;
            case Lt: push(a < b); break;
            case Le: push(a <= b); break;
            case Gt: push(a > b); break;
            case Ge: push(a >= b); break;
            case Eq: push(std::abs(a - b) < 1e-9); break;
            case Ne: push(std::abs(a - b) >= 1e-9); break;
            case And: push(a != 0 && b != 0); break;
            case Or: push(a != 0 || b != 0); break;
        }
    }
    result.value = top ? stack[0] : 0;
    return result;
}

}  // namespace cscore
