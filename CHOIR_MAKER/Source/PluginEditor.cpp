#include "PluginEditor.h"

ChoirMakerAudioProcessorEditor::ChoirMakerAudioProcessorEditor (ChoirMakerAudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    setSize (700, 620);

    auto setupSlider = [this] (juce::Slider& s, juce::Label& l, const juce::String& text)
    {
        l.setText (text, juce::dontSendNotification);
        l.setJustificationType (juce::Justification::centredRight);
        addAndMakeVisible (l);

        s.setSliderStyle (juce::Slider::LinearHorizontal);
        s.setTextBoxStyle (juce::Slider::TextBoxRight, false, 80, 24);
        addAndMakeVisible (s);
    };

    setupSlider (voicesSlider, voicesLabel, "Voices");
    setupSlider (choirSlider, choirLabel, "Choir Amount");
    setupSlider (pitchSlider, pitchLabel, "Pitch Spread");
    setupSlider (timingSlider, timingLabel, "Timing");
    setupSlider (widthSlider, widthLabel, "Stereo Width");
    setupSlider (humanizeSlider, humanizeLabel, "Humanize");
    setupSlider (dryWetSlider, dryWetLabel, "Dry/Wet");
    setupSlider (outputSlider, outputLabel, "Output");

    presetLabel.setText ("Preset", juce::dontSendNotification);
    presetLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (presetLabel);

    juce::StringArray presetNames {
        "Init Default", "Cathedral", "Chamber", "Pop Choir", "Vintage Tape",
        "Boys Choir", "Female Ensemble", "Male Choir", "Whisper", "Epic Trailer"
    };
    presetBox.addItemList (presetNames, 1);
    addAndMakeVisible (presetBox);

    modeLabel.setText ("Mode", juce::dontSendNotification);
    modeLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (modeLabel);

    juce::StringArray modeNames {
        "Cathedral", "Chamber", "Pop Stack", "Vintage Tape", "Boys Choir",
        "Female Ensemble", "Male Choir", "Whisper", "Epic Trailer", "Lo-Fi Choir"
    };
    modeBox.addItemList (modeNames, 1);
    addAndMakeVisible (modeBox);

    voicesAttachment = std::make_unique<SliderAttachment> (processor.apvts, "voices", voicesSlider);
    choirAttachment = std::make_unique<SliderAttachment> (processor.apvts, "choirAmount", choirSlider);
    pitchAttachment = std::make_unique<SliderAttachment> (processor.apvts, "pitchSpread", pitchSlider);
    timingAttachment = std::make_unique<SliderAttachment> (processor.apvts, "timing", timingSlider);
    widthAttachment = std::make_unique<SliderAttachment> (processor.apvts, "stereoWidth", widthSlider);
    humanizeAttachment = std::make_unique<SliderAttachment> (processor.apvts, "humanize", humanizeSlider);
    dryWetAttachment = std::make_unique<SliderAttachment> (processor.apvts, "dryWet", dryWetSlider);
    outputAttachment = std::make_unique<SliderAttachment> (processor.apvts, "output", outputSlider);

    modeAttachment = std::make_unique<ComboAttachment> (processor.apvts, "mode", modeBox);
    presetAttachment = std::make_unique<ComboAttachment> (processor.apvts, "preset", presetBox);

    presetBox.addListener (this);
}

ChoirMakerAudioProcessorEditor::~ChoirMakerAudioProcessorEditor()
{
    presetBox.removeListener (this);
}

void ChoirMakerAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff1b1b1f));
    g.setColour (juce::Colours::white);
    g.setFont (20.0f);
    g.drawText ("CHOIR MAKER", getLocalBounds().removeFromTop (36),
                juce::Justification::centred, true);
}

void ChoirMakerAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (10);
    area.removeFromTop (36);

    auto row = [&] (juce::Label& label, juce::Component& comp, int height = 28)
    {
        auto r = area.removeFromTop (height);
        label.setBounds (r.removeFromLeft (130));
        comp.setBounds (r);
    };

    row (presetLabel, presetBox);
    row (modeLabel, modeBox);

    row (voicesLabel, voicesSlider);
    row (choirLabel, choirSlider);
    row (pitchLabel, pitchSlider);
    row (timingLabel, timingSlider);
    row (widthLabel, widthSlider);
    row (humanizeLabel, humanizeSlider);
    row (dryWetLabel, dryWetSlider);
    row (outputLabel, outputSlider);
}

void ChoirMakerAudioProcessorEditor::comboBoxChanged (juce::ComboBox* comboBoxThatHasChanged)
{
    if (comboBoxThatHasChanged == &presetBox)
        processor.applyFactoryPreset (presetBox.getSelectedItemIndex());
}