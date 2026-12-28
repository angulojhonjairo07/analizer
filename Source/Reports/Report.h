#pragma once
#include "../DSP/Stereo.h"
#include <cstdio>
#include <memory>
#include <string>

using Report = std::vector<std::pair<std::string, std::string>>;

inline std::string num (double v, const char* unit)
{
    if (v <= Meters::none) return "N/A";
    char s[64]; std::snprintf (s, sizeof s, "%.2f %s", v, unit); return s;
}

// Analisis de un archivo completo, bloque a bloque
struct Offline
{
    Offline (double rate) : sr (rate) { m->prepare (sr); bands.fill (0); }

    void add (const float* l, const float* r, int count, int channels)
    {
        for (int done = 0; done < count;)
        {
            const int n = std::min (count - done, (int) (sr / 10) );
            const float* ch[] = { l + done, r + done };
            m->process (ch, channels, n);
            maxM = std::max (maxM, m->momentary.load());
            maxS = std::max (maxS, m->shortTerm.load());
            for (int i = done; i < done + n; ++i)
            {
                ll += (double) l[i] * l[i]; rr += (double) r[i] * r[i]; lr += (double) l[i] * r[i];
                bl.push_back (l[i]); br.push_back (r[i]);
                if ((int) bl.size() == Meters::fftSize) window();
            }
            done += n;
        }
        total += count; stereo = channels > 1;
    }

    Report finish (const std::string& name, int bits, bool isFloat)
    {
        const double tp = m->truePeak, in = m->integrated, mid = ll + rr + 2 * lr, side = ll + rr - 2 * lr;
        const double sw = std::sqrt (std::max (0.0, side)), sm = std::sqrt (std::max (0.0, mid));
        const bool st = stereo && ll > 0 && rr > 0;
        Report out {
            { "Archivo", name }, { "Duracion", num (total / sr, "s") }, { "Sample Rate", num (sr, "Hz") },
            { "Bit Depth", bits > 0 ? std::to_string (bits) + (isFloat ? " bit float" : " bit") : "N/A" },
            { "LUFS Integrated", num (in, "LUFS") }, { "Short-Term max", num (maxS, "LUFS") },
            { "Momentary max", num (maxM, "LUFS") }, { "True Peak max", num (tp, "dBTP") },
            { "Sample Peak", num (m->samplePeak, "dBFS") }, { "RMS", num (m->avgRms, "dBFS") },
            { "Dynamic Range (estilo TT)", num (m->dr, "dB") }, { "Loudness Range", num (m->lra, "LU") },
            { "PLR", tp <= Meters::none || in <= Meters::none ? "N/A" : num (tp - in, "dB") },
            { "Stereo Width", st ? num (100 * sw / (sw + sm), "%") : "N/A" },
            { "Correlacion", st ? num (lr / std::sqrt (ll * rr), "") : "N/A" },
            { "THD+N", windows > 0 && tones == windows ? num (thdn / tones, "%") : "N/A" },
            { "Clipping", std::to_string (m->clips.load()) + " muestras" } };
        const char* names[] = { "Sub", "Bass", "Low Mid", "Mid", "High Mid", "Presence", "Brilliance" };
        for (int i = 0; i < 7; ++i)
            out.push_back ({ std::string ("Banda ") + names[i], windows ? num (Meters::db (bands[(size_t) i] / windows), "dBFS") : "N/A" });
        return out;
    }

private:
    void window()
    {
        const auto a = analyze (bl.data(), br.data(), sr, spec);
        if (a.signal)
        {
            ++windows;
            for (size_t i = 0; i < 7; ++i)
                if (a.bands[i] > Meters::none) bands[i] += std::pow (10.0, a.bands[i] / 10);
            if (a.tone) { ++tones; thdn += a.thdn; }
        }
        bl.clear(); br.clear();
    }
    std::unique_ptr<Meters> m = std::make_unique<Meters>();
    std::vector<std::complex<float>> spec = std::vector<std::complex<float>> (Meters::fftSize);
    std::vector<float> bl, br;
    std::array<double, 7> bands {};
    double sr, ll = 0, rr = 0, lr = 0, thdn = 0;
    float maxM = Meters::none, maxS = Meters::none;
    long long total = 0;
    int windows = 0, tones = 0;
    bool stereo = false;
};

inline std::string toText (const Report& r)
{
    std::string s = "DJ JHOON AUDIO ANALYZER PRO - BERMAN RECORD\n\n";
    for (auto& p : r) s += p.first + ": " + p.second + "\n";
    return s;
}
inline std::string toCsv (const Report& r)
{
    auto q = [] (const std::string& v) { std::string o = "\""; for (char c : v) { o += c; if (c == '"') o += c; } return o + "\""; };
    std::string s = "Medicion,Valor\n";
    for (auto& p : r) s += q (p.first) + "," + q (p.second) + "\n";
    return s;
}
inline std::string toPdf (const std::string& text)
{
    std::string body = "BT /F1 10 Tf 13 TL 40 800 Td (";
    for (unsigned char c : text)
    {
        if (c == '\n') body += ") Tj T* (";
        else { if (c == '(' || c == ')' || c == '\\') body += '\\'; body += (c < 32 || c > 126) ? '?' : (char) c; }
    }
    body += ") Tj ET";
    const std::string obj[] = { "<</Type/Catalog/Pages 2 0 R>>", "<</Type/Pages/Kids[3 0 R]/Count 1>>",
        "<</Type/Page/Parent 2 0 R/MediaBox[0 0 595 842]/Resources<</Font<</F1 4 0 R>>>>/Contents 5 0 R>>",
        "<</Type/Font/Subtype/Type1/BaseFont/Helvetica>>",
        "<</Length " + std::to_string (body.size()) + ">>stream\n" + body + "\nendstream" };
    std::string pdf = "%PDF-1.4\n", xref = "xref\n0 6\n0000000000 65535 f \n";
    for (int i = 0; i < 5; ++i)
    {
        char off[32]; std::snprintf (off, sizeof off, "%010zu 00000 n \n", pdf.size()); xref += off;
        pdf += std::to_string (i + 1) + " 0 obj" + obj[i] + "endobj\n";
    }
    const auto at = pdf.size();
    return pdf + xref + "trailer<</Size 6/Root 1 0 R>>\nstartxref\n" + std::to_string (at) + "\n%%EOF";
}
inline Report compare (const Report& a, const Report& b)
{
    Report out;
    for (size_t i = 0; i < std::min (a.size(), b.size()); ++i)
    {
        double x, y; char d[64] = "";
        if (std::sscanf (a[i].second.c_str(), "%lf", &x) == 1 && std::sscanf (b[i].second.c_str(), "%lf", &y) == 1 && a[i].first != "Archivo")
            std::snprintf (d, sizeof d, "  (dif. %+.2f)", y - x);
        out.push_back ({ a[i].first, "A " + a[i].second + " | B " + b[i].second + d });
    }
    return out;
}
