#pragma once

#include <algorithm>
#include <cmath>

namespace micro {

// One channel. Voltages are relative to the virtual ground. The caller supplies
// the oversampled rate and smoothed 0..1 controls. See docs/KHAN_PEDAL.md.
class KhanPedal {
    struct SeriesRC {
        double resistance = 0.0, admittance = 0.0, history = 0.0;

        void prepare(double twiceRate, double r, double c) noexcept {
            resistance = 1.0 / (twiceRate * c);
            admittance = 1.0 / (r + resistance);
        }

        double current(double v) noexcept {
            const double i = (v - history) * admittance;
            history += 2.0 * resistance * i;
            return i;
        }
    };

    SeriesRC input, buffer, lowLeg, level;
    double feedbackG = 0.0, toneG = 0.0, toneR = 0.0;
    double feedbackHistory = 0.0, shuntHistory = 0.0, wiperHistory = 0.0;
    double previousZ = 0.0, diodeSlope = 0.0, diodeOffset = 0.0;

    // Apply symmetry before Newton. For z >= 0 the residual is increasing and
    // convex. The last diode tangent lies below the curve, so its intersection
    // with the new load line is an upper bound even when drive has changed.
    // For large jumps use the resistor-only and one-way diode bounds instead.
    double feedbackVolts(double current, double conductance) noexcept {
        constexpr double is = 2.52e-9;
        constexpr double u = 1.752 * 8.617333262145e-5 * 300.0;
        const double a = u * conductance, b = std::abs(current);
        if (b < a * 1.0e-5)
            return u * current / (a + 2.0 * is);

        double z = (b + diodeOffset) / (a + diodeSlope);
        if (std::abs(z - previousZ) > 0.75) {
            z = b / a;
            if (z > 5.0)
                z = std::min(z, std::log(1.0 + b / is));
        }
        for (int k = 0; k < 10; ++k) {
            const double expZ = std::exp(z);
            const double forward = is * expZ, reverse = is / expZ;
            const double slope = forward + reverse, amps = forward - reverse;
            const double error = a * z + amps - b;
            if (std::abs(error) < 1.0e-11 * (a + slope)) {
                previousZ = z;
                diodeSlope = slope;
                diodeOffset = z * slope - amps;
                break;
            }
            z -= error / (a + slope);
        }
        return std::copysign(u * z, current);
    }

    static double headroom(double v) noexcept {
        // Approximate excursion of the 9 V op amps, outside normal operation.
        return std::clamp(v, -3.0, 3.0);
    }

public:
    KhanPedal() noexcept { prepare(192000.0); }

    void prepare(double oversampledRate) noexcept {
        const double k = 2.0 * (std::isfinite(oversampledRate)
            ? std::clamp(oversampledRate, 8000.0, 6144000.0) : 192000.0);
        input.prepare(k, 1000.0 + 510000.0, 27.0e-9);
        buffer.prepare(k, 10000.0, 1.0e-6);
        lowLeg.prepare(k, 4700.0, 47.0e-9);
        feedbackG = k * 51.0e-12;
        toneG = k * 220.0e-9;
        toneR = 1.0 / toneG;
        level.prepare(k, 1000.0 + 100000.0, 1.0e-6);
        reset();
    }

    void reset() noexcept {
        input.history = buffer.history = lowLeg.history = level.history = 0.0;
        feedbackHistory = shuntHistory = wiperHistory = 0.0;
        previousZ = diodeSlope = diodeOffset = 0.0;
    }

    double process(double inputVolts, double drive01, double tone01) noexcept {
        const double drive = std::isfinite(drive01) ? std::clamp(drive01, 0.0, 1.0) : 0.0;
        const double tone = std::isfinite(tone01) ? std::clamp(tone01, 0.0, 1.0) : 0.5;
        const double vin = std::isfinite(inputVolts) ? headroom(inputVolts) : 0.0;
        const double emitter = 510000.0 * input.current(vin);
        const double v = headroom(10000.0 * buffer.current(emitter));

        // Solve the parallel diode pair, drive resistor and 51 pF capacitor
        // together. The non-inverting input survives outside the clipped term.
        const double gf = 1.0 / (51000.0 + 500000.0 * drive);
        const double drop = feedbackVolts(lowLeg.current(v) + feedbackG * feedbackHistory,
                                          gf + feedbackG);
        feedbackHistory = 2.0 * drop - feedbackHistory;
        const double clipped = headroom(v + drop);

        // W-like taper. Both ends of the pot sit at the same voltage, so the
        // wiper sees their parallel resistance. Its current splits across the
        // two inputs. The + branch loads the 1k/220n filter in this same step.
        const double ccw = 1.0 - tone;
        const double p = tone * tone / (tone * tone + ccw * ccw);
        const double gw = 1.0 / (220.0 + toneR + 20000.0 * p * (1.0 - p));
        const double gp = (1.0 - p) * gw;
        const double node = (0.001 * clipped + toneG * shuntHistory + gp * wiperHistory)
                          / (0.0011 + toneG + gp);
        const double i = gw * (node - wiperHistory);
        shuntHistory = 2.0 * node - shuntHistory;
        wiperHistory += 2.0 * toneR * i;
        const double shaped = headroom(node + 1000.0 * p * i);
        return 100000.0 * level.current(shaped);
    }
};

} // namespace micro
