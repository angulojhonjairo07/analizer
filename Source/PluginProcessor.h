#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "DSP/Meters.h"

class AnalyzerProcessor : public juce::AudioProcessor
{
public:
    AnalyzerProcessor();

    void prepareToPlay (double sr, int block) override { meters.prepare (sr);
        if (refRate > 0 && refRate != sr) { useRef = false; ref.setSize (0, 0); refSpec.clear(); refRate = 0; }
        transport.prepareToPlay (block, sr); }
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
        if (useRef && ! isNonRealtime())  // B: suena la referencia; se sigue midiendo la mezcla
        {
            const juce::SpinLock::ScopedTryLockType lock (refLock);
            if (lock.isLocked() && ref.getNumSamples() > 0)
            {
                const float gain = refGain;
                const int total = ref.getNumSamples();
                const int from = juce::jlimit (0, total - 1, (int) (loopStart * total));
                const int to = juce::jlimit (from + 1, total, (int) (loopEnd * total));
                for (int i = 0; i < b.getNumSamples(); ++i)
                {
                    if (refPos < from || refPos >= to) refPos = from;
                    for (int c = 0; c < b.getNumChannels(); ++c)
                        b.setSample (c, i, gain * ref.getSample (juce::jmin (c, ref.getNumChannels() - 1), refPos));
                    ++refPos;
                }
                return;
            }
        }
        // Escucha: se mide antes, la medicion no cambia
        const int how = monitor;  // 0 estereo, 1 mono, 2 L, 3 R, 4 mid, 5 side, 6 invertir R
        if (how != 0 && ! isNonRealtime() && b.getNumChannels() > 1)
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
    bool loadReference (const juce::File&);
    juce::AudioBuffer<float> ref;
    juce::SpinLock refLock;
    int refPos = 0;
    double refRate = 0;
    std::atomic<bool> useRef { false };
    std::atomic<float> refGain { 1.0f };
    float refLufs = Meters::none, refPeak = 0.0f;
    std::vector<std::complex<float>> refSpec;  // solo hilo de interfaz

    std::atomic<float> loopStart { 0.0f }, loopEnd { 1.0f };
    float specCal = 5.0f;
    int genre = 0;  // perfil de la guia de 4 bandas
    int speed = 1;  // 0 muy lenta, 1 lenta, 2 media, 3 rapida
    float smoothing() const  // fraccion por cuadro, a 20 cuadros/s
    {
        const float tau[] = { 2.0f, 1.0f, 0.45f, 0.12f };
        return 1.0f - std::exp (-0.05f / tau[juce::jlimit (0, 3, speed)]);
    }  // dB solo de dibujo
    static juce::PropertiesFile::Options prefsOptions()
    {
        juce::PropertiesFile::Options o;
        o.applicationName = "AudioAnalyzerPro";
        o.folderName = "DJ JHOON";
        o.filenameSuffix = ".settings";
        o.osxLibrarySubFolder = "Application Support";
        return o;
    }
    void loadPrefs()
    {
        juce::PropertiesFile f (prefsOptions());
        width = f.getIntValue ("width", width);
        height = f.getIntValue ("height", height);
        tab = f.getIntValue ("tab", tab);
        specMode = f.getIntValue ("mode", specMode);
        specTilt = f.getIntValue ("tilt", specTilt);
        target = f.getIntValue ("target", target);
        specCal = (float) f.getDoubleValue ("cal", specCal);
        speed = f.getIntValue ("speed", speed);
        genre = f.getIntValue ("genre", genre);
    }
    void savePrefs()
    {
        juce::PropertiesFile f (prefsOptions());
        f.setValue ("width", width); f.setValue ("height", height); f.setValue ("tab", tab);
        f.setValue ("mode", specMode); f.setValue ("tilt", specTilt);
        f.setValue ("target", target); f.setValue ("cal", (double) specCal); f.setValue ("speed", speed); f.setValue ("genre", genre);
        f.saveIfNeeded();
    }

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
