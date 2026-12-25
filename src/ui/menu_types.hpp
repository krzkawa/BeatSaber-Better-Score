#pragma once
#include "HMUI/FlowCoordinator.hpp"
#include "HMUI/ViewController.hpp"
#include "custom-types/shared/macros.hpp"

/// One of the three panels. `kind` picks what it shows: 0 settings, 1 profiles, 2 value editor.
DECLARE_CLASS_CODEGEN(CustomScoring, PanelViewController, HMUI::ViewController) {
    DECLARE_DEFAULT_CTOR();
    DECLARE_INSTANCE_FIELD_DEFAULT(int, kind, 0);
    DECLARE_OVERRIDE_METHOD_MATCH(
        void, DidActivate, &HMUI::ViewController::DidActivate, bool firstActivation, bool addedToHierarchy, bool screenSystemEnabling
    );
};

DECLARE_CLASS_CODEGEN(CustomScoring, MenuFlowCoordinator, HMUI::FlowCoordinator) {
    DECLARE_DEFAULT_CTOR();
    DECLARE_OVERRIDE_METHOD_MATCH(
        void, DidActivate, &HMUI::FlowCoordinator::DidActivate, bool firstActivation, bool addedToHierarchy, bool screenSystemEnabling
    );
    DECLARE_OVERRIDE_METHOD_MATCH(void, BackButtonWasPressed, &HMUI::FlowCoordinator::BackButtonWasPressed, HMUI::ViewController* topViewController);
};
