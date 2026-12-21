// Служебная утилита: прогоняет звук через плагин и сохраняет картинки интерфейса.
#include "../src/plugin/PluginEditor.h"
#include "../src/plugin/Presets.h"
#include "synth.h"

int main(int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::File dir(argc > 1 ? juce::String(argv[1]) : juce::String("/tmp"));
    int failures = 0;
    ChoirProcessor proc;
    proc.setRateAndBufferSizeDetails(48000, 512);
    proc.prepareToPlay(48000, 512);
    const auto song = synth::sing({ { 64, 3, 0 } }, 48000);
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> buf(2, 512);
    auto feed = [&] {
        for (size_t i = 0; i + 512 <= song.size() / 2; i += 512) {
            buf.copyFrom(0, 0, song.data() + i, 512);
            buf.copyFrom(1, 0, song.data() + i, 512);
            proc.processBlock(buf, midi);
        }
    };
    // все пресеты звучат
    for (int i = 0; i < proc.getNumPrograms(); ++i) {
        proc.applyPreset(i);
        proc.reset();
        feed();
        const float m = buf.getMagnitude(0, 512);
        const bool ok = m > 0.01f && m <= 1.0f;
        failures += ok ? 0 : 1;
        printf("[%s] preset %s peak %.3f\n", ok ? "OK" : "FAIL", factoryPresets()[(size_t)i].name, m);
    }
    // состояние сохраняется и восстанавливается
    proc.applyPreset(9);
    juce::MemoryBlock state;
    proc.getStateInformation(state);
    ChoirProcessor other;
    other.setStateInformation(state.getData(), (int)state.getSize());
    for (int i = 0; i < proc.getParameters().size(); ++i)
        if (std::abs(proc.getParameters()[i]->getValue() - other.getParameters()[i]->getValue()) > 1.0e-4f) ++failures;
    printf("state restore checked, failures: %d\n", failures);

    proc.reset();
    feed();
    std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
    for (int tab = 0; tab < 5; ++tab) {
        static_cast<ChoirEditor*>(ed.get())->showTab(tab);
        const auto img = ed->createComponentSnapshot(ed->getLocalBounds());
        const auto f = dir.getChildFile("ui_" + juce::String(tab) + ".png");
        f.deleteFile();
        juce::FileOutputStream os(f);
        juce::PNGImageFormat().writeImageToStream(img, os);
    }
    return failures == 0 ? 0 : 1;
}
