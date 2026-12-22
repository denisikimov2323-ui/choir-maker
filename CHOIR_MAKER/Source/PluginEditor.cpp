#include "PluginEditor.h"

namespace
{
    const juce::Colour background (0xff141319), panel (0xff201e29), accent (0xffffa53d), textColour (0xfff0ecf7);
}

ChoirMakerAudioProcessorEditor::ChoirMakerAudioProcessorEditor (ChoirMakerAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    look.setColour (juce::Slider::trackColourId, accent);
    look.setColour (juce::Slider::thumbColourId, textColour);
    look.setColour (juce::Slider::backgroundColourId, panel.brighter (0.2f));
    look.setColour (juce::Slider::textBoxTextColourId, textColour);
    look.setColour (juce::Slider::textBoxOutlineColourId, panel.brighter (0.3f));
    look.setColour (juce::ComboBox::backgroundColourId, panel);
    look.setColour (juce::ComboBox::textColourId, textColour);
    look.setColour (juce::ComboBox::outlineColourId, panel.brighter (0.3f));
    look.setColour (juce::ComboBox::arrowColourId, accent);
    look.setColour (juce::PopupMenu::backgroundColourId, panel);
    look.setColour (juce::PopupMenu::highlightedBackgroundColourId, accent.darker (0.4f));
    look.setColour (juce::Label::textColourId, textColour);
    setLookAndFeel (&look);

    const char* boxIds[numBoxes]   = { "preset", "carrierMode", "mode" };
    const char* boxNames[numBoxes] = { "Preset", "Carrier Mode", "Mode" };
    const juce::StringArray items[numBoxes] = { ChoirMakerAudioProcessor::presetNames(),
                                                ChoirMakerAudioProcessor::carrierNames(),
                                                ChoirMakerAudioProcessor::modeNames() };
    for (size_t i = 0; i < numBoxes; ++i)
    {
        boxes[i].addItemList (items[i], 1);
        boxLabels[i].setText (boxNames[i], juce::dontSendNotification);
        addAndMakeVisible (boxes[i]);
        addAndMakeVisible (boxLabels[i]);
        boxAttachments[i] = std::make_unique<ComboBoxAttachment> (audioProcessor.apvts, boxIds[i], boxes[i]);
    }

    // назначается после привязки, чтобы открытие окна не сбрасывало ручки
    boxes[0].onChange = [this] { audioProcessor.applyFactoryPreset (boxes[0].getSelectedItemIndex()); };

    const char* ids[numSliders]   = { "pitch", "formant", "buzz", "mouth", "sibilance",
                                      "vibrato", "carrierLevel", "dryWet", "output" };
    const char* names[numSliders] = { "Pitch (st)", "Formant (st)", "Buzz / Drive", "Mouth / Tube", "Sibilance",
                                      "Vibrato", "Carrier Level", "Dry / Wet", "Output (dB)" };
    for (size_t i = 0; i < numSliders; ++i)
    {
        sliders[i].setSliderStyle (juce::Slider::LinearHorizontal);
        sliders[i].setTextBoxStyle (juce::Slider::TextBoxRight, false, 72, 24);
        sliderLabels[i].setText (names[i], juce::dontSendNotification);
        addAndMakeVisible (sliders[i]);
        addAndMakeVisible (sliderLabels[i]);
        sliderAttachments[i] = std::make_unique<SliderAttachment> (audioProcessor.apvts, ids[i], sliders[i]);
    }

    setSize (720, 620);
}

ChoirMakerAudioProcessorEditor::~ChoirMakerAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

void ChoirMakerAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (background);
    g.setColour (accent);
    g.setFont (juce::Font (juce::FontOptions (30.0f, juce::Font::bold)));
    g.drawText ("TALKBOX PIPE", 24, 14, 400, 40, juce::Justification::centredLeft);
    g.setColour (textColour.withAlpha (0.55f));
    g.setFont (juce::Font (juce::FontOptions (14.0f)));
    g.drawText ("vocoder / talkbox", 420, 14, 276, 40, juce::Justification::centredRight);
    g.setColour (panel);
    g.fillRoundedRectangle (16.0f, 66.0f, 688.0f, 82.0f, 10.0f);
    g.fillRoundedRectangle (16.0f, 160.0f, 688.0f, 444.0f, 10.0f);
}

void ChoirMakerAudioProcessorEditor::resized()
{
    for (size_t i = 0; i < numBoxes; ++i)
    {
        const int x = 28 + (int) i * 224;
        boxLabels[i].setBounds (x, 76, 216, 22);
        boxes[i].setBounds (x, 102, 216, 32);
    }
    for (size_t i = 0; i < numSliders; ++i)
    {
        const int y = 172 + (int) i * 47;
        sliderLabels[i].setBounds (32, y, 140, 40);
        sliders[i].setBounds (176, y, 512, 40);
    }
}
