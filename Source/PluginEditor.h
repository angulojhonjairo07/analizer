#pragma once
#include "PluginProcessor.h"
#include "UI/Panel.h"
#include "UI/Spectrum.h"

class AnalyzerEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit AnalyzerEditor (AnalyzerProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void selectTab (int);

    AnalyzerProcessor& processor;
    juce::OwnedArray<juce::TextButton> tabs;
    juce::OwnedArray<Panel> panels;
    Spectrum spectrum;
    juce::TextButton resetButton { "REINICIAR" };
};
