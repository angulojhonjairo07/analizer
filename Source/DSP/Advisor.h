#pragma once
#include <array>
#include <cmath>
#include <cstdio>
#include <string>

// Referencias de 2026; las plataformas pueden cambiarlas
struct Target { const char* name; double lufs, ceiling; };
inline const Target targets[] = { { "Spotify", -14, -1 }, { "Apple Music", -16, -1 }, { "YouTube", -14, -1 },
    { "TIDAL", -14, -1 }, { "Amazon Music", -14, -2 }, { "Deezer", -15, -1 }, { "Club / mezcla fuerte", -8, -1 },
    { "Reggaeton (orientativo)", -8, -1 }, { "Trap (orientativo)", -8, -1 }, { "Afrobeat (orientativo)", -9, -1 }, { "Boom bap (orientativo)", -10, -1 } };

struct Metrics
{
    double lufs = -1000, tp = -1000, plr = -1000, corr = 1, monoLoss = 0, balance = 0;
    int clips = 0;
    std::array<double, 7> bands { -1000, -1000, -1000, -1000, -1000, -1000, -1000 };
};

inline std::string fmt (const char* f, double a, double b = 0)
{
    char s[256]; std::snprintf (s, sizeof s, f, a, b); return s;
}

inline std::string advise (const Metrics& m, int which)
{
    const Target& t = targets[which];
    if (m.lufs <= -999 || m.tp <= -999) return "Reproduce la canción completa para recibir consejos.\n";
    // Spotify pide -2 dBTP a masters más fuertes que -14 LUFS
    const double ceil = which == 0 && m.lufs > -14 ? -2 : t.ceiling;
    std::string s = std::string (t.name) + fmt (": referencia %.0f LUFS, techo %.0f dBTP\n", t.lufs, ceil)
                  + fmt ("Tu audio: %.1f LUFS, %.1f dBTP\n\n", m.lufs, m.tp);
    if (m.tp > ceil)
        s += fmt ("[PICOS] Te pasas %.1f dB. En el limitador final activa True Peak y pon el techo en %.0f dB. ", m.tp - ceil, ceil)
           + "Si sigue pasando, baja la ganancia de entrada del limitador.\n\n";
    if (m.clips > 0)
        s += "[CLIPPING] Baja el fader o la ganancia ANTES del punto que satura; bajar después no repara el recorte.\n\n";
    if (m.lufs > t.lufs + 1)
        s += fmt ("[VOLUMEN] %.1f LU sobre la referencia: la plataforma puede bajarlo. No es un error; ", m.lufs - t.lufs)
           + "si suena aplastado, quita ganancia al limitador.\n\n";
    else if (m.lufs < t.lufs - 1)
        s += fmt ("[VOLUMEN] %.1f LU por debajo. Sube poco a poco la ganancia del limitador, sin superar el techo.\n\n", t.lufs - m.lufs);
    if (m.plr > -999 && m.plr < 8)
        s += fmt ("[DINÁMICA] PLR %.1f dB, muy comprimido. Reduce limitación o clipper y revisa que el golpe del kick no se pierda.\n\n", m.plr);
    if (m.corr < 0.3 || m.monoLoss < -3)
        s += "[FASE] Pierdes sonido en mono. Reduce ensanchadores estéreo, deja el grave (bajo 120 Hz) en mono y prueba cada pista.\n\n";
    if (std::abs (m.balance) > 1)
        s += fmt (m.balance > 0 ? "[BALANCE] La derecha suena %.1f dB más fuerte. Revisa paneos.\n\n"
                                : "[BALANCE] La izquierda suena %.1f dB más fuerte. Revisa paneos.\n\n", std::abs (m.balance));

    // Energía por octava (el ruido rosa queda plano). Orientativo.
    const double octaves[] = { 1.585, 2.059, 1, 2, 1, 0.585, 1.737 };
    const char* range[] = { "20-60 Hz", "60-250 Hz", "250-500 Hz", "500-2k Hz", "2k-4k Hz", "4k-6k Hz", "6k-20k Hz" };
    const char* cut[] = { "recorta subgrave o usa un paso alto suave en lo que no sea kick o 808", "revisa el choque entre kick y 808; prueba sidechain",
        "puede sonar encajonado: recorta 1-3 dB en instrumentos", "puede sonar nasal: busca qué pista domina", "puede cansar: baja un poco o usa EQ dinámico",
        "revisa sibilancia: de-esser en la voz", "puede sonar chillón: suaviza hi-hats" };
    double density[7], mean = 0;
    for (int i = 0; i < 7; ++i) { density[i] = m.bands[(size_t) i] - 10 * std::log10 (octaves[i]); mean += density[i] / 7; }
    if (m.bands[0] > -999)
        for (int i = 0; i < 7; ++i)
        {
            if (density[i] > mean + 6) s += std::string ("[EQ ") + range[i] + "] Destaca: " + cut[i] + ".\n\n";
            if (density[i] < mean - 9) s += std::string ("[EQ ") + range[i] + "] Poca energía. Si lo echas en falta, realza 1-2 dB en la pista que corresponda.\n\n";
        }
    return s + "Los consejos de EQ son orientativos: decide con el oído y una canción de referencia.\n";
}
