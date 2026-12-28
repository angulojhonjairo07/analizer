#pragma once
#include "../PluginProcessor.h"

// Ultimos 60 s de Short-Term (cian) y Momentary (rojo)
struct History : public juce::Component
{
    explicit History (Meters& m) : meters (m) { s.fill (Meters::none); mo.fill (Meters::none); }

    void tick()
    {
        if (++count < 5) return;
        count = 0;
        s[(size_t) pos] = meters.shortTerm;
        mo[(size_t) pos] = meters.momentary;
        pos = (pos + 1) % (int) s.size();
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colour (0xff0c0c0e));
        const auto a = getLocalBounds().toFloat().reduced (34.0f, 22.0f);
        g.setColour (juce::Colours::white);
        g.drawText ("HISTORIAL 60 s  (cian: Short-Term, rojo: Momentary)", 10, 2, getWidth() - 20, 18, juce::Justification::left);
        for (int l = 0; l >= -40; l -= 10)
        {
            const float y = a.getY() - a.getHeight() * (float) l / 40.0f;
            g.setColour (juce::Colour (0xff333338));
            g.drawHorizontalLine ((int) y, a.getX(), a.getRight());
            g.setColour (juce::Colours::grey);
            g.drawText (juce::String (l), 2, (int) y - 7, 30, 14, juce::Justification::right);
        }
        auto draw = [&] (const std::array<float, 240>& v, juce::Colour c)
        {
            g.setColour (c);
            for (int i = 0; i < 240; ++i)
            {
                const float x = v[(size_t) ((pos + i) % 240)];
                if (x > -40.0f)
                    g.fillRect (a.getX() + a.getWidth() * (float) i / 240.0f,
                                a.getY() - a.getHeight() * juce::jmin (0.0f, x) / 40.0f, 3.0f, 3.0f);
            }
        };
        draw (mo, juce::Colour (0xffff2a2a));
        draw (s, juce::Colour (0xff35d6ff));
    }

    Meters& meters;
    std::array<float, 240> s {}, mo {};
    int pos = 0, count = 0;
};
