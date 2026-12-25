#include "results.hpp"

#include "HMUI/CurvedTextMeshPro.hpp"
#include "TMPro/TextAlignmentOptions.hpp"
#include "UnityEngine/GameObject.hpp"
#include "UnityEngine/Transform.hpp"
#include "beatsaber-hook/shared/safeptr.hpp"
#include "bsml/shared/BSML-Lite.hpp"

namespace cscore::ui::results {

static safe_ptr<HMUI::CurvedTextMeshPro*, true> mark;

void label(GlobalNamespace::ResultsViewController* view, std::string const& profile) {
    if (profile.empty()) {
        if (mark)
            mark->get_gameObject()->SetActive(false);
        return;
    }
    if (!mark) {
        mark = BSML::Lite::CreateText(view->get_transform(), "", TMPro::FontStyles::Normal, 4, {0, -36}, {120, 10});
        mark->set_alignment(TMPro::TextAlignmentOptions::Center);
    }
    mark->set_text(fmt::format("<color=#FFC040>CUSTOM SCORING</color>  <noparse>{}</noparse>\n<size=75%>Not saved, not submitted</size>", profile));
    mark->get_gameObject()->SetActive(true);
    if (view->_newHighScoreText)
        view->_newHighScoreText->SetActive(false);
}

}  // namespace cscore::ui::results
