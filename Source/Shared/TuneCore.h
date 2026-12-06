#pragma once
#include <cmath>
#include <algorithm>

// Logica de afinacao do Gv Tune (C++ puro, testavel fora do JUCE).
namespace tune
{
    inline int pc (int n) { return ((n % 12) + 12) % 12; }

    struct ScaleDef { const char* name; int deg[7]; int count; };
    inline constexpr ScaleDef kScales[10] =
    {
        { "Cromatica",       { 0, 1, 2, 3, 4, 5, 6 },  12 },   // especial: todas as notas
        { "Maior",           { 0, 2, 4, 5, 7, 9, 11 }, 7 },
        { "Menor natural",   { 0, 2, 3, 5, 7, 8, 10 }, 7 },
        { "Menor harmonica", { 0, 2, 3, 5, 7, 8, 11 }, 7 },
        { "Menor melodica",  { 0, 2, 3, 5, 7, 9, 11 }, 7 },
        { "Dorico",          { 0, 2, 3, 5, 7, 9, 10 }, 7 },
        { "Frigio",          { 0, 1, 3, 5, 7, 8, 10 }, 7 },
        { "Lidio",           { 0, 2, 4, 6, 7, 9, 11 }, 7 },
        { "Mixolidio",       { 0, 2, 4, 5, 7, 9, 10 }, 7 },
        { "Locrio",          { 0, 1, 3, 5, 6, 8, 10 }, 7 },
    };

    class Corrector
    {
    public:
        void setScale (int key, int scaleIndex)
        {
            const auto& s = kScales[std::max (0, std::min (9, scaleIndex))];
            for (auto& m : mask) m = false;
            if (s.count == 12) { for (auto& m : mask) m = true; }
            else for (int i = 0; i < 7; ++i) mask[pc (key + s.deg[i])] = true;
            haveTarget = false;
        }

        void setHeld (const bool* held128, int n = 128)
        {
            heldCount = 0;
            for (int i = 0; i < 128 && i < n; ++i) { held[i] = held128[i]; if (held[i]) ++heldCount; }
        }

        void reset() { haveTarget = false; corr = 0.0f; }

        int nearestScaleNote (float midi) const
        {
            const int c = (int) std::lround (midi);
            int best = c;
            float bestD = 1.0e9f;
            for (int n = c - 6; n <= c + 6; ++n)
            {
                if (! mask[pc (n)]) continue;
                const float d = std::fabs (midi - (float) n);
                if (d < bestD) { bestD = d; best = n; }
            }
            return best;
        }

        // nota tocada no teclado (qualquer oitava) mais proxima da voz; -1 se nenhuma
        int nearestHeld (float midi) const
        {
            float bestD = 1.0e9f;
            int best = -1;
            for (int n = 0; n < 128; ++n)
            {
                if (! held[n]) continue;
                const int cand = n + 12 * (int) std::lround ((midi - (float) n) / 12.0f);
                const float d = std::fabs (midi - (float) cand);
                if (d < bestD) { bestD = d; best = cand; }
            }
            return best;
        }

        // Chamado a cada "hop". Devolve a correcao em cents (positivo = subir).
        float step (bool voiced, float midi, float speedMs, float hopSec, bool midiMode)
        {
            if (! voiced)
            {
                haveTarget = false;
                corr *= 0.5f;
                target = -1;
                return corr;
            }

            if (midiMode)
            {
                target = heldCount > 0 ? nearestHeld (midi) : -1;
                if (target < 0) { corr = 0.0f; return 0.0f; }
            }
            else
            {
                if (! haveTarget || std::fabs (midi - (float) curTarget) > 0.65f)
                {
                    curTarget = nearestScaleNote (midi);
                    haveTarget = true;
                }
                target = curTarget;
            }

            const float err = ((float) target - midi) * 100.0f;
            const float alpha = speedMs <= 0.5f ? 1.0f : 1.0f - std::exp (-hopSec * 1000.0f / speedMs);
            corr += (err - corr) * alpha;
            return corr;
        }

        int   getTarget() const { return target; }
        float getCorrection() const { return corr; }

    private:
        bool mask[12] {};
        bool held[128] {};
        int  heldCount = 0;
        bool haveTarget = false;
        int  curTarget = 60, target = -1;
        float corr = 0.0f;
    };
}
