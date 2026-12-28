#pragma once
#include "../PluginProcessor.h"
#include "../Reports/Report.h"

class FileBar : public juce::Component, private juce::Thread, private juce::Timer
{
public:
    juce::TextEditor view;

    explicit FileBar (AnalyzerProcessor& p) : juce::Thread ("analisis"), processor (p)
    {
        for (auto* b : { &open, &play, &stop, &saveA, &saveB, &show, &save, &load, &ab }) addAndMakeVisible (b);
        load.onClick = [this] { chooseReference(); };
        ab.onClick = [this] { processor.useRef = ! processor.useRef && processor.refRate > 0; match(); };
        addAndMakeVisible (status);
        view.setMultiLine (true);
        view.setReadOnly (true);
        const bool standalone = p.wrapperType == juce::AudioProcessor::wrapperType_Standalone;
        for (auto* b : { &open, &play, &stop }) b->setEnabled (standalone);
        open.onClick = [this] { chooseFile(); };
        play.onClick = [this] { auto& t = processor.transport; if (t.isPlaying()) t.stop(); else t.start(); };
        stop.onClick = [this] { processor.transport.stop(); processor.transport.setPosition (0); };
        saveA.onClick = [this] { a = current(); status.setText ("Captura A guardada", juce::dontSendNotification); };
        saveB.onClick = [this] { b = current(); status.setText ("Captura B guardada", juce::dontSendNotification); };
        show.onClick = [this]
        {
            view.setText (juce::String (toText (selected())));
            view.setVisible (! view.isVisible());
            view.toFront (false);
        };
        save.onClick = [this] { exportReport(); };
        startTimerHz (5);
    }
    ~FileBar() override { processor.useRef = false; stopThread (4000); }

    void resized() override
    {
        auto r = getLocalBounds();
        for (auto* btn : { &open, &play, &stop, &saveA, &saveB, &show, &save, &load, &ab })
            btn->setBounds (r.removeFromLeft (80).reduced (2, 0));
        status.setBounds (r);
    }

private:
    // Iguala el volumen de la referencia al Integrated de tu mezcla, sin recortar
    void match()
    {
        ab.setButtonText (processor.useRef ? "B: REF" : "A: MEZCLA");
        ab.setToggleState (processor.useRef, juce::dontSendNotification);
        const float mix = processor.meters.integrated, other = processor.refLufs;
        if (processor.refRate <= 0) return;
        float db = mix <= Meters::none || other <= Meters::none ? 0.0f : mix - other;
        db = juce::jmin (db, -juce::Decibels::gainToDecibels (processor.refPeak, -100.0f));
        processor.refGain = juce::Decibels::decibelsToGain (db);
        if (processor.useRef)
            status.setText ("Ref " + juce::String (db, 1) + " dB", juce::dontSendNotification);
    }

    void chooseReference()
    {
        chooser = std::make_unique<juce::FileChooser> ("Cargar referencia", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.mp3");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
            [this] (const juce::FileChooser& fc)
            {
                const auto f = fc.getResult();
                if (f == juce::File()) return;
                const bool ok = processor.loadReference (f);
                status.setText (ok ? "Ref: " + juce::String (processor.refLufs, 1) + " LUFS" : juce::String ("No se pudo cargar"),
                                juce::dontSendNotification);
            });
    }

    Report current()
    {
        if (ready && ! processor.fileName.isEmpty()) return result;
        auto& m = processor.meters;  // captura en vivo
        return { { "Archivo", "captura en vivo" }, { "LUFS Integrated", num (m.integrated, "LUFS") },
                 { "True Peak max", num (m.truePeak, "dBTP") }, { "RMS", num (m.avgRms, "dBFS") },
                 { "Dynamic Range", num (m.dr, "dB") }, { "Loudness Range", num (m.lra, "LU") } };
    }
    Report selected() { return ! a.empty() && ! b.empty() ? compare (a, b) : current(); }

    void chooseFile()
    {
        chooser = std::make_unique<juce::FileChooser> ("Abrir audio", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.mp3");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
            [this] (const juce::FileChooser& fc)
            {
                const auto f = fc.getResult();
                if (f == juce::File()) return;
                stopThread (4000);
                if (! processor.loadFile (f)) { status.setText ("No se pudo abrir", juce::dontSendNotification); return; }
                file = f; ready = false; busy = true;
                status.setText ("Analizando...", juce::dontSendNotification);
                startThread();
            });
    }

    void run() override
    {
        std::unique_ptr<juce::AudioFormatReader> reader (processor.formats.createReaderFor (file));
        if (reader == nullptr) return;
        Offline off (reader->sampleRate);
        juce::AudioBuffer<float> buf (2, 32768);
        const int channels = juce::jmin (2, (int) reader->numChannels);
        for (juce::int64 pos = 0; pos < reader->lengthInSamples && ! threadShouldExit(); pos += 32768)
        {
            const int n = (int) juce::jmin ((juce::int64) 32768, reader->lengthInSamples - pos);
            reader->read (&buf, 0, n, pos, true, true);
            off.add (buf.getReadPointer (0), buf.getReadPointer (channels - 1), n, channels);
        }
        if (threadShouldExit()) return;
        const bool mp3 = file.hasFileExtension ("mp3");  // MP3 no tiene bit depth real
        result = off.finish (file.getFileName().toStdString(), mp3 ? 0 : (int) reader->bitsPerSample,
                             reader->usesFloatingPointData);
        ready = true;
    }

    void timerCallback() override
    {
        match();
        if (busy && ready) { busy = false; status.setText ("Listo: " + file.getFileName(), juce::dontSendNotification); }
    }

    void exportReport()
    {
        const auto report = selected();
        chooser = std::make_unique<juce::FileChooser> ("Exportar informe", juce::File(), "*.pdf;*.csv;*.txt");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                | juce::FileBrowserComponent::warnAboutOverwriting,
            [this, report] (const juce::FileChooser& fc)
            {
                const auto f = fc.getResult();
                if (f == juce::File()) return;
                const auto data = f.hasFileExtension ("pdf") ? toPdf (toText (report))
                                : f.hasFileExtension ("csv") ? toCsv (report) : toText (report);
                status.setText (f.replaceWithData (data.data(), data.size()) ? "Informe guardado" : "Error al guardar",
                                juce::dontSendNotification);
            });
    }

    AnalyzerProcessor& processor;
    juce::TextButton open { "ABRIR" }, play { "PLAY/PAUSA" }, stop { "STOP" }, saveA { "GUARDAR A" },
                     saveB { "GUARDAR B" }, show { "VER" }, save { "EXPORTAR" }, load { "CARGAR REF" }, ab { "A: MEZCLA" };
    juce::Label status;
    juce::File file;
    Report result, a, b;
    std::atomic<bool> ready { false };
    bool busy = false;
    std::unique_ptr<juce::FileChooser> chooser;
};
