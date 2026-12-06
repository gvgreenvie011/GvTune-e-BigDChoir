#include "GvProcessor.h"
#include "GvEditor.h"
#include <cmath>

namespace
{
    const char* keyNames[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
}

GvProcessor::GvProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    keyP       = apvts.getRawParameterValue ("key");
    scaleP     = apvts.getRawParameterValue ("scale");
    speedP     = apvts.getRawParameterValue ("speed");
    mixP       = apvts.getRawParameterValue ("mix");
    transposeP = apvts.getRawParameterValue ("transpose");
    vibDepthP  = apvts.getRawParameterValue ("vibdepth");
    vibRateP   = apvts.getRawParameterValue ("vibrate");
    midiModeP  = apvts.getRawParameterValue ("midimode");
    outP       = apvts.getRawParameterValue ("out");
}

juce::AudioProcessorValueTreeState::ParameterLayout GvProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    StringArray keys, scales;
    for (auto* k : keyNames) keys.add (k);
    for (auto& s : tune::kScales) scales.add (s.name);

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "key", 1 },   "Tonalidade", keys, 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "scale", 1 }, "Escala", scales, 0));

    // 0 ms = efeito "hard tune" (degraus); valores maiores = correcao natural
    NormalisableRange<float> speedRange (0.0f, 400.0f, 0.1f);
    speedRange.setSkewForCentre (60.0f);
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "speed", 1 }, "Velocidade",
                    speedRange, 0.0f, AudioParameterFloatAttributes().withLabel ("ms")));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "mix", 1 }, "Mix",
                    NormalisableRange<float> (0.0f, 1.0f, 0.01f), 1.0f));
    layout.add (std::make_unique<AudioParameterInt>   (ParameterID { "transpose", 1 }, "Transpor", -12, 12, 0));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "vibdepth", 1 }, "Vibrato",
                    NormalisableRange<float> (0.0f, 80.0f, 0.1f), 0.0f, AudioParameterFloatAttributes().withLabel ("cents")));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "vibrate", 1 }, "Taxa do vibrato",
                    NormalisableRange<float> (2.0f, 9.0f, 0.1f), 5.5f, AudioParameterFloatAttributes().withLabel ("Hz")));
    layout.add (std::make_unique<AudioParameterBool>  (ParameterID { "midimode", 1 }, "Afinar pelo MIDI", false));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "out", 1 }, "Saida",
                    NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f, AudioParameterFloatAttributes().withLabel ("dB")));
    return layout;
}

bool GvProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;
    const auto in = layouts.getMainInputChannelSet();
    return in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono();
}

void GvProcessor::prepareToPlay (double sampleRate, int)
{
    fs = sampleRate;
    fastPitch.prepare (fs);
    const int maxP = (int) fastPitch.getMaxPeriod() + 4;
    voice.prepare (maxP);
    hop = fastPitch.getHop();

    // o atraso real acompanha a nota (menor nas agudas); informamos ao host o valor para ~200 Hz
    latency = (int) std::lround (PsolaLL::averageLatency ((float) (fs / 200.0)));
    setLatencySamples (latency);

    const int size = juce::nextPowerOfTwo (juce::jmax (8 * maxP, (int) (fs * 0.2)));
    inMask = size - 1;
    ringL.assign ((size_t) size, 0.0f);
    ringR.assign ((size_t) size, 0.0f);
    ringM.assign ((size_t) size, 0.0f);

    hopCounter = 0;
    writePos = 0;
    corrector.reset();
    track.clear();
    period = (float) (fs * 0.005);
    voicedState = false;
    unvoicedCount = 0;
    ratioNow = 1.0f;
    vibPhase = 0.0f;
    wetGate = 0.0f;
    outGain = 1.0f;
    lastKey = lastScale = -1;
    for (auto& h : held) h = false;
}

void GvProcessor::analyse()
{
    {
        double e = 0.0;
        const int n = 1024;
        for (int j = 1; j <= n; ++j)
        {
            const float v = ringM[(size_t) ((writePos - j) & (int64_t) inMask)];
            e += (double) v * v;
        }
        dbgLevelDb.store (juce::Decibels::gainToDecibels ((float) std::sqrt (e / n), -100.0f));
    }

    const auto res = fastPitch.analyse();
    voicedState = res.voiced;
    period = res.period;

    const float hopSec = (float) hop / (float) fs;
    float midi = 0.0f;
    if (voicedState)
        midi = 69.0f + 12.0f * std::log2 (((float) fs / period) / 440.0f);

    const float cents = corrector.step (voicedState, midi, speedMs, hopSec, midiMode);

    // vibrato opcional (com o hard tune ele continua audivel)
    vibPhase += 6.2831853f * vibRate * hopSec;
    if (vibPhase > 6.2831853f) vibPhase -= 6.2831853f;
    const float vib = vibDepth * std::sin (vibPhase);

    const bool correcting = voicedState && (! midiMode || corrector.getTarget() >= 0);
    correctingNow = correcting;
    ratioNow = correcting ? std::pow (2.0f, (cents + vib) / 1200.0f + transposeSemis / 12.0f) : 1.0f;

    // cada fatia da voz usa a correcao calculada para o instante de onde ela foi tirada
    if (voicedState) track.push (writePos - 1 - (int64_t) fastPitch.getLag(), period, ratioNow);
    else             track.clear();

    dbgVoiced.store (voicedState ? 1 : 0);
    dbgMidi.store (midi);
    dbgTarget.store (correcting ? corrector.getTarget() : -1);
    dbgCorrection.store (cents);
}

void GvProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    const int numIn = getTotalNumInputChannels();
    const int numSamples = buffer.getNumSamples();
    for (int ch = numIn; ch < buffer.getNumChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);

    // notas MIDI seguradas (modo "afinar pelo MIDI")
    bool heldChanged = false;
    for (const auto meta : midiMessages)
    {
        const auto m = meta.getMessage();
        if (m.isNoteOn())          { held[m.getNoteNumber() & 127] = true;  heldChanged = true; }
        else if (m.isNoteOff())    { held[m.getNoteNumber() & 127] = false; heldChanged = true; }
        else if (m.isAllNotesOff() || m.isAllSoundOff()) { for (auto& h : held) h = false; heldChanged = true; }
    }
    midiMessages.clear();
    if (heldChanged)
    {
        corrector.setHeld (held);
        int cnt = 0;
        for (auto h : held) cnt += h ? 1 : 0;
        dbgMidiHeld.store (cnt);
    }

    const int key = (int) keyP->load(), scale = (int) scaleP->load();
    if (key != lastKey || scale != lastScale)
    {
        corrector.setScale (key, scale);
        lastKey = key; lastScale = scale;
    }

    speedMs        = speedP->load();
    vibDepth       = vibDepthP->load();
    vibRate        = vibRateP->load();
    transposeSemis = transposeP->load();
    midiMode       = midiModeP->load() > 0.5f;
    const float mix = mixP->load();
    const float outTarget = juce::Decibels::decibelsToGain (outP->load(), -24.0f);

    float* L = buffer.getWritePointer (0);
    float* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;

    for (int i = 0; i < numSamples; ++i)
    {
        const float l = L[i];
        const float r = (numIn > 1 && R != nullptr) ? R[i] : l;
        const float mono = 0.5f * (l + r);

        const size_t wi = (size_t) (writePos & (int64_t) inMask);
        ringL[wi] = l;
        ringR[wi] = r;
        ringM[wi] = mono;
        fastPitch.push (mono);
        ++writePos;

        if (++hopCounter >= hop)
        {
            hopCounter = 0;
            analyse();
        }

        // voz seca atrasada (mesma latencia informada ao host)
        const size_t di = (size_t) ((writePos - 1 - latency) & (int64_t) inMask);
        const float dryL = ringL[di], dryR = ringR[di];

        const float gateTarget = correctingNow ? 1.0f : 0.0f;
        wetGate += (gateTarget - wetGate) * (gateTarget > wetGate ? 0.01f : 0.004f);

        // trecho sem nota (consoantes, respiracao): passa a voz original intacta
        const float w = mix * wetGate;
        const float s = voice.tick (ringM.data(), inMask, writePos - 1, period, ratioNow, voicedState, &track);

        outGain += (outTarget - outGain) * 0.002f;
        L[i] = (dryL * (1.0f - w) + s * w) * outGain;
        if (R != nullptr) R[i] = (dryR * (1.0f - w) + s * w) * outGain;
    }
}

juce::AudioProcessorEditor* GvProcessor::createEditor()
{
    return new GvEditor (*this);
}

void GvProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void GvProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new GvProcessor();
}
