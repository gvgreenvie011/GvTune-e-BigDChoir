#pragma once
#include <vector>
#include <cmath>
#include <algorithm>
#include <cstdint>

// Rastreador de tom leve e de baixa latencia (monofonico), em dois estagios:
//  1) "grosso": YIN em sinal decimado (~12 kHz), so para achar/confirmar a nota (barato);
//  2) "fino":   correlacao normalizada em taxa cheia, janela curta (1,5 periodo) e so em volta
//               do periodo ja conhecido (+-5%), com interpolacao parabolica (precisao de sub-amostra).
// A estimativa fina usa as amostras mais recentes, entao atrasa ~1,25 periodo (em vez de ~25 ms).
class FastPitch
{
public:
    struct Result { bool voiced = false; float period = 0.0f; float confidence = 0.0f; };

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        D = std::max (1, (int) std::lround (fs / 12000.0));
        fsd = fs / (double) D;

        // filtro anti-alias (sinc com janela de Hann) para o estagio grosso
        taps = 8 * D + 1;
        fir.assign ((size_t) taps, 0.0f);
        const double fc = 0.40 * fsd / fs;
        double sum = 0.0;
        const int mid = (taps - 1) / 2;
        for (int i = 0; i < taps; ++i)
        {
            const double n = (double) (i - mid);
            const double s = n == 0.0 ? 2.0 * fc : std::sin (2.0 * 3.14159265358979 * fc * n) / (3.14159265358979 * n);
            const double w = 0.5 * (1.0 + std::cos (3.14159265358979 * n / (double) (mid + 1)));
            fir[(size_t) i] = (float) (s * w);
            sum += s * w;
        }
        for (auto& c : fir) c = (float) (c / sum);

        tauMinD = std::max (2, (int) (fsd / 1000.0));
        tauMaxD = (int) (fsd / 70.0) + 1;
        winD = tauMaxD + 24;
        needD = winD + tauMaxD + 2;
        coarseEvery = std::max (1, (int) std::lround (0.012 * fsd));

        minPeriod = (float) (fs / 1000.0);
        maxPeriod = (float) (fs / 70.0);

        int size = 1;
        while (size < (int) (4.0 * fs / 70.0) + 16) size <<= 1;
        xr.assign ((size_t) size, 0.0f);
        cs.assign ((size_t) size, 0.0);
        mask = size - 1;
        xd.assign (1024, 0.0f);
        dmask = 1023;
        lin.assign ((size_t) needD + 4, 0.0f);
        diff.assign ((size_t) tauMaxD + 4, 0.0f);
        cmnd.assign ((size_t) tauMaxD + 4, 1.0f);
        ns.assign (4096, 0.0f);
        hop = std::max (D, ((int) std::lround (0.003 * fs) / D) * D);
        reset();
    }

    void reset()
    {
        std::fill (xr.begin(), xr.end(), 0.0f);
        std::fill (cs.begin(), cs.end(), 0.0);
        std::fill (xd.begin(), xd.end(), 0.0f);
        wp = 0; wd = 0; decCount = 0; sinceCoarse = 0; eSum = 0.0;
        tracking = false; lost = 0; P = (float) (fs / 200.0); conf = 0.0f;
    }

    int getHop() const noexcept { return hop; }
    // distancia (amostras) entre o instante mais novo e o centro da ultima medida fina
    float getLag() const noexcept { return lastLag; }
    float getMaxPeriod() const noexcept { return maxPeriod; }

    void push (float x)
    {
        const int64_t i = wp;
        xr[(size_t) (i & mask)] = x;
        cs[(size_t) (i & mask)] = (i > 0 ? cs[(size_t) ((i - 1) & mask)] : 0.0) + (double) x * (double) x;
        ++wp;

        const float old = xr[(size_t) ((i - 512) & mask)];
        eSum += (double) x * x - (i >= 512 ? (double) old * old : 0.0);
        if (eSum < 0.0) eSum = 0.0;

        if (++decCount >= D)
        {
            decCount = 0;
            float y = 0.0f;
            const int64_t last = wp - 1;
            for (int k = 0; k < taps; ++k)
                y += fir[(size_t) k] * xr[(size_t) ((last - k) & mask)];
            xd[(size_t) (wd & dmask)] = y;
            ++wd;
            ++sinceCoarse;
        }
    }

    // chamar uma vez a cada "hop" amostras
    Result analyse()
    {
        Result r;
        const double rms = std::sqrt (eSum / 512.0);
        if (rms < 0.0008)
        {
            tracking = false; lost = 0;
            return r;
        }

        float cP = 0.0f, cC = 0.0f;
        bool haveC = false;
        if (! tracking || sinceCoarse >= coarseEvery)
        {
            sinceCoarse = 0;
            haveC = coarse (cP, cC);
        }

        float nP = 0.0f, nC = 0.0f;
        bool ok = false;

        if (tracking)
        {
            ok = fine (P, nP, nC) && nC >= 0.5f;
            if (haveC && cC > 0.85f && (! ok || std::fabs (cP - P) > 0.08f * P))
            {
                float p2 = 0.0f, c2 = 0.0f;                 // salto de nota: segue o detector grosso
                if (fine (cP, p2, c2) && c2 >= 0.6f) { nP = p2; nC = c2; ok = true; }
            }
            if (ok) lost = 0;
            else if (++lost >= 4) tracking = false;
        }
        else if (haveC)
        {
            float p2 = 0.0f, c2 = 0.0f;
            if (fine (cP, p2, c2) && c2 >= 0.6f) { nP = p2; nC = c2; ok = true; tracking = true; lost = 0; }
        }

        if (ok) { P = std::min (maxPeriod, std::max (minPeriod, nP)); conf = nC; }

        r.voiced = tracking;
        r.period = P;
        r.confidence = conf;
        return r;
    }

private:
    // ---- estagio grosso: YIN no sinal decimado ----
    bool coarse (float& periodFull, float& confidence)
    {
        if (wd < needD) return false;
        for (int i = 0; i < needD; ++i)
            lin[(size_t) i] = xd[(size_t) ((wd - needD + i) & dmask)];

        for (int tau = 1; tau <= tauMaxD; ++tau)
        {
            float sum = 0.0f;
            for (int j = 0; j < winD; j += 2)
            {
                const float d = lin[(size_t) j] - lin[(size_t) (j + tau)];
                sum += d * d;
            }
            diff[(size_t) tau] = sum;
        }
        cmnd[0] = 1.0f;
        float running = 0.0f;
        for (int tau = 1; tau <= tauMaxD; ++tau)
        {
            running += diff[(size_t) tau];
            cmnd[(size_t) tau] = running > 0.0f ? diff[(size_t) tau] * (float) tau / running : 1.0f;
        }

        int tau = tauMinD;
        bool found = false;
        while (tau < tauMaxD)
        {
            if (cmnd[(size_t) tau] < 0.2f)
            {
                while (tau + 1 < tauMaxD && cmnd[(size_t) tau + 1] < cmnd[(size_t) tau]) ++tau;
                found = true;
                break;
            }
            ++tau;
        }
        if (! found)
        {
            float minV = 1.0e9f;
            for (int t2 = tauMinD; t2 < tauMaxD; ++t2)
                if (cmnd[(size_t) t2] < minV) { minV = cmnd[(size_t) t2]; tau = t2; }
            if (minV > 0.4f) return false;
        }

        float t = (float) tau;
        if (tau > 1 && tau < tauMaxD)
        {
            const float s0 = cmnd[(size_t) tau - 1], s1 = cmnd[(size_t) tau], s2 = cmnd[(size_t) tau + 1];
            const float denom = 2.0f * (s0 - 2.0f * s1 + s2);
            if (std::fabs (denom) > 1.0e-9f) t += (s0 - s2) / denom;
        }
        periodFull = t * (float) D;
        confidence = 1.0f - cmnd[(size_t) tau];
        return periodFull >= minPeriod && periodFull <= maxPeriod;
    }

    // ---- estagio fino: correlacao normalizada, janela curta, so perto de P0 ----
    bool fine (float P0, float& periodOut, float& confidence)
    {
        if (P0 < minPeriod || P0 > maxPeriod) return false;
        const int W = std::min (2000, std::max (48, (int) std::lround (1.5f * P0)));
        const int tauLo = std::max (8, (int) std::floor (P0 * 0.95f) - 1);
        const int tauHi = (int) std::ceil (P0 * 1.05f) + 1;
        const int n = tauHi - tauLo + 1;
        if (n < 5 || n > 4000) return false;
        if ((int64_t) (W + tauHi + 4) > (int64_t) mask - 600 || wp < (int64_t) (W + tauHi + 4)) return false;

        const int step = P0 > 500.0f ? 3 : (P0 > 300.0f ? 2 : 1);
        const int64_t t = wp;
        const int64_t a0 = t - W;
        const double EA = cs[(size_t) ((t - 1) & mask)] - cs[(size_t) ((a0 - 1) & mask)];
        if (EA <= 1.0e-9) return false;

        int best = -1;
        float bestV = -2.0f;
        for (int k = 0; k < n; ++k)
        {
            const int tau = tauLo + k;
            const int64_t b0 = a0 - tau;
            float r = 0.0f;
            for (int j = 0; j < W; j += step)
                r += xr[(size_t) ((a0 + j) & mask)] * xr[(size_t) ((b0 + j) & mask)];
            r *= (float) step;
            const double EB = cs[(size_t) ((b0 + W - 1) & mask)] - cs[(size_t) ((b0 - 1) & mask)];
            const float v = (float) (2.0 * (double) r / (EA + EB + 1.0e-12));
            ns[(size_t) k] = v;
            if (v > bestV) { bestV = v; best = k; }
        }
        if (best <= 0 || best >= n - 1) return false;       // pico na borda: periodo mudou demais

        const float y0 = ns[(size_t) best - 1], y1 = ns[(size_t) best], y2 = ns[(size_t) best + 1];
        const float denom = y0 - 2.0f * y1 + y2;
        float delta = 0.0f, peak = y1;
        if (denom < -1.0e-9f)
        {
            delta = 0.5f * (y0 - y2) / denom;
            delta = std::max (-1.0f, std::min (1.0f, delta));
            peak = y1 - 0.25f * (y0 - y2) * delta;
        }
        periodOut = (float) (tauLo + best) + delta;
        lastLag = 0.5f * (float) (W + tauLo + best);
        confidence = std::min (1.0f, peak);
        return true;
    }

    double fs = 44100.0, fsd = 11025.0;
    int D = 4, taps = 33, tauMinD = 11, tauMaxD = 158, winD = 182, needD = 342, coarseEvery = 132, hop = 128;
    float minPeriod = 44.0f, maxPeriod = 630.0f;
    std::vector<float> fir, xr, xd, lin, diff, cmnd, ns;
    std::vector<double> cs;
    int mask = 0, dmask = 1023;
    int64_t wp = 0, wd = 0;
    int decCount = 0, sinceCoarse = 0, lost = 0;
    double eSum = 0.0;
    bool tracking = false;
    float P = 220.0f, conf = 0.0f, lastLag = 275.0f;
};
