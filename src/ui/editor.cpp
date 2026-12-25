#include "editor.hpp"

#include <fmt/format.h>

#include "../engine/scoring.hpp"
#include "../game/session.hpp"

namespace cscore::ui {

Editor& editor() {
    static Editor instance;
    return instance;
}

void Editor::load() {
    auto const& active = game::store().active();
    profile = active.name;
    draft = active.config;
    readOnly = active.builtin;
    dirty = false;
}

void Editor::refresh() {
    if (profile != game::store().active().name || !dirty)
        load();
}

std::string Editor::save() {
    if (!dirty)
        return "";
    auto result = game::store().save(profile, draft);
    if (result)
        dirty = false;
    return result.error;
}

std::string Editor::select(std::string const& name) {
    if (name == profile)
        return "";
    if (auto error = save(); !error.empty())
        return "Not switched, \"" + profile + "\" has a problem: " + error;
    auto result = game::store().setActive(name);
    load();
    return result.error;
}

void Editor::resetSection(Section section) {
    Config defaults;
    for (auto const& field : fields()) {
        if (field.section != section)
            continue;
        switch (field.type) {
            case FieldType::Bool:
                field.asBool(draft) = field.asBool(defaults);
                break;
            case FieldType::Int:
            case FieldType::Enum:
                field.asInt(draft) = field.asInt(defaults);
                break;
            case FieldType::Float:
                field.asFloat(draft) = field.asFloat(defaults);
                break;
            case FieldType::Text:
                field.asText(draft) = field.asText(defaults);
                break;
        }
    }
    dirty = true;
}

void Editor::resetAll() {
    draft = Config{};
    dirty = true;
}

std::string Editor::sampleScores() const {
    Engine engine(draft);
    if (!engine.usable())
        return engine.problems().front();
    auto points = [&](float quality) {
        CutInput cut;
        cut.preRating = cut.postRating = quality;
        cut.preAngle = quality * 100.0;
        cut.postAngle = quality * 60.0;
        cut.centerDistance = 0.3f * (1 - quality);
        cut.planeAngle = 45 * (1 - quality);
        cut.directionDeviation = 60 * (1 - quality);
        cut.direction = Direction::Down;
        Slot slot;
        return engine.preview({}, cut, slot).points;
    };
    return fmt::format("Perfect cut {}   good cut {}   half cut {}   poor cut {}", points(1), points(0.8f), points(0.5f), points(0.2f));
}

FormulaStage Editor::stageOf(Field const& field) {
    if (field.key == "multiplierFormula")
        return FormulaStage::Multiplier;
    if (field.key == "swingFormula")
        return FormulaStage::Swing;
    if (field.key == "cutFormula")
        return FormulaStage::Cut;
    return FormulaStage::Note;
}

std::string setEnabled(bool enabled) {
    auto& store = game::store();
    store.settings.enabled = enabled;
    game::updateSubmission();
    return store.saveSettings().error;
}

std::string statusText() {
    auto const& store = game::store();
    if (auto problem = game::readiness(); !problem.empty())
        return "<color=#FF6060>Cannot run: " + problem + "</color>";
    if (!store.settings.enabled)
        return "Off. The game scores normally.";
    return "<color=#FFC040>On.</color> Solo and party maps use \"" + store.active().name + "\". Scores are not saved or submitted.";
}

}  // namespace cscore::ui
