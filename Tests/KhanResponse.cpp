#include "Khan.h"

#include <chrono>
#include <complex>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <string_view>
#include <vector>

namespace {
using Complex = std::complex<double>;
using Spectrum = std::vector<Complex>;
constexpr double twoPi = 2.0 * micro::pi;
constexpr int baseRate = 48000, frames = 32768;
int checks = 0, failed = 0;

void check(bool pass, const char* message) {
    ++checks;
    if (!pass) {
        std::cerr << "FAIL " << message << '\n';
        ++failed;
    }
}

double db(double amplitude) {return 20.0 * std::log10(std::max(1.e-15, amplitude));}

micro::Parameters settings(double drive, double tone, double heat, double beyond) {
    micro::Parameters p;
    p.khan = true;
    p.khanValves = true;
    p.drive = drive;
    p.khanTone = tone;
    p.khanHeat = heat;
    p.khanBeyond = beyond;
    return p;
}

// A common time grid across oversampling factors gives the same bin spacing.
// Compare the orthogonal projection onto 20 Hz..20 kHz, with no downsampled
// images, arbitrary gain matching or phase alignment in the measurement.
void fft(Spectrum& v) {
    const auto n = v.size();
    for (size_t i = 1, j = 0; i < n; ++i) {
        size_t bit = n >> 1;
        for (; (j & bit) != 0; bit >>= 1) j ^= bit;
        j ^= bit;
        if (j > i) std::swap(v[i], v[j]);
    }
    for (size_t width = 2; width <= n; width *= 2) {
        const auto half = width / 2;
        const auto root = std::polar(1., -twoPi / double(width));
        for (size_t start = 0; start < n; start += width) {
            Complex w = 1;
            for (size_t j = start; j < start + half; ++j) {
                const Complex a = v[j], b = w * v[j + half];
                v[j] = a + b;
                v[j + half] = a - b;
                w *= root;
            }
        }
    }
}

struct Stimulus {
    const char* name;
    int bin1, bin2;
    double amplitude;
    bool burst;
    micro::Parameters p;
};

double probe(const Stimulus& s, int sample, int n) {
    const double phase = twoPi * double(sample) / n;
    double v = std::sin(s.bin1 * phase);
    if (s.bin2 != 0) v = 0.5 * (v + std::sin(s.bin2 * phase));
    if (s.burst) {
        const double seconds = (double(sample) / n - 0.43) * frames / baseRate;
        if (seconds <= 0.) return 0.;
        const double edge = std::min(seconds / 0.0005, 1.);
        v *= 0.5 * (1. - std::cos(micro::pi * edge)) * std::exp(-seconds / 0.047);
    }
    return s.amplitude * v;
}

constexpr int firstBin = (20 * frames + baseRate - 1) / baseRate;
constexpr int lastBin = 20000 * frames / baseRate;
Spectrum project(const Stimulus& s, int factor) {
    micro::Khan stage;
    stage.prepare(baseRate * factor);
    stage.reset(s.p);
    const int n = frames * factor;
    Spectrum v(size_t(n), Complex{});
    double dry[1] {};
    for (int i = s.burst ? 0 : -n; i < n; ++i) {
        double x[] {probe(s, i, n)};
        stage.sample(x, dry, 1, s.p);
        // Periodic Hann. A coherent sinusoid has only the centre bin and two
        // neighbours. The transient sits near the window maximum.
        if (i >= 0) v[size_t(i)] = x[0] * (1.0 - std::cos(twoPi * i / n)) / double(n);
    }
    check(stage.failures() == 0, "spectral probe circuit solves converge");
    fft(v);
    return Spectrum(v.begin(), v.begin() + lastBin + 1);
}

double error(const Spectrum& actual, const Spectrum& reference) {
    double delta = 0, wanted = 0;
    for (size_t k = firstBin; k <= lastBin; ++k) {
        delta += std::norm(actual[k] - reference[k]);
        wanted += std::norm(reference[k]);
    }
    check(wanted > 1e-10 && std::isfinite(delta + wanted), "finite non-silent spectra");
    return db(std::sqrt(delta / wanted));
}

// For steady single-frequency tests only. Off-harmonic residue includes
// settling and numerical noise as well as foldback. It is not a THD score.
double offHarmonics(const Spectrum& actual, int bin) {
    double off = 0, total = 0;
    for (int k = firstBin; k <= lastBin; ++k) {
        const int distance = std::min(k % bin, bin - k % bin);
        const double power = std::norm(actual[size_t(k)]);
        total += power;
        if (distance > 1) off += power;
    }
    return db(std::sqrt(off / total));
}

void compare(const Stimulus& s) {
    const auto y4 = project(s, 4), y8 = project(s, 8), y16 = project(s, 16), y32 = project(s, 32);
    const auto d4 = error(y4, y32), d8 = error(y8, y32), d16 = error(y16, y32);
    std::cout << s.name << " input " << s.bin1 * double(baseRate) / frames;
    if (s.bin2) std::cout << " + " << s.bin2 * double(baseRate) / frames;
    std::cout << " Hz, 20 Hz-20 kHz error vs 32x (4x/8x/16x) " << d4 << " / " << d8 << " / " << d16 << " dBr";
    if (!s.bin2 && !s.burst) {
        const double a4 = offHarmonics(y4, s.bin1), a8 = offHarmonics(y8, s.bin1);
        const double a32 = offHarmonics(y32, s.bin1);
        std::cout << ", off-harmonic (4x/8x/16x/32x) " << a4 << " / " << a8 << " / " << offHarmonics(y16,s.bin1) << " / " << a32 << " dBr";
        check((a8 < a4 || a8 < -150.) && (a32 < a8 || a32 < -150.),
              "residue decreases with oversampling or reaches measurement floor");
    }
    std::cout << '\n';
    check(d4 < -20. && d8 < d4 && d8 < -35. && d16 < d8, "higher oversampling approaches 32x reference");
}

void gainScan() {
    constexpr int rate = baseRate * 4;
    micro::Khan stage;
    stage.prepare(rate);
    std::cout << "amp,heat,beyond,peakDB,rmsDB,toneAtPeak\n";
    for (double amp : {0.125, 1.0}) {
        for (double heat : {0., 25., 50., 75., 100.}) {
            for (double beyond : {0., 25., 50., 75., 100.}) {
                double peak = 0, rms = 0, toneAtPeak = 0;
                for (double tone : {0., 50., 100.}) {
                    auto p = settings(100, tone, heat, beyond);
                    stage.reset(p);
                    double energy = 0;
                    for (int i = 0; i < rate/4; ++i) {
                        double t = double(i) / rate;
                        double hz = i < rate/16 ? 80. : i < rate/8 ? 1000. : i < 3*rate/16 ? 3600. : 8800.;
                        double frame[1] {amp * std::sin(twoPi * hz * t)}, dry[1] {};
                        stage.sample(frame, dry, 1, p);
                        if (std::abs(frame[0]) > peak) {peak = std::abs(frame[0]); toneAtPeak = tone;}
                        energy += frame[0]*frame[0];
                    }
                    rms = std::max(rms, std::sqrt(4 * energy / rate));
                    check(stage.failures() == 0, "gain scan converges");
                }
                std::cout << amp << ',' << heat << ',' << beyond << ',' << db(peak) << ',' << db(rms)
                          << ',' << toneAtPeak << '\n';
            }
        }
    }
}

// Exercise the actual stereo path. Peak readings are taken before the JUCE
// decimator, downstream EQ, mix, level match or output trim.
void headroom(bool valves) {
    auto p = settings(100, 100, 100, valves ? 100 : 0);
    p.khanValves = valves;
    for (int factor : {4, 8}) {
        const int rate = baseRate * factor;
        micro::Khan stage;
        stage.prepare(rate);
        std::vector<double> pattern(size_t(rate), 0.);
        for (size_t i = 0; i < pattern.size(); ++i) {
            double t = double(i) / rate;
            if (t < 0.25) pattern[i] = std::sin(twoPi * 80 * t);
            else if (t < 0.50) pattern[i] = std::sin(twoPi * 1000 * t);
            else if (t < 0.75) pattern[i] = std::sin(twoPi * 8800 * t);
            else pattern[i] = 0.5 * (std::sin(twoPi * 5200 * t) + std::sin(twoPi * 11800 * t));
        }
        for (double amplitude : {0.125, 0.5, 1.0, 2.0}) {
            stage.reset(p);
            bool okay = true;
            double peak = 0, energy = 0;
            int over = 0;
            double dry[2] {};
            const auto start = std::chrono::steady_clock::now();
            for (double sample : pattern) {
                double frame[] {amplitude * sample, -amplitude * sample};
                stage.sample(frame, dry, 2, p);
                for (auto v : frame) {
                    okay &= std::isfinite(v);
                    peak = std::max(peak, std::abs(v));
                    energy += v * v;
                    if (std::abs(v) > 1.0) ++over;
                }
            }
            const double wall = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
            std::cout << (valves ? "max valves + Beyond" : "max pedal only")
                      << ", stereo " << factor << "x input " << db(amplitude) << " dBFS"
                      << " peak " << db(peak) << " dBFS RMS " << db(std::sqrt(energy / (2 * rate)))
                      << " dBFS over " << 50.0 * over / rate << "% wall " << wall * 1000
                      << " ms/audio second, failures " << stage.failures() << '\n';
            check(okay && std::isfinite(energy) && peak > 0.001 && peak < 8, "finite, bounded stereo stress");
            check(stage.failures() == 0, "all max-control circuit solves converge");
            if (amplitude <= 1.) check(over == 0, "full-scale segmented input stays below full scale");
        }
    }
}

void pedalSweep() {
    auto p = settings(100, 100, 0, 0);
    p.khanValves = false;
    for (int factor : {4, 8}) {
        const int rate = baseRate * factor;
        micro::Khan stage;
        stage.prepare(rate);
        stage.reset(p);
        const double ratio = std::exp(std::log(1000.) / (2 * rate));
        double phase = 0, hz = 20, peak = 0, peakHz = 0;
        bool okay = true;
        for (int i = 0; i < 2 * rate; ++i) {
            double frame[1] {std::sin(phase)}, dry[1] {};
            stage.sample(frame, dry, 1, p);
            okay &= std::isfinite(frame[0]);
            if (std::abs(frame[0]) > peak) {
                peak = std::abs(frame[0]);
                peakHz = hz;
            }
            phase += twoPi * hz / rate;
            hz *= ratio;
        }
        std::cout << "max pedal sweep " << factor << "x at 0 dBFS peak " << db(peak)
                  << " dBFS near " << peakHz << " Hz\n";
        check(okay && peak > 0.01 && peak < 1., "full-scale pedal sweep is finite with headroom");
        check(stage.failures() == 0, "all pedal sweep solves converge");
    }
}
} // namespace

int main(int argc, char** argv) {
    std::cout << std::fixed << std::setprecision(3);
    if (argc > 1 && std::string_view(argv[1]) == "--gain-scan") gainScan();
    else {
        headroom(true);
        headroom(false);
        pedalSweep();
        const auto normal = settings(30, 50, 45, 0), maxed = settings(100, 100, 100, 100);
        compare({"default", 683, 0, 0.25, false, normal});
        compare({"Horde core", 6593, 0, 0.125, false, settings(87, 55, 82, 68)});
        compare({"HF", 6593, 0, 0.5, false, settings(100, 100, 100, 0)});
        compare({"HF Beyond", 6593, 0, 0.5, false, maxed});
        compare({"two-tone Beyond", 2969, 9599, 0.5, false, maxed});
        compare({"burst Beyond", 127, 2119, 1., true, maxed});
    }
    std::cout << checks << " checks, " << failed << " failures\n";
    return failed == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
