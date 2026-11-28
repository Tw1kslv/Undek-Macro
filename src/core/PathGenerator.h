#pragma once

#include "core/HumanizationProfile.h"
#include "core/RandomizationEngine.h"
#include "core/Vec2.h"

#include <vector>

namespace undek {

struct PathStep {
    Vec2 position;
    double delay_ms = 0.0;
};

class PathGenerator {
public:
    explicit PathGenerator(const HumanizationProfile& profile, RandomizationEngine& rng);

    // c1/c2 are optional and receive the two curve handles, so a preview can draw them.
    // `target_width` overrides the profile's target size for one move, which is
    // how a Click inside a radius turns that radius into an easier target.
    // `fixed_c1` and `fixed_c2` plan the curve through handles chosen by hand,
    // which is what a dragged handle in the editor's preview does. Both or
    // neither: one hand picked handle and one random one is not a curve anyone
    // asked for.
    std::vector<PathStep> generatePath(const Vec2& from, const Vec2& to, Vec2* c1 = nullptr,
                                       Vec2* c2 = nullptr, double target_width = 0.0,
                                       const Vec2* fixed_c1 = nullptr,
                                       const Vec2* fixed_c2 = nullptr);
    void setProfile(const HumanizationProfile& profile);

    static Vec2 evaluateBezier(const Vec2& p0, const Vec2& p1, const Vec2& p2, const Vec2& p3,
                               double t);
    static double smoothstep(double t);
    static double minJerk(double t);
    static double easeInOut(double t);
    static double asymmetric(double t);
    // The progress along the curve at `t`, by the profile named in the settings.
    // An unknown name falls back to minimum jerk rather than a straight line.
    static double velocityAt(const std::string& profile, double t);
    // Distance widens the chance of an overshoot, but it must never pass 1.
    static double overshootChance(double dist, double probability);

private:
    HumanizationProfile profile_;
    RandomizationEngine& rng_;
};

} // namespace undek
