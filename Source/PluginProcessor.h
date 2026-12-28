#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "DSP/Meters.h"

class AnalyzerProcessor : public juce::AudioProcessor
{
public:
    AnalyzerProcessor();

    void prepareToPlay (double sr, int block) override { meters.prepare (sr); transport.prepareToPlay (block, sr); }
    void releaseResources() override { transport.releaseResources(); }
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    // Paso directo: el buffer no se toca, latencia cero.
    void processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer&) override
    {
        if (transport.isPlaying())  // solo hay archivo en Standalone
        {
            juce::AudioSourceChannelInfo info (b);
            transport.getNextAudioBlock (info);
        }
        meters.process (b.getArrayOfReadPointers(), getTotalNumInputChannels(), b.getNumSamples());
        if (monoMonitor && b.getNumChannels() > 1)  // solo escucha; se mide antes
        {
            b.addFrom (0, 0, b, 1, 0, b.getNumSamples());
            b.applyGain (0, 0, b.getNumSamples(), 0.5f);
            b.copyFrom (1, 0, b, 0, 0, b.getNumSamples());
        }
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
    std::atomic<bool> monoMonitor { false };
    juce::AudioFormatManager formats;
    juce::TimeSliceThread reader { "lectura" };
    std::unique_ptr<juce::AudioFormatReaderSource> source;
    juce::AudioTransportSource transport;
    juce::String fileName;
    bool loadFile (const juce::File&);
    ~AnalyzerProcessor() override { transport.setSource (nullptr); reader.stopThread (2000); }

    int width = 1200, height = 700, tab = 0;
};
