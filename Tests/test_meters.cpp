#include "../Source/DSP/Meters.h"
#include <cstdio>
#include <memory>
#include "../Source/Reports/Report.h"

int fails = 0;
void check (const char* name, double got, double want, double tol)
{
    const bool ok = std::abs (got - want) <= tol;
    fails += ! ok;
    std::printf ("%s %s: %.2f (esperado %.2f)\n", ok ? "OK " : "MAL", name, got, want);
}
void feed (Meters& m, double sr, double freq, double amp, double seconds, double phase = 0)
{
    std::vector<float> x ((size_t) (sr * seconds));
    for (size_t i = 0; i < x.size(); ++i) x[i] = (float) (amp * std::sin (6.283185307179586 * freq * i / sr + phase));
    const float* ch[] = { x.data(), x.data() };
    m.process (ch, 2, (int) x.size());
}
int main()
{
    auto m = std::make_unique<Meters>();
    const double a = std::pow (10.0, -23.0 / 20.0);
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        m->prepare (sr);
        feed (*m, sr, 1000, a, 10);
        check ("Integrated", m->integrated, -23, 0.1);
        check ("Short-term", m->shortTerm, -23, 0.1);
        check ("Momentary", m->momentary, -23, 0.1);
        check ("RMS", m->rms, -26.01, 0.05);
        check ("LRA", m->lra, 0, 0.1);
        feed (*m, sr, 1000, 0, 10);
        check ("Gating tras silencio", m->integrated, -23, 0.2);
        m->prepare (sr);
        feed (*m, sr, sr / 4, 1.0, 1, 0.785398163);
        check ("Sample Peak fs/4", m->samplePeak, -3.01, 0.05);
        check ("True Peak fs/4", m->truePeak, 0, 0.3);
    }
    std::vector<std::complex<float>> d (1024);
    for (int i = 0; i < 1024; ++i) d[i] = { (float) std::sin (6.2831853 * 64 * i / 1024), 0 };
    Meters::fft (d);
    check ("FFT bin 64", std::abs (d[64]), 512, 0.5);
    // Informe de un archivo de 12 s y DR de una senoidal (0 dB)
    std::vector<float> x (48000 * 12);
    for (size_t i = 0; i < x.size(); ++i) x[i] = (float) (a * std::sin (6.283185307179586 * 1000 * i / 48000));
    Offline off (48000);
    off.add (x.data(), x.data(), (int) x.size(), 2);
    const auto r = off.finish ("seno.wav", 24, false);
    check ("Informe LUFS", std::stod (r[4].second), -23, 0.1);
    check ("Informe DR seno", std::stod (r[10].second), 0, 0.1);
    check ("Comparacion A=B", compare (r, r)[4].second.find ("+0.00") != std::string::npos, 1, 0);
    // Un pico de una sola muestra no se puede perder
    m->prepare (48000);
    for (auto& b : m->burst) b = 0.0f;
    std::vector<float> spike (48000, 0.0f);
    spike[12345] = 0.9f;
    const float* two[] = { spike.data(), spike.data() };
    m->process (two, 2, 48000);
    check ("Pico de 1 muestra", m->burst[0].load(), 0.9, 0.001);
    std::printf ("Fallos: %d\n", fails);
    return fails != 0;
}
