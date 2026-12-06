#pragma once
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <algorithm>

// Motor harmonico do BigD Choir (C++ puro, sem JUCE, para poder ser testado).
// Dada a nota da melodia, escolhe o acorde (dentro da escala) e distribui as
// vozes Soprano / Contralto / Tenor / Baixo com conducao de vozes suave.
namespace harmony
{
    inline int pc (int n) { return ((n % 12) + 12) % 12; }

    inline const char* noteNameOfPc (int p)
    {
        static const char* n[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        return n[pc (p)];
    }

    struct HeptScale { const char* name; int deg[7]; };
    inline constexpr HeptScale kScales[9] =
    {
        { "Maior",           { 0, 2, 4, 5, 7, 9, 11 } },
        { "Menor natural",   { 0, 2, 3, 5, 7, 8, 10 } },
        { "Menor harmonica", { 0, 2, 3, 5, 7, 8, 11 } },
        { "Menor melodica",  { 0, 2, 3, 5, 7, 9, 11 } },
        { "Dorico",          { 0, 2, 3, 5, 7, 9, 10 } },
        { "Frigio",          { 0, 1, 3, 5, 7, 8, 10 } },
        { "Lidio",           { 0, 2, 4, 6, 7, 9, 11 } },
        { "Mixolidio",       { 0, 2, 4, 5, 7, 9, 10 } },
        { "Locrio",          { 0, 1, 3, 5, 6, 8, 10 } },
    };

    enum Role { Soprano = 0, Contralto = 1, Tenor = 2, Baixo = 3, numRoles = 4 };

    struct Result
    {
        int  chordRootPc = -1;     // -1 = ainda sem acorde
        int  quality     = 0;      // 0 maior, 1 menor, 2 diminuto, 3 aumentado
        int  pitch[4]    = { -1, -1, -1, -1 };   // nota MIDI de cada voz
    };

    class Engine
    {
    public:
        void setScale (int key, int scaleIndex)
        {
            keyPc = pc (key);
            scale = &kScales[std::max (0, std::min (8, scaleIndex))];
            reset();
        }
        void setLeadRole (int r)  { leadRole = std::max (0, std::min (2, r)); }
        void setRichness (int r)  { richness = std::max (0, std::min (2, r)); }

        void reset()
        {
            curRoot = -1;
            for (int i = 0; i < 4; ++i) prevPitch[i] = -1;
            prevLead = -1;
            res = Result();
        }

        // nota da melodia (MIDI inteiro, pertencente a escala)
        const Result& update (int leadNote)
        {
            const int d = degreeOf (pc (leadNote));
            if (d < 0 || scale == nullptr) return res;
            selectChord (d);
            assign (leadNote);
            return res;
        }

        const Result& current() const { return res; }

    private:
        int degreeOf (int p) const
        {
            for (int i = 0; i < 7; ++i)
                if (pc (keyPc + scale->deg[i]) == p) return i;
            return -1;
        }

        int numOffsets() const { return richness == 0 ? 3 : (richness == 1 ? 4 : 5); }
        static int offsetAt (int i) { static const int o[5] = { 0, 2, 4, 6, 8 }; return o[i]; }

        bool chordContains (int root, int d) const
        {
            const int off = (d - root + 7) % 7;
            for (int i = 0; i < numOffsets(); ++i)
                if (offsetAt (i) % 7 == off) return true;
            return false;
        }

        void selectChord (int d)
        {
            if (curRoot >= 0 && chordContains (curRoot, d))
                return;   // a melodia cabe no acorde atual: mantem (sem trocar de acorde a toa)

            static const float base[7] = { 0.0f, 2.0f, 3.0f, 0.8f, 0.5f, 1.2f, 4.0f };   // I ii iii IV V vi vii
            float best = 1.0e9f;
            int bestR = 0;
            for (int r = 0; r < 7; ++r)
            {
                if (! chordContains (r, d)) continue;
                float s = base[r];
                const int off = (d - r + 7) % 7;
                if (off == 6 || off == 1) s += 0.8f;                 // melodia como extensao (7a/9a): menos estavel
                if (curRoot >= 0)
                {
                    const int step = (r - curRoot + 7) % 7;
                    if (step == 3 || step == 4) s -= 1.0f;           // movimento de 4a/5a
                    else if (step == 5)         s -= 0.3f;
                }
                if (s < best) { best = s; bestR = r; }
            }
            curRoot = bestR;
        }

        void buildChord()
        {
            chordMask = 0;
            for (int i = 0; i < numOffsets(); ++i)
                chordMask |= 1u << pc (keyPc + scale->deg[(curRoot + offsetAt (i)) % 7]);
            rootPc = pc (keyPc + scale->deg[curRoot]);

            const int third = (scale->deg[(curRoot + 2) % 7] - scale->deg[curRoot] + 12) % 12;
            const int fifth = (scale->deg[(curRoot + 4) % 7] - scale->deg[curRoot] + 12) % 12;
            res.quality = (third == 4 && fifth == 8) ? 3 : (third == 4 ? 0 : (fifth == 6 ? 2 : 1));
            res.chordRootPc = rootPc;
        }

        struct Cand { int p; float c; };

        // busca conjunta das 4 vozes: custo total minimo, sem cruzar vozes
        void search (int role, float acc)
        {
            if (acc >= bestTotal) return;
            if (role == 4)
            {
                bestTotal = acc;
                for (int i = 0; i < 4; ++i) bestP[i] = curP[i];
                return;
            }
            for (int i = 0; i < nc[role]; ++i)
            {
                const Cand& cd = cands[role][i];
                if (enforceOrder && role > 0 && cd.p > curP[role - 1] - 2) continue;

                float c = acc + cd.c;
                for (int k = 0; k < role; ++k)
                {
                    const int dd = std::abs (cd.p - curP[k]);
                    if (dd < 2) c += 50.0f;
                    else if (dd < 3) c += 3.0f;
                    if (pc (cd.p) == pc (curP[k])) c += (role == leadRole || k == leadRole) ? 2.0f : 6.0f;
                }
                curP[role] = cd.p;
                search (role + 1, c);
            }
        }

        void assign (int lead)
        {
            buildChord();

            // janela (relativa a melodia) de cada voz, conforme a posicao da voz do cantor; 3o valor = dobra em unissono
            // (limite de -17 semitons: o PSOLA abre buracos no som em descidas maiores)
            static const int win[3][4][3] =
            {
                { {  0,  0, 1 }, { -9, -3, 0 }, { -15,  -8, 0 }, { -17, -11, 0 } },   // voz do cantor = soprano
                { {  3,  9, 0 }, {  0,  0, 1 }, {  -9,  -3, 0 }, { -17, -11, 0 } },   // voz do cantor = contralto
                { {  7, 13, 0 }, {  2,  8, 0 }, {   0,   0, 1 }, { -14,  -5, 0 } },   // voz do cantor = tenor
            };

            bool done = false;
            for (int pass = 0; pass < 3 && ! done; ++pass)
            {
                // passada 0: so notas do acorde; 1: notas da escala; 2: sem exigir ordem (ultimo recurso)
                enforceOrder = pass < 2;
                for (int role = 0; role < 4; ++role)
                {
                    const int* w = win[leadRole][role];
                    nc[role] = 0;
                    if (w[2] == 1) { cands[role][nc[role]++] = { lead, 0.0f }; continue; }

                    const int mid = lead + (w[0] + w[1]) / 2;
                    const int prev = prevPitch[role] >= 0 ? prevPitch[role] : mid;
                    for (int cand = w[0] + lead; cand <= w[1] + lead && nc[role] < 24; ++cand)
                    {
                        if (pass == 0 && ! (chordMask & (1u << pc (cand)))) continue;
                        if (pass >= 1 && degreeOf (pc (cand)) < 0) continue;

                        float c = std::fabs ((float) (cand - prev)) + 0.15f * std::fabs ((float) (cand - mid));
                        if (role == Baixo)
                        {
                            if (pc (cand) == rootPc) c -= 4.0f;
                            else if (pc (cand) == pc (rootPc + 7)) c -= 1.0f;
                        }
                        // evita quintas/oitavas paralelas com a melodia
                        if (prevLead >= 0 && prevPitch[role] >= 0 && cand != prevPitch[role] && lead != prevLead)
                        {
                            const int pi = pc (prevPitch[role] - prevLead), ni = pc (cand - lead);
                            if (pi == ni && (ni == 7 || ni == 0)) c += 12.0f;
                        }
                        cands[role][nc[role]++] = { cand, c };
                    }
                }

                bestTotal = 1.0e9f;
                search (0, 0.0f);
                done = bestTotal < 1.0e8f;
            }

            if (! done)
                for (int i = 0; i < 4; ++i) bestP[i] = lead + (win[leadRole][i][0] + win[leadRole][i][1]) / 2;

            for (int i = 0; i < 4; ++i) { res.pitch[i] = bestP[i]; prevPitch[i] = bestP[i]; }
            prevLead = lead;
        }

        Cand cands[4][24];
        int  nc[4] = { 0, 0, 0, 0 };
        int  curP[4] = { 0, 0, 0, 0 }, bestP[4] = { 0, 0, 0, 0 };
        float bestTotal = 1.0e9f;
        bool enforceOrder = true;

        const HeptScale* scale = &kScales[0];
        int keyPc = 0, leadRole = 1, richness = 0;
        int curRoot = -1, rootPc = 0;
        unsigned chordMask = 0;
        int prevPitch[4] = { -1, -1, -1, -1 };
        int prevLead = -1;
        Result res;
    };
}
