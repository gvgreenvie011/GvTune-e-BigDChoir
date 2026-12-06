#pragma once
#include <vector>
#include <cmath>
#include <algorithm>
#include <cstdint>

// Reverb de rede de atrasos realimentados (FDN de 8 linhas, matriz de Householder) com
// difusao na entrada, pre-delay, amortecimento de agudos e modulacao leve (sem "metalico").
// C++ puro, testavel fora do JUCE.
namespace verb
{
    struct Room
    {
        const char* name;
        float rt60;        // tempo de decaimento (s) para Tamanho = 1
        float size;        // escala dos atrasos internos (tamanho fisico do espaco)
        float hfScale;     // 1 = brilhante, <1 = mais escuro (paredes absorvem agudos)
        float predelayMs;
    };

    // indice 0 = totalmente seco (reverb desligado)
    inline constexpr Room kRooms[7] =
    {
        { "Seco",     0.0f, 0.0f, 1.00f,  0.0f },
        { "Estudio",  0.35f, 0.35f, 0.85f,  3.0f },
        { "Sala",     0.90f, 0.55f, 0.80f,  8.0f },
        { "Plate",    1.80f, 0.70f, 1.15f,  4.0f },
        { "Salao",    2.60f, 0.95f, 0.75f, 22.0f },
        { "Capela",   3.80f, 1.10f, 0.62f, 30.0f },
        { "Catedral", 6.50f, 1.45f, 0.52f, 42.0f },
    };

    class Reverb
    {
    public:
        static constexpr int N = 8;

        void prepare (double sampleRate)
        {
            fs = sampleRate;
            maxLen = (int) (fs * 0.30) + 8;               // ate ~300 ms por linha (tamanho 2x)
            int size = 1;
            while (size < maxLen + 16) size <<= 1;
            for (auto& l : line) l.assign ((size_t) size, 0.0f);
            lineMask = size - 1;

            int pdSize = 1;
            while (pdSize < (int) (fs * 0.1) + 8) pdSize <<= 1;
            pdL.assign ((size_t) pdSize, 0.0f);
            pdR.assign ((size_t) pdSize, 0.0f);
            pdMask = pdSize - 1;

            static const float apMsL[4] = { 4.7f, 6.9f, 9.3f, 12.1f };
            static const float apMsR[4] = { 5.3f, 7.7f, 10.1f, 13.3f };
            for (int i = 0; i < 4; ++i)
            {
                apL[i].init ((int) (fs * apMsL[i] / 1000.0));
                apR[i].init ((int) (fs * apMsR[i] / 1000.0));
            }
            hpK = (float) std::exp (-2.0 * 3.14159265358979 * 140.0 / fs);
            clear();
            setParams (2.0f, 0.7f, 0.6f, 10.0f);
            for (int i = 0; i < N; ++i) lenCur[i] = lenTarget[i];
        }

        void clear()
        {
            for (auto& l : line) std::fill (l.begin(), l.end(), 0.0f);
            std::fill (pdL.begin(), pdL.end(), 0.0f);
            std::fill (pdR.begin(), pdR.end(), 0.0f);
            for (auto& a : apL) a.clear();
            for (auto& a : apR) a.clear();
            for (int i = 0; i < N; ++i) lp[i] = 0.0f;
            wp = 0; pdW = 0; hpL = hpR = 0.0f; xL1 = xR1 = 0.0f;
            lfoPhase = 0.0;
        }

        // rt60: s | sizeScale: escala dos atrasos | brightness 0..1 | predelayMs
        void setParams (float rt60Sec, float sizeScale, float brightness, float predelayMs)
        {
            static const float baseMs[N] = { 29.7f, 37.1f, 41.1f, 43.7f, 53.0f, 61.3f, 67.7f, 73.9f };
            const float sc = std::max (0.2f, std::min (2.0f, sizeScale));
            for (int i = 0; i < N; ++i)
            {
                const float len = std::max (12.0f, std::min ((float) (maxLen - 40), (float) (fs * baseMs[i] * sc / 1000.0)));
                lenTarget[i] = len;
                const float rt = std::max (0.05f, rt60Sec) * (1.0f + 0.4f * std::min (1.0f, rt60Sec / 1.5f));
                // ganho por volta para atingir o RT60 desejado
                gain[i] = (float) std::pow (10.0, -3.0 * (double) len / (fs * (double) rt));
            }
            // agudos: 1,6 kHz (escuro) ... 14 kHz (brilhante)
            const float b = std::max (0.0f, std::min (1.0f, brightness));
            const double fc = 1600.0 * std::pow (14000.0 / 1600.0, (double) b);
            dampK = (float) std::exp (-2.0 * 3.14159265358979 * std::min (fc, fs * 0.45) / fs);
            predelay = std::max (0.0f, std::min (95.0f, predelayMs)) * (float) fs / 1000.0f;
        }

        void process (float inL, float inR, float& outL, float& outR)
        {
            // pre-delay
            pdL[(size_t) (pdW & pdMask)] = inL;
            pdR[(size_t) (pdW & pdMask)] = inR;
            const int pd = (int) predelay;
            float xl = pdL[(size_t) ((pdW - pd) & pdMask)];
            float xr = pdR[(size_t) ((pdW - pd) & pdMask)];
            ++pdW;

            // filtro passa-altas (tira o "barro" dos graves) e difusao
            hpL = hpK * (hpL + xl - xL1); xL1 = xl; xl = hpL;
            hpR = hpK * (hpR + xr - xR1); xR1 = xr; xr = hpR;
            for (auto& a : apL) xl = a.process (xl);
            for (auto& a : apR) xr = a.process (xr);

            // modulacao lenta dos atrasos
            lfoPhase += 0.37 / fs;
            if (lfoPhase > 1.0) lfoPhase -= 1.0;

            float d[N], v[N];
            float sum = 0.0f;
            for (int i = 0; i < N; ++i)
            {
                lenCur[i] += std::max (-0.02f, std::min (0.02f, lenTarget[i] - lenCur[i]));   // troca de tamanho sem estalo
                const double ph = lfoPhase + (double) i * 0.125;
                const float mod = 1.5f * (float) std::sin (6.28318530718 * ph) * (float) (fs / 44100.0);
                float rd = (float) wp - (lenCur[i] + mod);
                const int64_t i0 = (int64_t) std::floor (rd);
                const float fr = rd - (float) i0;
                const float a0 = line[i][(size_t) (i0 & lineMask)];
                const float a1 = line[i][(size_t) ((i0 + 1) & lineMask)];
                d[i] = a0 + fr * (a1 - a0);

                lp[i] = (1.0f - dampK) * d[i] + dampK * lp[i];     // agudos morrem mais rapido
                v[i] = lp[i] * gain[i];
                sum += v[i];
            }
            const float s = sum * (2.0f / (float) N);
            for (int i = 0; i < N; ++i)
            {
                const float in = (i & 1) ? xr : xl;
                line[i][(size_t) (wp & lineMask)] = v[i] - s + in * 0.5f;
            }
            ++wp;

            static const float sL[N] = { 1, 1, -1, -1, 1, 1, -1, -1 };
            static const float sR[N] = { 1, -1, -1, 1, 1, -1, -1, 1 };
            float l = 0.0f, r = 0.0f;
            for (int i = 0; i < N; ++i) { l += sL[i] * d[i]; r += sR[i] * d[i]; }
            outL = l * 0.35f;
            outR = r * 0.35f;
        }

    private:
        struct Allpass
        {
            std::vector<float> buf; int mask = 0, pos = 0, len = 1;
            void init (int length) { len = std::max (2, length); int s = 1; while (s < len + 2) s <<= 1; buf.assign ((size_t) s, 0.0f); mask = s - 1; pos = 0; }
            void clear() { std::fill (buf.begin(), buf.end(), 0.0f); pos = 0; }
            float process (float x)
            {
                const float d = buf[(size_t) ((pos - len) & mask)];
                const float w = x + 0.55f * d;
                buf[(size_t) (pos & mask)] = w;
                ++pos;
                return d - 0.55f * w;
            }
        };

        double fs = 44100.0;
        int maxLen = 14000, lineMask = 0, pdMask = 0;
        std::vector<float> line[N], pdL, pdR;
        Allpass apL[4], apR[4];
        float lenCur[N] {}, lenTarget[N] {}, gain[N] {}, lp[N] {};
        float dampK = 0.5f, predelay = 0.0f, hpK = 0.98f, hpL = 0.0f, hpR = 0.0f, xL1 = 0.0f, xR1 = 0.0f;
        int64_t wp = 0, pdW = 0;
        double lfoPhase = 0.0;
    };
}
