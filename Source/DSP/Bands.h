#pragma once
#include <algorithm>
#include <complex>
#include <vector>
#include <cmath>
#include "Meters.h"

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

// Espectro (potencia media de L y R) de una ventana Hann que termina 'back' muestras antes de 'pos'.
// Deja en s la raiz de la potencia, para usar bandPower. len = potencia de 2.
template <class Ring>
inline void stereoSpectrum (const Ring& left, const Ring& right, int pos, int back, int len, std::vector<std::complex<float>>& s)
{
    const int size = (int) left.size();
    s.resize ((size_t) len);
    for (int i = 0; i < len; ++i)
    {
        const size_t at = (size_t) ((pos - back - len + i + 4 * size) % size);
        const float w = 0.5f - 0.5f * std::cos (6.2831853f * (float) i / (float) len);
        s[(size_t) i] = { w * (float) left[at], w * (float) right[at] };
    }
    Meters::fft (s);
    for (int k = 1; k < len / 2; ++k)  // los dos canales salen de una sola FFT
        s[(size_t) k] = { std::sqrt (0.25f * (std::norm (s[(size_t) k]) + std::norm (s[(size_t) (len - k)]))), 0.0f };
}

// Pico de cada banda entre todas las ventanas nuevas: cortas para agudos, largas para graves
template <class Ring>
inline void peakBands (const Ring& left, const Ring& right, int pos, int fresh, double sr, const std::vector<double>& freq,
                       double half, std::vector<std::complex<float>>& s, std::vector<double>& best, std::vector<double>& steady)
{
    const int lens[] = { 8192, 2048, 1024 };
    const double from[] = { 0.0, 300.0, 2000.0 };
    best.assign (freq.size(), 0.0);
    for (int pass = 0; pass < 3; ++pass)
    {
        const int len = lens[pass], hop = len / 4;
        for (int back = 0; back == 0 || (back < fresh && back + len <= (int) left.size()); back += hop)
        {
            stereoSpectrum (left, right, pos, back, len, s);
            for (size_t i = 0; i < freq.size(); ++i)
                if (freq[i] >= from[pass])
                {
                    const double p = bandPower (s, freq[i] / half, freq[i] * half, sr / len) * 4.0 / (len * 0.375 * len);
                    best[i] = std::max (best[i], p);
                    if (pass == 0) steady[i] = p;
                }
        }
    }
}
