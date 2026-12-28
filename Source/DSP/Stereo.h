#pragma once
#include "Meters.h"

struct Analysis
{
    bool signal = false, stereo = false, tone = false;
    double corr = 0, width = 0, balance = 0, monoLoss = 0, thd = 0, thdn = 0, hz = 0, level = 0;
    std::array<double, 7> bands {};  // dBFS
};

// L, R: Meters::fftSize muestras. spec: buffer de ese tamano.
inline Analysis analyze (const float* L, const float* R, double sr, std::vector<std::complex<float>>& spec)
{
    const int N = Meters::fftSize;
    Analysis a;
    a.bands.fill (Meters::none);
    double ll = 0, rr = 0, lr = 0, sw2 = 0;
    for (int i = 0; i < N; ++i)
    {
        ll += (double) L[i] * L[i]; rr += (double) R[i] * R[i]; lr += (double) L[i] * R[i];
        const double p = 6.283185307179586 * i / N;  // Blackman-Harris
        const double w = 0.35875 - 0.48829 * std::cos (p) + 0.14128 * std::cos (2 * p) - 0.01168 * std::cos (3 * p);
        sw2 += w * w;
        spec[(size_t) i] = { (float) (0.5 * (L[i] + R[i]) * w), 0.0f };
    }
    if (ll + rr < 1e-8 * N || sr <= 0) return a;
    a.signal = true;
    a.stereo = ll > 1e-12 && rr > 1e-12;
    if (a.stereo) a.corr = lr / std::sqrt (ll * rr);
    const double mid = (ll + rr + 2 * lr) / 4, side = (ll + rr - 2 * lr) / 4;
    a.width = 100.0 * std::sqrt (std::max (0.0, side)) / (std::sqrt (std::max (0.0, side)) + std::sqrt (std::max (0.0, mid)));
    a.balance = 10 * std::log10 ((rr + 1e-12) / (ll + 1e-12));  // + = derecha
    a.monoLoss = 10 * std::log10 (std::max (1e-12, mid) / ((ll + rr) / 2));

    Meters::fft (spec);
    auto power = [&] (int b) { return (double) std::norm (spec[(size_t) b]); };
    auto around = [&] (int c) { double s = 0; for (int b = std::max (1, c - 4); b <= std::min (N / 2 - 1, c + 4); ++b) s += power (b); return s; };
    const int lo = (int) std::ceil (20 * N / sr), hi = std::min (N / 2 - 1, (int) (20000 * N / sr));
    const double edge[] = { 20, 60, 250, 500, 2000, 4000, 6000, 20000 };
    std::array<double, 7> sum {};
    double total = 0;
    int peak = lo;
    for (int b = lo; b <= hi; ++b)
    {
        total += power (b);
        if (power (b) > power (peak)) peak = b;
        for (int i = 0; i < 7; ++i)
            if (b * sr / N >= edge[i] && b * sr / N < edge[i + 1]) sum[(size_t) i] += power (b);
    }
    for (int i = 0; i < 7; ++i) a.bands[(size_t) i] = Meters::db (4 * sum[(size_t) i] / (N * sw2));

    // THD solo si la senal es un tono dominante
    const double fund = around (peak);
    if (peak > 8 && total > 0 && fund / total > 0.8)
    {
        const double y0 = std::log (power (peak - 1) + 1e-30), y1 = std::log (power (peak) + 1e-30), y2 = std::log (power (peak + 1) + 1e-30);
        const double exact = peak + 0.5 * (y0 - y2) / (y0 - 2 * y1 + y2);
        double harm = 0;
        for (int h = 2; h <= 10 && h * exact < hi; ++h) harm += around ((int) std::lround (h * exact));
        a.tone = true;
        a.hz = exact * sr / N;
        a.level = 10 * std::log10 (fund);
        a.thd = 100 * std::sqrt (harm / fund);
        a.thdn = 100 * std::sqrt (std::max (0.0, total - fund) / fund);
    }
    return a;
}
