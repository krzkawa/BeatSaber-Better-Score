#pragma once
// The three panels of the main menu screen.

#include <string>

#include "../engine/config.hpp"
#include "UnityEngine/Transform.hpp"

namespace cscore::ui {

namespace settings {
void build(UnityEngine::Transform* parent);
/// Throws the drawn pages away and draws the current one again from the draft.
void redraw();
Section section();
}  // namespace settings

namespace profiles {
void build(UnityEngine::Transform* parent);
/// Updates texts and buttons after an edit.
void refresh();
/// Also reads the list of profiles and import files again.
void refreshAll();
/// Shows a one-off message; `bad` colours it as a problem.
void message(std::string const& text, bool bad = false);
}  // namespace profiles

namespace value {
void build(UnityEngine::Transform* parent);
/// Opens a formula or a number for typing with the keypad.
void open(Field const& field);
void close();
}  // namespace value

}  // namespace cscore::ui
