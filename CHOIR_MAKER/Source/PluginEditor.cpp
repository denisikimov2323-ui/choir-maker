#include "PluginEditor.h"

ChoirMakerAudioProcessorEditor::ChoirMakerAudioProcessorEditor(ChoirMakerAudioProcessor& p)
    : AudioProcessorEditor(&p), processor(p)
{
    setSize(620, 430);
    title.setText("CHOIR MAKER", juce::dontSendNotification);
    title.setFont(juce::Font(juce::FontOptions(29.0f, juce::Font::bold)));
    title.setColour(juce::Label::textColourId, juce::Colour(0xfff3f0ff));
    addAndMakeVisible(title);
    subtitle.setText("VOCAL MULTIPLIER  /  VST3", juce::dontSendNotification);
    subtitle.setFont(juce::Font(juce::FontOptions(11.0f)));
    subtitle.setColour(juce::Label::textColourId, juce::Colour(0xffa99bc9));
    addAndMakeVisible(subtitle);

    setupSlider(voices, voicesL, "VOICES");
    setupSlider(amount, amountL, "CHOIR AMOUNT");
    setupSlider(pitch, pitchL, "PITCH SPREAD (cents)");
    setupSlider(timing, timingL, "TIMING (ms)");
    setupSlider(width, widthL, "STEREO WIDTH");
    setupSlider(human, humanL, "HUMANIZE");
    setupSlider(mix, mixL, "DRY / WET");
    setupSlider(output, outputL, "OUTPUT (dB)");

    voices.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    voices.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 64, 20);
    voices.setRange(1, 100, 1);
    auto style = [](juce::Slider& s) {
        s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 68, 20);
        s.setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xffa78bfa));
        s.setColour(juce::Slider::thumbColourId, juce::Colour(0xffeee8ff));
        s.setColour(juce::Slider::textBoxTextColourId, juce::Colours::white);
        s.setColour(juce::Slider::textBoxBackgroundColourId, juce::Colour(0xff252334));
        s.setColour(juce::Slider::textBoxOutlineColourId, juce::Colour(0xff39334d));
    };
    for (auto* s : { &voices, &amount, &pitch, &timing, &width, &human, &mix, &output }) style(*s);
    aVoices = std::make_unique<Attachment>(processor.parameters, "voices", voices);
    aAmount = std::make_unique<Attachment>(processor.parameters, "amount", amount);
    aPitch = std::make_unique<Attachment>(processor.parameters, "pitch", pitch);
    aTiming = std::make_unique<Attachment>(processor.parameters, "timing", timing);
    aWidth = std::make_unique<Attachment>(processor.parameters, "width", width);
    aHuman = std::make_unique<Attachment>(processor.parameters, "human", human);
    aMix = std::make_unique<Attachment>(processor.parameters, "mix", mix);
    aOutput = std::make_unique<Attachment>(processor.parameters, "output", output);
}
void ChoirMakerAudioProcessorEditor::setupSlider(juce::Slider& s, juce::Label& l, const juce::String& name)
{
    l.setText(name, juce::dontSendNotification);
    l.setJustificationType(juce::Justification::centred);
    l.setFont(juce::Font(juce::FontOptions(10.5f, juce::Font::bold)));
    l.setColour(juce::Label::textColourId, juce::Colour(0xffc7bddb));
    addAndMakeVisible(l);
    addAndMakeVisible(s);
}
void ChoirMakerAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff15131d));
    g.setColour(juce::Colour(0xff211d2d));
    g.fillRoundedRectangle(getLocalBounds().toFloat().reduced(12.0f), 16.0f);
    g.setColour(juce::Colour(0xff8b5cf6));
    g.fillRoundedRectangle(24.0f, 77.0f, 572.0f, 2.0f, 1.0f);
    g.setColour(juce::Colour(0xffa78bfa).withAlpha(0.10f));
    g.fillRoundedRectangle(25.0f, 94.0f, 570.0f, 300.0f, 12.0f);
}
void ChoirMakerAudioProcessorEditor::resized()
{
    title.setBounds(25, 18, 300, 38);
    subtitle.setBounds(28, 52, 260, 18);
    juce::Component* sliders[] = { &voices, &amount, &pitch, &timing, &width, &human, &mix, &output };
    juce::Component* labels[] = { &voicesL, &amountL, &pitchL, &timingL, &widthL, &humanL, &mixL, &outputL };
    const int left = 30, top = 112, cellW = 140, cellH = 136;
    for (int i = 0; i < 8; ++i)
    {
        const int col = i % 4, row = i / 4;
        const int x = left + col * 140, y = top + row * 136;
        labels[i]->setBounds(x, y, cellW, 22);
        sliders[i]->setBounds(x + 13, y + 20, cellW - 26, 108);
    }
}
