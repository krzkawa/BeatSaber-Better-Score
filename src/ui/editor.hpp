#pragma once
// The profile being edited, separate from how it is drawn. The menu and the song-select tab share it.

#include <string>

#include "../engine/config.hpp"
#include "../engine/formula.hpp"

namespace cscore::ui {

class Editor {
   public:
    /// Starts editing the active profile from its saved state.
    void load();
    /// Loads only if another profile became active or nothing is loaded; keeps unsaved changes otherwise.
    void refresh();

    Config draft;
    std::string profile;
    bool dirty = false;
    bool readOnly = true;

    /// Returns an error message or an empty string.
    std::string save();
    /// Saves first if needed, then switches. On failure nothing changes.
    std::string select(std::string const& name);
    void resetSection(Section section);
    void resetAll();
    /// "Perfect cut 115, average cut 93" for the current draft.
    std::string sampleScores() const;

    static FormulaStage stageOf(Field const& field);
};
Editor& editor();

/// Turns the mod on or off and keeps score submission in step. Returns an error message or an empty string.
std::string setEnabled(bool enabled);
/// One line describing what will happen when a map starts.
std::string statusText();

}  // namespace cscore::ui
