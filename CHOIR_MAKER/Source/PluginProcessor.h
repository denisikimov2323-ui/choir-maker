#pragma once
#include <JuceHeader.h>
#include <array>
#include <atomic>

class ChoirMakerAudioProcessor : public juce::AudioProcessor
{
public:
    static constexpr int numBands = 16;

    ChoirMakerAudioProcessor();
    ~ChoirMakerAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                       { return true; }
    const juce::String getName() const override           { return "TALKBOX PIPE"; }
    bool acceptsMidi() const override                     { return true; }
    bool producesMidi() const override                    { return false; }
    bool isMidiEffect() const override                    { return false; }
    double getTailLengthSeconds() const override          { return 3.0; }

    int getNumPrograms() override                         { return 1; }
    int getCurrentProgram() override                      { return 0; }
    void setCurrentProgram (int) override                 {}
    const juce::String getProgramName (int) override      { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // Вызывается интерфейсом при выборе пресета.
    void applyFactoryPreset (int index);

    static juce::StringArray presetNames();
    static juce::StringArray modeNames();
    static juce::StringArray carrierNames();

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    struct Biquad
    {
        float b0 = 0, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;

        float process (float x) noexcept
        {
            const float y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
        void clear() noexcept { z1 = z2 = 0; }
        void set (double nb0, double nb1, double nb2, double a0, double na1, double na2) noexcept
        {
            b0 = (float) (nb0 / a0); b1 = (float) (nb1 / a0); b2 = (float) (nb2 / a0);
            a1 = (float) (na1 / a0); a2 = (float) (na2 / a0);
        }
        void bandPass (double sr, double f, double q) noexcept
        {
            const double w = juce::MathConstants<double>::twoPi * juce::jlimit (20.0, sr * 0.45, f) / sr;
            const double al = std::sin (w) / (2.0 * q);
            set (al, 0.0, -al, 1.0 + al, -2.0 * std::cos (w), 1.0 - al);
        }
        void highPass (double sr, double f) noexcept
        {
            const double w = juce::MathConstants<double>::twoPi * juce::jlimit (10.0, sr * 0.45, f) / sr;
            const double al = std::sin (w) / 1.414, c = std::cos (w);
            set ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
        }
        void lowPass (double sr, double f) noexcept
        {
            const double w = juce::MathConstants<double>::twoPi * juce::jlimit (10.0, sr * 0.45, f) / sr;
            const double al = std::sin (w) / 1.414, c = std::cos (w);
            set ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
        }
        void peak (double sr, double f, double q, double db) noexcept
        {
            const double A = std::pow (10.0, db / 40.0);
            const double w = juce::MathConstants<double>::twoPi * juce::jlimit (20.0, sr * 0.45, f) / sr;
            const double al = std::sin (w) / (2.0 * q), c = std::cos (w);
            set (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
        }
    };

    // каскад из двух полосовых фильтров даёт более разборчивую "речь"
    struct Band
    {
        Biquad first, second;
        float process (float x) noexcept       { return second.process (first.process (x)); }
        void clear() noexcept                  { first.clear(); second.clear(); }
        void set (double sr, double f) noexcept { first.bandPass (sr, f, 4.2); second.bandPass (sr, f, 4.2); }
    };

    float param (const char* id) const noexcept { return apvts.getRawParameterValue (id)->load(); }
    void handleMidi (const juce::MidiMessage&) noexcept;
    void updateFilters (float formantSemis, float mouth, float lowCut, float highCut) noexcept;
    float oscillator (double& phase, double increment, float drive) noexcept;

    std::array<Band, numBands> modBands, carrierBandsL, carrierBandsR;
    std::array<float, numBands> envelopes {};
    std::array<Biquad, 3> mouthL, mouthR;
    Biquad sibilanceHp, toneHpL, toneHpR, toneLpL, toneLpR;
    juce::Reverb reverb;
    juce::Random random;

    double sampleRate = 44100.0;
    double phaseL = 0.0, phaseR = 0.0, lfoPhase = 0.0;
    float attackCoef = 0, releaseCoef = 0, sibEnv = 0, voiceEnv = 0;
    float smoothedNoteHz = 130.81f, holdL = 0, holdR = 0;
    int holdCounter = 0;
    std::array<int, 16> heldNotes {};
    int numHeld = 0, currentNote = 48;

    juce::SmoothedValue<float> mixSmoothed, gainSmoothed;
    std::atomic<int> lastPreset { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChoirMakerAudioProcessor)
};
