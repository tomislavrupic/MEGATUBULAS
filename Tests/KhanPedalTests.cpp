#include "KhanPedal.h"
#include <array>
#include <chrono>
#include <complex>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <numbers>

namespace {
using C = std::complex<double>;
constexpr double pi = std::numbers::pi_v<double>;
constexpr double is = 2.52e-9, u = 1.752 * 8.617333262145e-5 * 300.0;
int checks = 0, failures = 0;

void check(bool pass, const char* name) {
    ++checks;
    if (!pass) {
        std::cerr << "FAIL " << name << '\n';
        ++failures;
    }
}

// Independently evaluate the small-signal impedances of the analog network.
// The test uses the bilinear image of each digital test frequency.
C smallSignal(double rate, double hz, double drive, double p) {
    const C s(0, 2 * rate * std::tan(pi * hz / rate));
    const C zIn = 511e3 + 1.0 / (s * 27e-9), zBuf = 1e4 + 1.0 / (s * 1e-6);
    const C zF = 1.0 / (1.0 / (51e3 + drive * 500e3) + 2 * is / u + s * 51e-12);
    const C zLow = 4.7e3 + 1.0 / (s * 47e-9);
    const C zW = 220.0 + 1.0 / (s * 220e-9) + p * (1 - p) * 20e3;
    const C gShunt = 1e-4 + s * 220e-9 + (1 - p) / zW;
    const C zOut = 101e3 + 1.0 / (s * 1e-6);
    return (510e3 / zIn) * (1e4 / zBuf) * (1.0 + zF / zLow)
         * (1.0 + 1e3 * p / zW) / (1.0 + 1e3 * gShunt) * (1e5 / zOut);
}

void sweep() {
    double maxError = 0;
    for (double rate : {176400., 384000.}) {
        for (double tone : {0., 0.5, 1.}) {
            double drive = 1.0 - tone;
            micro::KhanPedal pedal;
            pedal.prepare(rate);
            constexpr int n = 6;
            std::array<double, n> hz {40, 100, 720, 1000, 4000, 16000};
            std::array<C, n> y {}, step {}, tonePhase {};
            for (int j = 0; j < n; ++j) {
                step[j] = std::polar(1.0, 2 * pi * hz[j] / rate);
                tonePhase[j] = 1;
            }
            const int count = int(rate / 10);
            for (int k = 0; k < count * 20; ++k) {
                double input = 0;
                for (auto v : tonePhase) input += v.real();
                const double output = pedal.process(1e-8 * input, drive, tone);
                for (int j = 0; j < n; ++j) {
                    if (k >= count * 19) y[j] += output * std::conj(tonePhase[j]);
                    tonePhase[j] *= step[j];
                }
            }
            for (int j = 0; j < n; ++j) {
                const C ratio = y[j] * (2e8 / count) / smallSignal(rate, hz[j], drive, tone);
                maxError = std::max(maxError, std::abs(ratio - C(1)));
                check(std::abs(ratio - C(1)) < 1e-6, "small-signal amplitude and phase");
            }
        }
    }
    std::cout << "max complex relative error " << maxError << '\n';
}

// Independent reference. Voltage and current history rather than companion
// sources, a 64-step bisection and the full two-variable tone matrix.
struct Reference {
    struct HP {
        double x = 0, y = 0;
        double sample(double input, double k) {
            y = ((k - 1) * y + k * (input - x)) / (1 + k);
            x = input;
            return y;
        }
    };
    HP front, buffer, low, output;
    double d = 0, ic = 0, vp = 0, vc = 0, iw = 0, ip = 0;
    double sample(double vin, double drive, double tone, double rate) {
        const double k = 2 * rate;
        const double e = 510. / 511. * front.sample(vin, k * 511e3 * 27e-9);
        const double x = buffer.sample(e, k * 1e4 * 1e-6);
        const double iLow = low.sample(x, k * 4.7e3 * 47e-9) / 4.7e3;
        const double g = 1 / (51e3 + 500e3 * drive);
        const auto resistive = [g](double v){return g * v + 2 * is * std::sinh(v / u);};
        double lo = -1., hi = 1.;
        for (int j = 0; j < 64; ++j) {
            const double mid = (lo + hi) / 2;
            const double required = iLow + ic - k * 51e-12 * (mid - d);
            if (resistive(mid) > required) hi = mid;
            else lo = mid;
        }
        d = (lo + hi) / 2;
        ic = iLow - resistive(d);
        const double clipped = x + d;
        const double p = tone == 0 ? 0 : 1 / (1 + std::pow(1 / tone - 1, 2));
        const double r = 220 + 20e3 * p * (1 - p), gc = k * 220e-9;
        const double a = gc + 0.0011, b = 1 - p, c = -gc, f = 1 + gc * r;
        const double y = clipped / 1e3 + ip + gc * vp, z = -iw - gc * vc;
        vp = (y * f - b * z) / (a * f - b * c);
        iw = (a * z - y * c) / (a * f - b * c);
        vc = vp - r * iw;
        ip = (clipped - vp) / 1e3 - vp / 1e4 - (1 - p) * iw;
        return 100. / 101. * output.sample(vp + 1e3 * p * iw, k * 101e3 * 1e-6);
    }
};

void transients() {
    double worst = 0;
    for (double rate : {32000., 176400., 192000., 384000., 768000., 1536000.}) {
        micro::KhanPedal pedal;
        pedal.prepare(rate);
        Reference ref;
        double maxError = 0;
        for (int i = 0; i < 8192; ++i) {
            const double drive = (i % 2048) / 2047.;
            const double tone = 0.5 + 0.5 * std::sin(i / 1800.);
            const double input = i < 200 ? (i % 2 ? 0.95 : -0.95)
                               : i < 2048 ? 0.4 * std::sin(0.00005 * i * i)
                               : i < 4400 ? -0.02 : i < 6540 ? 0.15 : 0.;
            const double y = pedal.process(input, drive, tone);
            const double expected = ref.sample(input, drive, tone, rate);
            maxError = std::max(maxError, std::abs(y - expected));
        }
        worst = std::max(worst, maxError);
        check(maxError < 1e-9, "nonlinear time-domain reference");
    }
    std::cout << "max absolute transient error in V " << worst << '\n';
}

void operation() {
    micro::KhanPedal a, b;
    constexpr double rate = 192000;
    constexpr double bad = std::numeric_limits<double>::quiet_NaN();
    double last = 0;
    for (int i = 0; i < int(rate); ++i) last = a.process(0.4, 0.5, 0.5);
    check(std::abs(last) < 1e-5, "input DC rejection");
    bool stable = true;
    double peak = 0;
    for (int i = 0; i < 200000; ++i) {
        const double x = i % 11 == 0 ? bad : i % 7 == 0 ? 1e308 : -1000;
        const double y = a.process(x, i % 7 == 0 ? bad : i % 2, i % 3 == 0 ? bad : i % 2);
        stable &= std::isfinite(y);
        peak = std::max(peak, std::abs(y));
    }
    check(stable && peak < 6.01, "bounded overload and invalid controls");
    a.reset();
    bool equal = true;
    for (int i = 0; i < 40000; ++i) {
        const double x = 0.4 * std::sin(2 * pi * 1000 * i / rate);
        equal &= a.process(x, 0.3, 0.5) == -b.process(-x, 0.3, 0.5);
    }
    check(equal, "deterministic reset and odd symmetry");
    std::array<double, 192> test {};
    for (int i = 0; i < 192; ++i) test[i] = std::sin(2 * pi * i / 192);
    for (double amplitude : {0.005, 0.05, 0.1, 0.4}) {
        a.reset();
        double total = 0, xmax = 0;
        const auto start = std::chrono::steady_clock::now();
        for (int i = 0; i < 10000; ++i) {
            for (auto x : test) {
                const double y = a.process(x * amplitude, 0.5, 0.5);
                total += y * y;
                if (i > 9900) xmax = std::max(xmax, std::abs(y));
            }
        }
        const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        std::cout << "1kHz input peak " << amplitude << "V, output peak " << xmax << "V RMS "
                  << std::sqrt(total / 1920000) << "V, ns/sample " << seconds * 1e9 / 1920000 << '\n';
        check(xmax > amplitude && xmax < 1.0, "normal operating level");
    }
}
} // namespace

int main() {
    sweep();
    transients();
    operation();
    std::cout << checks << " checks, " << failures << " failures\n";
    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
