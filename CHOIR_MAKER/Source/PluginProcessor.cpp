#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

ChoirMakerAudioProcessor::ChoirMakerAudioProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "CHOIR_MAKER_PARAMS", createParameterLayout())
{
}

ChoirMakerAudioProcessor::~ChoirMakerAudioProcessor() = default;

juce::AudioProcessorValueTreeState::ParameterLayout ChoirMakerAudioProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<juce::AudioParameterInt> (
        juce::ParameterID {"voices", 1}, "Voices", 1, 100, 12));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID {"choirAmount", 1}, "Choir Amount",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.65f));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID {"pitchSpread", 1}, "Pitch Spread",
        juce::NormalisableRange<float> (0.0f, 50.0f, 0.1f), 8.0f));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID {"timing", 1}, "Timing",
        juce::NormalisableRange<float> (0.0f, 50.0f, 0.1f), 12.0f));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID {"stereoWidth", 1}, "Stereo Width",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.8f));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID {"humanize", 1}, "Humanize",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.5f));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID {"dryWet", 1}, "Dry/Wet",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.75f));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID {"output", 1}, "Output",
        juce::NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f));

    juce::StringArray modes {
        "Cathedral", "Chamber", "Pop Stack", "Vintage Tape", "Boys Choir",
        "Female Ensemble", "Male Choir", "Whisper", "Epic Trailer", "Lo-Fi Choir"
    };
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID {"mode", 1}, "Mode", modes, 0));

    juce::StringArray presets {
        "Init Default", "Cathedral", "Chamber", "Pop Choir", "Vintage Tape",
        "Boys Choir", "Female Ensemble", "Male Choir", "Whisper", "Epic Trailer"
    };
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID {"preset", 1}, "Preset", presets, 0));

    return layout;
}

bool ChoirMakerAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& mainIn = layouts.getMainInputChannelSet();
    const auto& mainOut = layouts.getMainOutputChannelSet();

    if (mainIn != mainOut)
        return false;

    return mainOut == juce::AudioChannelSet::mono()
        || mainOut == juce::AudioChannelSet::stereo();
}

void ChoirMakerAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    juce::ignoreUnused (samplesPerBlock);

    currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    maxDelaySamples = (int) std::ceil (120.0 * 0.001 * currentSampleRate) + 64;

    inputBufferL.assign ((size_t) maxDelaySamples, 0.0f);
    inputBufferR.assign ((size_t) maxDelaySamples, 0.0f);
    inputWritePos = 0;

    for (int i = 0; i < kMaxVoices; ++i)
    {
        auto& v = voices[(size_t) i];
        const float fi = (float) i;
        v.lfoPhaseL = hash01 (fi * 1.6180339f + 0.13f) * juce::MathConstants<float>::twoPi;
        v.lfoPhaseR = hash01 (fi * 2.7182818f + 0.57f) * juce::MathConstants<float>::twoPi;
        v.resetStates();
    }
}

void ChoirMakerAudioProcessor::releaseResources()
{
    for (auto& v : voices)
        v.resetStates();
}

float ChoirMakerAudioProcessor::hash01 (float x)
{
    const float s = std::sin (x * 12.9898f) * 43758.5453f;
    return s - std::floor (s);
}

float ChoirMakerAudioProcessor::readInterpolated (const std::vector<float>& buf,
                                                  int writePos, float delay, int size)
{
    if (size <= 1)
        return 0.0f;

    float readPos = (float) writePos - delay;
    while (readPos < 0.0f)
        readPos += (float) size;
    while (readPos >= (float) size)
        readPos -= (float) size;

    int i0 = (int) std::floor (readPos);
    const float frac = readPos - (float) i0;
    int i1 = i0 + 1;
    if (i1 >= size)
        i1 -= size;
    if (i0 < 0)
        i0 += size;

    return buf[(size_t) i0] * (1.0f - frac) + buf[(size_t) i1] * frac;
}

float ChoirMakerAudioProcessor::processFormant (Voice& v, float x, bool isLeft)
{
    float bp;
    if (isLeft)
    {
        bp = v.b0 * x + v.b1 * v.x1L + v.b2 * v.x2L - v.a1 * v.y1L - v.a2 * v.y2L;
        v.x2L = v.x1L;
        v.x1L = x;
        v.y2L = v.y1L;
        v.y1L = bp;
    }
    else
    {
        bp = v.b0 * x + v.b1 * v.x1R + v.b2 * v.x2R - v.a1 * v.y1R - v.a2 * v.y2R;
        v.x2R = v.x1R;
        v.x1R = x;
        v.y2R = v.y1R;
        v.y1R = bp;
    }

    const float y = x * (1.0f - v.formantMix) + bp * v.formantMix;

    float lpState = isLeft ? v.lpStateL : v.lpStateR;
    lpState += v.lpCoeff * (y - lpState);
    if (isLeft)
        v.lpStateL = lpState;
    else
        v.lpStateR = lpState;

    return lpState;
}

void ChoirMakerAudioProcessor::updateVoiceParameters (int numVoices, float choirAmount,
                                                       float pitchSpread, float timingMs,
                                                       float stereoWidth, float humanize,
                                                       int mode)
{
    struct ModeProfile
    {
        float formantBaseHz;
        float formantQ;
        float dampingHz;
        float timingScale;
        float spreadScale;
        float widthScale;
        float gainScale;
    };

    static const ModeProfile modeProfiles[10] = {
        {  780.0f, 2.4f,  7500.0f, 1.45f, 1.15f, 1.10f, 0.95f },
        {  720.0f, 2.8f,  6500.0f, 0.85f, 0.90f, 0.85f, 1.00f },
        { 1050.0f, 2.2f,  9500.0f, 0.50f, 0.70f, 0.95f, 1.05f },
        {  640.0f, 2.0f,  3800.0f, 1.05f, 1.00f, 0.75f, 0.95f },
        { 1180.0f, 2.6f,  8500.0f, 0.95f, 1.10f, 0.95f, 0.92f },
        {  920.0f, 2.5f,  8000.0f, 1.00f, 1.00f, 1.00f, 0.96f },
        {  580.0f, 2.3f,  5500.0f, 1.15f, 1.05f, 0.95f, 1.02f },
        { 1650.0f, 3.2f, 10500.0f, 1.10f, 1.25f, 1.15f, 0.82f },
        {  760.0f, 2.2f,  8000.0f, 1.35f, 1.35f, 1.20f, 0.98f },
        {  850.0f, 1.9f,  2900.0f, 0.80f, 1.00f, 0.80f, 0.90f }
    };

    const auto& mp = modeProfiles[(size_t) juce::jlimit (0, 9, mode)];
    const float effTimingMs    = timingMs * mp.timingScale;
    const float effPitchSpread = pitchSpread * mp.spreadScale * (0.35f + 0.65f * choirAmount);
    const float effWidth       = juce::jlimit (0.0f, 1.0f, stereoWidth * mp.widthScale);

    const float twoPi = juce::MathConstants<float>::twoPi;
    const float fs = (float) currentSampleRate;

    for (int i = 0; i < numVoices; ++i)
    {
        auto& voice = voices[(size_t) i];
        const float fi = (float) i;
        const float h1 = hash01 (fi * 1.6180339f + 0.13f);
        const float h2 = hash01 (fi * 2.7182818f + 0.57f);
        const float h3 = hash01 (fi * 3.1415926f + 0.91f);
        const float h4 = hash01 (fi * 4.6692016f + 0.23f);

        const float s1 = h1 * 2.0f - 1.0f;
        const float s2 = h2 * 2.0f - 1.0f;
        const float s3 = h3 * 2.0f - 1.0f;
        const float s4 = h4 * 2.0f - 1.0f;

        const float pitchCents = s1 * effPitchSpread * (0.4f + 0.6f * humanize);
        const float ratioDelta = std::pow (2.0f, pitchCents / 1200.0f) - 1.0f;

        float lfoRate = 0.18f + 0.45f * h2 + 0.25f * humanize * h3;
        if (mode == 3) lfoRate *= 1.25f;
        if (mode == 7) lfoRate *= 0.85f;
        lfoRate = juce::jlimit (0.05f, 2.0f, lfoRate);

        float modDepthSec = ratioDelta / (twoPi * juce::jmax (0.05f, lfoRate));
        modDepthSec += humanize * 0.0012f * (0.5f + 0.5f * h4);
        modDepthSec = juce::jlimit (-0.012f, 0.012f, modDepthSec);

        const float baseDelaySec = (effTimingMs * 0.001f) * (0.15f + 0.85f * h1)
                                 + humanize * effTimingMs * 0.0004f * s2;

        voice.lfoRate = lfoRate;
        voice.baseDelay = juce::jlimit (0.002f, 0.095f, baseDelaySec) * fs;
        voice.modDepth = modDepthSec * fs;

        const float formantJitter = 1.0f + s2 * (0.04f + 0.14f * humanize);
        const float targetFormant = juce::jlimit (80.0f, 0.45f * fs,
                                                  mp.formantBaseHz * formantJitter);
        const float targetFormantQ = juce::jlimit (0.5f, 8.0f,
                                                   mp.formantQ * (1.0f + 0.15f * s3 * humanize));
        const float targetFormantMix = juce::jlimit (0.0f, 0.55f,
                                                     0.10f + 0.35f * choirAmount * (0.6f + 0.4f * h3));
        const float targetDamping = juce::jlimit (500.0f, 0.45f * fs,
                                                  mp.dampingHz * (1.0f - 0.15f * humanize * h4));

        voice.formantFreq = targetFormant;
        voice.formantQ = targetFormantQ;
        voice.formantMix = targetFormantMix;
        voice.dampingFreq = targetDamping;

        float w0 = twoPi * voice.formantFreq / fs;
        w0 = juce::jlimit (0.001f, juce::MathConstants<float>::pi * 0.95f, w0);
        const float cosw = std::cos (w0);
        const float sinw = std::sin (w0);
        const float alpha = sinw / (2.0f * voice.formantQ);
        const float a0 = 1.0f + alpha;
        voice.b0 = alpha / a0;
        voice.b1 = 0.0f;
        voice.b2 = -alpha / a0;
        voice.a1 = -2.0f * cosw / a0;
        voice.a2 = (1.0f - alpha) / a0;

        voice.lpCoeff = 1.0f - std::exp (-twoPi * voice.dampingFreq / fs);
        voice.lpCoeff = juce::jlimit (0.0f, 1.0f, voice.lpCoeff);

        const float panPos = s4 * effWidth;
        const float panAngle = (panPos + 1.0f) * 0.25f * juce::MathConstants<float>::pi;
        voice.panL = std::cos (panAngle);
        voice.panR = std::sin (panAngle);

        voice.gain = (1.0f / std::sqrt ((float) juce::jmax (1, numVoices) * 0.85f + 1.0f))
                   * mp.gainScale;
    }
}

void ChoirMakerAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();

    if (numSamples <= 0 || numChannels <= 0)
        return;

    const int numVoices = juce::jlimit (1, kMaxVoices,
        (int) std::lround (apvts.getRawParameterValue ("voices")->load()));
    const float choirAmount = juce::jlimit (0.0f, 1.0f, apvts.getRawParameterValue ("choirAmount")->load());
    const float pitchSpread = juce::jlimit (0.0f, 50.0f, apvts.getRawParameterValue ("pitchSpread")->load());
    const float timingMs    = juce::jlimit (0.0f, 50.0f, apvts.getRawParameterValue ("timing")->load());
    const float stereoWidth = juce::jlimit (0.0f, 1.0f, apvts.getRawParameterValue ("stereoWidth")->load());
    const float humanize    = juce::jlimit (0.0f, 1.0f, apvts.getRawParameterValue ("humanize")->load());
    const float dryWet      = juce::jlimit (0.0f, 1.0f, apvts.getRawParameterValue ("dryWet")->load());
    const float outputDb    = juce::jlimit (-24.0f, 12.0f, apvts.getRawParameterValue ("output")->load());
    const int mode          = juce::jlimit (0, 9,
        (int) std::lround (apvts.getRawParameterValue ("mode")->load()));

    updateVoiceParameters (numVoices, choirAmount, pitchSpread, timingMs, stereoWidth, humanize, mode);

    const float* inL = buffer.getReadPointer (0);
    const float* inR = numChannels > 1 ? buffer.getReadPointer (1) : inL;
    float* outL = buffer.getWritePointer (0);
    float* outR = numChannels > 1 ? buffer.getWritePointer (1) : nullptr;

    const float outGain = juce::Decibels::decibelsToGain (outputDb);
    const float twoPi = juce::MathConstants<float>::twoPi;
    const float invSampleRate = 1.0f / (float) currentSampleRate;
    const int bufSize = maxDelaySamples;

    int writePos = inputWritePos;

    for (int n = 0; n < numSamples; ++n)
    {
        const float dryL = inL[n];
        const float dryR = inR[n];

        inputBufferL[(size_t) writePos] = dryL;
        inputBufferR[(size_t) writePos] = dryR;

        float wetL = 0.0f;
        float wetR = 0.0f;

        for (int v = 0; v < numVoices; ++v)
        {
            auto& voice = voices[(size_t) v];

            voice.lfoPhaseL += twoPi * voice.lfoRate * invSampleRate;
            voice.lfoPhaseR += twoPi * voice.lfoRate * invSampleRate;
            if (voice.lfoPhaseL > twoPi) voice.lfoPhaseL -= twoPi;
            if (voice.lfoPhaseR > twoPi) voice.lfoPhaseR -= twoPi;

            float delayL = voice.baseDelay + voice.modDepth * std::sin (voice.lfoPhaseL);
            float delayR = voice.baseDelay + voice.modDepth * std::sin (voice.lfoPhaseR);
            delayL = juce::jlimit (1.0f, (float) (bufSize - 2), delayL);
            delayR = juce::jlimit (1.0f, (float) (bufSize - 2), delayR);

            float sampleL = readInterpolated (inputBufferL, writePos, delayL, bufSize);
            float sampleR = readInterpolated (inputBufferR, writePos, delayR, bufSize);

            sampleL = processFormant (voice, sampleL, true);
            sampleR = processFormant (voice, sampleR, false);

            wetL += sampleL * voice.gain * voice.panL;
            wetR += sampleR * voice.gain * voice.panR;
        }

        if (++writePos >= bufSize)
            writePos = 0;

        float outSampleL = dryL * (1.0f - dryWet) + wetL * dryWet;
        float outSampleR = dryR * (1.0f - dryWet) + wetR * dryWet;

        outSampleL *= outGain;
        outSampleR *= outGain;

        if (numChannels == 1)
        {
            outL[n] = 0.5f * (outSampleL + outSampleR);
        }
        else
        {
            outL[n] = outSampleL;
            outR[n] = outSampleR;
        }
    }

    inputWritePos = writePos;
}

void ChoirMakerAudioProcessor::setParamValue (const juce::String& id, float value)
{
    if (auto* p = apvts.getParameter (id))
        p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void ChoirMakerAudioProcessor::applyFactoryPreset (int presetIndex)
{
    struct Preset
    {
        int voices;
        float choir, pitch, timing, width, humanize, dryWet, output;
        int mode;
    };

    static const Preset presets[10] = {
        { 12, 0.65f,  8.0f, 12.0f, 0.80f, 0.50f, 0.75f,  0.0f, 0 },
        { 32, 0.85f, 14.0f, 22.0f, 0.95f, 0.65f, 0.80f, -1.0f, 0 },
        { 16, 0.55f,  6.0f,  8.0f, 0.70f, 0.35f, 0.70f,  0.0f, 1 },
        { 20, 0.70f,  5.0f,  6.0f, 0.85f, 0.45f, 0.78f,  0.0f, 2 },
        { 24, 0.75f, 10.0f, 14.0f, 0.65f, 0.70f, 0.82f, -2.0f, 3 },
        { 28, 0.80f, 12.0f, 16.0f, 0.85f, 0.60f, 0.78f, -1.0f, 4 },
        { 24, 0.78f,  9.0f, 13.0f, 0.90f, 0.55f, 0.76f,  0.0f, 5 },
        { 20, 0.75f,  7.0f, 15.0f, 0.80f, 0.50f, 0.75f,  0.0f, 6 },
        { 40, 0.90f, 18.0f, 20.0f, 1.00f, 0.80f, 0.85f, -3.0f, 7 },
        { 48, 0.95f, 20.0f, 28.0f, 1.00f, 0.75f, 0.88f, -2.0f, 8 }
    };

    const int idx = juce::jlimit (0, 9, presetIndex);
    const auto& p = presets[idx];

    setParamValue ("voices", (float) p.voices);
    setParamValue ("choirAmount", p.choir);
    setParamValue ("pitchSpread", p.pitch);
    setParamValue ("timing", p.timing);
    setParamValue ("stereoWidth", p.width);
    setParamValue ("humanize", p.humanize);
    setParamValue ("dryWet", p.dryWet);
    setParamValue ("output", p.output);
    setParamValue ("mode", (float) p.mode);
}

void ChoirMakerAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void ChoirMakerAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml && xml->hasTagName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* ChoirMakerAudioProcessor::createEditor()
{
    return new ChoirMakerAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ChoirMakerAudioProcessor();
}