#include "PluginEditor.h"

AnalyzerProcessor::AnalyzerProcessor()
    : AudioProcessor (BusesProperties()
          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)) {}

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
}

void AnalyzerProcessor::setStateInformation (const void* data, int size)
{
    if (size < 12) return;
    juce::MemoryInputStream in (data, (size_t) size, false);
    width  = juce::jlimit (960, 1920, in.readInt());
    height = juce::jlimit (560, 1120, in.readInt());
    tab    = juce::jlimit (0, 8, in.readInt());
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new AnalyzerProcessor(); }
