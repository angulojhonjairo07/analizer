#pragma once
#include "../PluginProcessor.h"

struct Settings : public juce::Component
{
    explicit Settings (AnalyzerProcessor& p) : processor (p)
    {
        cal.setRange (0.0, 12.0, 0.5);
        cal.setValue (p.specCal, juce::dontSendNotification);
        cal.setTextValueSuffix (" dB");
        cal.onValueChange = [this] { processor.specCal = (float) cal.getValue(); };
        loop.setSliderStyle (juce::Slider::TwoValueHorizontal);
        loop.setRange (0.0, 1.0, 0.001);
        loop.setMinAndMaxValues (p.loopStart, p.loopEnd, juce::dontSendNotification);
        loop.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        loop.onValueChange = [this]
        {
            processor.loopStart = (float) loop.getMinValue();
            processor.loopEnd = (float) loop.getMaxValue();
            repaint();
        };
        addAndMakeVisible (cal);
        addAndMakeVisible (loop);
    }

    void resized() override
    {
        cal.setBounds (30, 70, getWidth() - 60, 34);
        loop.setBounds (30, 160, getWidth() - 60, 34);
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colour (0xff101013));
        g.setColour (juce::Colour (0xffff2a2a));
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (2.0f), 10.0f, 1.5f);
        auto line = [&] (const juce::String& s, int y, float size, juce::Colour c)
        {
            g.setColour (c);
            g.setFont (juce::FontOptions (size, juce::Font::bold));
            g.drawText (s, 30, y, getWidth() - 60, 24, juce::Justification::centredLeft);
        };
        const auto white = juce::Colours::white, grey = juce::Colours::silver;
        line ("CALIBRACION VISUAL DEL ESPECTRO", 42, 16.0f, white);
        const double len = processor.refRate > 0 ? processor.ref.getNumSamples() / processor.refRate : 0.0;
        auto at = [len] (float f) { const int s = (int) (f * len); return juce::String (s / 60) + ":" + juce::String (s % 60).paddedLeft ('0', 2); };
        line (len > 0 ? "PUNTOS A/B DE LA REFERENCIA:  A " + at (processor.loopStart) + "   B " + at (processor.loopEnd)
                      : juce::String ("PUNTOS A/B: carga primero una referencia"), 132, 16.0f, white);
        line ("Tamano de ventana: arrastra la esquina. Se guarda al cerrar.", 215, 14.0f, grey);
        line ("ACERCA DE", 265, 18.0f, juce::Colour (0xffff2a2a));
        line ("DJ JHOON AUDIO ANALYZER PRO  -  version 1.2", 292, 15.0f, white);
        line ("Creado por DJ JHOON  |  BERMAN RECORD  |  Uso personal", 316, 14.0f, grey);
        line ("Mide - Analiza - Mezcla - Mejora", 340, 14.0f, grey);
    }

    AnalyzerProcessor& processor;
    juce::Slider cal, loop;
};
