#include "BigDProcessor.h"
#include "BigDEditor.h"
#include <cmath>

namespace
{
    const char* keyNames[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const char* partNames[4] = { "Soprano", "Contralto", "Tenor", "Baixo" };

    const float defaultLevel[4] = { -6.0f, -6.0f, -7.0f, -8.0f };
    const float defaultPan[4]   = { -0.4f, 0.4f, -0.7f, 0.7f };
}

BigDProcessor::BigDProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    keyP      = apvts.getRawParameterValue ("key");
    scaleP    = apvts.getRawParameterValue ("scale");
    roleP     = apvts.getRawParameterValue ("role");
    richP     = apvts.getRawParameterValue ("rich");
    choirP    = apvts.getRawParameterValue ("choir");
    doubleP   = apvts.getRawParameterValue ("double");
    dryP      = apvts.getRawParameterValue ("dry");
    wetP      = apvts.getRawParameterValue ("wet");
    humanizeP = apvts.getRawParameterValue ("humanize");
    widthP    = apvts.getRawParameterValue ("width");
    breathP   = apvts.getRawParameterValue ("breath");
    roomP     = apvts.getRawParameterValue ("room");
    amountP   = apvts.getRawParameterValue ("amount");
    sizeP     = apvts.getRawParameterValue ("rsize");
    brightP   = apvts.getRawParameterValue ("bright");
    sendP     = apvts.getRawParameterValue ("send");

    for (int p = 0; p < numParts; ++p)
    {
        const juce::String id = "p" + juce::String (p + 1) + "_";
        onP[p]    = apvts.getRawParameterValue (id + "on");
        levelP[p] = apvts.getRawParameterValue (id + "level");
        panP[p]   = apvts.getRawParameterValue (id + "pan");
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout BigDProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    StringArray keys, scaleNames;
    for (auto* k : keyNames) keys.add (k);
    for (auto& s : harmony::kScales) scaleNames.add (s.name);

    const auto dB = AudioParameterFloatAttributes().withLabel ("dB");

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "key", 1 },   "Tonalidade", keys, 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "scale", 1 }, "Escala", scaleNames, 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "role", 1 },  "Sua voz e",
                    StringArray { "Soprano", "Contralto", "Tenor" }, 1));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "rich", 1 },  "Acordes",
                    StringArray { "Triades", "Setimas", "Nonas" }, 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "choir", 1 }, "Coro",
                    StringArray { "Solo (1 por parte)", "Dupla (2 por parte)" }, 0));
    layout.add (std::make_unique<AudioParameterBool>   (ParameterID { "double", 1 }, "Dobrar minha voz", false));
    layout.add (std::make_unique<AudioParameterFloat>  (ParameterID { "dry", 1 },   "Voz original",
                    NormalisableRange<float> (-60.0f, 6.0f, 0.1f), 0.0f, dB));
    layout.add (std::make_unique<AudioParameterFloat>  (ParameterID { "wet", 1 },   "Coral",
                    NormalisableRange<float> (-60.0f, 6.0f, 0.1f), 0.0f, dB));
    layout.add (std::make_unique<AudioParameterFloat>  (ParameterID { "humanize", 1 }, "Humanizacao",
                    NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.5f));
    layout.add (std::make_unique<AudioParameterFloat>  (ParameterID { "width", 1 }, "Abertura",
                    NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.8f));
    layout.add (std::make_unique<AudioParameterFloat>  (ParameterID { "breath", 1 }, "Consoantes",
                    NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.5f));

    StringArray rooms;
    for (auto& r : verb::kRooms) rooms.add (r.name);
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "room", 1 }, "Ambiente", rooms, 5));
    layout.add (std::make_unique<AudioParameterFloat>  (ParameterID { "amount", 1 }, "Quantidade de ambiente",
                    NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.35f));
    layout.add (std::make_unique<AudioParameterFloat>  (ParameterID { "rsize", 1 }, "Tamanho do ambiente",
                    NormalisableRange<float> (0.5f, 1.5f, 0.01f), 1.0f));
    layout.add (std::make_unique<AudioParameterFloat>  (ParameterID { "bright", 1 }, "Brilho do ambiente",
                    NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.55f));
    layout.add (std::make_unique<AudioParameterFloat>  (ParameterID { "send", 1 }, "Ambiente na sua voz",
                    NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.25f));

    for (int p = 0; p < numParts; ++p)
    {
        const String id   = "p" + String (p + 1) + "_";
        const String name = String (partNames[p]) + " ";
        layout.add (std::make_unique<AudioParameterBool>  (ParameterID { id + "on", 1 }, name + "ativo", true));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { id + "level", 1 }, name + "volume",
                        NormalisableRange<float> (-36.0f, 6.0f, 0.1f), defaultLevel[p], dB));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { id + "pan", 1 }, name + "pan",
                        NormalisableRange<float> (-1.0f, 1.0f, 0.01f), defaultPan[p]));
    }
    return layout;
}

bool BigDProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;
    const auto in = layouts.getMainInputChannelSet();
    return in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono();
}

void BigDProcessor::prepareToPlay (double sampleRate, int)
{
    fs = sampleRate;
    detector.prepare (fs);
    maxPeriod = detector.getTauMax() + 2;
    latency = PsolaVoice::latencyFor (maxPeriod);
    setLatencySamples (latency);

    const int size = juce::nextPowerOfTwo ((int) (fs * 0.5));
    inMask = size - 1;
    ringL.assign ((size_t) size, 0.0f);
    ringR.assign ((size_t) size, 0.0f);
    ringM.assign ((size_t) size, 0.0f);
    detectBuf.assign ((size_t) detector.getRequiredSamples(), 0.0f);

    reverb.prepare (fs);
    lastRoom = -1; lastSize = lastBright = -1.0f; rgCur = 0.0f; reverb.clear();
    hop = juce::jmax (64, (int) (fs * 0.006));
    hopCounter = 0;
    writePos = 0;

    period = (float) (fs * 0.008);
    voicedState = false;
    unvoicedCount = 0;
    haveNote = false;
    lastKey = lastScale = lastRole = lastRich = -1;
    dryGain = 1.0f;
    voicedGate = 0.0f;
    voicing = harmony::Result();

    for (int v = 0; v < numVoices; ++v)
    {
        voices[v].prepare (maxPeriod);
        juce::Random rng (4321 + v * 91);
        detuneStatic[v] = rng.nextFloat() * 2.0f - 1.0f;
        delayStatic[v]  = rng.nextFloat();
        lfoRate[v]      = 0.25f + rng.nextFloat() * 0.45f;
        lfoPhase[v]     = rng.nextFloat() * 6.2831853f;
        voiceTargetRatio[v] = voiceRatio[v] = 1.0f;
        voiceExtra[v] = 0;
        voiceGain[v] = 0.0f;
        voiceOn[v] = false;
    }
}

int BigDProcessor::nearestScaleNote (float midi) const
{
    const int c = (int) std::lround (midi);
    int best = c;
    float bestD = 1.0e9f;
    for (int n = c - 6; n <= c + 6; ++n)
    {
        if (! inScale[harmony::pc (n)]) continue;
        const float d = std::fabs (midi - (float) n);
        if (d < bestD) { bestD = d; best = n; }
    }
    return best;
}

void BigDProcessor::analyse()
{
    // 1) detectar o tom da voz
    const int req = detector.getRequiredSamples();
    const int64_t start = writePos - req;
    for (int j = 0; j < req; ++j)
        detectBuf[(size_t) j] = ringM[(size_t) ((start + j) & (int64_t) inMask)];

    {
        double e = 0.0;
        const int n = juce::jmin (1024, req);
        for (int j = req - n; j < req; ++j) e += (double) detectBuf[(size_t) j] * detectBuf[(size_t) j];
        dbgLevelDb.store (juce::Decibels::gainToDecibels ((float) std::sqrt (e / n), -100.0f));
    }

    const auto res = detector.detect (detectBuf.data());
    if (res.voiced)
    {
        unvoicedCount = 0;
        if (voicedState && std::fabs (res.period - period) < 0.1f * period)
            period = 0.5f * (period + res.period);
        else
            period = res.period;
        voicedState = true;
    }
    else if (++unvoicedCount >= 3)
    {
        voicedState = false;
    }

    // 2) nota atual dentro da escala (com histerese) e harmonizacao em 4 partes
    if (voicedState)
    {
        const float freq = (float) fs / period;
        const float midi = 69.0f + 12.0f * std::log2 (freq / 440.0f);
        if (! haveNote || std::fabs (midi - (float) curNote) > 0.65f)
        {
            const int n = nearestScaleNote (midi);
            if (! haveNote || n != curNote)
            {
                curNote = n;
                voicing = engine.update (curNote);
            }
            haveNote = true;
        }
    }

    dbgVoiced.store (voicedState ? 1 : 0);
    dbgFreq.store (voicedState ? (float) fs / period : 0.0f);
    dbgNote.store (voicedState && haveNote ? curNote : -1);
    dbgChordRoot.store (voicing.chordRootPc);
    dbgChordQuality.store (voicing.quality);
    dbgLeadRole.store (leadRole);
    for (int i = 0; i < 4; ++i) dbgPitch[i].store (voicedState && haveNote ? voicing.pitch[i] : -1);

    // 3) razao de transposicao de cada voz
    const float hopSec = (float) hop / (float) fs;
    for (int v = 0; v < numVoices; ++v)
    {
        const int part = v % numParts;
        const int copy = v / numParts;

        lfoPhase[v] += 6.2831853f * lfoRate[v] * hopSec;
        if (lfoPhase[v] > 6.2831853f) lfoPhase[v] -= 6.2831853f;

        float ratio = 1.0f;
        if (voiceOn[v] && voicedState && haveNote && voicing.pitch[part] >= 0)
        {
            int semis = voicing.pitch[part] - curNote;
            if (semis < -17) semis += 12;            // abaixo disso o PSOLA abre buracos
            const float spread = copy == 0 ? 6.0f : 13.0f;
            const float cents = humanizeAmt * (spread * detuneStatic[v] + 5.0f * std::sin (lfoPhase[v]));
            ratio = std::pow (2.0f, (float) semis / 12.0f + cents / 1200.0f);
        }
        voiceTargetRatio[v] = ratio;
        voiceExtra[v] = (int) ((0.004f + humanizeAmt * 0.016f * (0.4f + delayStatic[v]) + (float) copy * 0.011f) * (float) fs);
    }
}

void BigDProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numIn = getTotalNumInputChannels();
    const int numSamples = buffer.getNumSamples();
    for (int ch = numIn; ch < buffer.getNumChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);

    // configuracao do motor de harmonia
    const int key = (int) keyP->load(), scale = (int) scaleP->load();
    const int role = (int) roleP->load(), rich = (int) richP->load();
    if (key != lastKey || scale != lastScale)
    {
        engine.setScale (key, scale);
        for (auto& b : inScale) b = false;
        for (int d : harmony::kScales[juce::jlimit (0, 8, scale)].deg)
            inScale[(key + d) % 12] = true;
        lastKey = key; lastScale = scale;
        haveNote = false;
        voicing = harmony::Result();
    }
    if (role != lastRole || rich != lastRich)
    {
        engine.setLeadRole (role);
        engine.setRichness (rich);
        lastRole = role; lastRich = rich;
        engine.reset();
        haveNote = false;
        voicing = harmony::Result();
    }
    leadRole = role;

    const float dryTarget = juce::Decibels::decibelsToGain (dryP->load(), -59.0f);
    const float wet       = juce::Decibels::decibelsToGain (wetP->load(), -59.0f);
    const float width     = widthP->load();
    const float breath    = breathP->load();
    humanizeAmt           = humanizeP->load();
    choirSize             = (int) choirP->load() == 1 ? 2 : 1;
    doubleLead            = doubleP->load() > 0.5f;

    const int   room   = juce::jlimit (0, 6, (int) roomP->load());
    const float rsize  = sizeP->load(), rbright = brightP->load();
    const float send   = sendP->load();
    roomAmt = room == 0 ? 0.0f : amountP->load();
    if (room != lastRoom || rsize != lastSize || rbright != lastBright)
    {
        if (room != 0)
        {
            const auto& R = verb::kRooms[room];
            reverb.setParams (R.rt60 * rsize, R.size * rsize, juce::jlimit (0.0f, 1.0f, rbright * R.hfScale + (R.hfScale - 1.0f) * 0.3f), R.predelayMs);
        }
        lastRoom = room; lastSize = rsize; lastBright = rbright;
    }

    float targetGain[numVoices], gL[numVoices], gR[numVoices];
    for (int v = 0; v < numVoices; ++v)
    {
        const int part = v % numParts;
        const int copy = v / numParts;

        bool active = onP[part]->load() > 0.5f && copy < choirSize;
        if (part == leadRole && ! doubleLead) active = false;       // a sua propria voz ja vem da "Voz original"
        if (active && ! voiceOn[v]) voices[v].reset();
        voiceOn[v] = active;

        const float copyTrim = choirSize == 2 ? 0.72f : 1.0f;          // 2 cantores por parte: soma em potencia
        targetGain[v] = active ? wet * copyTrim * juce::Decibels::decibelsToGain (levelP[part]->load(), -35.9f) : 0.0f;

        float pan = panP[part]->load();
        if (copy == 1) pan = -pan * 0.6f;
        const float angle = (juce::jlimit (-1.0f, 1.0f, pan * width) + 1.0f) * 0.78539816f;
        gL[v] = std::cos (angle);
        gR[v] = std::sin (angle);
    }

    float* L = buffer.getWritePointer (0);
    float* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;

    for (int i = 0; i < numSamples; ++i)
    {
        const float l = L[i];
        const float r = (numIn > 1 && R != nullptr) ? R[i] : l;

        const size_t wi = (size_t) (writePos & (int64_t) inMask);
        ringL[wi] = l;
        ringR[wi] = r;
        ringM[wi] = 0.5f * (l + r);
        ++writePos;

        if (++hopCounter >= hop)
        {
            hopCounter = 0;
            analyse();
            for (int v = 0; v < numVoices; ++v)       // desliza entre as notas, sem saltos bruscos
                voiceRatio[v] += (voiceTargetRatio[v] - voiceRatio[v]) * 0.45f;
        }

        // voz original, atrasada para alinhar com o coral
        const size_t di = (size_t) ((writePos - 1 - latency) & (int64_t) inMask);
        dryGain += (dryTarget - dryGain) * 0.002f;
        float outL = ringL[di] * dryGain;
        float outR = ringR[di] * dryGain;
        const float leadL = outL, leadR = outR;
        outL = outR = 0.0f;
        float choirL = 0.0f, choirR = 0.0f;

        // so canta quando ha nota; consoantes (s, t, ch...) passam direto pelo coral
        const float gateTarget = voicedState ? 1.0f : 0.0f;
        voicedGate += (gateTarget - voicedGate) * (gateTarget > voicedGate ? 0.01f : 0.004f);

        const float consonant = 0.5f * (ringL[di] + ringR[di]) * breath * wet * (1.0f - voicedGate) * 0.7f;
        choirL += consonant;
        choirR += consonant;

        for (int v = 0; v < numVoices; ++v)
        {
            voiceGain[v] += (targetGain[v] * voicedGate - voiceGain[v]) * 0.002f;
            if (! voiceOn[v] && voiceGain[v] < 1.0e-4f)
            {
                voiceGain[v] = 0.0f;
                continue;
            }
            const float s = voices[v].tick (ringM.data(), inMask, writePos, period, voiceRatio[v], voiceExtra[v]) * voiceGain[v];
            choirL += s * gL[v];
            choirR += s * gR[v];
        }

        // ambiente: o coral inteiro (e um pouco da sua voz) entra na sala; "Seco" nao passa por ela
        float rvL = 0.0f, rvR = 0.0f;
        rgCur += (roomAmt * 2.2f - rgCur) * 0.002f;          // liga/desliga o ambiente sem estalo
        if (roomAmt > 0.0f || rgCur > 1.0e-4f)
            reverb.process (roomAmt > 0.0f ? choirL + send * leadL : 0.0f,
                            roomAmt > 0.0f ? choirR + send * leadR : 0.0f, rvL, rvR);
        const float rg = rgCur;
        outL = leadL + choirL + rvL * rg;
        outR = leadR + choirR + rvR * rg;

        L[i] = outL;
        if (R != nullptr) R[i] = outR;
    }
}

juce::AudioProcessorEditor* BigDProcessor::createEditor()
{
    return new BigDEditor (*this);
}

void BigDProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void BigDProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new BigDProcessor();
}
