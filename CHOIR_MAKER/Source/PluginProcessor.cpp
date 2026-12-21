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
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    maxDelaySamples = (int) std::ceil (120.0 * 0.001 * currentSampleRate) + 64;

    inputBufferL.assign ((size_t) maxDelaySamples, 0.0f);
    inputBufferR.assign ((size_t) maxDelaySamples, 0.0f);
    inputWritePos = 0;

    wetBufferL.assign ((size_t) juce::jmax (64, samplesPerBlock), 0.0f);
    wetBufferR.assign ((size_t) juce::jmax (64, samplesPerBlock), 0.0f);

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
        {  780.0f, 2.4f,  7500.0f, 1.45f, 1.15f, 1.10f, 0.95f }, // Cathedral
        {  720.0f, 2.8f,  6500.0f, 0.85f, 0.90f, 0.85f, 1.00f }, // Chamber
        { 1050.0f, 2.2f,  9500.0f, 0.50f, 0.70f, 0.95f, 1.05f }, // Pop Stack
        {  640.0f, 2.0f,  3800.0f, 1.05f, 1.00f, 0.75f, 0.95f }, // Vintage Tape
        { 1180.0f, 2.6f,  8500.0f, 0.95f, 1.10f, 0.95f, 0.92f }, // Boys Choir
        {  920.0f, 2.5f,  8000.0f, 1.00f, 1.00f, 1.00f, 0.96f }, // Female Ensemble
        {  580.0f, 2.3f,  5500.0f, 1.15f, 1.05f, 0.95f, 1.02f }, // Male Choir
        { 1650.0f, 3.2f, 10500.0f, 1.10f, 1.25f, 1.15f, 0.82f }, // Whisper
        {  760.0f, 2.2f,  8000.0f, 1.35f, 1.35f, 1.20f, 0.98f }, // Epic Trailer
        {  850.0f, 1.9f,  2900.0f, 0.80f, 1.00f, 0.80f, 0.90f }  // Lo-Fi Choir
    };

    const auto& mp = modeProfiles[(size_t) juce::jlimit (0, 9, mode)];
    const float effTimingMs    = timingMs * mp.timingScale;
    const float effPitchSpread = pitchSpread * mp.spreadScale * (0.35f + 0.65f * choirAmount);
    const float effWidth       = juce::jlimit (0.0f, 1.0f, stereoWidth * mp.widthScale);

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

        float modDepthSec = ratioDelta / (juce::MathConstants<float>::twoPi * juce::jmax (0.05f, lfoRate));
        modDepthSec += humanize * 0.0012f * (0.5f + 0.5f * h4);
        modDepthSec = juce::jlimit (-0.012f, 0.012f, modDepthSec);

        const float baseDelaySec = (effTimingMs * 0.001f) * (0.15f + 0.85f * h1)
                                 + humanize * effTimingMs * 0.0004f * s2;

        const float targetBaseDelay = juce::jlimit (0.002f, 0.095f, baseDelaySec) * (float) currentSampleRate;
        const float targetModDepth  = modDepthSec * (float) currentSampleRate;

        const float formantJitter = 1.0f + s2 * (0.04f + 0.14f * humanize);
        const float targetFormant  = juce::jlimit (120.0f, 4000.0f, mp.formantBaseHz * formantJitter);
        const float targetFormantQ = juce::jlimit (0.7f, 6.0f, mp.formantQ * (1.0f + 0.15f * s3 * humanize));
        const float targetFormantMix = juce::jlimit (0.0f, 0.55f,
                                                     0.10f + 0.35f * choirAmount * (0.6f + 0.4f * h3));
        const float targetDamping  = juce::jlimit (800.0f, 18000.0f,
                                                   mp.dampingHz * (1.0f - 0.15f * humanize * h4));

        const float panPos = s4 * effWidth;
        const float panAngle = (panPos + 1.0f) * 0.25f * juce::MathConstants<float>::pi;
        const float targetPanL = std::cos (panAngle);
        const float targetPanR = std::sin (panAngle);

        const float targetGain = (1.0f / std::sqrt ((float) juce::jmax (1, numVoices) * 0.85f + 1.0f))
                               * mp.gainScale;

        const float alpha = 0.25f;
        voice.lfoRate      = lfoRate;
        voice.baseDelay   += alpha * (targetBaseDelay - voice.baseDelay);
        voice.modDepth    += alpha * (targetModDepth  - voice.modDepth);
        voice.formantFreq += alpha * (targetFormant   - voice.formantFreq);
        voice.formantQ     = targetFormantQ;
        voice.formantMix  += alpha * (targetFormantMix - voice.formantMix);
        voice.dampingFreq  = targetDamping;
        voice.panL        += alpha * (targetPanL - voice.panL);
        voice.panR        += alpha * (targetPanR - voice.panR);
        voice.gain        += alpha * (targetGain - voice.gain);
    }
}

void ChoirMakerAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples  = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();

    if (numSamples <= 0 || numChannels <= 0)
        return;

    if ((int) wetBufferL.size() < numSamples)
    {
        wetBufferL.resize ((size_t) numSamples, 0.0f);
        wetBufferR.resize ((size_t) numSamples, 0.0f);
    }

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

    int pos = inputWritePos;
    for (int n = 0; n < numSamples; ++n)
    {
        inputBufferL[(size_t) pos] = inL[n];
        inputBufferR[(size_t) pos] = inR[n];
        if (++pos >= maxDelaySamples)
            pos = 0;
    }

    const int