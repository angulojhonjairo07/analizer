#pragma once
#include <juce_audio_utils/juce_audio_utils.h>

struct Panel : public juce::Component
{
    Panel (juce::String t, juce::StringArray r) : title (std::move (t)), rows (std::move (r)) {}

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat().reduced (3.0f);
        g.setGradientFill ({ juce::Colour (0xff17171a), 0, 0,
                             juce::Colour (0xff08080a), 0, b.getBottom(), false });
        g.fillRoundedRectangle (b, 7.0f);
        g.setColour (juce::Colour (0xff6b6b72));
        g.drawRoundedRectangle (b, 7.0f, 1.0f);

        auto area = getLocalBounds().reduced (12, 8);
        auto head = area.removeFromTop (22);
        g.setColour (juce::Colour (0xffff2a2a));
        g.fillEllipse ((float) head.getX(), (float) head.getCentreY() - 4.0f, 8.0f, 8.0f);
        g.setColour (juce::Colours::white);
        g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        g.drawText (title, head.withTrimmedLeft (14), juce::Justification::centredLeft);

        const int h = juce::jmin (34, area.getHeight() / juce::jmax (1, rows.size()));
        g.setFont (juce::FontOptions (juce::jlimit (10.0f, 15.0f, (float) h * 0.7f)));
        for (auto& row : rows)
        {
            auto line = area.removeFromTop (h);
            g.setColour (juce::Colours::lightgrey);
            g.drawText (row.upToFirstOccurrenceOf ("|", false, false), line, juce::Justification::centredLeft);
            const auto value = row.fromFirstOccurrenceOf ("|", false, false);
            g.setColour (value.isEmpty() ? juce::Colours::grey : juce::Colour (0xff35d6ff));
            g.drawText (value.isEmpty() ? juce::String ("N/A") : value, line, juce::Justification::centredRight);
        }
    }

    juce::String title;
    juce::StringArray rows;  // "Nombre|valor"; sin valor se muestra N/A
};
