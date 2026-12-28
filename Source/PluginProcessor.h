#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "DSP/Meters.h"

class AnalyzerProcessor : public juce::AudioProcessor
{
public:
    AnalyzerProcessor();

    void prepareToPlay (double sr, int) override { meters.prepare (sr); }
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    // Paso directo: el buffer no se toca, latencia cero.
    void processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer&) override
    {
        meters.process (b.getArrayOfReadPointers(), getTotalNumInputChannels(), b.getNumSamples());
    }
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override               { return true; }
    const juce::String getName() const override   { return "DJ JHOON AUDIO ANALYZER PRO"; }
    bool acceptsMidi() const override             { return false; }
    bool producesMidi() const override            { return false; }
    double getTailLengthSeconds() const override  { return 0.0; }
    int getNumPrograms() override                 { return 1; }
    int getCurrentProgram() override              { return 0; }
    void setCurrentProgram (int) override         {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    Meters meters;
    int width = 1200, height = 700, tab = 0;
};
