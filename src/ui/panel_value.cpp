#include <algorithm>
#include <charconv>
#include <cmath>

#include "../engine/formula.hpp"
#include "../engine/formula_edit.hpp"
#include "UnityEngine/Transform.hpp"
#include "UnityEngine/UI/VerticalLayoutGroup.hpp"
#include "bsml/shared/BSML-Lite.hpp"
#include "editor.hpp"
#include "panels.hpp"
#include "widgets.hpp"

using namespace UnityEngine;

namespace cscore::ui::value {

static Ref<GameObject> idle, active, formulaTools;
static Ref<HMUI::CurvedTextMeshPro> title, line, verdict, help;
static Ref<BSML::DropdownListSetting> variableChoice;
static Ref<UI::Button> applyButton;
static Field const* target = nullptr;
static FormulaEdit text;
static std::string variable, function;

static std::optional<double> number() {
    auto const& s = text.text();
    double value = 0;
    // std::from_chars for double is missing in some NDK libraries, strtod is always there
    char* end = nullptr;
    value = std::strtod(s.c_str(), &end);
    if (s.empty() || end != s.c_str() + s.size() || !std::isfinite(value))
        return std::nullopt;
    return value;
}

/// Empty when the text can be applied.
static std::string problem() {
    if (target->type == FieldType::Text)
        return Formula::compile(text.text(), Editor::stageOf(*target)).error();
    auto value = number();
    if (!value)
        return "Type a number";
    if (*value < target->min || *value > target->max)
        return fmt::format("Must be between {:g} and {:g}", target->min, target->max);
    return "";
}

static void refresh() {
    line->set_text("<noparse>" + text.display() + "</noparse>");
    auto error = problem();
    bool const ok = target->type == FieldType::Text ? Formula::compile(text.text(), Editor::stageOf(*target)).valid() : error.empty();
    verdict->set_text(ok ? "<color=#80FF80>Valid</color>" : "<color=#FF6060><noparse>" + error + "</noparse></color>");
    applyButton->set_interactable(ok);
}

static void type(std::string_view token) {
    if (!text.insert(token))
        profiles::message("The formula is at its maximum length", true);
    refresh();
}

static void describe() {
    std::string out;
    for (auto const& v : variables())
        if (variable == v.name)
            out += fmt::format("<b>{}</b>  {}\n", v.name, v.description);
    for (auto const& f : functions())
        if (function == f.name)
            out += fmt::format("<b>{}</b>  {}", f.name, f.description);
    help->set_text(out);
}

static std::vector<std::string> variablesFor(FormulaStage stage) {
    std::vector<std::string> names;
    for (auto const& v : variables())
        if (v.stages & static_cast<uint8_t>(stage))
            names.emplace_back(v.name);
    return names;
}

void close() {
    target = nullptr;
    if (active) {
        active->SetActive(false);
        idle->SetActive(true);
    }
}

void open(Field const& field) {
    if (editor().readOnly)
        return;
    target = &field;
    bool const formula = field.type == FieldType::Text;
    title->set_text(field.label);
    if (formula) {
        text.set(field.asText(editor().draft));
        auto names = variablesFor(Editor::stageOf(field));
        variable = names.front();
        setOptions(variableChoice.ptr(), names, variable);
        describe();
    } else {
        double const value = field.type == FieldType::Int ? field.asInt(editor().draft) : field.asFloat(editor().draft);
        text.set(fmt::format("{:g}", value));
    }
    formulaTools->SetActive(formula);
    idle->SetActive(false);
    active->SetActive(true);
    refresh();
}

static void apply() {
    auto& draft = editor().draft;
    if (target->type == FieldType::Text)
        target->asText(draft) = text.text();
    else if (target->type == FieldType::Int)
        target->asInt(draft) = static_cast<int>(std::lround(*number()));
    else
        target->asFloat(draft) = *number();
    editor().dirty = true;
    close();
    settings::redraw();
    profiles::refresh();
}

void build(Transform* parent) {
    auto resting = page(parent);
    idle = resting.root;
    heading(resting.content, "How it works");
    paragraph(
        resting.content,
        "1. Choose a profile on the left. The built-in ones cannot be changed; Duplicate makes your own copy.\n"
        "2. Change anything in the middle. The sample scores on the left follow along.\n"
        "3. Save, switch on \"Use custom scoring\" and play in Solo or Party.\n\n"
        "While custom scoring is on, scores are never saved or sent to leaderboards, and maps show a CUSTOM SCORING mark. "
        "Campaign and multiplayer always keep the normal rules.\n\n"
        "This panel becomes a keypad when you edit a formula or type an exact number.",
        18
    );

    auto editing = page(parent);
    active = editing.root;
    auto content = editing.content;
    title = heading(content, "");
    line = paragraph(content, "", 4, 4);
    verdict = paragraph(content, "", 2);

    auto keys = [&](std::initializer_list<char const*> tokens) {
        auto keyRow = row(content);
        for (auto token : tokens)
            button(keyRow, token, [token] { type(token); }, 12);
    };
    keys({"7", "8", "9", "-", "."});
    keys({"4", "5", "6"});
    keys({"1", "2", "3", "0"});
    auto moves = row(content);
    button(moves, "<<", [] { text.left(); refresh(); }, 14);
    button(moves, ">>", [] { text.right(); refresh(); }, 14);
    button(moves, "Delete", [] { text.backspace(); refresh(); }, 20);
    button(moves, "Clear", [] { text.set(""); refresh(); }, 20);
    auto finish = row(content);
    applyButton = button(finish, "Apply", apply);
    button(finish, "Cancel", close);

    auto group = BSML::Lite::CreateVerticalLayoutGroup(content->get_transform());
    group->set_childControlHeight(true);
    group->set_childForceExpandHeight(false);
    auto tools = group->get_gameObject();
    formulaTools = tools;
    content = tools;
    keys({"+", "*", "/", "^", "%"});
    keys({"(", ")", ","});
    keys({"<", "<=", ">", ">=", "=="});
    keys({"&&", "||", "!", "!="});
    variable = variables().front().name;
    function = functions().front().name;
    auto choice = dropdown(content, "Variable", {variable}, variable, [](std::string const& name) {
        variable = name;
        describe();
    });
    variableChoice = choice;
    button(content, "Insert variable", [] { type(variable); });
    std::vector<std::string> names;
    for (auto const& f : functions())
        names.emplace_back(f.name);
    dropdown(content, "Function", names, function, [](std::string const& name) {
        function = name;
        describe();
    });
    button(content, "Insert function", [] { type(function + "("); });
    help = paragraph(content, "", 6);
    close();
}

}  // namespace cscore::ui::value
