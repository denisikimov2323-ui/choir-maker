#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "../dsp/ChoirEngine.h"

inline juce::String ru(const char* s) { return juce::String::fromUTF8(s); }

class ChoirProcessor : public juce::AudioProcessor {
public:
    ChoirProcessor();

    void prepareToPlay(double sampleRate, int blockSize) override;
    void releaseResources() override {}
    void reset() override;
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Choir Maker"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 6.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return program; }
    void setCurrentProgram(int) override;
    const juce::String getProgramName(int) override;
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    void applyPreset(int index);
    juce::AudioProcessorValueTreeState apvts;
    choir::ChoirEngine engine;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    choir::Params readParams() const;
    float v(const char* id) const;

    juce::AudioBuffer<float> scratch;   // 4 источника + dry L/R + выход L/R
    int program = 0;
    bool wasPlaying = false;
    double bpm = 120.0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ChoirProcessor)
};
