#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

class ChoirMakerAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit ChoirMakerAudioProcessorEditor(ChoirMakerAudioProcessor&);
    ~ChoirMakerAudioProcessorEditor() override = default;
    void paint(juce::Graphics&) override;
    void resized() override;
private:
    ChoirMakerAudioProcessor& processor;
    juce::Label title, subtitle;
    juce::Slider voices, amount, pitch, timing, width, human, mix, output;
    juce::Label voicesL, amountL, pitchL, timingL, widthL, humanL, mixL, outputL;
    using Attachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    std::unique_ptr<Attachment> aVoices, aAmount, aPitch, aTiming, aWidth, aHuman, aMix, aOutput;
    void setupSlider(juce::Slider&, juce::Label&, const juce::String&);
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ChoirMakerAudioProcessorEditor)
};
