#pragma once
// Measures how far the blade really turned before and after a cut.
// The game stops counting at 100 and 60 degrees; this keeps going, using the same rules
// (0.4 s window, segments whose plane is turned away from the cut fade out between 75 and 90 degrees).

namespace cscore {

struct Vec3 {
    double x = 0, y = 0, z = 0;
};
/// Angle between two directions in degrees, 0-180. Zero-length input gives 0.
double angleBetween(Vec3 a, Vec3 b);

struct BladeSample {
    double time = 0;
    double angle = 0;  // degrees turned since the previous sample
    Vec3 normal;       // plane the blade swept in
};

constexpr double kSwingWindow = 0.4;

/// Adds up blade movement walking away from the cut: newest first for the pre-swing, oldest first for the post-swing.
/// add() returns false once further samples no longer count.
class SwingMeter {
   public:
    SwingMeter(double cutTime, Vec3 cutNormal) : cutTime_(cutTime), normal_(cutNormal) {}
    bool add(BladeSample const& sample);
    double degrees() const { return total_; }

   private:
    double cutTime_;
    Vec3 normal_;
    double total_ = 0;
};

/// The game's rating is exact below its maximum; above it, only the measurement knows.
double swingAngle(double gameRating, double fullAngle, double measured, bool gameRates);

}  // namespace cscore
