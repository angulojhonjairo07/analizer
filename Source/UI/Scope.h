#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "../DSP/Stereo.h"

struct Scope : public juce::Component
{
    explicit Scope (Meters& m) : meters (m) {}

    Analysis update (double sr, float k)
    {
        const int N = Meters::fftSize, start = meters.ringPos.load();
        for (int i = 0; i < N; ++i)
        {
            L[(size_t) i] = meters.ringL[(size_t) ((start + i) % N)].load();
            R[(size_t) i] = meters.ringR[(size_t) ((start + i) % N)].load();
        }
        const Analysis before = last;
        last = analyze (L.data(), R.data(), sr, spec);
        const auto raw = last.bands;
        // Las lecturas usan un promedio FIJO: no cambian con la velocidad
        if (before.signal && last.signal)
        {
            auto soft = [] (double& now, double old, double amount) { if (now > -999 && old > -999) now = old + amount * (now - old); };
            soft (last.corr, before.corr, 0.12); soft (last.width, before.width, 0.12);
            soft (last.balance, before.balance, 0.12); soft (last.monoLoss, before.monoLoss, 0.12);
            for (size_t i = 0; i < 7; ++i) soft (last.bands[i], before.bands[i], 0.05);
            for (size_t i = 0; i < 4; ++i)
            {
                soft (last.band4[i], before.band4[i], 0.05);
                if (last.has4[i] && before.has4[i]) soft (last.corr4[i], before.corr4[i], 0.12);
            }
        }
        // Barras del EQ: suben al instante, la velocidad solo cambia la caida
        for (size_t i = 0; i < 7; ++i)
        {
            const double now = juce::jmax (-90.0, raw[i]);
            eq[i] = now > eq[i] ? now : eq[i] + k * (now - eq[i]);
        }
        // THD solo con un tono quieto durante 1 s (20 lecturas)
        const bool same = last.tone && std::abs (last.hz - hz) < 0.5 && std::abs (last.level - level) < 0.1;
        stable = same ? stable + 1 : 0;
        hz = last.hz; level = last.level;
        last.tone = stable >= 20;
        history[(size_t) pos] = (float) last.corr;
        pos = (pos + 1) % (int) history.size();
        repaint();
        return last;
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colour (0xff0c0c0e));
        auto area = getLocalBounds().reduced (8);
        g.setColour (juce::Colours::white);
        g.drawText ("STEREO / CORRELACION / EQ", area.removeFromTop (18), juce::Justification::left);
        auto corr = area.removeFromBottom (area.getHeight() / 4).toFloat();
        auto gonio = area.removeFromLeft (area.getWidth() / 2).toFloat();

        const float r = juce::jmin (gonio.getWidth(), gonio.getHeight()) * 0.48f;
        g.setColour (juce::Colour (0xff444449));
        g.drawEllipse (gonio.getCentreX() - r, gonio.getCentreY() - r, 2 * r, 2 * r, 1.0f);
        g.setColour (juce::Colour (0xaaff2a2a));
        for (size_t i = 0; i < L.size(); i += 8)
            g.fillRect (gonio.getCentreX() + r * juce::jlimit (-0.7f, 0.7f, (R[i] - L[i]) * 0.5f),
                        gonio.getCentreY() - r * juce::jlimit (-0.7f, 0.7f, (R[i] + L[i]) * 0.5f), 1.5f, 1.5f);

        const float bw = (float) area.getWidth() / 7.0f;
        const char* names[] = { "20", "60", "250", "500", "2k", "4k", "6k" };
        g.setFont (juce::FontOptions (10.0f));
        for (int i = 0; i < 7; ++i)
        {
            auto col = juce::Rectangle<float> ((float) area.getX() + bw * (float) i, (float) area.getY(), bw, (float) area.getHeight()).reduced (2.0f);
            g.setColour (juce::Colours::silver);
            g.drawText (names[i], col.removeFromBottom (12.0f), juce::Justification::centred);
            const float h = col.getHeight() * juce::jlimit (0.0f, 1.0f, (float) (last.bands[(size_t) i] + 72.0) / 72.0f);
            g.setColour (juce::Colour (0xff25d366));
            g.fillRect (col.removeFromBottom (h));
        }

        g.setColour (juce::Colour (0xff444449));
        g.drawRect (corr);
        g.drawHorizontalLine ((int) corr.getCentreY(), corr.getX(), corr.getRight());
        const int n = (int) history.size();
        for (int i = 0; i < n; ++i)
        {
            const float v = history[(size_t) ((pos + i) % n)];
            g.setColour (v > 0.5f ? juce::Colours::limegreen : v >= 0.0f ? juce::Colours::yellow : juce::Colours::red);
            g.fillRect (corr.getX() + corr.getWidth() * (float) i / (float) n,
                        corr.getCentreY() - v * corr.getHeight() * 0.48f, 2.0f, 2.0f);
        }
    }

    Meters& meters;
    Analysis last;
    std::array<double, 7> eq { -90, -90, -90, -90, -90, -90, -90 };
    std::vector<float> L = std::vector<float> (Meters::fftSize), R = L;
    std::vector<std::complex<float>> spec = std::vector<std::complex<float>> (Meters::fftSize);
    std::array<float, 200> history {};
    int pos = 0, stable = 0;
    double hz = 0, level = 0;
};
