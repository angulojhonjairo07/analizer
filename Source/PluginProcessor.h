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
        if (meters.resetRequest) markCount = 0;
        markPeaks (b);
        meters.process (b.getArrayOfReadPointers(), getTotalNumInputChannels(), b.getNumSamples());
        // Escucha: se mide antes, la medicion no cambia
        const int how = monitor;  // 0 estereo, 1 mono, 2 L, 3 R, 4 mid, 5 side, 6 invertir R
        if (how != 0 && b.getNumChannels() > 1)
        {
            auto* l = b.getWritePointer (0);
            auto* r = b.getWritePointer (1);
            for (int i = 0; i < b.getNumSamples(); ++i)
            {
                const float x = l[i], y = r[i], m = 0.5f * (x + y), sd = 0.5f * (x - y);
                l[i] = how == 1 || how == 4 ? m : how == 2 ? x : how == 3 ? y : how == 5 ? sd : x;
                r[i] = how == 6 ? -y : how == 5 ? sd : l[i];
            }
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
    std::atomic<int> monitor { 0 };
    int specMode = 1, specTilt = 2, target = 0;
    std::array<std::atomic<float>, 32> marks {};
    std::atomic<int> markCount { 0 };
    void markPeaks (const juce::AudioBuffer<float>& b)
    {
        const int n = markCount;
        if (n >= 32 || b.getMagnitude (0, b.getNumSamples()) < 0.891f) return;
        double now = -1.0;
        if (transport.isPlaying()) now = transport.getCurrentPosition();
        else if (auto* head = getPlayHead())
            if (auto pos = head->getPosition())
                if (pos->getIsPlaying())
                    if (auto t = pos->getTimeInSeconds()) now = *t;
        if (now < 0) return;
        for (int i = 0; i < n; ++i)
            if (std::abs (marks[(size_t) i] - (float) now) < 2.0f) return;
        marks[(size_t) n] = (float) now;
        markCount = n + 1;
    }
    juce::AudioFormatManager formats;
    juce::TimeSliceThread reader { "lectura" };
    std::unique_ptr<juce::AudioFormatReaderSource> source;
    juce::AudioTransportSource transport;
    juce::String fileName;
    bool loadFile (const juce::File&);
    ~AnalyzerProcessor() override { transport.setSource (nullptr); reader.stopThread (2000); }

    int width = 1200, height = 700, tab = 0;
};
