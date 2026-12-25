#include "menu.hpp"

#include "../game/session.hpp"
#include "UnityEngine/Transform.hpp"
#include "bsml/shared/BSML-Lite.hpp"
#include "bsml/shared/BSML.hpp"
#include "bsml/shared/BSML/Components/Settings/ToggleSetting.hpp"
#include "bsml/shared/Helpers/creation.hpp"
#include "editor.hpp"
#include "main.hpp"
#include "menu_types.hpp"
#include "panels.hpp"
#include "widgets.hpp"

DEFINE_TYPE(CustomScoring, PanelViewController);
DEFINE_TYPE(CustomScoring, MenuFlowCoordinator);

using namespace cscore;
using namespace cscore::ui;

void CustomScoring::PanelViewController::DidActivate(bool firstActivation, bool, bool) {
    if (!firstActivation)
        return;
    auto parent = get_transform();
    if (kind == 0)
        settings::build(parent);
    else if (kind == 1)
        profiles::build(parent);
    else
        value::build(parent);
}

void CustomScoring::MenuFlowCoordinator::DidActivate(bool firstActivation, bool, bool) {
    editor().refresh();
    if (!firstActivation) {
        // the active profile or a switch may have been changed beside the song list
        settings::redraw();
        profiles::refreshAll();
        return;
    }
    showBackButton = true;
    SetTitle("Custom Scoring", HMUI::ViewController::AnimationType::In);
    auto panel = [](int kind) {
        auto view = BSML::Helpers::CreateViewController<PanelViewController*>();
        view->kind = kind;
        return view;
    };
    ProvideInitialViewControllers(panel(0), panel(1), panel(2), nullptr, nullptr);
}

void CustomScoring::MenuFlowCoordinator::BackButtonWasPressed(HMUI::ViewController*) {
    if (auto error = editor().save(); !error.empty()) {
        // stay here: leaving would play with something other than what is on screen
        profiles::message("Fix this or press Undo changes before leaving: " + error, true);
        return;
    }
    _parentFlowCoordinator->DismissFlowCoordinator(this, HMUI::ViewController::AnimationDirection::Horizontal, nullptr, false);
}

namespace {

Ref<BSML::ToggleSetting> tabEnabled, tabOverlay;
Ref<BSML::DropdownListSetting> tabProfile;
Ref<HMUI::CurvedTextMeshPro> tabStatus;
bool tabRefreshing = false;

void refreshTab(std::string const& error = "") {
    tabRefreshing = true;
    auto& store = game::store();
    std::vector<std::string> names;
    for (auto const& profile : store.profiles())
        names.push_back(profile.name);
    setOptions(tabProfile.ptr(), names, store.active().name);
    tabEnabled->set_Value(store.settings.enabled);
    tabOverlay->set_Value(store.settings.showOverlay);
    tabStatus->set_text(error.empty() ? statusText() : "<color=#FF6060><noparse>" + error + "</noparse></color>");
    tabRefreshing = false;
}

void showTab(UnityEngine::GameObject* parent, bool firstActivation) {
    if (firstActivation || !tabStatus) {
        auto content = page(parent->get_transform()).content;
        auto where = content->get_transform();
        tabEnabled = BSML::Lite::CreateToggle(where, "Use custom scoring", false, [](bool on) {
            if (!tabRefreshing && game::store().settings.enabled != on)
                refreshTab(setEnabled(on));
        });
        tabProfile = dropdown(content, "Profile", {"Vanilla"}, "Vanilla", [](std::string const& name) {
            if (tabRefreshing)
                return;
            editor().refresh();
            auto error = editor().select(name);
            // the dropdown is still closing, so only touch the text unless the switch failed
            if (error.empty())
                tabStatus->set_text(statusText());
            else
                refreshTab(error);
        });
        tabOverlay = BSML::Lite::CreateToggle(where, "Show live overlay", false, [](bool on) {
            if (tabRefreshing || game::store().settings.showOverlay == on)
                return;
            game::store().settings.showOverlay = on;
            refreshTab(game::store().saveSettings().error);
        });
        tabStatus = paragraph(content, "", 4);
        paragraph(content, "All settings are under Custom Scoring in the main menu.", 1);
    }
    refreshTab();
}

}  // namespace

void cscore::ui::registerMenus() {
    editor().load();
    BSML::Register::RegisterMainMenu<CustomScoring::MenuFlowCoordinator*>("Custom Scoring", "Design your own scoring system");
    // "Custom" is what BSML calls every other screen, party mode included
    BSML::Register::RegisterGameplaySetupTab("Custom Scoring", showTab, static_cast<BSML::MenuType>(int(BSML::MenuType::Solo) | int(BSML::MenuType::Custom)));
}
