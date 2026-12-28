#pragma once
#include <algorithm>
#include <complex>
#include <vector>

// Potencia entre f1 y f2 Hz; reparte los bins que caen en el borde
inline double bandPower (const std::vector<std::complex<float>>& s, double f1, double f2, double binHz)
{
    const int last = (int) s.size() / 2 - 1;
    const int from = std::max (1, (int) (f1 / binHz + 0.5)), to = std::min (last, (int) (f2 / binHz + 0.5));
    double sum = 0;
    for (int b = from; b <= to; ++b)
    {
        const double part = std::min (f2, (b + 0.5) * binHz) - std::max (f1, (b - 0.5) * binHz);
        if (part > 0) sum += std::norm (s[(size_t) b]) * part / binHz;
    }
    return sum;
}
