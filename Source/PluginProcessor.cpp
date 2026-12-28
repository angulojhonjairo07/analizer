#include "PluginEditor.h"

AnalyzerProcessor::AnalyzerProcessor()
    : AudioProcessor (BusesProperties()
          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
          .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    formats.registerBasicFormats();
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
    if (size >= 24) target = juce::jlimit (0, 6, in.readInt());
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new AnalyzerProcessor(); }
