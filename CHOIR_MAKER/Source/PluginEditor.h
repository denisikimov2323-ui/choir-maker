#pragma once
#include <JuceHeader.h>
#include <array>
#include <memory>
#include "PluginProcessor.h"

class ChoirMakerAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit ChoirMakerAudioProcessorEditor (ChoirMakerAudioProcessor&);
    ~ChoirMakerAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboBoxAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    static constexpr int numSliders = 9;
    static constexpr int numBoxes = 3;

    ChoirMakerAudioProcessor& audioProcessor;
    juce::LookAndFeel_V4 look;

    std::array<juce::Slider, numSliders> sliders;
    std::array<juce::Label, numSliders> sliderLabels;
    std::array<juce::ComboBox, numBoxes> boxes;
    std::array<juce::Label, numBoxes> boxLabels;

    // привязки объявлены после компонентов, чтобы уничтожаться раньше них
    std::array<std::unique_ptr<SliderAttachment>, numSliders> sliderAttachments;
    std::array<std::unique_ptr<ComboBoxAttachment>, numBoxes> boxAttachments;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChoirMakerAudioProcessorEditor)
};
