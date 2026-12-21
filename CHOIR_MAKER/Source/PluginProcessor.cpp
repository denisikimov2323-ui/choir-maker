#include "PluginProcessor.h"
#include "PluginEditor.h"

ChoirMakerAudioProcessor::ChoirMakerAudioProcessor()
    : AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true)
                                      .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      parameters(*this, nullptr, "PARAMETERS", createParameterLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout ChoirMakerAudioProcessor::createParameterLayout()
{
    using APF = juce::AudioParameterFloat;
    using API = juce::AudioParameterInt;
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;
    p.push_back(std::make_unique<API>("voices", "Voices", 1, 100, 12));
    p.push_back(std::make_unique<APF>("amount", "Choir Amount", juce::NormalisableRange<float>(0, 1, 0.001f), 0.75f));
    p.push_back(std::make_unique<APF>("pitch", "Pitch Spread", juce::NormalisableRange<float>(0, 30, 0.1f), 8.0f));
    p.push_back(std::make_unique<APF>("timing", "Timing", juce::NormalisableRange<float>(0, 40, 0.1f), 12.0f));
    p.push_back(std::make_unique<APF>("width", "Stereo Width", juce::NormalisableRange<float>(0, 100, 0.1f), 85.0f));
    p.push_back(std::make_unique<APF>("human", "Humanize", juce::NormalisableRange<float>(0, 100, 0.1f), 55.0f));
    p.push_back(std::make_unique<APF>("mix", "Dry / Wet", juce::NormalisableRange<float>(0, 100, 0.1f), 70.0f));
    p.push_back(std::make_unique<APF>("output", "Output", juce::NormalisableRange<float>(-18, 6, 0.1f), 0.0f));
    return juce::AudioProcessorValueTreeState::ParameterLayout(std::move(p));
}

void ChoirMakerAudioProcessor::prepareToPlay(double sr, int)
{
    currentSampleRate = sr;
    const int maxDelay = juce::jmax(2048, (int)(sr * 0.12));
    for (auto& v : voices)
    {
        v.delay.setSize(2, maxDelay);
        v.delay.clear();
        v.writePos = 0;
        v.phase = random.nextDouble();
        v.smoothGain = 0.0f;
    }
}
void ChoirMakerAudioProcessor::releaseResources() {}
bool ChoirMakerAudioProcessor::isBusesLayoutSupported(const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet();
    const auto out = l.getMainOutputChannelSet();
    return in == out && (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo());
}

void ChoirMakerAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int channels = getTotalNumOutputChannels();
    const int n = buffer.getNumSamples();
    for (int c = getTotalNumInputChannels(); c < channels; ++c) buffer.clear(c, 0, n);

    const int count = juce::jlimit(1, maxVoices, (int)parameters.getRawParameterValue("voices")->load());
    const float amount = parameters.getRawParameterValue("amount")->load();
    const float pitch = parameters.getRawParameterValue("pitch")->load();
    const float timing = parameters.getRawParameterValue("timing")->load();
    const float width = parameters.getRawParameterValue("width")->load() / 100.0f;
    const float human = parameters.getRawParameterValue("human")->load() / 100.0f;
    const float mix = parameters.getRawParameterValue("mix")->load() / 100.0f;
    const float outGain = juce::Decibels::decibelsToGain(parameters.getRawParameterValue("output")->load());
    const int delaySize = voices[0].delay.getNumSamples();
    const float baseDelay = (float)(currentSampleRate * 0.018);

    for (int i = 0; i < n; ++i)
    {
        const float inL = buffer.getSample(0, i);
        const float inR = channels > 1 ? buffer.getSample(1, i) : inL;
        float choirL = 0.0f, choirR = 0.0f;

        for (int vi = 0; vi < count; ++vi)
        {
            auto& v = voices[(size_t)vi];
            // Stable per-voice offsets make each layer subtly different.
            if (i == 0)
            {
                const float position = count == 1 ? 0.0f : (2.0f * vi / (float)(count - 1) - 1.0f);
                v.pan = position * width;
                const float rand = (float)random.nextFloat() * 2.0f - 1.0f;
                v.detune = position * pitch + rand * pitch * 0.35f * human;
                v.timeOffset = random.nextFloat() * timing * 0.001f * (float)currentSampleRate * human;
                v.smoothGain = amount / std::sqrt((float)count);
            }
            const float mono = 0.5f * (inL + inR);
            v.delay.setSample(0, v.writePos, mono);
            v.delay.setSample(1, v.writePos, mono);

            // A very shallow, slow modulated delay creates independent vocal-like pitch motion.
            const double rate = 0.10 + 0.013 * (vi % 9);
            v.phase += rate / currentSampleRate;
            if (v.phase >= 1.0) v.phase -= 1.0;
            const float wobble = std::sin((float)(v.phase * juce::MathConstants<double>::twoPi));
            const float depth = 1.2f + std::abs(v.detune) * 0.20f;
            const float delaySamples = juce::jlimit(2.0f, (float)delaySize - 2.0f,
                baseDelay + v.timeOffset + (v.detune * 0.7f) + wobble * depth);
            const float readPos = (float)v.writePos - delaySamples;
            const int r0 = ((int)std::floor(readPos) + delaySize) % delaySize;
            const int r1 = (r0 + 1) % delaySize;
            const float frac = readPos - std::floor(readPos);
            const float s0 = v.delay.getSample(0, r0);
            const float s1 = v.delay.getSample(0, r1);
            const float sample = s0 + (s1 - s0) * frac;
            const float angle = (v.pan + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
            choirL += sample * std::cos(angle) * v.smoothGain;
            choirR += sample * std::sin(angle) * v.smoothGain;
            v.writePos = (v.writePos + 1) % delaySize;
        }
        const float dryGain = std::cos(mix * juce::MathConstants<float>::halfPi);
        const float wetGain = std::sin(mix * juce::MathConstants<float>::halfPi);
        buffer.setSample(0, i, (inL * dryGain + choirL * wetGain) * outGain);
        if (channels > 1) buffer.setSample(1, i, (inR * dryGain + choirR * wetGain) * outGain);
    }
}

juce::AudioProcessorEditor* ChoirMakerAudioProcessor::createEditor() { return new ChoirMakerAudioProcessorEditor(*this); }
void ChoirMakerAudioProcessor::getStateInformation(juce::MemoryBlock& dest)
{
    auto state = parameters.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, dest);
}
void ChoirMakerAudioProcessor::setStateInformation(const void* data, int size)
{
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, size));
    if (xml && xml->hasTagName(parameters.state.getType())) parameters.replaceState(juce::ValueTree::fromXml(*xml));
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ChoirMakerAudioProcessor(); }
