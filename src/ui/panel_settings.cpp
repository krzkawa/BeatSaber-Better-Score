#include <array>
#include <cmath>

#include "../game/session.hpp"
#include "HMUI/TextSegmentedControl.hpp"
#include "UnityEngine/Object.hpp"
#include "bsml/shared/BSML-Lite.hpp"
#include "bsml/shared/BSML/Components/Settings/SliderSetting.hpp"
#include "bsml/shared/BSML/Components/Settings/ToggleSetting.hpp"
#include "editor.hpp"
#include "main.hpp"
#include "panels.hpp"
#include "widgets.hpp"

using namespace UnityEngine;

namespace cscore::ui::settings {

constexpr int kPages = static_cast<int>(Section::Count);

static Ref<Transform> parent;
static std::array<Ref<GameObject>, kPages> pages;
static int shown = 0;
static bool drawing = false;

Section section() {
    return static_cast<Section>(shown);
}

static void edited() {
    editor().dirty = true;
    profiles::refresh();
}

static int decimals(double step) {
    int digits = 0;
    while (digits < 4 && std::abs(step - std::round(step)) > 1e-9) {
        step *= 10;
        digits++;
    }
    return digits;
}

static void storeNumber(Field const& field, double value) {
    // the slider reports its own rounding when it is created; only real moves count
    value = std::clamp(std::round(value / field.step) * field.step, field.min, field.max);
    double const old = field.type == FieldType::Int ? field.asInt(editor().draft) : field.asFloat(editor().draft);
    if (drawing || std::abs(value - old) < field.step / 2)
        return;
    if (field.type == FieldType::Int)
        field.asInt(editor().draft) = static_cast<int>(std::lround(value));
    else
        field.asFloat(editor().draft) = value;
    edited();
}

static void addField(GameObject* content, Field const& field) {
    auto& draft = editor().draft;
    bool const locked = editor().readOnly;
    auto where = content->get_transform();
    switch (field.type) {
        case FieldType::Bool: {
            auto toggle = BSML::Lite::CreateToggle(where, field.label, field.asBool(draft), [&field](bool on) {
                if (drawing || field.asBool(editor().draft) == on)
                    return;
                field.asBool(editor().draft) = on;
                edited();
            });
            toggle->set_interactable(!locked);
            BSML::Lite::AddHoverHint(toggle, field.hint);
            break;
        }
        case FieldType::Int:
        case FieldType::Float: {
            double const value = field.type == FieldType::Int ? field.asInt(draft) : field.asFloat(draft);
            auto slider = BSML::Lite::CreateSliderSetting(
                where, field.label, float(field.step), float(value), float(field.min), float(field.max), 0, true, {0, 0},
                [&field](float v) { storeNumber(field, v); }
            );
            slider->digits = decimals(field.step);
            slider->set_Value(float(value));
            slider->set_interactable(!locked);
            BSML::Lite::AddHoverHint(slider, field.hint);
            break;
        }
        case FieldType::Enum: {
            auto choice = dropdown(content, field.label, field.options, field.options[field.asInt(draft)], [&field](std::string const& picked) {
                auto it = std::find(field.options.begin(), field.options.end(), picked);
                int const index = static_cast<int>(it - field.options.begin());
                if (drawing || it == field.options.end() || field.asInt(editor().draft) == index)
                    return;
                field.asInt(editor().draft) = index;
                edited();
            });
            choice->set_interactable(!locked);
            BSML::Lite::AddHoverHint(choice, field.hint);
            break;
        }
        case FieldType::Text: {
            paragraph(content, field.label + ":  <noparse>" + field.asText(draft) + "</noparse>", 3);
            auto edit = button(content, "Edit " + field.label, [&field] { value::open(field); });
            edit->set_interactable(!locked);
            BSML::Lite::AddHoverHint(edit, field.hint);
            break;
        }
    }
}

/// Lets the player type any number of this page instead of dragging a slider.
static void addExactEntry(GameObject* content, Section section) {
    static std::string chosen;
    std::vector<std::string> names;
    for (auto const& field : fields())
        if (field.section == section && (field.type == FieldType::Float || field.type == FieldType::Int))
            names.push_back(field.group + ": " + field.label);
    if (names.empty() || editor().readOnly)
        return;
    chosen = names.front();
    heading(content, "Type an exact number");
    dropdown(content, "Setting", names, chosen, [](std::string const& picked) { chosen = picked; });
    button(content, "Open keypad", [section] {
        for (auto const& field : fields())
            if (field.section == section && field.group + ": " + field.label == chosen)
                return value::open(field);
    });
}

static void addOverlaySettings(GameObject* content) {
    auto where = content->get_transform();
    auto toggle = [&](char const* label, char const* hint, bool Settings::* member) {
        auto t = BSML::Lite::CreateToggle(where, label, game::store().settings.*member, [member](bool on) {
            if (drawing || game::store().settings.*member == on)
                return;
            game::store().settings.*member = on;
            if (auto result = game::store().saveSettings(); !result)
                profiles::message(result.error, true);
        });
        BSML::Lite::AddHoverHint(t, hint);
    };
    auto slider = [&](char const* label, char const* hint, double Settings::* member, float min, float max) {
        auto s = BSML::Lite::CreateSliderSetting(where, label, 0.1f, float(game::store().settings.*member), min, max, 0, true, {0, 0}, [member](float v) {
            double const value = std::round(v * 10) / 10;
            if (drawing || std::abs(game::store().settings.*member - value) < 0.05)
                return;
            game::store().settings.*member = value;
            if (auto result = game::store().saveSettings(); !result)
                profiles::message(result.error, true);
        });
        BSML::Lite::AddHoverHint(s, hint);
    };
    heading(content, "Live overlay (applies to all profiles)");
    toggle("Show live overlay", "Total, multiplier, combo and the last cut while you play", &Settings::showOverlay);
    toggle("Show point breakdown", "Adds swing and cut accuracy parts of the last cut", &Settings::overlayBreakdown);
    toggle("Compare with normal game", "Shows what the unmodified game would have given", &Settings::overlayVanilla);
    toggle("Custom numbers on cuts", "The number that flies off each note shows your points", &Settings::customCutNumbers);
    slider("Position left / right", "Metres from the centre", &Settings::overlayX, -5, 5);
    slider("Position height", "Metres above the floor", &Settings::overlayY, 0, 6);
    slider("Distance", "Metres in front of you", &Settings::overlayZ, 2, 15);
    slider("Size", "1 is normal", &Settings::overlayScale, 0.3f, 3);
    heading(content, "Troubleshooting");
    toggle("Debug log", "Writes every note to the mod's log and checks our vanilla numbers against the game", &Settings::debugLog);
}

static void draw(int index) {
    drawing = true;
    auto [content, root] = page(parent.ptr(), 12);
    pages[index] = root;
    auto const section = static_cast<Section>(index);
    if (editor().readOnly)
        paragraph(content, "<color=#FFC040>\"" + editor().profile + "\" is a built-in preset. Press Duplicate on the left to make a copy you can change.</color>", 2);
    std::string const* group = nullptr;
    for (auto const& field : fields()) {
        if (field.section != section)
            continue;
        if (!group || *group != field.group) {
            group = &field.group;
            heading(content, field.group);
        }
        addField(content, field);
    }
    if (section == Section::Advanced)
        addOverlaySettings(content);
    addExactEntry(content, section);
    drawing = false;
}

static void show(int index) {
    shown = index;
    if (!pages[index])
        draw(index);
    for (int i = 0; i < kPages; i++)
        if (pages[i])
            pages[i]->SetActive(i == index);
}

void redraw() {
    if (!parent)
        return;
    for (auto& page : pages) {
        if (page) {
            page->SetActive(false);
            Object::Destroy(page.ptr());
        }
        page = nullptr;
    }
    show(shown);
}

void build(Transform* where) {
    parent = where;
    static std::vector<std::string_view> const names = [] {
        std::vector<std::string_view> out;
        for (int i = 0; i < kPages; i++)
            out.push_back(sectionName(static_cast<Section>(i)));
        return out;
    }();
    shown = 0;
    BSML::Lite::CreateTextSegmentedControl(where, {0, 36}, {130, 7}, std::span<std::string_view const>(names), [](int index) { show(index); });
    redraw();
}

}  // namespace cscore::ui::settings
