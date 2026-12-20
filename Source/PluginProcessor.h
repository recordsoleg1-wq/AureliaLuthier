#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <vector>

class AureliaLuthierAudioProcessor : public juce::AudioProcessor
{
public:
    static constexpr int kNumBands = 64;
    static constexpr int kNumModalResonators = 4;

    AureliaLuthierAudioProcessor();
    ~AureliaLuthierAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

   #ifndef JucePlugin_PreferredChannelConfigurations
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
   #endif

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    const juce::String getName() const override;

    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int index, const juce::String& newName) override;

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    void triggerAnalyze();
    void toggleFreeze();

    bool isAnalyzing() const noexcept { return analyzingActive.load(); }
    float getAnalyzeProgress() const noexcept { return analyzeProgress.load(); }
    int getFreezeStage() const noexcept { return freezeStage.load(); } // 0=Off, 1=Source, 2=Full Lock

    juce::File getPresetsFolder() const;
    juce::StringArray getSavedPresetNames() const;
    bool saveUserPreset (const juce::String& presetName);
    bool loadUserPreset (const juce::String& presetName);
    bool deleteUserPreset (const juce::String& presetName);

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    void initERBFrequencies();
    void updateHPFCoefficients (bool isBassLayer);
    void updateToneAndEqCoefficients (float toneControl, float eq80, float eq240, float eq850, float eq2500, float eq6500, bool force);
    void computeTargetWoodCurve (std::array<float, kNumBands>& outCurve);
    void updateERBFilters (bool forceAll);

    double currentSampleRate = 44100.0;
    int currentBlockSize = 512;

    std::array<float, kNumBands> erbCenterFreqs {};
    std::array<float, kNumBands> erbBandwidth {};
    std::array<float, kNumBands> goertzelCoeff {};
    std::array<float, kNumBands> sourceProfileDb {};
    std::array<float, kNumBands> accumulatedEnergy {};
    std::array<float, kNumBands> appliedBandGainDb {};
    std::array<float, kNumBands> targetWoodCurveDb {};
    std::array<bool, kNumBands>  bandActive {}; // Умный байпас полос < 0.15 дБ для экономии CPU

    using IIRFilter = juce::dsp::IIR::Filter<float>;
    using IIRCoeffs = juce::dsp::IIR::Coefficients<float>;
    std::array<std::array<IIRFilter, kNumBands>, 2> erbFilters;

    // Входной HPF (4-й порядок: 80 Гц или 35 Гц для баса)
    std::array<IIRFilter, 2> hpfStage1;
    std::array<IIRFilter, 2> hpfStage2;
    bool lastHpfBassMode = false;

    // Пассивный гитарный TONE (LPF на деке) + 5-полосный выходной EQ
    std::array<IIRFilter, 2> passiveToneFilter;
    std::array<IIRFilter, 2> eqBand80;
    std::array<IIRFilter, 2> eqBand240;
    std::array<IIRFilter, 2> eqBand850;
    std::array<IIRFilter, 2> eqBand2500;
    std::array<IIRFilter, 2> eqBand6500;

    float lastToneVal = -999.0f;
    float lastEq80 = -999.0f, lastEq240 = -999.0f, lastEq850 = -999.0f, lastEq2500 = -999.0f, lastEq6500 = -999.0f;

    // Модальные резонаторы породы дерева (4 резонанса деки) + Акустический резонанс голосника
    std::array<std::array<IIRFilter, kNumModalResonators>, 2> woodModalFilters;
    std::array<IIRFilter, 2> acousticBodyHelmholtz;
    std::array<IIRFilter, 2> acousticBoxScoop;
    int lastWoodConfigHash = -1;

    // Стерео-расширение и микро-дисперсия L/R
    std::array<IIRFilter, 2> stereoAllpass1;
    std::array<IIRFilter, 2> stereoAllpass2;
    std::array<IIRFilter, 2> stereoSideHpf;

    // Состояние анализатора
    std::atomic<bool> analyzingActive { false };
    std::atomic<float> analyzeProgress { 0.0f };
    std::atomic<int> freezeStage { 0 };
    int analyzeSamplesRemaining = 0;
    int analyzeTotalSamples = 0;
    int analyzeFrameCount = 0;
    int analyzeBandCursor = 0;
    bool hasCapturedProfile = false;

    // Студийный гейт (Noise Floor)
    float gateEnvelope = 0.0f;
    float gateGainSmoothed = 1.0f;

    // Двухконтурный шейпер атаки и сустейна
    std::array<float, 2> fastEnv { 0.0f, 0.0f };
    std::array<float, 2> slowEnv { 0.0f, 0.0f };

    // Zero-Latency Октавер / Бас-конвертер (-1 OCT)
    std::array<IIRFilter, 2> octTrackerFilter;
    std::array<IIRFilter, 2> octSmoothFilter;
    std::array<float, 2> octPrevSample { 0.0f, 0.0f };
    std::array<float, 2> octSquareState { 1.0f, 1.0f };
    std::array<float, 2> octEnvFollower { 0.0f, 0.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AureliaLuthierAudioProcessor)
};
