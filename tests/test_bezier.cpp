#include "core/HumanizationProfile.h"
#include "core/PathGenerator.h"
#include "core/RandomizationEngine.h"

#include <cmath>
#include <iostream>

namespace {

bool near(double a, double b, double eps = 2.0) {
    return std::fabs(a - b) <= eps;
}

} // namespace

int main() {
    undek::HumanizationProfile profile = undek::HumanizationProfile::defaults();
    undek::RandomizationEngine rng(profile);
    undek::PathGenerator paths(profile, rng);

    const undek::Vec2 from{0, 0};
    const undek::Vec2 to{300, 200};
    const auto steps = paths.generatePath(from, to);

    if (steps.size() < 2) {
        std::cerr << "FAIL: path too short\n";
        return 1;
    }

    const auto& last = steps.back().position;
    if (!near(last.x, to.x, 15.0) || !near(last.y, to.y, 15.0)) {
        std::cerr << "FAIL: path endpoint (" << last.x << "," << last.y << ") far from target\n";
        return 1;
    }

    const double s0 = undek::PathGenerator::smoothstep(0.0);
    const double s1 = undek::PathGenerator::smoothstep(1.0);
    if (!near(s0, 0.0, 0.001) || !near(s1, 1.0, 0.001)) {
        std::cerr << "FAIL: smoothstep endpoints\n";
        return 1;
    }

    const undek::Vec2 mid =
        undek::PathGenerator::evaluateBezier({0, 0}, {50, 100}, {150, 50}, {300, 200}, 0.5);
    if (mid.x <= 0 || mid.y <= 0) {
        std::cerr << "FAIL: bezier midpoint degenerate\n";
        return 1;
    }

    // The preview needs the curve handles; a straight move should still report two
    undek::Vec2 c1{}, c2{};
    const auto guided = paths.generatePath(from, to, &c1, &c2);
    if (guided.empty() || !std::isfinite(c1.x) || !std::isfinite(c1.y) || !std::isfinite(c2.x) ||
        !std::isfinite(c2.y) || (c1.x == c2.x && c1.y == c2.y)) {
        std::cerr << "FAIL: control points not reported\n";
        return 1;
    }

    // A handle pulled in the preview is the handle the path is planned through,
    // or the plot would draw a curve the run never takes.
    const undek::Vec2 pulled1{40, 260};
    const undek::Vec2 pulled2{210, 30};
    undek::Vec2 back1{}, back2{};
    const auto manual = paths.generatePath(from, to, &back1, &back2, 0.0, &pulled1, &pulled2);
    if (manual.empty() || !near(back1.x, pulled1.x, 1e-9) || !near(back1.y, pulled1.y, 1e-9) ||
        !near(back2.x, pulled2.x, 1e-9) || !near(back2.y, pulled2.y, 1e-9)) {
        std::cerr << "FAIL: dragged handles not honoured\n";
        return 1;
    }

    using undek::PathGenerator;
    if (!near(PathGenerator::minJerk(0.0), 0.0, 1e-9) ||
        !near(PathGenerator::minJerk(1.0), 1.0, 1e-9) ||
        !near(PathGenerator::minJerk(0.5), 0.5, 1e-9)) {
        std::cerr << "FAIL: minJerk endpoints\n";
        return 1;
    }
    double prev_mj = 0.0;
    for (int i = 1; i <= 100; ++i) {
        const double v = PathGenerator::minJerk(i / 100.0);
        if (v < prev_mj) {
            std::cerr << "FAIL: minJerk not monotone\n";
            return 1;
        }
        prev_mj = v;
    }

    const double distances[] = {3.0, 25.0, 120.0, 600.0, 1800.0};
    for (double d : distances) {
        for (int trial = 0; trial < 200; ++trial) {
            const undek::Vec2 a{100, 100};
            const undek::Vec2 b{100 + d * 0.8, 100 + d * 0.6};
            const auto path = paths.generatePath(a, b);
            if (path.empty()) {
                std::cerr << "FAIL: empty path\n";
                return 1;
            }
            const auto& e = path.back().position;
            if (std::fabs(e.x - b.x) > 1e-6 || std::fabs(e.y - b.y) > 1e-6) {
                std::cerr << "FAIL: path must end exactly on target (d=" << d << ")\n";
                return 1;
            }
            double total = 0.0;
            for (const auto& s : path) {
                if (!std::isfinite(s.position.x) || !std::isfinite(s.position.y) ||
                    s.delay_ms < 0.0) {
                    std::cerr << "FAIL: bad step\n";
                    return 1;
                }
                const undek::Vec2 chord = b - a;
                const undek::Vec2 rel = s.position - a;
                const double perp = std::fabs(rel.x * chord.y - rel.y * chord.x) / chord.length();
                if (perp > d * 0.6 + 10.0) {
                    std::cerr << "FAIL: path strays too far\n";
                    return 1;
                }
                total += s.delay_ms;
            }
            if (d >= 25.0 && (total < 50.0 || total > 3000.0)) {
                std::cerr << "FAIL: duration " << total << " ms out of range for d=" << d << "\n";
                return 1;
            }
        }
    }

    // The speed curve is a separate choice from the trajectory now, and each one
    // has to be a real progress function: 0 at the start, 1 at the end, never
    // going backwards.
    {
        using undek::PathGenerator;
        const char* names[] = {"jerk", "ease", "asymmetric"};
        for (const char* name : names) {
            if (std::fabs(PathGenerator::velocityAt(name, 0.0)) > 1e-9 ||
                std::fabs(PathGenerator::velocityAt(name, 1.0) - 1.0) > 1e-9) {
                std::cerr << "FAIL: " << name << " doesn't run from 0 to 1\n";
                return 1;
            }
            double previous = -1.0;
            for (int i = 0; i <= 100; ++i) {
                const double v = PathGenerator::velocityAt(name, i / 100.0);
                if (v < previous) {
                    std::cerr << "FAIL: " << name << " isn't monotone\n";
                    return 1;
                }
                previous = v;
            }
            if (std::fabs(PathGenerator::velocityAt("nonsense", 0.4) -
                          PathGenerator::minJerk(0.4)) > 1e-9) {
                std::cerr << "FAIL: an unknown curve should fall back to minimum jerk\n";
                return 1;
            }
        }
        // The three are actually different shapes, not the same one under three
        // names.
        const double at_quarter = PathGenerator::velocityAt("jerk", 0.25);
        if (std::fabs(PathGenerator::velocityAt("ease", 0.25) - at_quarter) < 1e-3 ||
            std::fabs(PathGenerator::velocityAt("asymmetric", 0.25) - at_quarter) < 1e-3) {
            std::cerr << "FAIL: the velocity profiles aren't distinguishable\n";
            return 1;
        }
    }

    // Fitts timing follows the width of the target, and the step grid follows
    // the clock rather than the distance, so neither is welded to the other.
    {
        undek::HumanizationProfile p = undek::HumanizationProfile::defaults();
        p.random_seed = 4242;
        p.overshoot_probability = 0.0;
        p.pause_probability = 0.0;
        p.path_wobble_px = 0.0;
        p.steps_per_100px = 400;
        undek::RandomizationEngine local_rng(p);
        undek::PathGenerator gen(p, local_rng);

        const auto total_ms = [](const std::vector<undek::PathStep>& path) {
            double total = 0.0;
            for (const auto& s : path)
                total += s.delay_ms;
            return total;
        };

        const auto narrow = gen.generatePath({0, 0}, {100, 0});
        const auto wide = gen.generatePath({0, 0}, {100, 0}, nullptr, nullptr, 200.0);
        if (!(total_ms(wide) < total_ms(narrow) * 0.7)) {
            std::cerr << "FAIL: a wide target should be reached sooner (" << total_ms(wide)
                      << " vs " << total_ms(narrow) << ")\n";
            return 1;
        }

        p.step_interval_ms = 4.0;
        gen.setProfile(p);
        const size_t fine = gen.generatePath({0, 0}, {100, 0}).size();
        p.step_interval_ms = 8.0;
        gen.setProfile(p);
        const size_t coarse = gen.generatePath({0, 0}, {100, 0}).size();
        if (!(fine > coarse + 10)) {
            std::cerr << "FAIL: the step interval has to change the sampling (" << fine << " vs "
                      << coarse << ")\n";
            return 1;
        }
    }

    // After an overshoot the move settles with however many points the profile
    // asks for. The move has to be long enough for the distance scaling in
    // overshootChance to reach 1: at 360 px a probability of 1 still comes out
    // at 0.9, so roughly one run in ten skipped the overshoot, and with it every
    // correction step the check below counts.
    {
        undek::HumanizationProfile p = undek::HumanizationProfile::defaults();
        p.random_seed = 7;
        p.overshoot_probability = 1.0;
        p.pause_probability = 0.0;
        p.path_wobble_px = 0.0;
        undek::RandomizationEngine local_rng(p);
        undek::PathGenerator gen(p, local_rng);

        // 1500 px puts dist / 400 well past the clamp of 2.
        const undek::Vec2 far{1200, 900};
        p.path_correction_steps = 1;
        gen.setProfile(p);
        const size_t one = gen.generatePath({0, 0}, far).size();
        p.path_correction_steps = 5;
        gen.setProfile(p);
        const size_t five = gen.generatePath({0, 0}, far).size();
        if (five != one + 4) {
            std::cerr << "FAIL: correction steps aren't honoured (" << one << " vs " << five
                      << ")\n";
            return 1;
        }
    }

    // Overshoot chance is a probability, so no distance or profile value may
    // push it past 1.
    {
        using undek::PathGenerator;
        const double chances[] = {0.0, 0.05, 0.4, 1.0};
        for (double p : chances) {
            const double far = PathGenerator::overshootChance(20000.0, p);
            const double want = std::min(1.0, p * 2.0);
            if (far < 0.0 || far > 1.0 || std::fabs(far - want) > 1e-9) {
                std::cerr << "FAIL: overshoot chance " << far << " for probability " << p << "\n";
                return 1;
            }
        }
        if (std::fabs(PathGenerator::overshootChance(0.0, 0.4) - 0.1) > 1e-9) {
            std::cerr << "FAIL: short moves should use the 0.25 multiplier\n";
            return 1;
        }
    }

    // A coordinate the app can't use must not become a curve full of infinities
    {
        const auto fallback = paths.generatePath({0, 0}, {std::nan(""), 10});
        if (fallback.size() != 1 || !std::isfinite(fallback[0].position.y)) {
            std::cerr << "FAIL: a bad target should become one straight step\n";
            return 1;
        }
    }

    std::cout << "Bezier path test: " << steps.size() << " steps, end (" << last.x << ", " << last.y
              << ")\n";
    std::cout << "PASS\n";
    return 0;
}
