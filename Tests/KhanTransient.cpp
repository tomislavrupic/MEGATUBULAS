#include "../Source/KhanTriode.h"

#include <iomanip>
#include <iostream>
#include <limits>

// Probe the actual real-time stages. The reference sends the same source
// voltages to both stages independently. No I/O is added to the plugin.
int main() {
    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);
    std::cout << std::setprecision(std::numeric_limits<double>::max_digits10);
    double fs = 0.0;
    if (!(std::cin >> fs) || !std::isfinite(fs) || fs <= 0.) return 1;
    micro::KhanTriode stages[2];
    stages[0].prepare(fs, false);
    stages[1].prepare(fs, true);
    double volts = 0.0;
    while (std::cin >> volts) {
        for (auto& stage : stages) {
            const auto vout = stage.process(volts);
            if (stage.failures() != 0) return 2;
            const auto& p = stage.point();
            std::cout << p.v.g << ' ' << p.v.k << ' ' << p.v.a << ' '
                      << vout << ' ' << p.ig << ' ' << p.ia << '\n';
        }
    }
    return std::cin.eof() && std::cout ? 0 : 3;
}
