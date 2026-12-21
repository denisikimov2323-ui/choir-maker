#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

class ChoirMakerAudioProcessorEditor : public juce::AudioProcessorEditor,
                                        private juce::ComboBox::Listener
{
public:
    explicit ChoirMakerAudioProcessorEditor (ChoirMakerAudioProcessor&);
    ~ChoirMakerAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void comboBoxChanged (juce::ComboBox* comboBoxThatHasChanged) override;

    ChoirMakerAudioProcessor& processor;

    juce::Slider voicesSlider, choirSlider, pitchSlider, timingSlider,
                  widthSlider, humanizeSlider, dryWetSlider, outputSlider;
    juce::ComboBox modeBox, presetBox;

    juce::Label voicesLabel, choirLabel, pitchLabel, timingLabel,
                 widthLabel, humanizeLabel, dryWetLabel, outputLabel,
                 modeLabel, presetLabel;

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    std::unique_ptr<SliderAttachment> voicesAttachment, choirAttachment, pitchAttachment,
        timingAttachment, widthAttachment, humanizeAttachment, dryWetAttachment, outputAttachment;
    std::unique_ptr<ComboAttachment> modeAttachment, presetAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChoirMakerAudioProcessorEditor)
};