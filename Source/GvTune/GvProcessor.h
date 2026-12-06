#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "../Shared/PitchDetector.h"
#include "../Shared/PsolaVoice.h"
#include "../Shared/TuneCore.h"

class GvProcessor : public juce::AudioProcessor
{
public:
    GvProcessor();
    ~GvProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Gv Tune"; }
    bool acceptsMidi() const override  { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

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
    std::atomic<int>   dbgVoiced { 0 };
    std::atomic<float> dbgMidi { 0.0f };        // nota cantada (MIDI fracionario)
    std::atomic<int>   dbgTarget { -1 };        // nota alvo
    std::atomic<float> dbgCorrection { 0.0f };  // cents
    std::atomic<int>   dbgMidiHeld { 0 };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void analyse();

    std::atomic<float> *keyP, *scaleP, *speedP, *mixP, *transposeP, *vibDepthP, *vibRateP, *midiModeP, *outP;

    double fs = 44100.0;
    int maxPeriod = 640, latency = 1800, inMask = 0, hop = 256, hopCounter = 0;
    int64_t writePos = 0;
    std::vector<float> ringL, ringR, ringM, detectBuf;
    YinDetector detector;
    PsolaVoice voice;
    tune::Corrector corrector;

    float period = 350.0f;
    bool voicedState = false;
    int unvoicedCount = 0;
    float targetRatio = 1.0f, ratio = 1.0f;
    float vibPhase = 0.0f;
    float wetGate = 0.0f, outGain = 1.0f;
    int lastKey = -1, lastScale = -1;
    bool held[128] {};

    // valores lidos uma vez por bloco
    float speedMs = 0.0f, vibDepth = 0.0f, vibRate = 5.0f, transposeSemis = 0.0f;
    bool midiMode = false;
    bool correctingNow = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GvProcessor)
};
