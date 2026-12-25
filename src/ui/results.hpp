#pragma once
#include <string>

#include "GlobalNamespace/ResultsViewController.hpp"

namespace cscore::ui::results {
/// Marks the results screen as custom scoring, or removes the mark when profile is empty.
void label(GlobalNamespace::ResultsViewController* view, std::string const& profile);
}  // namespace cscore::ui::results
