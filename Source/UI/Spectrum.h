#pragma once
#include "../PluginProcessor.h"
#include "../DSP/Bands.h"

class Spectrum : public juce::Component
{
public:
    explicit Spectrum (AnalyzerProcessor& p) : processor (p)
    {
        mode.addItemList ({ "1/1 octava", "1/3 octava", "1/6 octava", "1/12 octava", "Linea FFT" }, 1);
        tilt.addItemList ({ "Sin inclinar", "1.5 dB/oct", "3 dB/oct", "4.5 dB/oct" }, 1);
        mode.setSelectedId (p.specMode + 1, juce::dontSendNotification);
        tilt.setSelectedId (p.specTilt + 1, juce::dontSendNotification);
        mode.onChange = [this] { processor.specMode = mode.getSelectedId() - 1; shown.clear(); update(); };
        tilt.onChange = [this] { processor.specTilt = tilt.getSelectedId() - 1; shown.clear(); update(); };
        for (int v = 0; v <= 12; ++v) cal.addItem ("Cal +" + juce::String (v), v + 1);
        speed.addItemList ({ "Muy lenta", "Lenta", "Media", "Rapida" }, 1);
        cal.setSelectedId (juce::roundToInt (p.specCal) + 1, juce::dontSendNotification);
        speed.setSelectedId (p.speed + 1, juce::dontSendNotification);
        cal.onChange = [this] { processor.specCal = (float) (cal.getSelectedId() - 1); shown.clear(); update(); };
        speed.onChange = [this] { processor.speed = speed.getSelectedId() - 1; };
        addAndMakeVisible (cal);
        addAndMakeVisible (speed);
        hold.onClick = [this] { repaint(); };
        for (juce::Component* c : { (juce::Component*) &mode, (juce::Component*) &tilt, (juce::Component*) &hold, (juce::Component*) &freeze })
            addAndMakeVisible (c);
        hold.setClickingTogglesState (true);
        freeze.setClickingTogglesState (true);
    }

    void resized() override
    {
        auto top = getLocalBounds().removeFromTop (26).reduced (4, 2);
        freeze.setBounds (top.removeFromRight (68));
        hold.setBounds (top.removeFromRight (48));
        for (auto* box : { &speed, &cal, &tilt, &mode })
            box->setBounds (top.removeFromRight (box == &cal ? 74 : box == &speed ? 86 : 92).reduced (2, 0));
    }

    void update()
    {
        const double sr = processor.getSampleRate();
        if (sr <= 0 || freeze.getToggleState()) return;
        auto& m = processor.meters;
        const int N = Meters::fftSize, pos = m.ringPos.load();
        const int fresh = lastPos < 0 ? 0 : juce::jmin ((pos - lastPos + N) % N, N - 2048);
        lastPos = pos;
        const int choice = juce::jlimit (0, 4, processor.specMode);
        const int perOctave[] = { 1, 3, 6, 12, 24 };
        const double step = 1.0 / perOctave[choice], half = std::pow (2.0, step / 2);
        const double slope = 1.5 * processor.specTilt;
        freq.clear();
        for (double f = choice == 0 ? 31.25 : 20.0; f <= 20000.0 && f < sr * 0.45; f *= std::pow (2.0, step))
            freq.push_back (f);
        steady.resize (freq.size());
        peakBands (m.ringL, m.ringR, pos, fresh, sr, freq, half, data, best, steady);
        auto shownDb = [&] (double p, double f, double extra)
        {
            const double db = p > 1e-12 ? 10.0 * std::log10 (p) + slope * std::log2 (f / 1000.0) + processor.specCal + extra : -90.0;
            return (float) juce::jlimit (-90.0, 0.0, db);
        };
        if (shown.size() != freq.size())
        {
            shown.assign (freq.size(), -90.0f); peaks = shown; average = shown; age.assign (freq.size(), 0);
        }
        other.clear();
        const float mix = m.integrated;
        const double offset = mix <= Meters::none || processor.refLufs <= Meters::none ? 0.0 : mix - processor.refLufs;
        for (size_t i = 0; i < freq.size(); ++i)
        {
            const float now = shownDb (best[i], freq[i], 0.0);
            // El pico sube al instante; la velocidad solo cambia la caida
            shown[i] = now > shown[i] ? now : shown[i] + processor.smoothing() * (now - shown[i]);
            if (now >= peaks[i] || (++age[i] > 40 && ! hold.getToggleState())) { peaks[i] = now; age[i] = 0; }
            average[i] += 0.02f * (shownDb (steady[i], freq[i], 0.0) - average[i]);
            if (! processor.refSpec.empty())
                other.push_back (shownDb (bandPower (processor.refSpec, freq[i] / half, freq[i] * half, sr / N)
                                          * 4.0 / (N * 0.375 * N), freq[i], offset));
        }
        repaint();
    }

    void mouseDoubleClick (const juce::MouseEvent&) override { shown.clear(); peaks.clear(); freeze.setToggleState (false, juce::dontSendNotification); update(); }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colour (0xff0c0c0e));
        auto area = getLocalBounds().toFloat().reduced (8.0f, 6.0f);
        area.removeFromTop (24.0f);
        area.removeFromBottom (14.0f);
        area.removeFromLeft (26.0f);
        g.setColour (juce::Colours::white);
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText ("SPECTRUM", 10, 4, 70, 20, juce::Justification::centredLeft);
        g.setFont (juce::FontOptions (10.0f));
        auto yOf = [&] (float d) { return area.getY() - area.getHeight() * juce::jlimit (-45.0f, 0.0f, d) / 45.0f; };
        for (int d = 0; d >= -45; d -= 5)
        {
            g.setColour (juce::Colour (0xff2c2c31));
            g.drawHorizontalLine ((int) yOf ((float) d), area.getX(), area.getRight());
            g.setColour (juce::Colours::grey);
            g.drawText (juce::String (d), 4, (int) yOf ((float) d) - 6, 26, 12, juce::Justification::centredLeft);
        }
        if (shown.empty()) return;
        auto xOf = [&] (double f) { return area.getX() + area.getWidth() * (float) (std::log10 (f / 20.0) / 3.0); };
        for (int f : { 31, 63, 125, 250, 500, 1000, 2000, 4000, 8000, 16000 })
            g.drawText (f < 1000 ? juce::String (f) : juce::String (f / 1000) + "k",
                        (int) xOf (f) - 18, (int) area.getBottom() + 2, 36, 12, juce::Justification::centred);

        const juce::ColourGradient fill (juce::Colour (0xffffb020), 0.0f, area.getY(), juce::Colour (0xffb00010), 0.0f, area.getBottom(), false);
        const bool line = processor.specMode == 4;
        const float width = area.getWidth() / (float) shown.size();
        juce::Path path;
        for (size_t i = 0; i < shown.size(); ++i)
        {
            // barras del mismo ancho, repartidas en todo el panel
            const float x = line ? xOf (freq[i]) : area.getX() + width * (float) i;
            if (line)
            {
                if (i == 0) path.startNewSubPath (x, yOf (shown[i])); else path.lineTo (x, yOf (shown[i]));
                continue;
            }
            g.setGradientFill (fill);
            g.fillRect (x + 1.0f, yOf (shown[i]), juce::jmax (1.0f, width - 2.0f), area.getBottom() - yOf (shown[i]));
            {
                g.setColour (juce::Colours::white);
                g.fillRect (x + 1.0f, yOf (peaks[i]), juce::jmax (1.0f, width - 2.0f), 2.0f);
            }
        }
        if (other.size() == shown.size())
        {
            juce::Path mine;  // cian: promedio de tu mezcla, comparable con la referencia
            for (size_t i = 0; i < average.size(); ++i)
            {
                const float x = line ? xOf (freq[i]) : area.getX() + width * ((float) i + 0.5f);
                if (i == 0) mine.startNewSubPath (x, yOf (average[i])); else mine.lineTo (x, yOf (average[i]));
            }
            g.setColour (juce::Colour (0xff35d6ff));
            g.strokePath (mine, juce::PathStrokeType (2.0f));
            juce::Path curve;  // blanco: referencia al mismo volumen
            for (size_t i = 0; i < other.size(); ++i)
            {
                const float x = line ? xOf (freq[i]) : area.getX() + width * ((float) i + 0.5f);
                if (i == 0) curve.startNewSubPath (x, yOf (other[i])); else curve.lineTo (x, yOf (other[i]));
            }
            g.setColour (juce::Colours::white);
            g.strokePath (curve, juce::PathStrokeType (2.0f));
        }
        if (line)
        {
            g.setColour (juce::Colour (0xffffb020));
            g.strokePath (path, juce::PathStrokeType (1.5f));
        }
    }

private:
    AnalyzerProcessor& processor;
    juce::ComboBox mode, tilt, cal, speed;
    juce::TextButton hold { "PICOS" }, freeze { "CONGELAR" };
    std::vector<std::complex<float>> data = std::vector<std::complex<float>> (Meters::fftSize);
    std::vector<float> shown, peaks, other, average;
    std::vector<int> age;
    std::vector<double> best, steady;
    int lastPos = -1;
    std::vector<double> freq;
};
