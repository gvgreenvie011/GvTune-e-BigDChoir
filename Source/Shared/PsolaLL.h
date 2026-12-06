#pragma once
#include <vector>
#include <cmath>
#include <cstdint>
#include <algorithm>

// Historico curto (um ponto por "hop") do periodo da voz e da razao de correcao, com o instante central
// da medida. Cada grain pede os valores do instante de ONDE ele foi tirado, e nao do instante atual.
struct RatioTrack
{
    static constexpr int N = 64;
    int64_t t[N] {};
    float   P[N] {};
    float   r[N] {};
    int head = 0, count = 0;

    void clear() { head = 0; count = 0; }

    void push (int64_t time, float period, float ratio)
    {
        t[head] = time; P[head] = period; r[head] = ratio;
        head = (head + 1) % N;
        if (count < N) ++count;
    }

    // devolve o periodo e a razao no instante 'time' (interpolacao linear; fora da faixa, o valor mais proximo)
    bool at (double time, float& period, float& ratio) const
    {
        if (count == 0) return false;
        int newest = (head + N - 1) % N;
        if (time >= (double) t[newest]) { period = P[newest]; ratio = r[newest]; return true; }
        for (int k = 1; k < count; ++k)
        {
            const int i1 = (head + N - k) % N, i0 = (i1 + N - 1) % N;
            if (time >= (double) t[i0])
            {
                const double span = (double) (t[i1] - t[i0]);
                const float f = span > 0.0 ? (float) ((time - (double) t[i0]) / span) : 1.0f;
                period = P[i0] + f * (P[i1] - P[i0]);
                ratio  = r[i0] + f * (r[i1] - r[i0]);
                return true;
            }
        }
        const int oldest = (head + N - count) % N;
        period = P[oldest]; ratio = r[oldest];
        return true;
    }
};

// PSOLA de baixa latencia para o Gv Tune.
//  - os grains sao centrados em pulsos reais da voz e alinhados por correlacao com o grain anterior;
//  - o espacamento entre grains e exato (posicao fracionaria, interpolacao cubica): nao ha
//    "tremida" de +-1 amostra que desafinaria o resultado;
//  - o atraso acompanha o periodo da nota (~2,75 periodos, em media), em vez de ser fixo no pior caso.
class PsolaLL
{
public:
    void prepare (int maxPeriodSamples)
    {
        maxP = maxPeriodSamples;
        int size = 1;
        while (size < 3 * maxP + 64) size <<= 1;
        acc.assign ((size_t) size, 0.0f);
        accMask = size - 1;
        seg.assign ((size_t) maxP + 8, 0.0f);
        reset();
    }

    void reset()
    {
        std::fill (acc.begin(), acc.end(), 0.0f);
        active = false; haveEpoch = false; segValid = false;
    }

    // atraso medio entrada->saida para um periodo P (amostras)
    static float averageLatency (float P) { return 2.75f * P + 3.0f; }

    // 'now' = indice da amostra mais recente escrita em 'in'. Chamar uma vez por amostra.
    float tick (const float* in, int inMask, int64_t now, float P, float ratio, bool voiced, const RatioTrack* track = nullptr)
    {
        if (voiced)
        {
            const int Pg = clampP (P);
            if (! active)
            {
                active = true;
                haveEpoch = false;
                segValid = false;
                nextCenter = (double) now + (double) Pg;
            }
            int guard = 0;
            while (nextCenter - (double) Pg <= (double) now && guard++ < 4)
                addGrain (in, inMask, now, P, ratio, track);
        }
        else
        {
            active = false;
        }

        const size_t i = (size_t) (now & (int64_t) accMask);
        const float y = acc[i];
        acc[i] = 0.0f;
        return y;
    }

private:
    int clampP (float P) const { return std::max (16, std::min (maxP, (int) std::lround (P))); }

    static float hermite (const float* in, int inMask, int64_t i0, float f)
    {
        const float y0 = in[(size_t) ((i0 - 1) & (int64_t) inMask)];
        const float y1 = in[(size_t) (i0 & (int64_t) inMask)];
        const float y2 = in[(size_t) ((i0 + 1) & (int64_t) inMask)];
        const float y3 = in[(size_t) ((i0 + 2) & (int64_t) inMask)];
        return y1 + 0.5f * f * (y2 - y0 + f * (2.0f * y0 - 5.0f * y1 + 4.0f * y2 - y3 + f * (3.0f * (y1 - y2) + y3 - y0)));
    }

    double findPeak (const float* in, int inMask, int64_t limit, int Pi) const
    {
        auto sm = [&] (int64_t p) {
            return in[(size_t) ((p - 1) & (int64_t) inMask)] + 2.0f * in[(size_t) (p & (int64_t) inMask)]
                   + in[(size_t) ((p + 1) & (int64_t) inMask)];
        };
        float best = -1.0e30f;
        int64_t bestPos = limit;
        for (int64_t p = limit - Pi + 1; p <= limit; ++p)
        {
            const float v = sm (p);
            if (v > best) { best = v; bestPos = p; }
        }
        const float y0 = sm (bestPos - 1), y1 = best, y2 = sm (bestPos + 1);
        const float den = y0 - 2.0f * y1 + y2;
        double frac = 0.0;
        if (den < -1.0e-9f) frac = std::max (-0.5, std::min (0.5, (double) (0.5f * (y0 - y2) / den)));
        return (double) bestPos + frac;
    }

    void storeSeg (const float* in, int inMask, double pos, int Pi)
    {
        segH = Pi / 2;
        segE = 0.0f;
        const int64_t i0 = (int64_t) std::floor (pos);
        const float fr = (float) (pos - (double) i0);
        for (int j = -segH; j <= segH; ++j)
        {
            const float v = hermite (in, inMask, i0 + j, fr);
            seg[(size_t) (j + segH)] = v;
            segE += v * v;
        }
        segValid = true;
    }

    float corrScore (const float* in, int inMask, int64_t pos, int step) const
    {
        float c = 0.0f, e = 1.0e-9f;
        for (int j = -segH; j <= segH; j += step)
        {
            const float v = in[(size_t) ((pos + j) & (int64_t) inMask)];
            c += v * seg[(size_t) (j + segH)];
            e += v * v;
        }
        return c / std::sqrt (e * (segE + 1.0e-9f));
    }

    double refine (const float* in, int inMask, int64_t pred, int Pi) const
    {
        const int delta = std::max (3, Pi / 4);
        float bestC = -1.0e30f;
        int64_t bestPos = pred;
        for (int d = -delta; d <= delta; d += 2)                      // busca grossa
        {
            const float sc = corrScore (in, inMask, pred + d, 2);
            if (sc > bestC) { bestC = sc; bestPos = pred + d; }
        }
        bestC = -1.0e30f;
        int64_t fineBest = bestPos;
        float sc[5] = { 0, 0, 0, 0, 0 };
        for (int k = -2; k <= 2; ++k)                                 // busca fina, passo 1
        {
            sc[k + 2] = corrScore (in, inMask, bestPos + k, 1);
            if (sc[k + 2] > bestC) { bestC = sc[k + 2]; fineBest = bestPos + k; }
        }
        const int ki = (int) (fineBest - bestPos) + 2;
        double frac = 0.0;
        if (ki >= 1 && ki <= 3)                                       // interpolacao parabolica: fracao de amostra
        {
            const float y0 = sc[ki - 1], y1 = sc[ki], y2 = sc[ki + 1];
            const float den = y0 - 2.0f * y1 + y2;
            if (den < -1.0e-9f) frac = std::max (-0.5, std::min (0.5, (double) (0.5f * (y0 - y2) / den)));
        }
        return (double) fineBest + frac;
    }

    void addGrain (const float* in, int inMask, int64_t now, float P, float ratio, const RatioTrack* track)
    {
        const int Pg = clampP (P);
        const int quarter = std::max (2, Pg / 4);
        const int64_t limit = now - Pg - 3 - quarter;          // pulso mais novo cuja metade direita ja existe

        if (! haveEpoch || std::fabs ((double) limit - epoch) > 8.0 * (double) Pg)
        {
            epoch = findPeak (in, inMask, limit, Pg);
            haveEpoch = true;
            storeSeg (in, inMask, epoch, Pg);
        }
        else
        {
            const double steps = std::floor ((double) (limit - epoch) / (double) P);
            if (steps >= 1.0)
            {
                const int64_t pred = (int64_t) std::llround (epoch + steps * (double) P);
                epoch = refine (in, inMask, pred, Pg);
                storeSeg (in, inMask, epoch, Pg);
            }
            while (epoch > (double) (limit + quarter)) epoch -= (double) Pg;        // nunca le o futuro
        }

        // periodo e razao do instante de onde este grain foi tirado (cancela o vibrato por completo)
        float Pe = P, re = ratio;
        if (track != nullptr) track->at (epoch, Pe, re);
        re = std::max (0.25f, std::min (4.0f, re));

        const double c = nextCenter;
        const int64_t m0 = std::max ((int64_t) std::ceil (c - (double) Pg), now);
        const int64_t m1 = (int64_t) std::floor (c + (double) Pg);
        const double dth = 3.14159265358979 / (double) Pg;
        const double th0 = dth * ((double) m0 - c);
        double cs = std::cos (th0), sn = std::sin (th0);
        const double cd = std::cos (dth), sd = std::sin (dth);
        const float norm = 1.0f / re;

        for (int64_t m = m0; m <= m1; ++m)
        {
            const float w = 0.5f * (1.0f + (float) cs);
            const double pos = epoch + ((double) m - c);
            const int64_t i0 = (int64_t) std::floor (pos);
            const float y = hermite (in, inMask, i0, (float) (pos - (double) i0));
            acc[(size_t) (m & (int64_t) accMask)] += y * w * norm;
            const double t = cs * cd - sn * sd;
            sn = sn * cd + cs * sd;
            cs = t;
        }
        nextCenter += (double) Pe / (double) re;
    }

    std::vector<float> acc, seg;
    int accMask = 0, maxP = 640, segH = 0;
    float segE = 0.0f;
    double nextCenter = 0.0;
    double epoch = 0.0;
    bool active = false, haveEpoch = false, segValid = false;
};
