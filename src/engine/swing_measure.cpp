#include "swing_measure.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace cscore {

double angleBetween(Vec3 a, Vec3 b) {
    double lengths = std::sqrt((a.x * a.x + a.y * a.y + a.z * a.z) * (b.x * b.x + b.y * b.y + b.z * b.z));
    if (!(lengths > 1e-12) || !std::isfinite(lengths))
        return 0;
    return std::acos(std::clamp((a.x * b.x + a.y * b.y + a.z * b.z) / lengths, -1.0, 1.0)) * 180 / std::numbers::pi;
}

bool SwingMeter::add(BladeSample const& sample) {
    double turned = angleBetween(sample.normal, normal_);
    // written so that a NaN time also ends the swing
    if (!(std::abs(sample.time - cutTime_) <= kSwingWindow) || turned > 90)
        return false;
    if (std::isfinite(sample.angle) && sample.angle > 0)
        total_ = std::min(720.0, total_ + sample.angle * (1 - std::clamp((turned - 75) / 15, 0.0, 1.0)));
    return true;
}

double swingAngle(double gameRating, double fullAngle, double measured, bool gameRates) {
    if (!gameRates)
        return measured;
    if (gameRating < 1)
        return std::max(0.0, gameRating) * fullAngle;
    return std::max(fullAngle, measured);
}

}  // namespace cscore
