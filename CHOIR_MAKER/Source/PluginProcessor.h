#pragma once

#include <array>
#include <vector>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

class ChoirMakerAudioProcessor : public juce::AudioProcessor
{
public:
    ChoirMakerAudioProcessor();
    ~ChoirMakerAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "CHOIR MAKER"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 1.5; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    void applyFactoryPreset (int presetIndex);

    juce::AudioProcessorValueTreeState apvts;

private:
    static constexpr int kMaxVoices = 100;

    struct Voice
    {
        float lfoPhaseL = 0.0f;
        float lfoPhaseR = 0.0f;
        float lfoRate = 0.3f;
        float baseDelay = 100.0f;
        float modDepth = 0.0f;
        float panL = 0.7071f;
        float panR = 0.7071f;
        float gain = 0.1f;
        float formantFreq = 900.0f;
        float formantQ = 2.2f;
        float formantMix = 0.25f;
        float dampingFreq = 6500.0f;

        float fIc1L = 0.0f, fIc2L = 0.0f;
        float fIc1R = 0.0f, fIc2R = 0.0f;
        float dIc1L = 0.0f, dIc2L = 0.0f;
        float dIc1R = 0.0f, dIc2R = 0.0f;

        void resetStates()
        {
            fIc1L = fIc2L = fIc1R = fIc2R = 0.0f;
            dIc1L = dIc2L = dIc1R = dIc2R = 0.0f;
        }
    };

    std::array<Voice, kMaxVoices> voices;
    std::vector<float> inputBufferL, inputBufferR;
    std::vector<float> wetBufferL, wetBufferR;

    int inputWritePos = 0;
    int maxDelaySamples = 4096;
    double currentSampleRate = 44100.0;

    static float hash01 (float x)
    {
        float s = std::sin (x * 12.9898f) * 43758.5453f;
        return s - std::floor (s);
    }

    void updateVoiceParameters (int numVoices, float choirAmount, float pitchSpread,
                                float timingMs, float stereoWidth, float humanize, int mode);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChoirMakerAudioProcessor)
};