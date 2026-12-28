#pragma once
#include "../PluginProcessor.h"
#include "../DSP/Advisor.h"
#include "Scope.h"

class Help : public juce::Component
{
public:
    Help (AnalyzerProcessor& p, Scope& sc) : processor (p), scope (sc)
    {
        for (int i = 0; i < 11; ++i) platform.addItem (targets[i].name, i + 1);
        platform.setSelectedId (p.target + 1, juce::dontSendNotification);
        platform.onChange = [this] { processor.target = platform.getSelectedId() - 1; update(); };
        text.setMultiLine (true);
        text.setReadOnly (true);
        text.setFont (juce::Font (juce::FontOptions (16.0f)));
        addAndMakeVisible (platform);
        addAndMakeVisible (text);
    }

    void resized() override
    {
        auto r = getLocalBounds();
        platform.setBounds (r.removeFromTop (30).removeFromLeft (240));
        text.setBounds (r.withTrimmedTop (6));
    }

    void update()
    {
        auto& m = processor.meters;
        Metrics x;
        x.lufs = m.integrated; x.tp = m.truePeak; x.clips = m.clips;
        if (x.lufs > -999 && x.tp > -999) x.plr = x.tp - x.lufs;
        if (scope.last.signal)
        {
            x.corr = scope.last.stereo ? scope.last.corr : 1.0;
            x.monoLoss = scope.last.monoLoss;
            x.balance = scope.last.stereo ? scope.last.balance : 0.0;
            x.bands = scope.last.bands;
        }
        juce::String s = juce::String::fromUTF8 (advise (x, processor.target).c_str());
        const int count = processor.markCount;
        if (count > 0)
        {
            s << juce::String::fromUTF8 ("\nMOMENTOS CON PICOS SOBRE -1 dBFS (min:seg de la canción):\n");
            for (int i = 0; i < juce::jmin (count, 32); ++i)
            {
                const int sec = (int) processor.marks[(size_t) i];
                s << sec / 60 << ":" << juce::String (sec % 60).paddedLeft ('0', 2) << "   ";
            }
        }
        if (s != text.getText()) text.setText (s, false);
    }

private:
    AnalyzerProcessor& processor;
    Scope& scope;
    juce::ComboBox platform;
    juce::TextEditor text;
};
