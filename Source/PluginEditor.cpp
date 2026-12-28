#include "PluginEditor.h"

AnalyzerEditor::AnalyzerEditor (AnalyzerProcessor& p) : AudioProcessorEditor (p), processor (p), spectrum (p.meters, p), scope (p.meters), fileBar (p)
{
    addAndMakeVisible (fileBar);
    addChildComponent (fileBar.view);
    addChildComponent (scope);
    addChildComponent (spectrum);
    addAndMakeVisible (resetButton);
    resetButton.onClick = [this] { processor.meters.resetRequest = true; };
    int i = 0;
    for (auto* name : { "ANALYZER", "SPECTRUM", "LOUDNESS", "METERS", "STEREO",
                        "CORRELATION", "DYNAMICS", "QUALITY", "SETTINGS" })
    {
        auto* b = tabs.add (new juce::TextButton (name));
        b->setColour (juce::TextButton::buttonColourId, juce::Colour (0xff141416));
        b->setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff8f0d12));
        b->onClick = [this, i] { selectTab (i); };
        addAndMakeVisible (b);
        ++i;
    }

    auto add = [this] (const char* t, juce::StringArray rows) { addChildComponent (panels.add (new Panel (t, rows))); };
    add ("LUFS / LOUDNESS", { "Integrated", "Short-Term", "Momentary", "True Peak", "LRA", "PLR" }); // 0
    add ("SPECTRUM ANALYZER", { "FFT" });                                             // 1
    add ("LEVEL METER", { "RMS", "Sample Peak", "True Peak", "Crest Factor" });                      // 2
    add ("STEREO FIELD", { "Stereo Width", "Balance L/R" });                                         // 3
    add ("PHASE CORRELATION", { "Correlacion", "Compatibilidad mono" });                             // 4
    add ("DYNAMICS", { "Dynamic Range", "Crest Factor", "LRA" });                                    // 5
    add ("QUALITY", { "THD+N", "Noise Floor", "SNR", "Clipping" });                                  // 6
    add ("FORMATO", { "Sample Rate", "Canales", "Bit Depth" });                                      // 7
    add ("SETTINGS", { "Tamano: arrastra la esquina", "Audio (Standalone): boton Options" });        // 8

    setResizable (true, true);
    setResizeLimits (960, 560, 1920, 1120);
    setSize (processor.width, processor.height);
    selectTab (processor.tab);
    timerCallback();
    startTimerHz (20);
}

void AnalyzerEditor::selectTab (int index)
{
    processor.tab = index;
    for (int i = 0; i < tabs.size(); ++i)
        tabs[i]->setToggleState (i == index, juce::dontSendNotification);
    resized();
}

void AnalyzerEditor::timerCallback()
{
    auto& m = processor.meters;
    auto f = [] (float v, const char* unit)
    {
        return v <= Meters::none ? juce::String() : juce::String (v, 1) + " " + unit;
    };
    auto diff = [] (float a, float b) { return a <= Meters::none || b <= Meters::none ? Meters::none : a - b; };
    auto set = [this] (int i, juce::StringArray rows)
    {
        if (panels[i]->rows != rows) { panels[i]->rows = rows; panels[i]->repaint(); }
    };
    const float tp = m.truePeak, sp = m.samplePeak, in = m.integrated;
    const auto crest = f (diff (sp, m.avgRms), "dB"), range = f (m.lra, "LU");
    set (0, { "Integrated|" + f (in, "LUFS"), "Short-Term|" + f (m.shortTerm, "LUFS"),
              "Momentary|" + f (m.momentary, "LUFS"), "True Peak max|" + f (tp, "dBTP"),
              "LRA|" + range, "PLR|" + f (diff (tp, in), "dB") });
    set (2, { "RMS|" + f (m.rms, "dBFS"), "Sample Peak max|" + f (sp, "dBFS"),
              "True Peak max|" + f (tp, "dBTP"), "Crest Factor|" + crest });
    const auto a = scope.update (processor.getSampleRate());
    auto num = [] (bool ok, double v, const char* u) { return ok ? juce::String (v, 2) + " " + u : juce::String(); };
    set (4, { "Correlacion|" + num (a.stereo, a.corr, ""), "Stereo Width (S/(M+S))|" + num (a.signal, a.width, "%"),
              "Balance (+ der.)|" + num (a.stereo, a.balance, "dB"), "Cambio en mono|" + num (a.signal, a.monoLoss, "dB") });
    set (5, { "DR (estilo TT)|" + f (m.dr, "dB"), "Crest Factor|" + crest, "LRA|" + range });
    set (6, { "THD|" + num (a.tone, a.thd, "%"), "THD+N|" + num (a.tone, a.thdn, "%"), "Noise Floor", "SNR", "Clipping (muestras)|" + juce::String (m.clips.load()) });
    const double sr = processor.getSampleRate();
    set (7, { "Sample Rate|" + (sr > 0 ? juce::String ((int) sr) + " Hz" : juce::String()),
              "Canales|" + juce::String (processor.getTotalNumInputChannels()), "Bit Depth" });
    if (spectrum.isVisible()) spectrum.repaint();
}

void AnalyzerEditor::resized()
{
    processor.width = getWidth();
    processor.height = getHeight();

    auto area = getLocalBounds().reduced (8);
    area.removeFromTop (64);
    auto bar = area.removeFromTop (36);
    for (int i = 0; i < tabs.size(); ++i)
        tabs[i]->setBounds (bar.removeFromLeft (bar.getWidth() / (tabs.size() - i)).reduced (2));
    area.removeFromBottom (26);

    for (auto* p : panels) p->setVisible (false);
    fileBar.setBounds (8, getHeight() - 32, getWidth() - 132, 24);
    fileBar.view.setBounds (getLocalBounds().reduced (60, 120));
    spectrum.setVisible (false);
    scope.setVisible (false);
    resetButton.setBounds (getWidth() - 118, getHeight() - 32, 110, 24);
    auto place = [this] (int i, juce::Rectangle<int> r)
    {
        juce::Component* view = panels[i];
        if (i == 1) view = &spectrum;
        if (i == 3) view = &scope;
        view->setBounds (r);
        view->setVisible (true);
    };

    if (processor.tab == 0)
    {
        auto top = area.removeFromTop (area.getHeight() * 58 / 100);
        place (0, top.removeFromLeft (top.getWidth() / 4));
        place (2, top.removeFromRight (top.getWidth() / 4));
        place (1, top);
        const int order[] = { 3, 4, 5, 6, 7 };
        for (int i = 0; i < 5; ++i)
            place (order[i], area.removeFromLeft (area.getWidth() / (5 - i)));
    }
    else
    {
        // pestana -> panel
        const int map[] = { 0, 1, 0, 2, 3, 4, 5, 6, 8 };
        place (map[processor.tab], area);
    }
}

void AnalyzerEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff050506));
    auto area = getLocalBounds().reduced (8);
    auto header = area.removeFromTop (64);

    auto text = [&g] (const char* s, juce::Rectangle<int> r, float size, juce::Colour c, juce::Justification j)
    {
        g.setColour (c);
        g.setFont (juce::FontOptions (size, juce::Font::bold));
        g.drawText (juce::String::fromUTF8 (s), r, j);
    };
    auto title = header;
    text ("DJ JHOON", title.removeFromTop (38), 34.0f, juce::Colours::white, juce::Justification::centredLeft);
    text ("AUDIO ANALYZER PRO", title, 18.0f, juce::Colour (0xffff2a2a), juce::Justification::centredLeft);
    text ("BERMAN RECORD", header, 22.0f, juce::Colours::silver, juce::Justification::centred);
    text ("MIDE • ANALIZA • MEZCLA • MEJORA", header, 14.0f, juce::Colours::silver, juce::Justification::centredRight);
    text ("",
          area.removeFromBottom (26), 12.0f, juce::Colours::orange, juce::Justification::centred);

    g.setColour (juce::Colour (0xffb3121a));
    g.fillRect (8, 72, getWidth() - 16, 2);
}
