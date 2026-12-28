#include "PluginEditor.h"

AnalyzerEditor::AnalyzerEditor (AnalyzerProcessor& p) : AudioProcessorEditor (p), processor (p), spectrum (p), scope (p.meters), fileBar (p), dash (p, scope), history (p.meters), help (p, scope), settings (p)
{
    addChildComponent (settings);
    addChildComponent (help);
    addChildComponent (history);
    setLookAndFeel (&look);
    addChildComponent (dash);
    addAndMakeVisible (fileBar);
    addChildComponent (fileBar.view);
    addChildComponent (scope);
    addChildComponent (spectrum);
    addAndMakeVisible (resetButton);
    resetButton.onClick = [this] { processor.meters.resetRequest = true; };
    int i = 0;
    for (auto* name : { "ANALYZER", "SPECTRUM", "LOUDNESS", "METERS", "STEREO",
                        "CORRELATION", "DYNAMICS", "QUALITY", "SETTINGS", "AYUDA" })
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

    const int savedW = processor.width, savedH = processor.height;
    setResizable (true, true);
    setResizeLimits (960, 560, 1920, 1120);
    setSize (savedW, savedH);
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
    const auto a = scope.update (processor.getSampleRate(), processor.smoothing());
    auto num = [] (bool ok, double v, const char* u) { return ok ? juce::String (v, 2) + " " + u : juce::String(); };
    set (4, { "Correlacion|" + num (a.stereo, a.corr, ""), "Stereo Width (S/(M+S))|" + num (a.signal, a.width, "%"),
              "Balance (+ der.)|" + num (a.stereo, a.balance, "dB"), "Cambio en mono|" + num (a.signal, a.monoLoss, "dB") });
    set (5, { "DR (estilo TT)|" + f (m.dr, "dB"), "Crest Factor|" + crest, "LRA|" + range });
    set (6, { "THD|" + num (a.tone, a.thd, "%"), "THD+N|" + num (a.tone, a.thdn, "%"), "Noise Floor", "SNR", "Clipping (muestras)|" + juce::String (m.clips.load()) });
    const double sr = processor.getSampleRate();
    set (7, { "Sample Rate|" + (sr > 0 ? juce::String ((int) sr) + " Hz" : juce::String()),
              "Canales|" + juce::String (processor.getTotalNumInputChannels()), "Bit Depth" });
    if (spectrum.isVisible()) spectrum.update();
    history.tick();
    if (settings.isVisible()) settings.repaint();
    if (help.isVisible() && ++helpCount % 20 == 0) help.update();
    if (dash.isVisible()) dash.tick (sr);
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
    area.removeFromBottom (46);
    fileBar.setBounds (8, getHeight() - 32, getWidth() - 132, 24);
    fileBar.view.setBounds (getLocalBounds().reduced (60, 120));
    resetButton.setBounds (getWidth() - 118, getHeight() - 32, 110, 24);

    for (auto* p : panels) p->setVisible (false);
    for (juce::Component* c : { (juce::Component*) &dash, (juce::Component*) &spectrum, (juce::Component*) &scope,
                                (juce::Component*) &history, (juce::Component*) &help, (juce::Component*) &settings })
        c->setVisible (false);

    const int tab = processor.tab;
    if (tab == 1) { spectrum.setBounds (area); spectrum.setVisible (true); }
    else if (tab == 8) { settings.setBounds (area); settings.setVisible (true); }
    else if (tab == 9) { help.setBounds (area); help.setVisible (true); help.update(); }
    else
    {
        if (tab == 2)
        {
            history.setBounds (area.removeFromBottom (area.getHeight() / 2));
            history.setVisible (true);
        }
        // Las pestanas se dibujan ampliadas
        const float zoom = tab == 0 ? 1.0f : tab == 2 ? 1.15f : 1.5f;
        dash.page = tab;
        dash.setTransform (juce::AffineTransform::scale (zoom));
        dash.setBounds ((area.toFloat() / zoom).toNearestInt());
        dash.resized();
        dash.setVisible (true);
        if (tab == 0)
        {
            spectrum.setBounds (dash.spectrumArea() + area.getPosition());
            spectrum.setVisible (true);
            spectrum.toFront (false);
        }
    }
}

void AnalyzerEditor::paint (juce::Graphics& g)
{
    const auto red = juce::Colour (0xffff2a2a);
    const float w = (float) getWidth(), h = (float) getHeight();
    g.fillAll (juce::Colour (0xff050506));
    g.drawImage (juce::ImageCache::getFromMemory (fondo, (int) sizeof (fondo)), getLocalBounds().toFloat());

    auto text = [&g] (const char* t, juce::Rectangle<float> r, float size, juce::Colour c, int style, juce::Justification j)
    {
        g.setColour (c);
        g.setFont (juce::FontOptions (size, style));
        g.drawText (juce::String::fromUTF8 (t), r, j);
    };
    g.drawImageWithin (juce::ImageCache::getFromMemory (logoJhoon, (int) sizeof (logoJhoon)), 10, 2, 300, 68,
                       juce::RectanglePlacement::centred);
    g.drawImageWithin (juce::ImageCache::getFromMemory (logoBerman, (int) sizeof (logoBerman)), getWidth() / 2 - 120, 8, 240, 54,
                       juce::RectanglePlacement::centred);
    const int bi = juce::Font::bold | juce::Font::italic;
    {
    juce::Graphics::ScopedSaveState tall (g);  // letras mas altas, mismo ancho
    g.addTransform (juce::AffineTransform::scale (1.0f, 1.5f, 0.0f, 35.0f));
    text ("Mide • Analiza • Mezcla • Mejora", { w - 290.0f, 20.0f, 280.0f, 30.0f }, 15.0f, juce::Colours::silver, bi, juce::Justification::centredRight);
    }

    g.setColour (red);
    g.setColour (juce::Colour (0xff77777f));
    g.drawRoundedRectangle (1.5f, 1.5f, w - 3.0f, h - 3.0f, 8.0f, 2.0f);
    g.setColour (red.withAlpha (0.6f));
    g.drawRoundedRectangle (4.0f, 4.0f, w - 8.0f, h - 8.0f, 6.0f, 1.0f);
    g.setColour (juce::Colours::silver);
    for (float x : { 8.0f, w - 14.0f })
        for (float y : { 8.0f, h - 14.0f })
            g.fillEllipse (x, y, 6.0f, 6.0f);
    g.setColour (red);
    g.fillRect (8.0f, 70.0f, w - 16.0f, 2.0f);
    g.fillRect (8.0f, h - 53.0f, w - 16.0f, 1.0f);
    text ("P R O F E S S I O N A L   A U D I O   A N A L Y Z E R   v1.6", { 0.0f, h - 52.0f, w, 18.0f }, 11.0f, juce::Colours::grey, juce::Font::bold, juce::Justification::centred);
    text ("DJ JHOON", { 14.0f, h - 52.0f, 150.0f, 18.0f }, 14.0f, juce::Colours::silver, bi, juce::Justification::centredLeft);
    text ("BERMAN RECORD", { w - 164.0f, h - 52.0f, 150.0f, 18.0f }, 13.0f, juce::Colours::silver, bi, juce::Justification::centredRight);
}
