#pragma once
#include "../PluginProcessor.h"
#include "Scope.h"

class Dashboard : public juce::Component
{
public:
    using R = juce::Rectangle<float>;
    juce::ComboBox mono, genre;
    int page = 0;

    Dashboard (AnalyzerProcessor& p, Scope& s) : processor (p), scope (s)
    {
        genre.addItemList ({ "General", "Trap", "Boom bap", "Reggaeton", "Detroit", "Dancehall", "Afrobeat", "Mi referencia" }, 1);
        genre.setSelectedId (juce::jlimit (0, 7, p.genre) + 1, juce::dontSendNotification);
        genre.onChange = [this] { processor.genre = genre.getSelectedId() - 1; repaint(); };
        addAndMakeVisible (genre);
        addAndMakeVisible (mono);
        mono.addItemList ({ "Estereo", "Mono", "Solo L", "Solo R", "Mid", "Side", "Invertir R" }, 1);
        mono.setSelectedId (p.monitor + 1, juce::dontSendNotification);
        mono.onChange = [this] { processor.monitor = mono.getSelectedId() - 1; };
    }
    ~Dashboard() override { processor.monitor = 0; }  // nunca queda activo oculto

    juce::Rectangle<int> spectrumArea() const { return box[1].reduced (5.0f).toNearestInt(); }

    void resized() override
    {
        auto area = getLocalBounds().toFloat();
        const float h = area.getHeight();
        auto row = area.removeFromTop (h * 0.52f);
        const float w = row.getWidth();
        box[0] = row.removeFromLeft (w * 0.22f);
        box[2] = row.removeFromRight (w * 0.19f);
        box[1] = row;
        row = area.removeFromTop (h * 0.24f);
        box[3] = row.removeFromLeft (w * 0.37f);
        box[4] = row.removeFromLeft (w * 0.22f);
        box[5] = row.removeFromLeft (w * 0.25f);
        box[6] = row;
        const float part[] = { 0.28f, 0.20f, 0.17f, 0.21f, 0.14f };
        for (int i = 0; i < 5; ++i) box[7 + i] = area.removeFromLeft (w * part[i]);
        if (page != 0)  // pestanas: solo sus paneles, el resto fuera de vista
        {
            for (auto& b : box) b = { -3000.0f, -3000.0f, 300.0f, 200.0f };
            std::vector<int> show { 0 };
            if (page == 3) show = { 2, 8 };
            if (page == 4) show = { 4, 11 };
            if (page == 5) show = { 5 };
            if (page == 6) show = { 6, 3 };
            if (page == 7) show = { 9, 10, 7 };
            auto all = getLocalBounds().toFloat();
            const float each = all.getWidth() / (float) show.size();
            for (int i : show) box[i] = all.removeFromLeft (each);
        }
        auto level4 = box[2].reduced (13.0f, 10.0f).withTrimmedTop (18.0f);
        level4 = level4.removeFromBottom (level4.getHeight() * 0.52f).withTrimmedTop (6.0f);
        genre.setBounds (level4.removeFromTop (20.0f).toNearestInt());
        auto m = box[11].reduced (12.0f);
        m.removeFromTop (20.0f);
        mono.setBounds (m.removeFromTop (juce::jmin (32.0f, m.getHeight() * 0.5f)).toNearestInt());
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const auto at = e.position;
        auto& k = processor.meters.partReset;
        if (box[0].contains (at)) k |= 1;
        if (box[2].contains (at) || box[8].contains (at) || box[10].contains (at)) { k |= 2; processor.markCount = 0; }
        if (box[6].contains (at)) k |= 4;
        if (box[3].contains (at)) wave.fill ({});
        if (box[4].contains (at) || box[5].contains (at)) scope.history.fill (0.0f);
    }

    void tick (double sr)
    {
        auto& m = processor.meters;
        juce::ignoreUnused (sr);
        const float k = processor.smoothing();
        float got[4];
        for (size_t i = 0; i < 4; ++i)  // sube al instante; la velocidad solo cambia la caida
        {
            got[i] = m.burst[i].exchange (0.0f);
            level[i] = got[i] > level[i] ? got[i] : level[i] + k * (got[i] - level[i]);
            if (got[i] >= held[i] || ++age[i] > 40) { held[i] = got[i]; age[i] = 0; }  // retiene 2 s
        }
        const float l = got[0], r = got[1];
        wave[(size_t) pos] = { l, r };
        pos = (pos + 1) % (int) wave.size();
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        auto& m = processor.meters;
        const auto& a = scope.last;
        const float tp = m.truePeak, sp = m.samplePeak, in = m.integrated, avg = m.avgRms;
        auto val = [] (float v, int d = 1) { return v <= Meters::none ? juce::String ("N/A") : juce::String (v, d); };
        auto diff = [] (float x, float y) { return x <= Meters::none || y <= Meters::none ? Meters::none : x - y; };
        const auto cyan = juce::Colour (0xff35d6ff), red = juce::Colour (0xffff2a2a),
                   green = juce::Colour (0xff25e05a), amber = juce::Colour (0xffffc21a);
        auto text = [&g] (const juce::String& s, R r, float size, juce::Colour c, juce::Justification j = juce::Justification::centred)
        {
            g.setColour (c);
            g.setFont (juce::FontOptions (size, juce::Font::bold));
            g.drawText (s, r, j);
        };
        auto frame = [&] (int i, const char* title)
        {
            auto r = box[i].reduced (3.0f);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xdd1b1b1f), r.getX(), r.getY(),
                                                     juce::Colour (0xdd050506), r.getX(), r.getBottom(), false));
            g.fillRoundedRectangle (r, 9.0f);
            g.setColour (juce::Colour (0xff8a8a92));
            g.drawRoundedRectangle (r, 9.0f, 1.5f);
            g.setColour (red.withAlpha (0.5f));
            g.drawRoundedRectangle (r.reduced (3.0f), 7.0f, 1.0f);
            r.reduce (10.0f, 7.0f);
            auto head = r.removeFromTop (18.0f);
            g.setColour (red);
            g.fillEllipse (head.getX(), head.getCentreY() - 4.0f, 9.0f, 9.0f);
            text (title, head.withTrimmedLeft (15.0f), 12.0f, juce::Colours::white, juce::Justification::centredLeft);
            g.setGradientFill (juce::ColourGradient (red.withAlpha (0.35f), head.getX(), head.getY(),
                                                     red.withAlpha (0.0f), head.getRight(), head.getY(), false));
            g.fillRect (head.withTrimmedTop (16.0f));
            return r;
        };
        auto row = [&] (R r, const char* name, const juce::String& v, juce::Colour c)
        {
            const float size = juce::jlimit (9.0f, 17.0f, r.getHeight() * 0.75f);
            text (name, r, size * 0.8f, juce::Colours::lightgrey, juce::Justification::centredLeft);
            text (v, r, size, c, juce::Justification::centredRight);
        };
        // Medidor LED de -36 a 0 dB
        auto led = [&] (R r, float db, bool vertical)
        {
            for (int i = 0; i < 24; ++i)
            {
                const float at = -36.0f + 1.5f * (float) i;
                auto c = at >= -4.5f ? red : at >= -12.0f ? amber : green;
                g.setColour (db > at ? c : c.withAlpha (0.12f));
                if (vertical) g.fillRect (r.getX(), r.getBottom() - r.getHeight() * (float) (i + 1) / 24.0f, r.getWidth(), r.getHeight() / 24.0f - 1.0f);
                else          g.fillRect (r.getX() + r.getWidth() * (float) i / 24.0f, r.getY(), r.getWidth() / 24.0f - 1.0f, r.getHeight());
            }
        };

        auto r = frame (0, "LUFS / LOUDNESS");
        auto bars = r.removeFromRight (r.getWidth() * 0.18f);
        led (bars.removeFromLeft (bars.getWidth() * 0.45f), m.momentary, true);
        bars.removeFromLeft (3.0f);
        led (bars, m.shortTerm, true);
        r.removeFromRight (8.0f);
        const float big = r.getHeight() / 7.0f;
        const char* names[] = { "Integrated", "Short-Term", "Momentary", "True Peak max" };
        const float values[] = { in, m.shortTerm, m.momentary, tp };
        for (int i = 0; i < 4; ++i)
        {
            auto line = r.removeFromTop (big * 1.3f);
            text (val (values[i]) + (i == 3 ? " dBTP" : " LUFS"), line.removeFromTop (line.getHeight() * 0.65f), big * 0.85f,
                  i == 0 ? juce::Colours::white : i == 3 ? amber : cyan, juce::Justification::centredLeft);
            text (names[i], line, juce::jmax (9.0f, big * 0.4f), juce::Colours::lightgrey, juce::Justification::centredLeft);
        }
        const float small = r.getHeight() / 2.0f;
        row (r.removeFromTop (small), "LRA", val (m.lra) + " LU", juce::Colours::white);
        row (r, "PLR", val (diff (tp, in)) + " dB", juce::Colours::white);

        r = frame (2, "LEVEL METER");
        {
            auto low = r.removeFromBottom (r.getHeight() * 0.52f).withTrimmedTop (6.0f);
            const char* four[] = { "BAJOS", "MEDIOS", "M.ALTOS", "BRILLO" };
            low.removeFromTop (22.0f);  // hueco del selector de genero
            // Guia: centro = equilibrado respecto al perfil habitual (orientativo)
            // Perfiles orientativos: bajos, medios, medios altos, brillo (dB relativos)
            const double profiles[7][4] = { { 5, 0, -3, -7 }, { 9, -2, -4, -7 }, { 6, 1, -4, -9 }, { 8, 0, -3, -7 },
                                            { 7, -1, -1, -5 }, { 8, 0, -2, -6 }, { 6, 0, -2, -6 } };
            const int pick = juce::jlimit (0, 7, processor.genre);
            double usual[4];
            for (int i = 0; i < 4; ++i) usual[i] = profiles[pick < 7 ? pick : 0][i];
            const bool noRef = pick == 7 && (processor.refSpec.empty() || processor.refRate <= 0);
            if (pick == 7 && ! noRef)  // medido de la referencia cargada
            {
                const double cut[] = { 20, 250, 2000, 6000, 20000 }, octs[] = { 3.644, 3.0, 1.585, 1.737 };
                for (int i = 0; i < 4; ++i)
                {
                    double sum = 0;
                    for (int k = 1; k < Meters::fftSize / 2; ++k)
                    {
                        const double f = k * processor.refRate / Meters::fftSize;
                        if (f >= cut[i] && f < cut[i + 1]) sum += std::norm (processor.refSpec[(size_t) k]);
                    }
                    usual[i] = Meters::db (sum / octs[i]);
                }
                const double middle = (usual[0] + usual[1] + usual[2] + usual[3]) / 4.0;
                for (auto& u : usual) u -= middle;
            }
            double mean = 0;
            for (size_t i = 0; i < 4; ++i) mean += (a.band4[i] - usual[i]) / 4.0;
            const float bw4 = low.getWidth() / 4.0f;
            for (size_t i = 0; i < 4; ++i)
            {
                auto col = low.removeFromLeft (bw4).reduced (2.0f, 0.0f);
                const double dev = a.signal ? a.band4[i] - usual[i] - mean : 0.0;
                const char* word = noRef ? "SIN REF" : ! a.signal ? "-" : dev > 4.0 ? "ALTO" : dev < -4.0 ? "BAJO" : "BIEN";
                const auto colour = ! a.signal ? juce::Colours::grey : dev > 4.0 ? red : dev < -4.0 ? cyan : green;
                text (four[i], col.removeFromBottom (12.0f), 9.0f, juce::Colours::silver);
                text (word, col.removeFromTop (12.0f), 10.0f, colour);
                auto track = col.reduced (bw4 * 0.14f, 2.0f);
                g.setColour (juce::Colour (0xff222228));
                g.fillRoundedRectangle (track, 3.0f);
                g.setColour (juce::Colours::white.withAlpha (0.7f));
                g.fillRect (track.getX() - 3.0f, track.getCentreY(), track.getWidth() + 6.0f, 1.0f);
                if (a.signal)
                {
                    const float y = track.getCentreY() - (float) juce::jlimit (-12.0, 12.0, dev) / 12.0f * track.getHeight() * 0.45f;
                    g.setColour (colour);
                    g.fillRect (track.getX(), juce::jmin (y, track.getCentreY()), track.getWidth(), std::abs (y - track.getCentreY()));
                    g.fillRect (track.getX() - 2.0f, y - 2.0f, track.getWidth() + 4.0f, 4.0f);
                }
            }
        }
        const char* ch[] = { "L", "R", "M", "S" };
        const float cw = r.getWidth() / 4.0f;
        for (size_t i = 0; i < 4; ++i)
        {
            auto col = r.removeFromLeft (cw).reduced (cw * 0.18f, 0.0f);
            text (ch[i], col.removeFromBottom (16.0f), 12.0f, juce::Colours::white);
            const float peakDb = juce::Decibels::gainToDecibels (held[i], -100.0f);
            text (peakDb > -99.0f ? juce::String (peakDb, 1) : "-", col.removeFromTop (11.0f).expanded (8.0f, 0.0f), 9.0f, juce::Colours::white);
            led (col, juce::Decibels::gainToDecibels (level[i], -100.0f), true);
            if (peakDb > -36.0f)
            {
                g.setColour (juce::Colours::white);
                g.fillRect (col.getX(), col.getBottom() - col.getHeight() * juce::jmin (1.0f, (peakDb + 36.0f) / 36.0f), col.getWidth(), 2.0f);
            }
        }

        r = frame (3, "WAVEFORM (ultimos 15 s)");
        const int count = (int) wave.size();
        for (int i = 0; i < count; ++i)
        {
            const auto& s = wave[(size_t) ((pos + i) % count)];
            const float x = r.getX() + r.getWidth() * (float) i / (float) count;
            for (int c = 0; c < 2; ++c)
            {
                const float v = c == 0 ? s.first : s.second, mid = r.getY() + r.getHeight() * (c == 0 ? 0.25f : 0.75f);
                const float half = juce::jmin (1.0f, v) * r.getHeight() * 0.23f;
                g.setColour (v >= 1.0f ? amber : red);
                g.fillRect (x, mid - half, juce::jmax (1.0f, r.getWidth() / (float) count), 2.0f * half + 1.0f);
            }
        }

        r = frame (4, "STEREO FIELD");
        auto side = r.removeFromRight (r.getWidth() * 0.35f);
        const float rad = juce::jmin (r.getWidth(), r.getHeight()) * 0.5f;
        const auto c = r.getCentre();
        g.setColour (amber.withAlpha (0.4f));
        g.drawEllipse (c.x - rad, c.y - rad, rad * 2.0f, rad * 2.0f, 1.0f);
        g.setColour (red.withAlpha (0.75f));
        for (size_t i = 0; i < scope.L.size(); i += 6)
            g.fillRect (c.x + rad * juce::jlimit (-0.7f, 0.7f, (scope.R[i] - scope.L[i]) * 0.6f),
                        c.y - rad * juce::jlimit (-0.7f, 0.7f, (scope.R[i] + scope.L[i]) * 0.6f), 1.5f, 1.5f);
        text ("WIDTH", side.removeFromTop (side.getHeight() * 0.4f), 11.0f, juce::Colours::white);
        text (a.signal ? juce::String (juce::roundToInt (a.width)) + "%" : "N/A", side.removeFromTop (24.0f), 20.0f, juce::Colours::white);
        const float kr = juce::jmin (side.getWidth(), side.getHeight()) * 0.4f;
        juce::Path arc;
        arc.addCentredArc (side.getCentreX(), side.getCentreY(), kr, kr, 0.0f, -2.4f,
                           -2.4f + 4.8f * juce::jlimit (0.01f, 1.0f, a.signal ? (float) a.width / 100.0f : 0.01f), true);
        g.setColour (red);
        g.strokePath (arc, juce::PathStrokeType (4.0f));

        r = frame (5, "PHASE CORRELATION");
        {
            auto side4 = r.removeFromRight (r.getWidth() * 0.55f).withTrimmedLeft (8.0f);
            const char* four[] = { "BAJOS", "MEDIOS", "M.ALTOS", "BRILLO" };
            const float rh4 = side4.getHeight() / 4.0f;
            for (size_t i = 0; i < 4; ++i)
            {
                auto line = side4.removeFromTop (rh4).reduced (0.0f, 1.0f);
                const double v = a.corr4[i];
                const auto col = ! a.has4[i] ? juce::Colours::grey : v > 0.5 ? green : v >= 0.0 ? amber : red;
                text (four[i], line.removeFromLeft (48.0f), 9.0f, col, juce::Justification::centredLeft);
                text (a.has4[i] ? juce::String (v, 2) : "N/A", line.removeFromRight (32.0f), 10.0f, col, juce::Justification::centredRight);
                auto track = line.reduced (3.0f, line.getHeight() * 0.2f);
                g.setColour (juce::Colour (0xff2a2a30));
                g.fillRect (track);
                if (a.has4[i])
                {
                    const float mid = track.getCentreX(), end = mid + (float) v * track.getWidth() * 0.5f;
                    g.setColour (col);
                    g.fillRect (juce::jmin (mid, end), track.getY(), std::abs (end - mid), track.getHeight());
                }
                g.setColour (juce::Colours::white);
                g.fillRect (track.getCentreX(), track.getY(), 1.0f, track.getHeight());
            }
        }
        const auto corrColour = a.corr > 0.5 ? green : a.corr >= 0.0 ? amber : red;
        text (a.stereo ? juce::String (a.corr, 2) : "N/A", r.removeFromRight (r.getWidth() * 0.3f), 20.0f, corrColour);
        g.setColour (juce::Colour (0xff55555c));
        g.drawRect (r);
        g.drawHorizontalLine ((int) r.getCentreY(), r.getX(), r.getRight());
        juce::Path trace;
        const int n = (int) scope.history.size();
        for (int i = 0; i < n; ++i)
        {
            const float x = r.getX() + r.getWidth() * (float) i / (float) (n - 1);
            const float y = r.getCentreY() - scope.history[(size_t) ((scope.pos + i) % n)] * r.getHeight() * 0.47f;
            if (i == 0) trace.startNewSubPath (x, y); else trace.lineTo (x, y);
        }
        g.setColour (green);
        g.strokePath (trace, juce::PathStrokeType (1.5f));

        r = frame (6, "DYNAMIC RANGE");
        const float dr = m.dr;
        text ("DR " + val (dr), r.removeFromTop (r.getHeight() * 0.55f), 26.0f, amber);
        led (r.removeFromTop (8.0f), dr <= Meters::none ? -100.0f : dr * 2.0f - 36.0f, false);
        row (r, "CREST FACTOR", val (diff (sp, avg)) + " dB", juce::Colours::white);

        r = frame (7, "EQ BALANCE (dBFS)");
        const char* hz[] = { "20", "60", "250", "500", "2k", "4k", "6k" };
        const float bw = r.getWidth() / 7.0f;
        for (size_t i = 0; i < 7; ++i)
        {
            auto col = r.removeFromLeft (bw).reduced (3.0f, 0.0f);
            text (hz[i], col.removeFromBottom (13.0f), 10.0f, juce::Colours::silver);
            led (col, (float) scope.eq[i] / 2.0f, true);  // escala de -72 a 0
        }

        r = frame (8, "RMS / PEAK");
        const float rh = r.getHeight() / 4.0f;
        row (r.removeFromTop (rh), "RMS", val (m.rms) + " dBFS", cyan);
        row (r.removeFromTop (rh), "Peak max", val (sp) + " dBFS", red);
        row (r.removeFromTop (rh), "True Peak", val (tp) + " dBTP", red);
        led (r.reduced (0.0f, 4.0f), m.rms, false);

        r = frame (9, "THD + NOISE");
        text (a.tone ? juce::String (a.thdn, 3) + " %" : "N/A", r.removeFromTop (r.getHeight() * 0.65f), 22.0f, green);
        text ("solo con tono de prueba", r, 10.0f, juce::Colours::grey);

        r = frame (10, "SAMPLE RATE & BIT DEPTH");
        const float fh = r.getHeight() / 3.0f;
        const double sr = processor.getSampleRate();
        row (r.removeFromTop (fh), "Sample Rate", sr > 0 ? juce::String (sr / 1000.0, 1) + " kHz" : "N/A", juce::Colours::white);
        row (r.removeFromTop (fh), "Bit Depth", "N/A", juce::Colours::white);
        const bool bad = tp > -1.0f || m.clips > 0;
        text (tp <= Meters::none ? "SIN SENAL" : bad ? "REVISAR PICOS" : "PICOS OK", r, 13.0f, bad ? amber : green);

        r = frame (11, "MONO CHECK");
        const bool on = processor.monitor != 0;
        text (on ? "SALIDA ALTERADA" : a.signal ? "Mono: " + juce::String (a.monoLoss, 1) + " dB" : "N/A",
              r.removeFromBottom (16.0f), 10.0f, on || a.monoLoss < -3.0 ? amber : green);
        tips (g);
    }

    // Consejo dentro del panel, solo cuando hay algo que corregir
    void tips (juce::Graphics& g)
    {
        auto& m = processor.meters;
        const auto& a = scope.last;
        const float tp = m.truePeak, in = m.integrated;
        auto tip = [&] (int i, const juce::String& s)
        {
            auto r = box[i].reduced (8.0f).removeFromBottom (28.0f);
            g.setColour (juce::Colour (0xee2a1a00));
            g.fillRoundedRectangle (r, 4.0f);
            g.setColour (juce::Colour (0xffffc21a));
            g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
            g.drawFittedText (s, r.toNearestInt().reduced (4, 0), juce::Justification::centred, 2);
        };
        if (tp > -1.0f) tip (0, "Pico alto: limitador True Peak, techo -1 dB");
        if (m.clips > 0) tip (2, "Clipping: baja ganancia antes del limitador");
        if (tp > -1.0f) tip (8, "Baja " + juce::String (tp + 1.0f, 1) + " dB");
        if (tp > Meters::none && in > Meters::none && tp - in < 8.0f) tip (6, "Muy comprimido: afloja el limitador");
        if (a.stereo && a.corr < 0.3) tip (5, "Fase: reduce ensanchadores");
        if (a.signal && a.width > 45.0) tip (4, "Muy ancho: prueba en mono");
        if (a.signal && a.monoLoss < -3.0) tip (11, "Grave en mono");
        if (a.signal)
        {
            const double octaves[] = { 1.585, 2.059, 1, 2, 1, 0.585, 1.737 };
            const char* names[] = { "20-60", "60-250", "250-500", "500-2k", "2k-4k", "4k-6k", "6k-20k" };
            double density[7], mean = 0, most = 6.0;
            int worst = -1;
            for (size_t i = 0; i < 7; ++i) { density[i] = a.bands[i] - 10 * std::log10 (octaves[i]); mean += density[i] / 7; }
            for (int i = 0; i < 7; ++i) if (density[i] - mean > most) { most = density[i] - mean; worst = i; }
            if (worst >= 0) tip (7, juce::String (names[worst]) + " Hz destaca: prueba -1 a -3 dB");
        }
    }

private:
    AnalyzerProcessor& processor;
    Scope& scope;
    R box[12];
    std::array<std::pair<float, float>, 300> wave {};
    std::array<float, 4> level {}, held {};
    std::array<int, 4> age {};
    int pos = 0;
};
