#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "MixDsp.h"

// Klangbild Ducker: senkt das Signal ab, sobald ein anderes (Sidechain) spielt –
// Musik unter die Stimme, Bass unter die Kick, Gitarren-Mitten unter den Gesang.
class DuckerAudioProcessor : public juce::AudioProcessor
{
public:
    DuckerAudioProcessor();
    ~DuckerAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Klangbild Ducker"; }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    struct Preset { const char* name; std::vector<std::pair<const char*, float>> values; };
    static const std::vector<Preset>& presets();
    int getNumPrograms() override { return (int) presets().size(); }
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    // Anzeige: Auslöser-Pegel und Absenkung (dB), etwa alle 10 ms
    mixdsp::History<500, 2> history;
    std::atomic<float> grNow { 0 }, keyNow { -100 };
    std::atomic<bool> keySilent { true };     // seit über vier Sekunden kein Auslöser-Signal

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void updateFilters (int keyFilter, int band);

    mixdsp::Biquad keyA, keyB;                                // Auslöser-Filter
    std::array<mixdsp::Biquad, 2> bandEq;                    // dynamische Glocke bzw. Kuhschwanz für „Nur Tiefen/Mitten“
    float eqSetDb = 1000.0f; int eqCount = 0;
    int lastKey = -1, lastBand = -1;
    float env = 0, grDb = 0, holdLeft = 0, silentFor = 0;
    float keyEnvAtk = 0.01f, keyEnvRel = 0.001f;
    int histPos = 0, histEvery = 480;
    double sr = 48000.0;
    int currentProgram = 0;
    juce::SmoothedValue<float> smOut;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DuckerAudioProcessor)
};
