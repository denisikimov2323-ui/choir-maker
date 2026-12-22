#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    // Профиль режима: добавки к положению ручек и особая обработка.
    struct ModeProfile
    {
        float formant;      // полутоны
        float buzz, mouth, sibilance, vibrato;
        float carrierScale; // масштаб носителя
        float octave;       // сдвиг высоты синта, полутоны
        float noise;        // доля шума в носителе
        float lowCut, highCut;
        float crush;        // период удержания сэмпла при 44.1 кГц (1 = выкл)
        float reverb;       // 0..1
    };

    const ModeProfile modeProfiles[10] =
    {
        //  form   buzz  mouth   sib    vib  scale  oct  noise  lowCut  highCut crush  rev
        {   0.0f,  0.00f, 0.20f, 0.00f, 0.00f, 1.0f,   0, 0.02f,   80,  12000,  1, 0.00f },  // Classic Talkbox
        {   0.0f,  0.10f,-0.30f, 0.15f, 0.00f, 1.1f,   0, 0.04f,  100,  14000,  1, 0.00f },  // Robot Vocoder
        {  -5.0f,  0.05f, 0.35f,-0.10f, 0.00f, 1.1f, -12, 0.02f,   45,   6000,  1, 0.08f },  // Deep Tube
        {   7.0f,  0.20f, 0.30f, 0.05f, 0.35f, 1.0f,   7, 0.03f,  150,  12000,  1, 0.15f },  // Alien Pipe
        {   1.0f,  0.45f, 0.10f, 0.00f, 0.00f, 0.6f,   0, 0.03f,  550,   4200,  1, 0.00f },  // Megaphone
        {   0.0f,  0.15f, 0.00f,-0.20f, 0.00f, 0.45f,  0, 0.03f,  400,   3200,  1, 0.00f },  // Telephone
        {   0.0f, -0.10f, 0.10f, 0.05f, 0.10f, 0.5f,   0, 0.03f,  120,  11000,  1, 0.65f },  // Cathedral Vox
        {   2.0f,  0.30f, 0.15f, 0.00f, 0.15f, 1.2f,  12, 0.00f,  120,  15000,  1, 0.05f },  // Synth Lead Talk
        {  -1.0f,  0.55f, 0.20f, 0.00f, 0.05f, 1.0f,   0, 0.10f,  150,   6500,  5, 0.00f },  // Lo-Fi Grunge
        {   1.0f, -0.50f, 0.25f, 0.45f, 0.00f, 1.3f,   0, 0.92f,  200,  15000,  1, 0.12f },  // Whisper Tube
    };

    struct Preset
    {
        float pitch, formant, buzz, mouth, sibilance, vibrato, carrierLevel, dryWet, output;
        int carrierMode, mode;
    };

    const Preset factoryPresets[10] =
    {
        //  pit  form  buzz  mouth  sib    vib   carr  wet   out  cm mode
        {   0,   0,   0.50f, 0.40f, 0.30f, 0.00f, 0.80f, 1.00f,  0,  0, 0 },  // Init Talkbox
        {   0,   1,   0.65f, 0.75f, 0.25f, 0.20f, 0.85f, 1.00f,  0,  0, 0 },  // Frampton Classic
        {   0,   0,   0.40f, 0.15f, 0.45f, 0.00f, 0.90f, 1.00f,  0,  0, 1 },  // Daft Robot
        { -12,  -3,   0.55f, 0.70f, 0.15f, 0.05f, 0.90f, 1.00f,  0,  0, 2 },  // Deep Male Tube
        {   5,   4,   0.60f, 0.65f, 0.30f, 0.60f, 0.80f, 1.00f,  0,  2, 3 },  // Alien Voice
        {   0,   0,   0.70f, 0.30f, 0.20f, 0.00f, 0.70f, 0.95f, -2,  1, 4 },  // Megaphone Vox
        {   0,   0,   0.35f, 0.10f, 0.15f, 0.00f, 0.75f, 1.00f, -6,  1, 5 },  // Old Phone
        {   0,   0,   0.20f, 0.45f, 0.25f, 0.20f, 0.80f, 0.90f, -6,  2, 6 },  // Church Pipe
        {   0,   2,   0.70f, 0.50f, 0.25f, 0.30f, 0.90f, 1.00f, -1,  0, 7 },  // Synth Talk Lead
        {   0,   1,   0.20f, 0.40f, 0.75f, 0.00f, 0.80f, 0.95f,  0,  0, 9 },  // Whisper Air
    };

    float polyBlep (double t, double dt) noexcept
    {
        if (t < dt)       { const double x = t / dt;         return (float) (x + x - x * x - 1.0); }
        if (t > 1.0 - dt) { const double x = (t - 1.0) / dt; return (float) (x * x + x + x + 1.0); }
        return 0.0f;
    }
}

juce::StringArray ChoirMakerAudioProcessor::presetNames()
{
    return { "Init Talkbox", "Frampton Classic", "Daft Robot", "Deep Male Tube", "Alien Voice",
             "Megaphone Vox", "Old Phone", "Church Pipe", "Synth Talk Lead", "Whisper Air" };
}
juce::StringArray ChoirMakerAudioProcessor::modeNames()
{
    return { "Classic Talkbox", "Robot Vocoder", "Deep Tube", "Alien Pipe", "Megaphone",
             "Telephone", "Cathedral Vox", "Synth Lead Talk", "Lo-Fi Grunge", "Whisper Tube" };
}
juce::StringArray ChoirMakerAudioProcessor::carrierNames()
{
    return { "Synth Buzz", "Voice Pipe", "Hybrid" };
}

ChoirMakerAudioProcessor::ChoirMakerAudioProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "TALKBOX", createParameterLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout ChoirMakerAudioProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    auto addFloat = [&layout] (const char* id, const char* name, float lo, float hi, float step, float def)
    {
        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { id, 1 }, name, juce::NormalisableRange<float> (lo, hi, step), def));
    };
    auto addChoice = [&layout] (const char* id, const char* name, const juce::StringArray& items)
    {
        layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id, 1 }, name, items, 0));
    };

    addFloat ("pitch",        "Pitch",        -24.0f, 24.0f, 1.0f,  0.0f);
    addFloat ("formant",      "Formant",      -12.0f, 12.0f, 0.1f,  0.0f);
    addFloat ("buzz",         "Buzz / Drive",   0.0f,  1.0f, 0.01f, 0.5f);
    addFloat ("mouth",        "Mouth / Tube",   0.0f,  1.0f, 0.01f, 0.4f);
    addFloat ("sibilance",    "Sibilance",      0.0f,  1.0f, 0.01f, 0.3f);
    addFloat ("vibrato",      "Vibrato",        0.0f,  1.0f, 0.01f, 0.0f);
    addFloat ("carrierLevel", "Carrier Level",  0.0f,  1.0f, 0.01f, 0.8f);
    addFloat ("dryWet",       "Dry / Wet",      0.0f,  1.0f, 0.01f, 1.0f);
    addFloat ("output",       "Output (dB)",  -24.0f, 12.0f, 0.1f,  0.0f);
    addChoice ("carrierMode", "Carrier Mode", carrierNames());
    addChoice ("mode",        "Mode",         modeNames());
    addChoice ("preset",      "Preset",       presetNames());
    return layout;
}

void ChoirMakerAudioProcessor::prepareToPlay (double newSampleRate, int)
{
    sampleRate = newSampleRate;
    attackCoef  = (float) std::exp (-1.0 / (0.004 * sampleRate));
    releaseCoef = (float) std::exp (-1.0 / (0.030 * sampleRate));
    reverb.setSampleRate (sampleRate);
    mixSmoothed.reset (sampleRate, 0.02);
    gainSmoothed.reset (sampleRate, 0.02);
    mixSmoothed.setCurrentAndTargetValue (param ("dryWet"));
    gainSmoothed.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (param ("output")));
    for (int i = 0; i < numBands; ++i)
        modBands[(size_t) i].set (sampleRate, 150.0 * std::pow (6500.0 / 150.0, i / double (numBands - 1)));
    sibilanceHp.highPass (sampleRate, 5000.0);
    reset();
}

void ChoirMakerAudioProcessor::reset()
{
    for (auto& b : modBands)      b.clear();
    for (auto& b : carrierBandsL) b.clear();
    for (auto& b : carrierBandsR) b.clear();
    for (auto& f : mouthL) f.clear();
    for (auto& f : mouthR) f.clear();
    for (auto* f : { &sibilanceHp, &toneHpL, &toneHpR, &toneLpL, &toneLpR }) f->clear();
    envelopes.fill (0.0f);
    reverb.reset();
    phaseL = 0.0;
    phaseR = 0.37;
    lfoPhase = 0.0;
    sibEnv = voiceEnv = holdL = holdR = 0.0f;
    holdCounter = 0;
    numHeld = 0;
    currentNote = 48;
    smoothedNoteHz = (float) juce::MidiMessage::getMidiNoteInHertz (currentNote);
}

bool ChoirMakerAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in  = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return in == out || (in == juce::AudioChannelSet::mono() && out == juce::AudioChannelSet::stereo());
}

void ChoirMakerAudioProcessor::handleMidi (const juce::MidiMessage& message) noexcept
{
    auto remove = [this] (int note)
    {
        int kept = 0;
        for (int i = 0; i < numHeld; ++i)
            if (heldNotes[(size_t) i] != note)
                heldNotes[(size_t) kept++] = heldNotes[(size_t) i];
        numHeld = kept;
    };

    if (message.isNoteOn())
    {
        remove (message.getNoteNumber());
        if (numHeld == (int) heldNotes.size())
            remove (heldNotes[0]);
        heldNotes[(size_t) numHeld++] = message.getNoteNumber();
        currentNote = message.getNoteNumber();
    }
    else if (message.isNoteOff())
    {
        remove (message.getNoteNumber());
        // пока держат другие клавиши, возвращаемся к последней; иначе нота остаётся
        if (numHeld > 0)
            currentNote = heldNotes[(size_t) (numHeld - 1)];
    }
    else if (message.isAllNotesOff() || message.isAllSoundOff())
    {
        numHeld = 0;
        currentNote = 48;
    }
}

void ChoirMakerAudioProcessor::updateFilters (float formantSemis, float mouth, float lowCut, float highCut) noexcept
{
    const double shift = std::pow (2.0, formantSemis / 12.0);
    for (int i = 0; i < numBands; ++i)
    {
        const double f = 150.0 * std::pow (6500.0 / 150.0, i / double (numBands - 1)) * shift;
        carrierBandsL[(size_t) i].set (sampleRate, f);
        carrierBandsR[(size_t) i].set (sampleRate, f);
    }
    const double peaks[3] = { 520.0, 1150.0, 2600.0 };
    const double gains[3] = { 12.0, 10.0, 8.0 };
    for (size_t i = 0; i < 3; ++i)
    {
        mouthL[i].peak (sampleRate, peaks[i] * shift, 4.0, gains[i] * mouth);
        mouthR[i].peak (sampleRate, peaks[i] * shift, 4.0, gains[i] * mouth);
    }
    toneHpL.highPass (sampleRate, lowCut);
    toneHpR.highPass (sampleRate, lowCut);
    toneLpL.lowPass (sampleRate, highCut);
    toneLpR.lowPass (sampleRate, highCut);
}

float ChoirMakerAudioProcessor::oscillator (double& phase, double increment, float drive) noexcept
{
    phase += increment;
    phase -= std::floor (phase);
    const float saw = (float) (2.0 * phase - 1.0) - polyBlep (phase, increment);
    const double shifted = phase + 0.68 - std::floor (phase + 0.68);
    const float pulse = (phase < 0.32 ? 1.0f : -1.0f) + polyBlep (phase, increment) - polyBlep (shifted, increment);
    const float mix = 0.65f * saw + 0.35f * pulse;
    const float k = 1.0f + 5.0f * drive;
    return std::tanh (mix * k) / std::tanh (k);
}

void ChoirMakerAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numIn  = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();
    if (numOut == 0 || numIn == 0)
        return;

    const auto& m = modeProfiles[juce::jlimit (0, 9, (int) param ("mode"))];
    const int carrierMode = (int) param ("carrierMode");

    const float formant   = juce::jlimit (-12.0f, 12.0f, param ("formant") + m.formant);
    const float buzz      = juce::jlimit (0.0f, 1.0f, param ("buzz") + m.buzz);
    const float mouth     = juce::jlimit (0.0f, 1.0f, param ("mouth") + m.mouth);
    const float sibilance = juce::jlimit (0.0f, 1.0f, param ("sibilance") + m.sibilance);
    const float vibrato   = juce::jlimit (0.0f, 1.0f, param ("vibrato") + m.vibrato);
    const float level     = param ("carrierLevel") * m.carrierScale;
    const float semis     = param ("pitch") + m.octave;

    updateFilters (formant, mouth, m.lowCut, m.highCut);

    juce::Reverb::Parameters rv;
    rv.roomSize = 0.85f;
    rv.damping  = 0.4f;
    rv.wetLevel = m.reverb * 0.4f;
    rv.dryLevel = 0.5f;    // juce::Reverb умножает dryLevel на 2
    rv.width    = 1.0f;
    reverb.setParameters (rv);

    mixSmoothed.setTargetValue (param ("dryWet"));
    gainSmoothed.setTargetValue (juce::Decibels::decibelsToGain (param ("output")));

    const float* inL = buffer.getReadPointer (0);
    const float* inR = buffer.getReadPointer (numIn > 1 ? 1 : 0);
    float* outL = buffer.getWritePointer (0);
    float* outR = numOut > 1 ? buffer.getWritePointer (1) : nullptr;

    const float glide = (float) (1.0 - std::exp (-1.0 / (0.012 * sampleRate)));
    const int holdLength = juce::jmax (1, juce::roundToInt (m.crush * sampleRate / 44100.0));
    auto midiIt = midi.begin();

    for (int n = 0; n < numSamples; ++n)
    {
        while (midiIt != midi.end() && (*midiIt).samplePosition <= n)
        {
            handleMidi ((*midiIt).getMessage());
            ++midiIt;
        }

        const float dryL = inL[n];
        const float dryR = inR[n];
        const float voice = 0.5f * (dryL + dryR);

        // высота носителя: MIDI + pitch + вибрато
        smoothedNoteHz += glide * ((float) juce::MidiMessage::getMidiNoteInHertz (currentNote) - smoothedNoteHz);
        lfoPhase += 5.5 / sampleRate;
        lfoPhase -= std::floor (lfoPhase);
        const float lfo = (float) std::sin (juce::MathConstants<double>::twoPi * lfoPhase);
        const double hz = smoothedNoteHz * std::pow (2.0, (semis + 0.6f * vibrato * lfo) / 12.0);
        const double inc = juce::jlimit (0.0, 0.45, hz / sampleRate);

        // носитель
        const float noise = random.nextFloat() * 2.0f - 1.0f;
        float synthL = oscillator (phaseL, inc, buzz);
        float synthR = oscillator (phaseR, inc * 1.003, buzz);
        synthL = synthL * (1.0f - m.noise) + noise * (m.noise + 0.03f * buzz);
        synthR = synthR * (1.0f - m.noise) + noise * (m.noise + 0.03f * buzz);

        const float voiceDrive = 2.0f + 10.0f * buzz;
        const float pipeL = std::tanh (dryL * voiceDrive);
        const float pipeR = std::tanh (dryR * voiceDrive);

        float carL = synthL, carR = synthR;
        if (carrierMode == 1)      { carL = pipeL; carR = pipeR; }
        else if (carrierMode == 2) { carL = 0.6f * synthL + 0.6f * pipeL; carR = 0.6f * synthR + 0.6f * pipeR; }

        // вокодер: огибающая каждой полосы голоса управляет той же полосой носителя
        float wetL = 0.0f, wetR = 0.0f;
        for (size_t b = 0; b < numBands; ++b)
        {
            const float rectified = std::abs (modBands[b].process (voice));
            const float coef = rectified > envelopes[b] ? attackCoef : releaseCoef;
            envelopes[b] = rectified + coef * (envelopes[b] - rectified);
            wetL += carrierBandsL[b].process (carL) * envelopes[b];
            wetR += carrierBandsR[b].process (carR) * envelopes[b];
        }
        const float makeup = 28.0f * level;
        wetL *= makeup;
        wetR *= makeup;

        for (size_t i = 0; i < 3; ++i)
        {
            wetL = mouthL[i].process (wetL);
            wetR = mouthR[i].process (wetR);
        }
        wetL *= 1.0f - 0.35f * mouth;
        wetR *= 1.0f - 0.35f * mouth;

        // свистящие и "воздух"
        const float high = sibilanceHp.process (voice);
        const float highAbs = std::abs (high);
        sibEnv = highAbs + (highAbs > sibEnv ? attackCoef : releaseCoef) * (sibEnv - highAbs);
        const float air = sibilance * (high * 1.2f + noise * sibEnv * 1.5f);

        wetL = toneLpL.process (toneHpL.process (wetL + air));
        wetR = toneLpR.process (toneHpR.process (wetR + air));

        if (holdLength > 1)
        {
            if (holdCounter == 0)
            {
                holdL = std::round (wetL * 48.0f) / 48.0f;
                holdR = std::round (wetR * 48.0f) / 48.0f;
            }
            holdCounter = (holdCounter + 1) % holdLength;
            wetL = holdL;
            wetR = holdR;
        }

        if (m.reverb > 0.0f)
            reverb.processStereo (&wetL, &wetR, 1);

        // смешивание, output gain и мягкое ограничение (выход не превышает 0 дБ)
        const float mix = mixSmoothed.getNextValue();
        const float gain = gainSmoothed.getNextValue();
        const float l = std::tanh ((dryL + (wetL - dryL) * mix) * gain);
        const float r = std::tanh ((dryR + (wetR - dryR) * mix) * gain);

        if (outR != nullptr) { outL[n] = l; outR[n] = r; }
        else                 { outL[n] = 0.5f * (l + r); }
    }
    midi.clear();
}

void ChoirMakerAudioProcessor::applyFactoryPreset (int index)
{
    // повторный вызов с тем же пресетом не должен затирать сохранённые настройки проекта
    if (index < 0 || index >= 10 || index == lastPreset.load())
        return;
    lastPreset = index;

    auto set = [this] (const char* id, float value)
    {
        if (auto* p = apvts.getParameter (id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (value));
            p->endChangeGesture();
        }
    };

    const auto& p = factoryPresets[index];
    set ("pitch", p.pitch);               set ("formant", p.formant);
    set ("buzz", p.buzz);                 set ("mouth", p.mouth);
    set ("sibilance", p.sibilance);       set ("vibrato", p.vibrato);
    set ("carrierLevel", p.carrierLevel); set ("dryWet", p.dryWet);
    set ("output", p.output);
    set ("carrierMode", (float) p.carrierMode);
    set ("mode", (float) p.mode);
}

void ChoirMakerAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void ChoirMakerAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        if (! xml->hasTagName (apvts.state.getType()))
            return;
        const auto tree = juce::ValueTree::fromXml (*xml);
        const auto presetState = tree.getChildWithProperty ("id", "preset");
        lastPreset = (int) presetState.getProperty ("value", 0);
        apvts.replaceState (tree);
    }
}

juce::AudioProcessorEditor* ChoirMakerAudioProcessor::createEditor()
{
    return new ChoirMakerAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ChoirMakerAudioProcessor();
}
