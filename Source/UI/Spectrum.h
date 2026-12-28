#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "../DSP/Meters.h"

struct Spectrum : public juce::Component
{
    Spectrum (Meters& m, const juce::AudioProcessor& p) : meters (m), processor (p) {}

    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colour (0xff0c0c0e));
        const auto area = getLocalBounds().toFloat().reduced (10.0f, 22.0f);
        const double sr = processor.getSampleRate();
        g.setColour (juce::Colours::white);
        g.drawText ("SPECTRUM  FFT 8192 Hann (dBFS)", getLocalBounds().removeFromTop (20).reduced (8, 0),
                    juce::Justification::centredLeft);
        if (sr <= 0) return;
        auto xOf = [&] (double f) { return area.getX() + area.getWidth() * (float) (std::log10 (f / 20.0) / 3.0); };
        auto yOf = [&] (double d) { return area.getY() + area.getHeight() * (float) (-d / 90.0); };
        g.setFont (juce::FontOptions (11.0f));
        for (int f : { 20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000 })
        {
            g.setColour (juce::Colour (0xff333338));
            g.drawVerticalLine ((int) xOf (f), area.getY(), area.getBottom());
            g.setColour (juce::Colours::grey);
            g.drawText (juce::String (f), (int) xOf (f) - 20, (int) area.getBottom() + 4, 40, 14, juce::Justification::centred);
        }
        for (int d = 0; d >= -90; d -= 18)
            g.drawText (juce::String (d), (int) area.getX(), (int) yOf (d) - 6, 30, 12, juce::Justification::left);

        const int N = Meters::fftSize, start = meters.ringPos.load();
        for (int i = 0; i < N; ++i)
        {
            const float hann = 0.5f - 0.5f * std::cos (6.2831853f * (float) i / (float) N);
            data[(size_t) i] = { meters.ring[(size_t) ((start + i) % N)].load() * hann, 0.0f };
        }
        Meters::fft (data);
        juce::Path path;
        for (float x = area.getX(); x <= area.getRight(); x += 2.0f)
        {
            const double t = (x - area.getX()) / area.getWidth();
            const int lo = juce::jlimit (1, N / 2 - 1, (int) (20.0 * std::pow (1000.0, t) * N / sr));
            const int hi = juce::jlimit (lo, N / 2 - 1, (int) (20.0 * std::pow (1000.0, t + 2.0 / area.getWidth()) * N / sr));
            float mag = 0.0f;
            for (int b = lo; b <= hi; ++b) mag = std::max (mag, std::abs (data[(size_t) b]));
            const float y = yOf (juce::jlimit (-90.0, 0.0, (double) juce::Decibels::gainToDecibels (mag * 4.0f / (float) N, -90.0f)));
            if (x <= area.getX()) path.startNewSubPath (x, y); else path.lineTo (x, y);
        }
        auto fill = path;
        fill.lineTo (area.getRight(), area.getBottom());
        fill.lineTo (area.getX(), area.getBottom());
        fill.closeSubPath();
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xeeff3a12), 0.0f, area.getY(),
                                                 juce::Colour (0x44800008), 0.0f, area.getBottom(), false));
        g.fillPath (fill);
        g.setColour (juce::Colour (0xffffb020));
        g.strokePath (path, juce::PathStrokeType (1.5f));
    }

    Meters& meters;
    const juce::AudioProcessor& processor;
    std::vector<std::complex<float>> data = std::vector<std::complex<float>> (Meters::fftSize);
};
