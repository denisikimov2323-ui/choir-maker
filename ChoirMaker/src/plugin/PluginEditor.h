#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

namespace ui {
const juce::Colour bg(0xff15141a), panel(0xff201e29), line(0xff332f42), text(0xffe9e6f5),
                   dim(0xff918ba6), violet(0xff8b5cf6), violetHi(0xffc4a7ff);
}

class ChoirLook : public juce::LookAndFeel_V4 {
public:
    ChoirLook();
    void drawRotarySlider(juce::Graphics&, int x, int y, int w, int h, float pos,
                          float start, float end, juce::Slider&) override;
};

// "Сцена": каждая точка - певец (положение = панорама, свечение = громкость).
class Stage : public juce::Component, private juce::Timer {
public:
    explicit Stage(ChoirProcessor& p) : proc(p) { startTimerHz(30); }
    void paint(juce::Graphics&) override;
private:
    void timerCallback() override { if (isShowing()) repaint(); }
    ChoirProcessor& proc;
};

class Page : public juce::Component {
public:
    explicit Page(ChoirProcessor& p) : proc(p) {}
    juce::Slider& knob(const juce::String& id, const char* title, juce::Rectangle<int> r);
    void combo(const juce::String& id, const char* title, juce::Rectangle<int> r);
    void toggle(const juce::String& id, const char* title, juce::Rectangle<int> r);
    void label(const juce::String& s, juce::Rectangle<int> r, float size = 13.0f, juce::Colour c = ui::dim);
protected:
    ChoirProcessor& proc;
    juce::OwnedArray<juce::Component> items;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::SliderAttachment> sliders;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::ComboBoxAttachment> combos;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::ButtonAttachment> buttons;
};

class ChoirEditor : public juce::AudioProcessorEditor {
public:
    explicit ChoirEditor(ChoirProcessor&);
    ~ChoirEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override {}
    void showTab(int i) { tabs.setCurrentTabIndex(i); }
private:
    ChoirLook look;
    ChoirProcessor& proc;
    juce::TabbedComponent tabs{ juce::TabbedButtonBar::TabsAtTop };
};
