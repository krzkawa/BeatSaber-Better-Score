#pragma once
// Small helpers around BSML so the panels read as a list of what is on them.

#include <functional>
#include <span>
#include <string>
#include <vector>

#include "HMUI/CurvedTextMeshPro.hpp"
#include "UnityEngine/GameObject.hpp"
#include "UnityEngine/UI/Button.hpp"
#include "beatsaber-hook/shared/safeptr.hpp"
#include "bsml/shared/BSML/Components/Settings/DropdownListSetting.hpp"

namespace cscore::ui {

template <class T>
using Ref = safe_ptr<T*, true>;

struct Page {
    UnityEngine::GameObject* content = nullptr;  // put rows in here
    UnityEngine::GameObject* root = nullptr;     // show, hide or destroy this
};
/// A scrolling column. `top` leaves room above it.
Page page(UnityEngine::Transform* parent, float top = 0);

HMUI::CurvedTextMeshPro* heading(UnityEngine::GameObject* parent, std::string const& text);
/// Text that wraps over up to `lines` lines.
HMUI::CurvedTextMeshPro* paragraph(UnityEngine::GameObject* parent, std::string const& text, int lines, float size = 3.4f);
UnityEngine::GameObject* row(UnityEngine::GameObject* parent);
UnityEngine::UI::Button* button(UnityEngine::GameObject* parent, std::string const& text, std::function<void()> press, float width = 0);
BSML::DropdownListSetting* dropdown(
    UnityEngine::GameObject* parent,
    std::string const& label,
    std::vector<std::string> const& options,
    std::string const& current,
    std::function<void(std::string)> choose
);
void setOptions(BSML::DropdownListSetting* dropdown, std::vector<std::string> const& options, std::string const& current);

}  // namespace cscore::ui
