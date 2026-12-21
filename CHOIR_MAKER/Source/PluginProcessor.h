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

        float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f;
        float lpCoeff = 0.5f;

        float x1L = 0.0f, x2L = 0.0f, y1L = 0.0f, y2L = 0.0f;
        float x1R = 0.0f, x2R = 0.0f, y1R = 0.0f, y2R = 0.0f;
        float lpStateL = 0.0f, lpStateR = 0.0f;

        void resetStates()
        {
            x1L = x2L = y1L = y2L = 0.0f;
            x1R = x2R = y1R = y2R = 0.0f;
            lpStateL = lpStateR = 0.0f;
        }
    };

    std::array<Voice, kMaxVoices> voices;
    std::vector<float> inputBufferL, inputBufferR;

    int inputWritePos = 0;
    int maxDelaySamples = 4096;
    double currentSampleRate = 44100.0;

    static float hash01 (float x);
    static float readInterpolated (const std::vector<float>& buf, int writePos,
                                   float delay, int size);
    static float processFormant (Voice& v, float x, bool isLeft);

    void updateVoiceParameters (int numVoices, float choirAmount, float pitchSpread,
                                float timingMs, float stereoWidth, float humanize, int mode);
    void setParamValue (const juce::String& id, float value);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChoirMakerAudioProcessor)
};