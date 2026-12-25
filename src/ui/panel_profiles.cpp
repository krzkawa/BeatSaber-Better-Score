#include "../game/session.hpp"
#include "HMUI/InputFieldView.hpp"
#include "bsml/shared/BSML-Lite.hpp"
#include "bsml/shared/BSML/Components/Settings/ToggleSetting.hpp"
#include "editor.hpp"
#include "panels.hpp"
#include "widgets.hpp"

using namespace UnityEngine;

namespace cscore::ui::profiles {

static constexpr char const* kNoImport = "(no files)";

static Ref<BSML::ToggleSetting> enabled;
static Ref<BSML::DropdownListSetting> chooser;
static Ref<BSML::DropdownListSetting> imports;
static Ref<HMUI::InputFieldView> nameField;
static Ref<HMUI::CurvedTextMeshPro> status;
static Ref<HMUI::CurvedTextMeshPro> note;
static Ref<HMUI::CurvedTextMeshPro> samples;
static Ref<UI::Button> saveButton, revertButton, renameButton, deleteButton, resetPageButton, resetAllButton, importButton;
static std::string importChoice;
static std::string deleteArmed;
static bool refreshing = false;

void message(std::string const& text, bool bad) {
    if (note)
        note->set_text(text.empty() ? "" : (bad ? "<color=#FF6060><noparse>" : "<color=#80FF80><noparse>") + text + "</noparse></color>");
}

static void refreshLists() {
    refreshing = true;
    std::vector<std::string> names;
    for (auto const& profile : game::store().profiles())
        names.push_back(profile.name);
    setOptions(chooser.ptr(), names, game::store().active().name);

    auto files = game::store().importable();
    if (std::find(files.begin(), files.end(), importChoice) == files.end())
        importChoice = files.empty() ? "" : files.front();
    importButton->set_interactable(!files.empty());
    if (files.empty())
        files.push_back(kNoImport);
    setOptions(imports.ptr(), files, importChoice.empty() ? kNoImport : importChoice);
    refreshing = false;
}

void refresh() {
    if (!status)
        return;
    refreshing = true;
    auto& e = editor();
    enabled->set_Value(game::store().settings.enabled);
    status->set_text(statusText());
    samples->set_text(e.sampleScores() + (e.dirty ? "\n<color=#FFC040>Unsaved changes</color>" : ""));
    saveButton->set_interactable(e.dirty);
    revertButton->set_interactable(e.dirty);
    for (auto* b : {&renameButton, &deleteButton, &resetPageButton, &resetAllButton})
        (*b)->set_interactable(!e.readOnly);
    refreshing = false;
}

void refreshAll() {
    if (!status)
        return;
    refreshLists();
    refresh();
}

/// After anything that changes which profile is active or what it contains.
static void reload() {
    value::close();
    refreshLists();
    settings::redraw();
    refresh();
}

/// Runs a store operation. The current draft is saved first so nothing typed is lost.
template <class F>
static void run(F&& operation, std::string const& success) {
    deleteArmed.clear();
    if (auto error = editor().save(); !error.empty())
        return message(error, true);
    Outcome result = operation();
    if (!result)
        return message(result.error, true);
    editor().load();
    reload();
    message(success);
}

static std::string typedName() {
    StringW text = nameField->get_text();
    return text ? std::string(text) : "";
}

static void create() {
    auto name = typedName();
    run(
        [&]() -> Outcome {
            if (auto problem = checkName(name); !problem.empty())
                return {problem};
            if (auto made = game::store().create(name, Config{}); !made)
                return made;
            return game::store().setActive(name);
        },
        "Created with the normal game's scoring as a starting point"
    );
}

static void duplicate() {
    run(
        [&]() -> Outcome {
            std::string made;
            if (auto result = game::store().duplicate(editor().profile, &made); !result)
                return result;
            return game::store().setActive(made);
        },
        "Copied. You are now editing the copy"
    );
}

static void rename() {
    run([&] { return game::store().rename(editor().profile, typedName()); }, "Renamed");
}

static void removeProfile() {
    auto const name = editor().profile;
    if (deleteArmed != name) {
        deleteArmed = name;
        return message("Press Delete again to delete \"" + name + "\" for good", true);
    }
    deleteArmed.clear();
    // unsaved edits of a profile that is going away do not matter
    editor().dirty = false;
    run([&] { return game::store().remove(name); }, "Deleted \"" + name + "\"");
}

static void exportProfile() {
    std::string path;
    if (auto error = editor().save(); !error.empty())
        return message(error, true);
    auto result = game::store().exportProfile(editor().profile, &path);
    refresh();
    message(result ? "Saved to " + path : result.error, !result);
}

static void importProfile() {
    std::string made;
    std::vector<std::string> warnings;
    run(
        [&]() -> Outcome {
            if (auto result = game::store().importProfile(importChoice, &made, &warnings); !result)
                return result;
            return game::store().setActive(made);
        },
        "Imported"
    );
    if (!warnings.empty())
        message("Imported, but some values were corrected: " + warnings.front(), true);
}

void build(Transform* parent) {
    auto content = page(parent).content;
    heading(content, "Custom Scoring");
    enabled = BSML::Lite::CreateToggle(content->get_transform(), "Use custom scoring", game::store().settings.enabled, [](bool on) {
        if (refreshing || game::store().settings.enabled == on)
            return;
        auto error = setEnabled(on);
        refresh();
        message(error, true);
    });
    status = paragraph(content, "", 3);
    note = paragraph(content, "", 3);

    heading(content, "Profile");
    chooser = dropdown(content, "Active profile", {"Vanilla"}, "Vanilla", [](std::string const& name) {
        if (refreshing)
            return;
        deleteArmed.clear();
        auto error = editor().select(name);
        value::close();
        settings::redraw();
        refresh();
        message(error, true);
        if (!error.empty())
            refreshLists();
    });
    samples = paragraph(content, "", 3);
    auto line = row(content);
    saveButton = button(line, "Save", [] {
        auto error = editor().save();
        refresh();
        message(error.empty() ? "Saved" : error, !error.empty());
    });
    revertButton = button(line, "Undo changes", [] {
        editor().load();
        value::close();
        settings::redraw();
        refresh();
        message("Back to the last saved version");
    });
    line = row(content);
    resetPageButton = button(line, "Reset this page", [] {
        editor().resetSection(settings::section());
        value::close();
        settings::redraw();
        refresh();
        message("This page is back to the normal game's values. Not saved yet");
    });
    resetAllButton = button(line, "Reset everything", [] {
        editor().resetAll();
        value::close();
        settings::redraw();
        refresh();
        message("All pages are back to the normal game's values. Not saved yet");
    });

    heading(content, "Manage profiles");
    nameField = BSML::Lite::CreateStringSetting(content->get_transform(), "Name for New or Rename", "", nullptr);
    line = row(content);
    button(line, "New", create);
    renameButton = button(line, "Rename", rename);
    button(line, "Duplicate", duplicate);
    deleteButton = button(line, "Delete", removeProfile);

    heading(content, "Share");
    button(content, "Export this profile", exportProfile);
    imports = dropdown(content, "File to import", {kNoImport}, kNoImport, [](std::string const& file) {
        if (!refreshing)
            importChoice = file == kNoImport ? "" : file;
    });
    line = row(content);
    importButton = button(line, "Import", importProfile);
    button(line, "Look for files", [] {
        refreshLists();
        message(importChoice.empty() ? "Put files in " + game::store().importDir().string() : "Found files to import");
    });

    refreshLists();
    refresh();
    if (auto const& warnings = game::store().loadWarnings(); !warnings.empty())
        message(warnings.front(), true);
}

}  // namespace cscore::ui::profiles
