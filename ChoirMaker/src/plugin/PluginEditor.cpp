#include "PluginEditor.h"
#include "Presets.h"

ChoirLook::ChoirLook() {
    setColour(juce::ResizableWindow::backgroundColourId, ui::bg);
    setColour(juce::ComboBox::backgroundColourId, ui::panel);
    setColour(juce::ComboBox::outlineColourId, ui::line);
    setColour(juce::ComboBox::textColourId, ui::text);
    setColour(juce::ComboBox::arrowColourId, ui::violetHi);
    setColour(juce::PopupMenu::backgroundColourId, ui::panel);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, ui::violet);
    setColour(juce::PopupMenu::textColourId, ui::text);
    setColour(juce::Slider::textBoxTextColourId, ui::text);
    setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour(juce::Label::textColourId, ui::dim);
    setColour(juce::TextButton::buttonColourId, ui::panel);
    setColour(juce::TextButton::buttonOnColourId, ui::violet);
    setColour(juce::TextButton::textColourOffId, ui::text);
    setColour(juce::ToggleButton::textColourId, ui::text);
    setColour(juce::ToggleButton::tickColourId, ui::violetHi);
    setColour(juce::TabbedComponent::outlineColourId, ui::line);
    setColour(juce::TabbedButtonBar::tabTextColourId, ui::dim);
    setColour(juce::TabbedButtonBar::frontTextColourId, ui::violetHi);
}

void ChoirLook::drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float pos,
                                 float start, float end, juce::Slider& s) {
    const auto area = juce::Rectangle<int>(x, y, w, h).toFloat().reduced(5.0f);
    const float r = juce::jmin(area.getWidth(), area.getHeight()) * 0.5f;
    const auto c = area.getCentre();
    const float a = start + pos * (end - start);
    const bool bipolar = s.getMinimum() < 0 && s.getMaximum() > 0;
    const float from = bipolar ? start + (float)s.valueToProportionOfLength(0.0) * (end - start) : start;
    juce::Path back, val;
    back.addCentredArc(c.x, c.y, r, r, 0, start, end, true);
    val.addCentredArc(c.x, c.y, r, r, 0, juce::jmin(from, a), juce::jmax(from, a), true);
    g.setColour(ui::line);
    g.strokePath(back, juce::PathStrokeType(4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour(ui::violet);
    g.strokePath(val, juce::PathStrokeType(4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour(ui::panel.brighter(0.08f));
    g.fillEllipse(juce::Rectangle<float>(2 * r - 12, 2 * r - 12).withCentre(c));
    g.setColour(ui::violetHi);
    g.drawLine({ c.getPointOnCircumference(r * 0.3f, a), c.getPointOnCircumference(r - 8, a) }, 2.5f);
}

void Stage::paint(juce::Graphics& g) {
    auto b = getLocalBounds().toFloat();
    g.setColour(ui::panel);
    g.fillRoundedRectangle(b, 10.0f);
    const float cx = b.getCentreX(), base = b.getBottom() - 34.0f;
    const float rx = b.getWidth() * 0.45f, ry = b.getHeight() - 70.0f;
    g.setColour(ui::line);
    for (int k = 1; k <= 4; ++k) {
        juce::Path arc;
        const float f = 0.25f + 0.1875f * (float)k;
        arc.addCentredArc(cx, base, rx * f, ry * f, 0, -1.5708f, 1.5708f, true);
        g.strokePath(arc, juce::PathStrokeType(1.0f));
    }
    static const juce::Colour partColours[4] = { juce::Colour(0xffff8ad1), juce::Colour(0xffffc46b),
                                                 juce::Colour(0xff5ee0c0), juce::Colour(0xff62a8ff) };
    int count = 0;
    for (int i = 0; i < choir::kMaxVoices; ++i) {
        const auto& s = proc.engine.singers[(size_t)i];
        if (!s.on.load()) continue;
        ++count;
        const int part = s.part.load();
        const float level = juce::jlimit(0.0f, 1.0f, std::sqrt(s.level.load()) * 1.3f);
        const float row = 0.4f + 0.56f * std::fmod((float)i * 0.5698403f, 1.0f);
        const float ang = s.pan.load() * 1.35f;
        const juce::Point<float> pt(cx + std::sin(ang) * rx * row, base - std::cos(ang) * ry * row);
        const auto col = part < 0 ? ui::violetHi : partColours[part & 3];
        g.setColour(col.withAlpha(0.10f + 0.25f * level));
        g.fillEllipse(juce::Rectangle<float>(10 + 16 * level, 10 + 16 * level).withCentre(pt));
        g.setColour(col.withAlpha(0.45f + 0.55f * level));
        g.fillEllipse(juce::Rectangle<float>(7, 7).withCentre(pt));
    }
    const float midi = proc.engine.detectedMidi.load();
    g.setColour(ui::text);
    g.setFont(juce::Font(juce::FontOptions(14.0f)));
    g.drawText(ru("Певцов на сцене: ") + juce::String(count), b.reduced(14, 10), juce::Justification::topLeft);
    g.drawText(midi > 0 ? ru("Нота: ") + juce::MidiMessage::getMidiNoteName(juce::roundToInt(midi), true, true, 4)
                        : ru("Нота: —"), b.reduced(14, 10), juce::Justification::topRight);
    const float peak = juce::jlimit(0.0f, 1.0f, proc.engine.outputPeak.load());
    auto meter = juce::Rectangle<float>(b.getX() + 14, b.getBottom() - 18, b.getWidth() - 28, 6);
    g.setColour(ui::line);
    g.fillRoundedRectangle(meter, 3);
    g.setColour(peak > 0.93f ? juce::Colour(0xffff5c7a) : ui::violet);
    g.fillRoundedRectangle(meter.withWidth(meter.getWidth() * peak), 3);
}

juce::Slider& Page::knob(const juce::String& id, const char* title, juce::Rectangle<int> r) {
    label(ru(title), r.removeFromTop(18));
    auto* s = new juce::Slider(juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow);
    s->setTextBoxStyle(juce::Slider::TextBoxBelow, false, 70, 18);
    s->setBounds(r);
    addAndMakeVisible(items.add(s));
    sliders.add(new juce::AudioProcessorValueTreeState::SliderAttachment(proc.apvts, id, *s));
    const int places = id == "width" || id.endsWith("pan") ? 2 : id == "output" || id == "formant" ? 1 : 0;
    s->textFromValueFunction = [places](double val) {
        return places > 0 ? juce::String(val, places) : juce::String(juce::roundToInt(val));
    };
    s->updateText();
    return *s;
}
void Page::combo(const juce::String& id, const char* title, juce::Rectangle<int> r) {
    label(ru(title), r.removeFromTop(18));
    auto* c = new juce::ComboBox();
    if (auto* p = dynamic_cast<juce::AudioParameterChoice*>(proc.apvts.getParameter(id)))
        c->addItemList(p->choices, 1);
    c->setBounds(r.withHeight(28));
    addAndMakeVisible(items.add(c));
    combos.add(new juce::AudioProcessorValueTreeState::ComboBoxAttachment(proc.apvts, id, *c));
}
void Page::toggle(const juce::String& id, const char* title, juce::Rectangle<int> r) {
    auto* b = new juce::ToggleButton(ru(title));
    b->setBounds(r);
    addAndMakeVisible(items.add(b));
    buttons.add(new juce::AudioProcessorValueTreeState::ButtonAttachment(proc.apvts, id, *b));
}
void Page::label(const juce::String& s, juce::Rectangle<int> r, float size, juce::Colour c) {
    auto* l = new juce::Label({}, s);
    l->setBounds(r);
    l->setJustificationType(juce::Justification::centred);
    l->setFont(juce::Font(juce::FontOptions(size)));
    l->setColour(juce::Label::textColourId, c);
    addAndMakeVisible(items.add(l));
}

namespace {
using R = juce::Rectangle<int>;

struct MainPage : Page {
    Stage stage;
    explicit MainPage(ChoirProcessor& p) : Page(p), stage(p) {
        stage.setBounds(16, 12, 640, 316);
        addAndMakeVisible(stage);
        combo("mode", "Режим", R(672, 12, 212, 46));
        combo("profile", "Профиль звучания", R(672, 68, 212, 46));
        knob("unison", "Унисон", R(672, 128, 100, 100));
        knob("harmony", "Гармония", R(784, 128, 100, 100));
        knob("voices", "Лимит голосов", R(672, 232, 100, 100));
        knob("output", "Выход, дБ", R(784, 232, 100, 100));
        const char* ids[] = { "detune", "humanize", "timing", "width", "room", "reverb", "dry", "wet" };
        const char* names[] = { "Расстройка", "Живость", "Тайминг", "Ширина", "Комната", "Реверб", "Сухой", "Хор" };
        for (int i = 0; i < 8; ++i) knob(ids[i], names[i], R(16 + i * 109, 350, 104, 116));
    }
};

struct HarmonyPage : Page {
    explicit HarmonyPage(ChoirProcessor& p) : Page(p) {
        combo("control", "Управление", R(16, 14, 160, 46));
        combo("key", "Тональность", R(188, 14, 100, 46));
        combo("scale", "Лад", R(300, 14, 120, 46));
        combo("style", "Стиль (для AUTO)", R(432, 14, 200, 46));
        knob("glide", "Плавность, мс", R(660, 6, 110, 90));
        knob("harmony", "Голоса", R(774, 6, 110, 90));
        static const char* names[4] = { "SOPRANO", "ALTO", "TENOR", "BASS" };
        for (int i = 0; i < 4; ++i) {
            const int x = 16 + i * 220;
            const juce::String id = "p" + juce::String(i);
            label(names[i], R(x, 106, 208, 24), 17.0f, ui::violetHi);
            toggle(id + "on", "Партия включена", R(x + 36, 134, 160, 24));
            knob(id + "level", "Громкость, дБ", R(x, 166, 104, 108));
            knob(id + "pan", "Панорама", R(x + 104, 166, 104, 108));
            knob(id + "int", "Интервал", R(x, 284, 104, 108));
            knob(id + "oct", "Октава", R(x + 104, 284, 104, 108));
        }
        label(ru("AUTO — по тональности и мелодии  •  MIDI — ноты из Piano Roll  •  MANUAL — «Интервал» (полутоны) и «Октава»"),
              R(16, 420, 868, 24));
    }
};

struct VoicePage : Page {
    explicit VoicePage(ChoirProcessor& p) : Page(p) {
        combo("profile", "Профиль звучания", R(330, 20, 240, 46));
        knob("formant", "Форманты", R(90, 100, 140, 150));
        knob("detune", "Расстройка, центы", R(280, 100, 140, 150));
        knob("humanize", "Живость", R(470, 100, 140, 150));
        knob("timing", "Тайминг", R(660, 100, 140, 150));
        knob("character", "Характер (вибрато, атака)", R(185, 280, 150, 150));
        knob("seed", "Random Seed", R(375, 280, 150, 150));
        knob("voices", "Лимит голосов", R(565, 280, 150, 150));
        label(ru("Один и тот же Seed всегда даёт один и тот же состав певцов"), R(150, 440, 600, 22));
    }
};

struct SpacePage : Page {
    explicit SpacePage(ChoirProcessor& p) : Page(p) {
        const char* ids[] = { "width", "spread", "depth", "room", "reverb", "delay", "dry", "wet", "output" };
        const char* names[] = { "Ширина", "Расстановка", "Глубина", "Комната", "Реверб", "Дилэй", "Сухой", "Хор", "Выход, дБ" };
        for (int i = 0; i < 9; ++i)
            knob(ids[i], names[i], R(100 + (i % 3) * 280, 10 + (i / 3) * 155, 140, 140));
    }
};

struct PresetPage : Page {
    std::unique_ptr<juce::FileChooser> chooser;
    juce::TextButton* button(const juce::String& s, R r, std::function<void()> fn) {
        auto* b = new juce::TextButton(s);
        b->setBounds(r);
        b->onClick = std::move(fn);
        addAndMakeVisible(items.add(b));
        return b;
    }
    explicit PresetPage(ChoirProcessor& p) : Page(p) {
        const auto& list = factoryPresets();
        for (int i = 0; i < (int)list.size(); ++i) {
            auto* b = button(list[(size_t)i].name, R(24 + (i % 3) * 288, 18 + (i / 3) * 70, 276, 56), {});
            b->setRadioGroupId(1);
            b->setClickingTogglesState(true);
            b->setToggleState(i == p.getCurrentProgram(), juce::dontSendNotification);
            b->onClick = [this, b, i] { if (b->getToggleState()) proc.applyPreset(i); };
        }
        button(ru("Сохранить свой пресет…"), R(170, 396, 270, 40), [this] { save(); });
        button(ru("Загрузить пресет…"), R(460, 396, 270, 40), [this] { load(); });
    }
    void save() {
        chooser = std::make_unique<juce::FileChooser>(ru("Сохранить пресет"),
            juce::File::getSpecialLocation(juce::File::userDocumentsDirectory), "*.choir");
        chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
            [this](const juce::FileChooser& fc) {
                const auto f = fc.getResult();
                if (f == juce::File()) return;
                juce::MemoryBlock data;
                proc.getStateInformation(data);
                f.withFileExtension("choir").replaceWithData(data.getData(), data.getSize());
            });
    }
    void load() {
        chooser = std::make_unique<juce::FileChooser>(ru("Загрузить пресет"),
            juce::File::getSpecialLocation(juce::File::userDocumentsDirectory), "*.choir");
        chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
            [this](const juce::FileChooser& fc) {
                juce::MemoryBlock data;
                if (fc.getResult().loadFileAsData(data)) proc.setStateInformation(data.getData(), (int)data.getSize());
            });
    }
};
} // namespace

ChoirEditor::ChoirEditor(ChoirProcessor& p) : AudioProcessorEditor(p), proc(p) {
    setLookAndFeel(&look);
    tabs.setBounds(0, 56, 900, 516);
    tabs.setTabBarDepth(34);
    tabs.setOutline(0);
    tabs.addTab(ru("ОСНОВНОЕ"), ui::bg, new MainPage(p), true);
    tabs.addTab(ru("РЕДАКТОР ГАРМОНИИ"), ui::bg, new HarmonyPage(p), true);
    tabs.addTab(ru("ХАРАКТЕР ГОЛОСОВ"), ui::bg, new VoicePage(p), true);
    tabs.addTab(ru("ПРОСТРАНСТВО"), ui::bg, new SpacePage(p), true);
    tabs.addTab(ru("ПРЕСЕТЫ"), ui::bg, new PresetPage(p), true);
    addAndMakeVisible(tabs);
    setSize(900, 572);
}
ChoirEditor::~ChoirEditor() { setLookAndFeel(nullptr); }

void ChoirEditor::paint(juce::Graphics& g) {
    g.fillAll(ui::bg);
    g.setGradientFill(juce::ColourGradient(ui::violet.withAlpha(0.35f), 0, 0, ui::bg, 520, 56, false));
    g.fillRect(0, 0, getWidth(), 56);
    g.setColour(ui::text);
    g.setFont(juce::Font(juce::FontOptions(24.0f, juce::Font::bold)));
    g.drawText("CHOIR MAKER 2.0", 18, 0, 320, 56, juce::Justification::centredLeft);
    g.setColour(ui::dim);
    g.setFont(juce::Font(juce::FontOptions(14.0f)));
    g.drawText(ru("один голос → целый хор"), 560, 0, 322, 56, juce::Justification::centredRight);
}
