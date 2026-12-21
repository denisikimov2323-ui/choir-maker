#pragma once
#include <JuceHeader.h>
#include <array>

class ChoirMakerAudioProcessor : public juce::AudioProcessor
{
public:
    ChoirMakerAudioProcessor();
    ~ChoirMakerAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "CHOIR MAKER"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    juce::AudioProcessorValueTreeState parameters;
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

private:
    static constexpr int maxVoices = 100;
    struct Voice
    {
        juce::AudioBuffer<float> delay;
        int writePos = 0;
        double phase = 0.0;
        float smoothGain = 0.0f;
        float pan = 0.0f;
        float detune = 0.0f;
        float timeOffset = 0.0f;
    };
    std::array<Voice, maxVoices> voices;
    double currentSampleRate = 44100.0;
    juce::Random random;
    float smoothedWet = 0.5f;
    float smoothedDry = 1.0f;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ChoirMakerAudioProcessor)
};
