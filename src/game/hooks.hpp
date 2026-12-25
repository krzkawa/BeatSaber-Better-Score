#pragma once
#include <string>

namespace cscore::game {
/// Installs every hook, or none. Returns why not, or an empty string.
std::string installHooks();
}  // namespace cscore::game
