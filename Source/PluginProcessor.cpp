#include "PluginEditor.h"

AnalyzerProcessor::AnalyzerProcessor()
    : AudioProcessor (BusesProperties()
          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
          .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    formats.registerBasicFormats();
    loadPrefs();
}

bool AnalyzerProcessor::loadFile (const juce::File& f)
{
    auto* r = formats.createReaderFor (f);
    if (r == nullptr) return false;
    transport.stop();
    transport.setSource (nullptr);
    const double rate = r->sampleRate;
    source = std::make_unique<juce::AudioFormatReaderSource> (r, true);
    if (! reader.isThreadRunning()) reader.startThread();
    transport.setSource (source.get(), 32768, &reader, rate);
    fileName = f.getFileName();
    meters.resetRequest = true;
    return true;
}

bool AnalyzerProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet();
    return in == l.getMainOutputChannelSet()
        && (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo());
}

bool AnalyzerProcessor::loadReference (const juce::File& f)
{
    std::unique_ptr<juce::AudioFormatReader> in (formats.createReaderFor (f));
    const double rate = getSampleRate();
    if (in == nullptr || rate <= 0 || in->lengthInSamples < in->sampleRate
        || in->lengthInSamples > in->sampleRate * 600) return false;
    const int len = (int) in->lengthInSamples, channels = juce::jmin (2, (int) in->numChannels);
    juce::AudioBuffer<float> raw (channels, len + 16);
    raw.clear();
    in->read (&raw, 0, len, 0, true, true);
    const double ratio = in->sampleRate / rate;
    juce::AudioBuffer<float> out (channels, (int) (len / ratio));
    for (int ch = 0; ch < channels; ++ch)
    {
        juce::LagrangeInterpolator resampler;
        resampler.process (ratio, raw.getReadPointer (ch), out.getWritePointer (ch), out.getNumSamples());
    }
    auto meter = std::make_unique<Meters>();
    meter->prepare (rate);
    meter->process (out.getArrayOfReadPointers(), channels, out.getNumSamples());

    const int N = Meters::fftSize;
    std::vector<std::complex<float>> data ((size_t) N);
    std::vector<double> power ((size_t) N, 0.0);
    int windows = 0;
    for (int start = 0; start + N <= out.getNumSamples(); start += N, ++windows)
    {
        for (int i = 0; i < N; ++i)
        {
            const float w = 0.5f - 0.5f * std::cos (6.2831853f * (float) i / (float) N);
            data[(size_t) i] = { w * out.getSample (0, start + i), w * out.getSample (channels - 1, start + i) };
        }
        Meters::fft (data);
        for (size_t i = 0; i < data.size(); ++i) power[i] += 0.25 * (std::norm (data[i]) + std::norm (data[(data.size() - i) % data.size()]));
    }
    if (windows == 0) return false;
    refSpec.assign ((size_t) N, {});
    for (size_t i = 0; i < refSpec.size(); ++i) refSpec[i] = { (float) std::sqrt (power[i] / windows), 0.0f };
    refLufs = meter->integrated;
    refPeak = out.getMagnitude (0, out.getNumSamples());
    refRate = rate;
    const juce::SpinLock::ScopedLockType lock (refLock);
    ref = std::move (out);
    refPos = 0;
    return true;
}

juce::AudioProcessorEditor* AnalyzerProcessor::createEditor() { return new AnalyzerEditor (*this); }

void AnalyzerProcessor::getStateInformation (juce::MemoryBlock& data)
{
    juce::MemoryOutputStream out (data, false);
    out.writeInt (width);
    out.writeInt (height);
    out.writeInt (tab);
    out.writeInt (specMode);
    out.writeInt (specTilt);
    out.writeInt (target);
}

void AnalyzerProcessor::setStateInformation (const void* data, int size)
{
    if (size < 12) return;
    juce::MemoryInputStream in (data, (size_t) size, false);
    width  = juce::jlimit (960, 1920, in.readInt());
    height = juce::jlimit (560, 1120, in.readInt());
    tab    = juce::jlimit (0, 9, in.readInt());
    if (size >= 20)
    {
        specMode = juce::jlimit (0, 4, in.readInt());
        specTilt = juce::jlimit (0, 3, in.readInt());
    }
    if (size >= 24) target = juce::jlimit (0, 10, in.readInt());
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new AnalyzerProcessor(); }
