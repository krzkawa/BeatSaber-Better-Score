#include "overlay.hpp"

#include "../game/session.hpp"
#include "HMUI/CurvedTextMeshPro.hpp"
#include "TMPro/TextAlignmentOptions.hpp"
#include "UnityEngine/Color.hpp"
#include "UnityEngine/GameObject.hpp"
#include "UnityEngine/Object.hpp"
#include "UnityEngine/RectTransform.hpp"
#include "UnityEngine/Transform.hpp"
#include "UnityEngine/Vector2.hpp"
#include "UnityEngine/Vector3.hpp"
#include "beatsaber-hook/shared/safeptr.hpp"
#include "bsml/shared/BSML-Lite.hpp"
#include "main.hpp"

using namespace UnityEngine;

namespace cscore::ui::overlay {

static safe_ptr<GameObject*, true> canvas;
static safe_ptr<HMUI::CurvedTextMeshPro*, true> title;
static safe_ptr<HMUI::CurvedTextMeshPro*, true> details;
static int shownRevision = -1;

static HMUI::CurvedTextMeshPro* text(float size, Vector2 position, Vector2 area) {
    auto t = BSML::Lite::CreateText(canvas->get_transform(), "", TMPro::FontStyles::Normal, size, position, area);
    t->set_alignment(TMPro::TextAlignmentOptions::Top);
    t->set_richText(true);
    // never in the way of anything
    t->set_raycastTarget(false);
    return t;
}

static void create() {
    hide();
    auto const& s = game::store().settings;
    canvas = BSML::Lite::CreateCanvas();
    auto transform = canvas->get_transform();
    transform->set_position({float(s.overlayX), float(s.overlayY), float(s.overlayZ)});
    transform->set_localScale(Vector3::op_Multiply(transform->get_localScale(), float(s.overlayScale)));
    title = text(6, {0, 0}, {200, 14});
    details = text(5, {0, -24}, {200, 34});
    shownRevision = -1;
}

void hide() {
    if (canvas)
        Object::Destroy(canvas.ptr());
    canvas = nullptr;
    title = nullptr;
    details = nullptr;
}

void show(game::Session const& session) {
    create();
    // <noparse> keeps a profile name from being read as formatting
    title->set_text(fmt::format("<color=#FFC040>CUSTOM SCORING</color>  <noparse>{}</noparse>", session.profile));
    details->get_gameObject()->SetActive(game::store().settings.showOverlay);
    update(session);
}

void showRefusal(std::string const& reason) {
    create();
    title->set_text(fmt::format("<color=#FF6060>CUSTOM SCORING IS OFF: normal scoring</color>\n<size=80%><noparse>{}</noparse></size>", reason));
}

void update(game::Session const& session) {
    auto const& settings = game::store().settings;
    if (!settings.showOverlay || session.revision == shownRevision || !details)
        return;
    shownRevision = session.revision;
    auto const& engine = session.engine;
    std::string out = fmt::format("{}   x{:.3g}   combo {}", engine.total(), engine.multiplier(), engine.combo());
    if (settings.overlayVanilla)
        out += fmt::format("   <color=#A0A0A0>normal game {}</color>", session.vanillaTotal());
    if (session.hasLast) {
        auto const& n = session.last;
        static constexpr char const* names[] = {"Cut", "Miss", "Bad cut", "Bomb", "Wall"};
        out += fmt::format("\n{} {:+} x{:.3g} = {:+}", names[static_cast<int>(n.event)], n.points, n.multiplier, n.added);
        if (settings.overlayVanilla && n.event == Event::GoodCut)
            out += fmt::format("   <color=#A0A0A0>normal {}</color>", n.vanillaPoints);
        if (settings.overlayBreakdown && n.event == Event::GoodCut)
            out += fmt::format(
                "\nswing {:.1f} ({:.1f} + {:.1f})   cut {:.1f} (centre {:.1f}, angle {:.1f}, direction {:.1f})", n.swingPoints, n.prePoints,
                n.postPoints, n.cutPoints, n.centerPoints, n.anglePoints, n.directionPoints
            );
        if (n.mathError)
            out += "\n<color=#FF6060>formula: division by zero or invalid value, counted as 0</color>";
    }
    details->set_text(out);
}

}  // namespace cscore::ui::overlay
