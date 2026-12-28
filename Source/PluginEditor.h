#pragma once
#include "PluginProcessor.h"
#include "UI/Panel.h"
#include "UI/Spectrum.h"
#include "UI/Scope.h"
#include "UI/FileBar.h"
#include "UI/Look.h"
#include "UI/Dashboard.h"

class AnalyzerEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit AnalyzerEditor (AnalyzerProcessor&);
    ~AnalyzerEditor() override { setLookAndFeel (nullptr); }
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void selectTab (int);

    Look look;
    AnalyzerProcessor& processor;
    juce::OwnedArray<juce::TextButton> tabs;
    juce::OwnedArray<Panel> panels;
    Spectrum spectrum;
    Scope scope;
    FileBar fileBar;
    Dashboard dash;
    juce::TextButton resetButton { "REINICIAR" };
};
