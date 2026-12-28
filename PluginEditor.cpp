#include "PluginEditor.h"

AnalyzerEditor::AnalyzerEditor (AnalyzerProcessor& p) : AudioProcessorEditor (p), processor (p)
{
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
    add ("SPECTRUM ANALYZER", { "FFT / RTA (Fase 2)" });                                             // 1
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
    startTimerHz (4);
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
    const double sr = processor.getSampleRate();
    const juce::StringArray rows {
        "Sample Rate|" + (sr > 0 ? juce::String ((int) sr) + " Hz" : juce::String()),
        "Canales|" + juce::String (processor.getTotalNumInputChannels()),
        "Bit Depth" };  // el host entrega float; el formato original no se conoce
    if (panels[7]->rows != rows) { panels[7]->rows = rows; panels[7]->repaint(); }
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
    auto place = [this] (int i, juce::Rectangle<int> r) { panels[i]->setBounds (r); panels[i]->setVisible (true); };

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
    text ("FASE 1: interfaz. Las mediciones N/A aun no estan implementadas.",
          area.removeFromBottom (26), 12.0f, juce::Colours::orange, juce::Justification::centred);

    g.setColour (juce::Colour (0xffb3121a));
    g.fillRect (8, 72, getWidth() - 16, 2);
}
