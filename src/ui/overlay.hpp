#pragma once
// The "custom scoring" mark during a map, with an optional live breakdown under it.

#include <string>

namespace cscore::game {
class Session;
}

namespace cscore::ui::overlay {
void show(game::Session const& session);
/// Custom scoring is switched on but cannot run here: say so instead of quietly using normal scoring.
void showRefusal(std::string const& reason);
void update(game::Session const& session);
void hide();
}  // namespace cscore::ui::overlay
