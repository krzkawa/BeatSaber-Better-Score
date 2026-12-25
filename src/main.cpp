#include "main.hpp"

#include "bsml/shared/BSML.hpp"
#include "custom-types/shared/register.hpp"
#include "game/hooks.hpp"
#include "game/session.hpp"
#include "scotland2/shared/modloader.h"
#include "ui/menu.hpp"

static modloader::ModInfo modInfo{MOD_ID, VERSION, 0};

extern "C" __attribute__((visibility("default"))) void setup(CModInfo* info) noexcept {
    *info = modInfo.to_c();
    Paper::Logger::RegisterFileContextId(MOD_ID);
    logger.info("CustomScoring {} set up", VERSION);
}

extern "C" __attribute__((visibility("default"))) void late_load() noexcept {
    using namespace cscore;
    custom_types::Register::AutoRegister();
    BSML::Init();

    auto& store = game::store();
    store.load();
    for (auto const& warning : store.loadWarnings())
        logger.warn("{}", warning);

    game::integrationError = game::installHooks();
    if (!game::integrationError.empty())
        logger.critical("Custom scoring is unavailable: {}", game::integrationError);
    game::updateSubmission();
    ui::registerMenus();
    logger.info("Loaded {} profiles, scoring is {}", store.profiles().size(), store.settings.enabled ? "enabled" : "disabled");
}
