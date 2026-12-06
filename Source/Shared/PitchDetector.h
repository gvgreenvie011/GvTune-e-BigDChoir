#pragma once
#include <vector>
#include <cmath>
#include <algorithm>

struct PitchResult
{
    bool  voiced = false;
    float period = 0.0f;   // in samples
};

// Detector de tom monofonico (algoritmo YIN, simplificado).
class YinDetector
{
public:
    void prepare (double sampleRate)
    {
        tauMin = std::max (2, (int) (sampleRate / 1000.0)); // ate ~1 kHz
        tauMax = (int) (sampleRate / 70.0);                  // a partir de ~70 Hz
        window = (int) (sampleRate * 0.03);
        diff.assign ((size_t) tauMax + 2, 0.0f);
        cmnd.assign ((size_t) tauMax + 2, 1.0f);
    }

    int getTauMax() const noexcept          { return tauMax; }
    int getRequiredSamples() const noexcept { return window + tauMax + 2; }

    // x: getRequiredSamples() amostras, a mais antiga primeiro
    PitchResult detect (const float* x)
    {
        PitchResult r;

        double energy = 0.0;
        for (int j = tauMax; j < tauMax + window; ++j)
            energy += (double) x[j] * x[j];
        if (std::sqrt (energy / window) < 0.0015)
            return r;

        for (int tau = 1; tau <= tauMax; ++tau)
        {
            float sum = 0.0f;
            for (int j = 0; j < window; j += 2)
            {
                const float d = x[j] - x[j + tau];
                sum += d * d;
            }
            diff[(size_t) tau] = sum;
        }

        cmnd[0] = 1.0f;
        float running = 0.0f;
        for (int tau = 1; tau <= tauMax; ++tau)
        {
            running += diff[(size_t) tau];
            cmnd[(size_t) tau] = running > 0.0f ? diff[(size_t) tau] * (float) tau / running : 1.0f;
        }

        const float threshold = 0.2f;
        int tau = tauMin;
        bool found = false;
        while (tau < tauMax)
        {
            if (cmnd[(size_t) tau] < threshold)
            {
                while (tau + 1 < tauMax && cmnd[(size_t) tau + 1] < cmnd[(size_t) tau])
                    ++tau;
                found = true;
                break;
            }
            ++tau;
        }
        if (! found)
        {
            // plano B (como no YIN original): menor valor, se for razoavelmente claro
            float minV = 1.0e9f;
            for (int t2 = tauMin; t2 < tauMax; ++t2)
                if (cmnd[(size_t) t2] < minV) { minV = cmnd[(size_t) t2]; tau = t2; }
            if (minV > 0.4f)
                return r;
        }

        float t = (float) tau;
        if (tau > 1 && tau < tauMax)
        {
            const float s0 = cmnd[(size_t) tau - 1], s1 = cmnd[(size_t) tau], s2 = cmnd[(size_t) tau + 1];
            const float denom = 2.0f * (s0 - 2.0f * s1 + s2);
            if (std::fabs (denom) > 1.0e-9f)
                t += (s0 - s2) / denom;
        }

        r.voiced = true;
        r.period = t;
        return r;
    }

private:
    int tauMin = 2, tauMax = 600, window = 1300;
    std::vector<float> diff, cmnd;
};
