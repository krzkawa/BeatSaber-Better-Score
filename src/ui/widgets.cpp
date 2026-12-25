#include "widgets.hpp"

#include "HMUI/SimpleTextDropdown.hpp"
#include "TMPro/TextAlignmentOptions.hpp"
#include "UnityEngine/RectOffset.hpp"
#include "UnityEngine/RectTransform.hpp"
#include "UnityEngine/TextAnchor.hpp"
#include "UnityEngine/Transform.hpp"
#include "UnityEngine/UI/HorizontalLayoutGroup.hpp"
#include "UnityEngine/UI/LayoutElement.hpp"
#include "UnityEngine/UI/VerticalLayoutGroup.hpp"
#include "UnityEngine/Vector2.hpp"
#include "bsml/shared/BSML-Lite.hpp"
#include "bsml/shared/BSML/Components/ExternalComponents.hpp"

using namespace UnityEngine;

namespace cscore::ui {

static void size(GameObject* object, float width, float height) {
    // both, because not every layout group resizes its children
    auto rect = object->GetComponent<RectTransform*>();
    auto const old = rect->get_sizeDelta();
    rect->set_sizeDelta({width > 0 ? width : old.x, height > 0 ? height : old.y});
    auto layout = object->GetComponent<UI::LayoutElement*>();
    if (!layout)
        layout = object->AddComponent<UI::LayoutElement*>();
    if (width > 0)
        layout->set_preferredWidth(width);
    if (height > 0)
        layout->set_preferredHeight(height);
}

Page page(Transform* parent, float top) {
    auto content = BSML::Lite::CreateScrollableSettingsContainer(parent);
    auto scroll = content->GetComponent<BSML::ExternalComponents*>()->Get<RectTransform*>();
    scroll->set_anchoredPosition({2, -top / 2});
    scroll->set_sizeDelta({0, -top});
    if (auto rows = content->GetComponent<UI::VerticalLayoutGroup*>()) {
        rows->set_childControlHeight(true);
        rows->set_childControlWidth(true);
    }
    return {content, scroll->get_gameObject()};
}

HMUI::CurvedTextMeshPro* heading(GameObject* parent, std::string const& text) {
    auto t = BSML::Lite::CreateText(parent->get_transform(), text, TMPro::FontStyles::Bold, 4.5f);
    t->set_alignment(TMPro::TextAlignmentOptions::BottomLeft);
    size(t->get_gameObject(), 88, 8);
    return t;
}

HMUI::CurvedTextMeshPro* paragraph(GameObject* parent, std::string const& text, int lines, float fontSize) {
    auto t = BSML::Lite::CreateText(parent->get_transform(), text, TMPro::FontStyles::Normal, fontSize);
    t->set_alignment(TMPro::TextAlignmentOptions::TopLeft);
    t->set_enableWordWrapping(true);
    size(t->get_gameObject(), 88, static_cast<float>(lines) * fontSize * 1.25f);
    return t;
}

GameObject* row(GameObject* parent) {
    auto group = BSML::Lite::CreateHorizontalLayoutGroup(parent->get_transform());
    group->set_spacing(1);
    group->set_childAlignment(TextAnchor::MiddleCenter);
    group->set_childForceExpandWidth(false);
    group->set_childControlWidth(true);
    size(group->get_gameObject(), 88, 8);
    return group->get_gameObject();
}

UI::Button* button(GameObject* parent, std::string const& text, std::function<void()> press, float width) {
    auto b = BSML::Lite::CreateUIButton(parent->get_transform(), text, std::move(press));
    BSML::Lite::ToggleButtonWordWrapping(b, false);
    if (width > 0)
        size(b->get_gameObject(), width, 7);
    return b;
}

BSML::DropdownListSetting* dropdown(
    GameObject* parent,
    std::string const& label,
    std::vector<std::string> const& options,
    std::string const& current,
    std::function<void(std::string)> choose
) {
    std::vector<std::string_view> views(options.begin(), options.end());
    return BSML::Lite::CreateDropdown(
        parent->get_transform(), label, current, std::span<std::string_view const>(views),
        [choose = std::move(choose)](StringW value) { choose(value ? std::string(value) : ""); }
    );
}

void setOptions(BSML::DropdownListSetting* dropdown, std::vector<std::string> const& options, std::string const& current) {
    auto list = ListW<System::Object*>::New();
    for (auto const& option : options)
        list->Add(static_cast<System::Object*>(StringW(option).convert()));
    dropdown->values = list;
    dropdown->UpdateChoices();
    dropdown->set_Value(static_cast<System::Object*>(StringW(current).convert()));
}

}  // namespace cscore::ui
