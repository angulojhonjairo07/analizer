#pragma once
#include <juce_audio_utils/juce_audio_utils.h>

struct Look : public juce::LookAndFeel_V4
{
    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override
    {
        const auto r = b.getLocalBounds().toFloat().reduced (1.0f);
        const bool on = b.getToggleState() || down;
        g.setGradientFill (juce::ColourGradient (juce::Colour (on ? 0xffa3101a : over ? 0xff35353c : 0xff242429), 0.0f, 0.0f,
                                                 juce::Colour (on ? 0xff33040a : 0xff09090b), 0.0f, r.getBottom(), false));
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (juce::Colour (on ? 0xffff2a2a : 0xff77777f));
        g.drawRoundedRectangle (r, 5.0f, on ? 2.0f : 1.0f);
    }
};
