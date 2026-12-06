#pragma once
#include <vector>
#include <cmath>
#include <cstdint>
#include <algorithm>

// Uma voz de harmonia, por PSOLA simplificado: pega "grains" de 2 periodos
// da voz de entrada e os re-espaca na saida. Isso muda a nota mas preserva
// o timbre (formantes) da voz, por isso soa natural em intervalos pequenos.
class PsolaVoice
{
public:
    void prepare (int maxPeriodSamples)
    {
        maxPeriod = maxPeriodSamples;
        int size = 1;
        while (size < 4 * maxPeriod + 8) size <<= 1;
        acc.assign ((size_t) size, 0.0f);
        accMask = size - 1;
        reset();
    }

    void reset()
    {
        std::fill (acc.begin(), acc.end(), 0.0f);
        readIdx = 0;
        countdown = 0.0f;
        haveEpoch = false;
    }

    // atraso (em amostras) entre o "agora" da entrada e o ponto de onde os grains sao lidos
    static int inputDelayFor (int maxPeriodSamples) { return (int) (1.8f * (float) maxPeriodSamples) + 2; }
    // latencia total, entrada -> saida
    static int latencyFor (int maxPeriodSamples)    { return inputDelayFor (maxPeriodSamples) + maxPeriodSamples; }

    // Latencia total em relacao a entrada: latencyFor(maxPeriod) (+ extraDelay)
    float tick (const float* in, int inMask, int64_t writePos,
                float period, float ratio, int extraDelay)
    {
        if (countdown <= 0.0f)
        {
            addGrain (in, inMask, writePos, period, ratio, extraDelay);
            countdown += period / ratio;
        }
        countdown -= 1.0f;

        const float y = acc[(size_t) readIdx];
        acc[(size_t) readIdx] = 0.0f;
        readIdx = (readIdx + 1) & accMask;
        return y;
    }

private:
    void addGrain (const float* in, int inMask, int64_t writePos,
                   float period, float ratio, int extraDelay)
    {
        const int P = std::max (8, std::min (maxPeriod, (int) period));
        const int center = (readIdx + maxPeriod) & accMask;

        // instante "desejado" na entrada
        const int64_t T = writePos - 1 - (int64_t) (inputDelayFor (maxPeriod) + extraDelay);
        if (! haveEpoch) { epoch = T; haveEpoch = true; }

        // anda na grade de periodos ate o pulso mais proximo de T...
        const double steps = std::floor ((double) (T - epoch) / (double) P + 0.5);
        epoch += (int64_t) std::llround (steps * (double) P);

        // ...e ajusta para o pico local, para o grain ficar centrado num pulso da voz
        const int half = std::max (2, P / 5);
        float best = -1.0e30f;
        int64_t bestPos = epoch;
        for (int k = -half; k <= half; ++k)
        {
            const float v = in[(size_t) ((epoch + k) & (int64_t) inMask)];
            if (v > best) { best = v; bestPos = epoch + k; }
        }
        epoch = bestPos;

        const float norm = 1.0f / std::sqrt (ratio); // mantem o volume parecido em qualquer intervalo
        const float pi = 3.14159265358979f;
        for (int k = -P; k <= P; ++k)
        {
            const float w = 0.5f * (1.0f + std::cos (pi * (float) k / (float) P));
            acc[(size_t) ((center + k) & accMask)] += in[(size_t) ((epoch + k) & (int64_t) inMask)] * w * norm;
        }
    }

    std::vector<float> acc;
    int accMask = 0, readIdx = 0, maxPeriod = 600;
    float countdown = 0.0f;
    int64_t epoch = 0;
    bool haveEpoch = false;
};
