#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Presets.h"

using APVTS = juce::AudioProcessorValueTreeState;

ChoirProcessor::ChoirProcessor()
    : AudioProcessor(BusesProperties()
          .withInput("Input", juce::AudioChannelSet::stereo(), true)
          .withInput("Take 2", juce::AudioChannelSet::stereo(), false)
          .withInput("Take 3", juce::AudioChannelSet::stereo(), false)
          .withInput("Take 4", juce::AudioChannelSet::stereo(), false)
          .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "CHOIR", createLayout()) {}

APVTS::ParameterLayout ChoirProcessor::createLayout() {
    APVTS::ParameterLayout layout;
    auto choice = [&](const char* id, const char* name, const juce::String& items, int def) {
        layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{ id, 1 }, ru(name),
                   juce::StringArray::fromTokens(items, "|", ""), def));
    };
    auto integer = [&](const juce::String& id, const juce::String& name, int lo, int hi, int def) {
        layout.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{ id, 1 }, name, lo, hi, def));
    };
    auto real = [&](const juce::String& id, const juce::String& name, float lo, float hi, float def) {
        layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ id, 1 }, name,
                   juce::NormalisableRange<float>(lo, hi, 0.01f), def));
    };
    choice("mode", "Режим", ru("Унисон|Гармония|Микс"), 0);
    choice("control", "Управление гармонией", "AUTO|MIDI|MANUAL", 0);
    choice("style", "Стиль гармонии", ru("Хорал SATB|Терции|Квинты|Октавы|Септаккорды"), 0);
    juce::StringArray profiles;
    for (int i = 0; i < choir::kNumProfiles; ++i) profiles.add(choir::profileAt(i).name);
    layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{ "profile", 1 }, ru("Профиль"), profiles, 9));
    choice("key", "Тональность", "C|C#|D|D#|E|F|F#|G|G#|A|A#|B", 0);
    choice("scale", "Лад", ru("Мажор|Минор"), 0);
    integer("voices", ru("Лимит голосов"), 1, 100, 100);
    integer("unison", ru("Голоса унисона"), 0, 100, 16);
    integer("harmony", ru("Голоса гармонии"), 0, 100, 16);
    real("detune", ru("Расстройка, центы"), 0, 50, 14);
    real("formant", ru("Форманты, полутоны"), -12, 12, 0);
    real("humanize", ru("Живость"), 0, 100, 50);
    real("timing", ru("Разброс по времени"), 0, 100, 40);
    real("character", ru("Характер"), 0, 100, 50);
    real("width", ru("Ширина"), 0, 2, 1);
    real("spread", ru("Расстановка"), 0, 100, 80);
    real("depth", ru("Глубина"), 0, 100, 40);
    real("room", ru("Комната"), 0, 100, 30);
    real("reverb", ru("Реверб"), 0, 100, 20);
    real("delay", ru("Дилэй"), 0, 100, 0);
    real("dry", ru("Сухой сигнал"), 0, 100, 0);
    real("wet", ru("Хор"), 0, 100, 100);
    real("output", ru("Выход, дБ"), -24, 12, 0);
    real("glide", ru("Плавность нот, мс"), 5, 250, 45);
    integer("seed", "Random Seed", 1, 9999, 1);

    static const char* partNames[4] = { "Soprano", "Alto", "Tenor", "Bass" };
    const choir::Params def;
    for (int i = 0; i < 4; ++i) {
        const juce::String p = "p" + juce::String(i), n = juce::String(partNames[i]) + " ";
        real(p + "level", n + ru("громкость"), -24, 12, 0);
        real(p + "pan", n + ru("панорама"), -1, 1, def.parts[i].pan);
        integer(p + "int", n + ru("интервал"), -12, 12, def.parts[i].interval);
        integer(p + "oct", n + ru("октава"), -2, 2, def.parts[i].octave);
        layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{ p + "on", 1 }, n + ru("вкл"), true));
    }
    return layout;
}

float ChoirProcessor::v(const char* id) const { return apvts.getRawParameterValue(id)->load(); }

choir::Params ChoirProcessor::readParams() const {
    choir::Params p;
    p.mode = (choir::Mode)(int)v("mode");
    p.control = (choir::HarmonyControl)(int)v("control");
    p.style = (choir::HarmonyStyle)(int)v("style");
    p.profile = (int)v("profile"); p.key = (int)v("key"); p.scale = (int)v("scale");
    p.voices = (int)v("voices"); p.unisonVoices = (int)v("unison"); p.harmonyVoices = (int)v("harmony");
    p.detune = v("detune"); p.formant = v("formant");
    p.humanize = v("humanize") * 0.01f; p.timing = v("timing") * 0.01f; p.character = v("character") * 0.01f;
    p.width = v("width"); p.spread = v("spread") * 0.01f; p.depth = v("depth") * 0.01f;
    p.room = v("room") * 0.01f; p.reverb = v("reverb") * 0.01f; p.delay = v("delay") * 0.01f;
    p.dry = v("dry") * 0.01f; p.wet = v("wet") * 0.01f;
    p.outputDb = v("output"); p.glideMs = v("glide"); p.seed = (uint32_t)v("seed");
    p.delayTimeSec = (float)(60.0 / juce::jlimit(40.0, 240.0, bpm) * 0.75);
    // идентификаторы партий собраны литералами: без выделения памяти в аудиопотоке
    static const char* ids[4][5] = {
        { "p0level", "p0pan", "p0int", "p0oct", "p0on" }, { "p1level", "p1pan", "p1int", "p1oct", "p1on" },
        { "p2level", "p2pan", "p2int", "p2oct", "p2on" }, { "p3level", "p3pan", "p3int", "p3oct", "p3on" } };
    for (int i = 0; i < 4; ++i) {
        p.parts[i].levelDb = v(ids[i][0]); p.parts[i].pan = v(ids[i][1]);
        p.parts[i].interval = (int)v(ids[i][2]); p.parts[i].octave = (int)v(ids[i][3]);
        p.parts[i].enabled = v(ids[i][4]) > 0.5f;
    }
    return p;
}

void ChoirProcessor::prepareToPlay(double sampleRate, int blockSize) {
    scratch.setSize(8, juce::jmax(64, blockSize));
    engine.setParams(readParams());
    engine.prepare(sampleRate, blockSize);
    setLatencySamples(engine.latencySamples());
    wasPlaying = false;
}

void ChoirProcessor::reset() {
    engine.setParams(readParams());
    engine.reset();
}

bool ChoirProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    const auto mono = juce::AudioChannelSet::mono(), stereo = juce::AudioChannelSet::stereo();
    if (in != mono && in != stereo) return false;
    if (out != mono && out != stereo) return false;
    if (in == stereo && out == mono) return false;
    for (int b = 1; b < layouts.inputBuses.size(); ++b) {
        const auto& s = layouts.inputBuses.getReference(b);
        if (!s.isDisabled() && s != mono && s != stereo) return false;
    }
    return true;
}

void ChoirProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals noDenormals;
    bool playing = false;
    if (auto* head = getPlayHead())
        if (auto pos = head->getPosition()) {
            playing = pos->getIsPlaying();
            if (auto b = pos->getBpm()) bpm = *b;
        }
    engine.setParams(readParams());
    if (playing && !wasPlaying) engine.reset();      // одинаковый рендер от старта
    wasPlaying = playing;

    const int total = buffer.getNumSamples(), cap = scratch.getNumSamples();
    auto midiIt = midi.begin();
    int pos = 0;
    while (pos < total) {
        while (midiIt != midi.end() && (*midiIt).samplePosition <= pos) {
            const auto m = (*midiIt).getMessage();
            if (m.isNoteOn()) engine.noteOn(m.getNoteNumber());
            else if (m.isNoteOff()) engine.noteOff(m.getNoteNumber());
            else if (m.isAllNotesOff() || m.isAllSoundOff()) engine.allNotesOff();
            ++midiIt;
        }
        int end = juce::jmin(total, pos + cap);
        if (midiIt != midi.end()) end = juce::jlimit(pos + 1, end, (*midiIt).samplePosition);
        const int n = end - pos;

        // входы копируются до записи: каналы выхода и дублей в буфере могут совпадать
        scratch.clear(0, n);
        const float* sources[4] = { nullptr, nullptr, nullptr, nullptr };
        for (int b = 0; b < juce::jmin(4, getBusCount(true)); ++b) {
            const auto bus = getBusBuffer(buffer, true, b);
            const int ch = bus.getNumChannels();
            if (ch == 0) continue;
            for (int c = 0; c < ch; ++c) scratch.addFrom(b, 0, bus, c, pos, n, 1.0f / (float)ch);
            sources[b] = scratch.getReadPointer(b);
            if (b == 0) {
                scratch.copyFrom(4, 0, bus, 0, pos, n);
                scratch.copyFrom(5, 0, bus, ch > 1 ? 1 : 0, pos, n);
            }
        }
        engine.process(sources, 4, scratch.getReadPointer(4), scratch.getReadPointer(5),
                       scratch.getWritePointer(6), scratch.getWritePointer(7), n);
        auto out = getBusBuffer(buffer, false, 0);
        if (out.getNumChannels() > 1) {
            out.copyFrom(0, pos, scratch, 6, 0, n);
            out.copyFrom(1, pos, scratch, 7, 0, n);
        } else if (out.getNumChannels() == 1) {
            out.copyFrom(0, pos, scratch.getReadPointer(6), n, 0.5f);
            out.addFrom(0, pos, scratch, 7, 0, n, 0.5f);
        }
        pos = end;
    }
    midi.clear();
}

int ChoirProcessor::getNumPrograms() { return (int)factoryPresets().size(); }
const juce::String ChoirProcessor::getProgramName(int i) {
    return juce::isPositiveAndBelow(i, getNumPrograms()) ? juce::String(factoryPresets()[(size_t)i].name) : juce::String();
}
void ChoirProcessor::setCurrentProgram(int i) {
    if (i != program) applyPreset(i);
}
void ChoirProcessor::applyPreset(int index) {
    if (!juce::isPositiveAndBelow(index, getNumPrograms())) return;
    program = index;
    for (auto* param : getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*>(param))
            if (r->paramID != "key" && r->paramID != "seed")      // тональность песни не трогаем
                r->setValueNotifyingHost(r->getDefaultValue());
    for (const auto& [id, value] : factoryPresets()[(size_t)index].values)
        if (auto* r = apvts.getParameter(id))
            r->setValueNotifyingHost(r->convertTo0to1(value));
}

void ChoirProcessor::getStateInformation(juce::MemoryBlock& data) {
    auto state = apvts.copyState();
    state.setProperty("program", program, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary(*xml, data);
}
void ChoirProcessor::setStateInformation(const void* data, int size) {
    if (auto xml = getXmlFromBinary(data, size))
        if (xml->hasTagName(apvts.state.getType())) {
            const auto tree = juce::ValueTree::fromXml(*xml);
            program = juce::jlimit(0, getNumPrograms() - 1, (int)tree.getProperty("program", 0));
            apvts.replaceState(tree);
        }
}

juce::AudioProcessorEditor* ChoirProcessor::createEditor() { return new ChoirEditor(*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ChoirProcessor(); }
