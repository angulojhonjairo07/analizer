#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <complex>
#include <vector>

// Sin JUCE: se prueba por separado. No reserva memoria al procesar.
struct Meters
{
    static constexpr int fftSize = 8192, taps = 24;
    static constexpr float none = -1000.0f;

    std::atomic<float> momentary { none }, shortTerm { none }, integrated { none }, lra { none },
                       truePeak { none }, samplePeak { none }, rms { none }, avgRms { none };
    std::atomic<int> clips { 0 };
    std::atomic<int> partReset { 0 };
    std::array<std::atomic<float>, 4> burst {};  // picos L, R, M, S sin leer  // 1 sonoridad, 2 picos, 4 DR
    std::atomic<bool> resetRequest { false };
    std::array<std::atomic<float>, fftSize> ring {}, ringL {}, ringR {};
    std::atomic<float> dr { none };
    std::atomic<int> ringPos { 0 };

    static double db (double power)   { return power > 1e-20 ? 10.0 * std::log10 (power) : none; }
    static double lufs (double power) { return power > 1e-20 ? -0.691 + 10.0 * std::log10 (power) : none; }

    void prepare (double sr)
    {
        const double pi = 3.141592653589793;
        // Ponderacion K (BS.1770): shelving + paso alto
        double K = std::tan (pi * 1681.974450955533 / sr), Q = 0.7071752369554196;
        const double Vh = std::pow (10.0, 3.999843853973347 / 20.0), Vb = std::pow (Vh, 0.4996667741545416);
        double a0 = 1.0 + K / Q + K * K;
        shelf = { (Vh + Vb * K / Q + K * K) / a0, 2.0 * (K * K - Vh) / a0, (Vh - Vb * K / Q + K * K) / a0,
                  2.0 * (K * K - 1.0) / a0, (1.0 - K / Q + K * K) / a0 };
        K = std::tan (pi * 38.13547087602444 / sr); Q = 0.5003270373238773;
        a0 = 1.0 + K / Q + K * K;
        high = { 1.0, -2.0, 1.0, 2.0 * (K * K - 1.0) / a0, (1.0 - K / Q + K * K) / a0 };
        // True Peak: interpolador sinc 4x con ventana Blackman
        for (int p = 0; p < 4; ++p)
            for (int t = 0; t < taps; ++t)
            {
                const double x = t - taps / 2 + p / 4.0, w = (x + taps / 2) / taps;
                const double s = x == 0.0 ? 1.0 : std::sin (pi * x) / (pi * x);
                fir[p][t] = (float) (s * (0.42 - 0.5 * std::cos (2 * pi * w) + 0.08 * std::cos (4 * pi * w)));
            }
        blockLen = (int) std::lround (sr / 10.0);
        reset();
    }

    void reset()
    {
        state = {}; hist = {}; kBlocks = {}; rBlocks = {}; iCount = {}; iSum = {}; sCount = {}; sSum = {};
        n = blocks = histPos = 0; kAcc = rAcc = totalR = 0.0; totalN = 0; peak = tp = 0.0f;
        clips = 0;
        drCount = {}; drPow = {}; drSum = 0; drN = 0; drPeak = first = second = 0; dr = none;
        for (auto* a : { &momentary, &shortTerm, &integrated, &lra, &truePeak, &samplePeak, &rms, &avgRms })
            a->store (none);
    }

    void process (const float* const* in, int channels, int samples)
    {
        if (resetRequest.exchange (false)) reset();
        if (const int k = partReset.exchange (0))
        {
            if (k & 1)
            {
                iCount = {}; iSum = {}; sCount = {}; sSum = {}; kBlocks = {}; rBlocks = {}; blocks = 0; totalR = 0; totalN = 0;
                for (auto* a : { &momentary, &shortTerm, &integrated, &lra, &rms, &avgRms }) a->store (none);
            }
            if (k & 2) { peak = tp = 0.0f; clips = 0; }
            if (k & 4) { drCount = {}; drPow = {}; drSum = 0; drN = 0; drPeak = first = second = 0; dr = none; }
        }
        channels = std::min (channels, 2);
        if (channels < 1 || blockLen < 1) return;
        int w = ringPos.load();
        float top[4] = {};
        for (int i = 0; i < samples; ++i)
        {
            const float a = in[0][i], b = in[channels - 1][i];
            top[0] = std::max (top[0], std::abs (a));
            top[1] = std::max (top[1], std::abs (b));
            top[2] = std::max (top[2], std::abs (a + b) * 0.5f);
            top[3] = std::max (top[3], std::abs (a - b) * 0.5f);
        }
        for (size_t i = 0; i < 4; ++i)
        {
            float old = burst[i].load();
            while (top[i] > old && ! burst[i].compare_exchange_weak (old, top[i])) {}
        }
        for (int i = 0; i < samples; ++i)
        {
            float mono = 0.0f;
            for (int c = 0; c < channels; ++c)
            {
                const float x = in[c][i];
                mono += x / (float) channels;
                peak = std::max (peak, std::abs (x));
                if (std::abs (x) >= 1.0f) ++clips;
                rAcc += (double) x * x / channels;
                const double k = run (high, state[c][1], run (shelf, state[c][0], x));
                kAcc += k * k;
                hist[c][histPos] = x;
                for (int p = 0; p < 4; ++p)
                {
                    float y = 0.0f;
                    for (int t = 0; t < taps; ++t) y += fir[p][t] * hist[c][(histPos - t + taps) % taps];
                    tp = std::max (tp, std::abs (y));
                }
            }
            histPos = (histPos + 1) % taps;
            ring[w].store (mono, std::memory_order_relaxed);
            ringL[w].store (in[0][i], std::memory_order_relaxed);
            ringR[w].store (in[channels - 1][i], std::memory_order_relaxed);
            for (int c = 0; c < channels; ++c)
            {
                drPeak = std::max (drPeak, std::abs (in[c][i]));
                drSum += (double) in[c][i] * in[c][i] / channels;
            }
            if (++drN == blockLen * 30) finishDr();
            w = (w + 1) % fftSize;
            if (++n == blockLen) finishBlock();
        }
        ringPos = w;
        samplePeak = (float) db ((double) peak * peak);
        truePeak = (float) db ((double) std::max (tp, peak) * std::max (tp, peak));
    }

    static void fft (std::vector<std::complex<float>>& d)  // tamano potencia de 2
    {
        const size_t N = d.size();
        for (size_t i = 1, j = 0; i < N; ++i)
        {
            size_t bit = N >> 1;
            for (; j & bit; bit >>= 1) j ^= bit;
            j ^= bit;
            if (i < j) std::swap (d[i], d[j]);
        }
        for (size_t len = 2; len <= N; len <<= 1)
        {
            const auto step = std::polar (1.0f, -6.2831853f / (float) len);
            for (size_t i = 0; i < N; i += len)
            {
                std::complex<float> w (1.0f, 0.0f);
                for (size_t k = 0; k < len / 2; ++k, w *= step)
                {
                    const auto u = d[i + k], v = d[i + k + len / 2] * w;
                    d[i + k] = u + v; d[i + k + len / 2] = u - v;
                }
            }
        }
    }

private:
    struct Coef { double b0, b1, b2, a1, a2; };
    struct State { double z1 = 0, z2 = 0; };
    static double run (const Coef& c, State& s, double x)
    {
        const double y = c.b0 * x + s.z1;
        s.z1 = c.b1 * x - c.a1 * y + s.z2;
        s.z2 = c.b2 * x - c.a2 * y;
        return y;
    }

    // Histogramas de 0.1 LU entre -70 y +30 LUFS
    using Count = std::array<double, 1000>;
    static void addTo (Count& count, Count& sum, double power)
    {
        const double l = lufs (power);
        if (l < -70.0) return;
        const int b = std::min (999, (int) ((l + 70.0) * 10.0));
        count[b] += 1; sum[b] += power;
    }
    static int gate (const Count& count, const Count& sum, double offset)
    {
        double c = 0, s = 0;
        for (int b = 0; b < 1000; ++b) { c += count[b]; s += sum[b]; }
        if (c == 0) return 1000;
        return std::max (0, (int) ((lufs (s / c) - offset + 70.0) * 10.0));
    }

    // DR estilo TT: bloques de 3 s, 20 % mas fuerte, segundo pico mas alto
    void finishDr()
    {
        const double p = 2.0 * drSum / drN;
        if (p > 1e-9)
        {
            const int b = std::max (0, std::min (999, (int) ((db (p) + 90.0) * 10.0)));
            drCount[b] += 1; drPow[b] += p;
            if (drPeak >= first) { second = first; first = drPeak; }
            else second = std::max (second, drPeak);
            double total = 0, used = 0, s = 0;
            for (auto c : drCount) total += c;
            const double want = std::max (1.0, std::floor (total * 0.2));
            for (int i = 999; i >= 0 && used < want; --i)
                if (drCount[i] > 0)
                {
                    const double take = std::min (drCount[i], want - used);
                    s += drPow[i] / drCount[i] * take; used += take;
                }
            if (total >= 2) dr = (float) (db ((double) second * second) - db (s / used));
        }
        drSum = 0; drN = 0; drPeak = 0;
    }

    void finishBlock()
    {
        kBlocks[blocks % 30] = kAcc / n; rBlocks[blocks % 30] = rAcc / n;
        totalR += rAcc; totalN += n; kAcc = rAcc = 0.0; n = 0; ++blocks;
        auto mean = [this] (const std::array<double, 30>& a, int len)
        {
            double s = 0;
            for (int i = 1; i <= len; ++i) s += a[(blocks - i) % 30];
            return s / len;
        };
        avgRms = (float) db (totalR / (double) totalN);
        if (blocks >= 3) rms = (float) db (mean (rBlocks, 3));
        if (blocks >= 4)
        {
            const double m = mean (kBlocks, 4);
            momentary = (float) lufs (m);
            addTo (iCount, iSum, m);
            double c = 0, s = 0;
            for (int b = gate (iCount, iSum, 10.0); b < 1000; ++b) { c += iCount[b]; s += iSum[b]; }
            if (c > 0) integrated = (float) lufs (s / c);
        }
        if (blocks >= 30)
        {
            const double st = mean (kBlocks, 30);
            shortTerm = (float) lufs (st);
            addTo (sCount, sSum, st);
            const int from = gate (sCount, sSum, 20.0);
            double total = 0;
            for (int b = from; b < 1000; ++b) total += sCount[b];
            auto percentile = [&] (double q)
            {
                double acc = 0;
                for (int b = from; b < 1000; ++b)
                    if ((acc += sCount[b]) >= q * total) return b / 10.0;
                return 0.0;
            };
            if (total > 0) lra = (float) (percentile (0.95) - percentile (0.10));
        }
    }

    Count drCount {}, drPow {};
    double drSum = 0;
    int drN = 0;
    float drPeak = 0, first = 0, second = 0;
    Coef shelf {}, high {};
    std::array<std::array<State, 2>, 2> state {};
    std::array<std::array<float, taps>, 2> hist {};
    float fir[4][taps] {};
    std::array<double, 30> kBlocks {}, rBlocks {};
    Count iCount {}, iSum {}, sCount {}, sSum {};
    double kAcc = 0, rAcc = 0, totalR = 0;
    long long totalN = 0;
    int n = 0, blockLen = 0, blocks = 0, histPos = 0;
    float peak = 0, tp = 0;
};
