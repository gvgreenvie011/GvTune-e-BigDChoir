#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "../Shared/PitchDetector.h"
#include "../Shared/PsolaVoice.h"
#include "../Shared/Harmony.h"
#include "../Shared/Reverb.h"

class BigDProcessor : public juce::AudioProcessor
{
public:
    static constexpr int numParts = 4;               // Soprano, Contralto, Tenor, Baixo
    static constexpr int numVoices = 8;              // 4 partes x 2 cantores (modo "Dupla")

    BigDProcessor();
    ~BigDProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "BigD Choir"; }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    // diagnostico (lido pela interface)
    std::atomic<float> dbgLevelDb { -100.0f };
    std::atomic<float> dbgFreq { 0.0f };
    std::atomic<int>   dbgVoiced { 0 };
    std::atomic<int>   dbgNote { -1 };
    std::atomic<int>   dbgChordRoot { -1 };
    std::atomic<int>   dbgChordQuality { 0 };
    std::atomic<int>   dbgPitch[4] { { -1 }, { -1 }, { -1 }, { -1 } };
    std::atomic<int>   dbgLeadRole { 1 };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    int  nearestScaleNote (float midi) const;
    void analyse();

    // parametros
    std::atomic<float> *keyP, *scaleP, *roleP, *richP, *choirP, *doubleP, *dryP, *wetP,
                       *humanizeP, *widthP, *breathP, *roomP, *amountP, *sizeP, *brightP, *sendP;
    std::atomic<float> *onP[numParts], *levelP[numParts], *panP[numParts];

    // audio
    double fs = 44100.0;
    int maxPeriod = 640, latency = 1800, inMask = 0, hop = 256, hopCounter = 0;
    int64_t writePos = 0;
    std::vector<float> ringL, ringR, ringM, detectBuf;
    YinDetector detector;
    PsolaVoice voices[numVoices];
    harmony::Engine engine;
    verb::Reverb reverb;
    int lastRoom = -1;
    float lastSize = -1.0f, lastBright = -1.0f, roomAmt = 0.0f;
    float rgCur = 0.0f;

    // analise
    float period = 350.0f;
    bool voicedState = false;
    int unvoicedCount = 0;
    bool haveNote = false;
    int curNote = 60;
    int lastKey = -1, lastScale = -1, lastRole = -1, lastRich = -1;
    bool inScale[12] {};
    float humanizeAmt = 0.0f;
    harmony::Result voicing;

    // estado das vozes
    bool  voiceOn[numVoices] {};
    float voiceTargetRatio[numVoices] {}, voiceRatio[numVoices] {};
    int   voiceExtra[numVoices] {};
    float voiceGain[numVoices] {};
    float detuneStatic[numVoices] {}, delayStatic[numVoices] {}, lfoPhase[numVoices] {}, lfoRate[numVoices] {};
    float dryGain = 1.0f, voicedGate = 0.0f;
    bool doubleLead = false;
    int  choirSize = 1, leadRole = 1;
    bool partOn[numParts] {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BigDProcessor)
};
