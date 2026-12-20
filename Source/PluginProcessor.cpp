#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

AureliaLuthierAudioProcessor::AureliaLuthierAudioProcessor()
    : AudioProcessor (BusesProperties()
                      .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                      .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createParameterLayout())
{
    initERBFrequencies();
    sourceProfileDb.fill (-60.0f);
    accumulatedEnergy.fill (0.0f);
    appliedBandGainDb.fill (0.0f);
    targetWoodCurveDb.fill (0.0f);
}

AureliaLuthierAudioProcessor::~AureliaLuthierAudioProcessor() = default;

juce::AudioProcessorValueTreeState::ParameterLayout AureliaLuthierAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    // Независимые слои (все три можно включить одновременно)
    params.push_back (std::make_unique<juce::AudioParameterBool> ("layer_acoustic", "Acoustic Layer", true));
    params.push_back (std::make_unique<juce::AudioParameterBool> ("layer_electric", "Electric Layer", true));
    params.push_back (std::make_unique<juce::AudioParameterBool> ("layer_bass",     "Bass Layer",     false));
    params.push_back (std::make_unique<juce::AudioParameterBool> ("hpf_on",         "80/35 Hz HPF",   true));

    // Блок 1: Гриф и накладка
    params.push_back (std::make_unique<juce::AudioParameterInt> ("neck_joint", "Neck Joint", 0, 3, 1)); // 0=Bolt-On, 1=Set-Neck, 2=Neck-Thru, 3=Dovetail
    params.push_back (std::make_unique<juce::AudioParameterInt> ("neck_wood",  "Neck Wood",  0, 1, 0)); // 0=Maple, 1=Mahogany
    params.push_back (std::make_unique<juce::AudioParameterInt> ("fretboard",  "Fretboard",  0, 1, 0)); // 0=Rosewood, 1=Ebony

    // Блок 2: Корпус и дека
    params.push_back (std::make_unique<juce::AudioParameterInt> ("body_shape", "Body Shape", 0, 3, 0)); // 0=Strat, 1=Les Paul, 2=Dreadnought, 3=Archtop
    params.push_back (std::make_unique<juce::AudioParameterInt> ("body_size",  "Body Size",  0, 2, 1)); // 0=Compact, 1=Standard, 2=Jumbo
    params.push_back (std::make_unique<juce::AudioParameterInt> ("body_wood",  "Body Wood",  0, 3, 0)); // 0=Mahogany, 1=Maple, 2=Rosewood, 3=Spruce

    // Блок 3: Бридж и струны
    params.push_back (std::make_unique<juce::AudioParameterInt> ("bridge_type", "Bridge Type", 0, 3, 1)); // 0=Jazz Trapeze, 1=String-Thru, 2=Tremolo Steel, 3=Acoustic Pin
    params.push_back (std::make_unique<juce::AudioParameterInt> ("string_type", "String Type", 0, 4, 0)); // 0=Nickel, 1=Steel, 2=Flatwound, 3=Bronze, 4=Nylon

    // Блок 4: 3 слота датчиков и 5-позиционник
    params.push_back (std::make_unique<juce::AudioParameterInt> ("pickup_neck",   "Neck Pickup",   0, 4, 0)); // 0=PAF, 1=P-90, 2=Single, 3=Piezo/Mic, 4=Off
    params.push_back (std::make_unique<juce::AudioParameterInt> ("pickup_mid",    "Middle Pickup", 0, 4, 1));
    params.push_back (std::make_unique<juce::AudioParameterInt> ("pickup_bridge", "Bridge Pickup", 0, 4, 2));
    params.push_back (std::make_unique<juce::AudioParameterInt> ("pickup_switch", "5-Way Switch",  1, 5, 1)); // 1..5

    // Ручки на деке (VOL и пассивный TONE)
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("vol_db",   "Volume (Out)", juce::NormalisableRange<float> (-18.0f, 18.0f, 0.1f), 0.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("tone_pct", "Passive Tone", juce::NormalisableRange<float> (0.0f, 100.0f, 0.5f), 100.0f));

    // Физика струны и динамика (7 ручек)
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("input_db",    "Input Gain",    juce::NormalisableRange<float> (-18.0f, 18.0f, 0.1f), 0.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("gate_pct",    "Noise Gate",    juce::NormalisableRange<float> (0.0f, 100.0f, 0.5f), 15.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("gauge_val",   "String Gauge",  juce::NormalisableRange<float> (9.0f, 15.0f, 0.1f), 10.5f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("attack_pct",  "Attack",        juce::NormalisableRange<float> (0.0f, 100.0f, 0.5f), 50.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("sustain_pct", "Sustain",       juce::NormalisableRange<float> (0.0f, 100.0f, 0.5f), 35.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("wood_pct",    "Wood Overtones",juce::NormalisableRange<float> (0.0f, 100.0f, 0.5f), 50.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("octaver_pct", "Octaver",       juce::NormalisableRange<float> (0.0f, 100.0f, 0.5f), 0.0f));

    // 5-полосный выходной эквалайзер
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("eq_80",   "EQ 80 Hz",   juce::NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("eq_240",  "EQ 240 Hz",  juce::NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("eq_850",  "EQ 850 Hz",  juce::NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("eq_2500", "EQ 2.5 kHz", juce::NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("eq_6500", "EQ 6.5 kHz", juce::NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f));

    return { params.begin(), params.end() };
}

void AureliaLuthierAudioProcessor::initERBFrequencies()
{
    const float fMin = 42.0f;
    const float fMax = 15500.0f;
    const float erbMin = 21.4f * std::log10 (0.00437f * fMin + 1.0f);
    const float erbMax = 21.4f * std::log10 (0.00437f * fMax + 1.0f);

    for (int i = 0; i < kNumBands; ++i)
    {
        const float t = static_cast<float> (i) / static_cast<float> (kNumBands - 1);
        const float erb = erbMin + t * (erbMax - erbMin);
        const float fc = (std::pow (10.0f, erb / 21.4f) - 1.0f) / 0.00437f;
        erbCenterFreqs[i] = fc;
        erbBandwidth[i] = 24.7f * (4.37f * fc / 1000.0f + 1.0f);
    }
}

void AureliaLuthierAudioProcessor::triggerAnalyze()
{
    if (freezeStage.load() == 2)
        return;

    accumulatedEnergy.fill (0.0f);
    analyzeFrameCount = 0;
    analyzeBandCursor = 0;
    analyzeTotalSamples = static_cast<int> (currentSampleRate * 4.5);
    analyzeSamplesRemaining = analyzeTotalSamples;
    analyzeProgress.store (0.0f);
    analyzingActive.store (true);
}

void AureliaLuthierAudioProcessor::toggleFreeze()
{
    int current = freezeStage.load();
    freezeStage.store ((current + 1) % 3);
}

juce::File AureliaLuthierAudioProcessor::getPresetsFolder() const
{
    auto dir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                   .getChildFile ("OlgertPlugin")
                   .getChildFile ("AureliaLuthier")
                   .getChildFile ("Presets");
    if (! dir.exists())
        dir.createDirectory();
    return dir;
}

juce::StringArray AureliaLuthierAudioProcessor::getSavedPresetNames() const
{
    juce::StringArray names;
    auto folder = getPresetsFolder();
    for (const auto& f : folder.findChildFiles (juce::File::findFiles, false, "*.xml"))
        names.add (f.getFileNameWithoutExtension());
    names.sort (true);
    return names;
}

bool AureliaLuthierAudioProcessor::saveUserPreset (const juce::String& presetName)
{
    auto cleanName = juce::File::createLegalFileName (presetName.trim());
    if (cleanName.isEmpty())
        return false;

    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    if (xml == nullptr)
        return false;

    return xml->writeTo (getPresetsFolder().getChildFile (cleanName + ".xml"));
}

bool AureliaLuthierAudioProcessor::loadUserPreset (const juce::String& presetName)
{
    auto file = getPresetsFolder().getChildFile (presetName + ".xml");
    if (! file.existsAsFile())
        return false;

    std::unique_ptr<juce::XmlElement> xml (juce::XmlDocument::parse (file));
    if (xml != nullptr && xml->hasTagName (apvts.state.getType()))
    {
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
        updateERBFilters (true);
        return true;
    }
    return false;
}

bool AureliaLuthierAudioProcessor::deleteUserPreset (const juce::String& presetName)
{
    auto file = getPresetsFolder().getChildFile (presetName + ".xml");
    return file.existsAsFile() && file.deleteFile();
}
void AureliaLuthierAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate > 8000.0 ? sampleRate : 44100.0;
    currentBlockSize = samplesPerBlock > 0 ? samplesPerBlock : 512;

    juce::dsp::ProcessSpec spec { currentSampleRate, static_cast<juce::uint32> (currentBlockSize), 1 };

    for (int ch = 0; ch < 2; ++ch)
    {
        hpfStage1[ch].prepare (spec);
        hpfStage2[ch].prepare (spec);
        passiveToneFilter[ch].prepare (spec);
        eqBand80[ch].prepare (spec);
        eqBand240[ch].prepare (spec);
        eqBand850[ch].prepare (spec);
        eqBand2500[ch].prepare (spec);
        eqBand6500[ch].prepare (spec);
        octTrackerFilter[ch].prepare (spec);
        octSmoothFilter[ch].prepare (spec);

        octTrackerFilter[ch].coefficients = IIRCoeffs::makeBandPass (currentSampleRate, 130.0f, 1.4f);
        octSmoothFilter[ch].coefficients  = IIRCoeffs::makeLowPass  (currentSampleRate, 240.0f, 0.8f);

        for (int m = 0; m < kNumModalResonators; ++m)
            woodModalFilters[ch][m].prepare (spec);

        for (int b = 0; b < kNumBands; ++b)
        {
            erbFilters[ch][b].prepare (spec);
            const float fc = juce::jlimit (30.0f, static_cast<float> (currentSampleRate * 0.45), erbCenterFreqs[b]);
            erbFilters[ch][b].coefficients = IIRCoeffs::makePeakFilter (currentSampleRate, fc, 9.5f, 1.0f);
        }
    }

    for (int b = 0; b < kNumBands; ++b)
    {
        const float w = 2.0f * juce::MathConstants<float>::pi * erbCenterFreqs[b] / static_cast<float> (currentSampleRate);
        goertzelCoeff[b] = 2.0f * std::cos (w);
    }

    appliedBandGainDb.fill (0.0f);
    lastToneVal = -999.0f;
    lastEq80 = -999.0f;
    lastWoodConfigHash = -1;
    updateHPFCoefficients (apvts.getRawParameterValue ("layer_bass")->load() > 0.5f);
    updateERBFilters (true);
}

void AureliaLuthierAudioProcessor::releaseResources() {}

#ifndef JucePlugin_PreferredChannelConfigurations
bool AureliaLuthierAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::mono()
        || layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}
#endif

void AureliaLuthierAudioProcessor::updateHPFCoefficients (bool isBassLayer)
{
    lastHpfBassMode = isBassLayer;
    const float cutoff = isBassLayer ? 35.0f : 80.0f;
    auto c1 = IIRCoeffs::makeHighPass (currentSampleRate, cutoff, 0.5411961f);
    auto c2 = IIRCoeffs::makeHighPass (currentSampleRate, cutoff, 1.3065630f);
    for (int ch = 0; ch < 2; ++ch)
    {
        hpfStage1[ch].coefficients = c1;
        hpfStage2[ch].coefficients = c2;
    }
}

void AureliaLuthierAudioProcessor::updateToneAndEqCoefficients (float toneControl, float eq80, float eq240, float eq850, float eq2500, float eq6500, bool force)
{
    if (force || std::abs (toneControl - lastToneVal) > 0.25f)
    {
        lastToneVal = toneControl;
        const float norm = juce::jlimit (0.0f, 1.0f, toneControl / 100.0f);
        const float cutoff = 750.0f * std::pow (18000.0f / 750.0f, norm);
        auto cTone = IIRCoeffs::makeLowPass (currentSampleRate, juce::jmin (cutoff, static_cast<float> (currentSampleRate * 0.45)), 0.85f);
        for (int ch = 0; ch < 2; ++ch)
            passiveToneFilter[ch].coefficients = cTone;
    }

    if (force || std::abs (eq80 - lastEq80) > 0.05f || std::abs (eq240 - lastEq240) > 0.05f
              || std::abs (eq850 - lastEq850) > 0.05f || std::abs (eq2500 - lastEq2500) > 0.05f
              || std::abs (eq6500 - lastEq6500) > 0.05f)
    {
        lastEq80 = eq80; lastEq240 = eq240; lastEq850 = eq850; lastEq2500 = eq2500; lastEq6500 = eq6500;
        auto c80   = IIRCoeffs::makeLowShelf  (currentSampleRate, 80.0f,   0.75f, juce::Decibels::decibelsToGain (eq80));
        auto c240  = IIRCoeffs::makePeakFilter(currentSampleRate, 240.0f,  1.20f, juce::Decibels::decibelsToGain (eq240));
        auto c850  = IIRCoeffs::makePeakFilter(currentSampleRate, 850.0f,  1.30f, juce::Decibels::decibelsToGain (eq850));
        auto c2500 = IIRCoeffs::makePeakFilter(currentSampleRate, 2500.0f, 1.30f, juce::Decibels::decibelsToGain (eq2500));
        auto c6500 = IIRCoeffs::makeHighShelf (currentSampleRate, 6500.0f, 0.75f, juce::Decibels::decibelsToGain (eq6500));

        for (int ch = 0; ch < 2; ++ch)
        {
            eqBand80[ch].coefficients   = c80;
            eqBand240[ch].coefficients  = c240;
            eqBand850[ch].coefficients  = c850;
            eqBand2500[ch].coefficients = c2500;
            eqBand6500[ch].coefficients = c6500;
        }
    }
}

void AureliaLuthierAudioProcessor::computeTargetWoodCurve (std::array<float, kNumBands>& outCurve)
{
    const bool isAcoustic = apvts.getRawParameterValue ("layer_acoustic")->load() > 0.5f;
    const bool isElectric = apvts.getRawParameterValue ("layer_electric")->load() > 0.5f;
    const bool isBass     = apvts.getRawParameterValue ("layer_bass")->load() > 0.5f;

    const int neckJoint  = static_cast<int> (apvts.getRawParameterValue ("neck_joint")->load());
    const int neckWood   = static_cast<int> (apvts.getRawParameterValue ("neck_wood")->load());
    const int fretboard  = static_cast<int> (apvts.getRawParameterValue ("fretboard")->load());
    const int bodyShape  = static_cast<int> (apvts.getRawParameterValue ("body_shape")->load());
    const int bodySize   = static_cast<int> (apvts.getRawParameterValue ("body_size")->load());
    const int bodyWood   = static_cast<int> (apvts.getRawParameterValue ("body_wood")->load());
    const int bridgeType = static_cast<int> (apvts.getRawParameterValue ("bridge_type")->load());
    const int stringType = static_cast<int> (apvts.getRawParameterValue ("string_type")->load());

    const int pNeck   = static_cast<int> (apvts.getRawParameterValue ("pickup_neck")->load());
    const int pMid    = static_cast<int> (apvts.getRawParameterValue ("pickup_mid")->load());
    const int pBridge = static_cast<int> (apvts.getRawParameterValue ("pickup_bridge")->load());
    const int swPos   = static_cast<int> (apvts.getRawParameterValue ("pickup_switch")->load());

    const float gaugeVal = apvts.getRawParameterValue ("gauge_val")->load();
    const float gaugeNorm = (gaugeVal - 9.0f) / 6.0f; // 0.0 (.009) .. 1.0 (.015)

    auto getPickupCurve = [] (int pType, float f) -> float
    {
        if (pType == 0) // Gibson PAF (тягучий, обволакивающий)
            return 2.4f * std::exp (-std::pow ((std::log2 (f / 180.0f)) / 0.85f, 2.0f))
                 + 1.6f * std::exp (-std::pow ((std::log2 (f / 1450.0f)) / 0.65f, 2.0f))
                 - 3.4f * juce::jlimit (0.0f, 1.0f, (f - 4200.0f) / 6500.0f);
        if (pType == 1) // Gibson P-90 (рычащая середина)
            return 1.2f * std::exp (-std::pow ((std::log2 (f / 220.0f)) / 0.8f, 2.0f))
                 + 3.2f * std::exp (-std::pow ((std::log2 (f / 1750.0f)) / 0.6f, 2.0f))
                 - 1.2f * juce::jlimit (0.0f, 1.0f, (f - 5800.0f) / 6000.0f);
        if (pType == 2) // Fender Single (стекло, резкий, чуть гнусавый)
            return -1.4f * std::exp (-std::pow ((std::log2 (f / 240.0f)) / 0.7f, 2.0f))
                 + 3.6f * std::exp (-std::pow ((std::log2 (f / 3200.0f)) / 0.55f, 2.0f))
                 + 2.4f * std::exp (-std::pow ((std::log2 (f / 6800.0f)) / 0.65f, 2.0f));
        if (pType == 3) // Piezo / Acoustic Mic
            return 2.2f * std::exp (-std::pow ((std::log2 (f / 110.0f)) / 0.7f, 2.0f))
                 - 1.8f * std::exp (-std::pow ((std::log2 (f / 550.0f)) / 0.6f, 2.0f))
                 + 3.4f * std::exp (-std::pow ((std::log2 (f / 8500.0f)) / 0.8f, 2.0f));
        return 0.0f;
    };

    for (int i = 0; i < kNumBands; ++i)
    {
        const float f = erbCenterFreqs[i];
        float db = 0.0f;

        // 1. Порода дерева корпуса / деки
        if (bodyWood == 0) // Mahogany (сладкое, тёплое, чуть гудящее)
            db += 2.8f * std::exp (-std::pow ((std::log2 (f / 135.0f)) / 0.65f, 2.0f))
                + 2.1f * std::exp (-std::pow ((std::log2 (f / 290.0f)) / 0.60f, 2.0f))
                - 1.8f * juce::jlimit (0.0f, 1.0f, (f - 4500.0f) / 7000.0f);
        else if (bodyWood == 1) // Maple (прорезной, звонкий, с атакой)
            db += -1.2f * std::exp (-std::pow ((std::log2 (f / 180.0f)) / 0.7f, 2.0f))
                + 2.6f * std::exp (-std::pow ((std::log2 (f / 1450.0f)) / 0.65f, 2.0f))
                + 3.0f * std::exp (-std::pow ((std::log2 (f / 3900.0f)) / 0.65f, 2.0f));
        else if (bodyWood == 2) // Rosewood (рояльный низ + серебристый верх)
            db += 3.1f * std::exp (-std::pow ((std::log2 (f / 95.0f)) / 0.65f, 2.0f))
                - 1.9f * std::exp (-std::pow ((std::log2 (f / 460.0f)) / 0.60f, 2.0f))
                + 2.8f * std::exp (-std::pow ((std::log2 (f / 8200.0f)) / 0.75f, 2.0f));
        else // Spruce (живая сбалансированная дека)
            db += 1.4f * std::exp (-std::pow ((std::log2 (f / 120.0f)) / 0.7f, 2.0f))
                + 1.8f * std::exp (-std::pow ((std::log2 (f / 5200.0f)) / 0.8f, 2.0f));

        // 2. Гриф и накладка
        db += (neckWood == 0) ? (1.2f * std::exp (-std::pow ((std::log2 (f / 2200.0f)) / 0.7f, 2.0f)))
                              : (1.3f * std::exp (-std::pow ((std::log2 (f / 260.0f)) / 0.7f, 2.0f)));
        db += (fretboard == 1) ? (1.8f * std::exp (-std::pow ((std::log2 (f / 4600.0f)) / 0.65f, 2.0f)))
                               : (1.1f * std::exp (-std::pow ((std::log2 (f / 160.0f)) / 0.7f, 2.0f)));

        // 3. Крепление грифа и форма/размер корпуса
        if (neckJoint == 0) db += 1.1f * std::exp (-std::pow ((std::log2 (f / 3100.0f)) / 0.7f, 2.0f));
        if (neckJoint == 2 || neckJoint == 3) db += 1.4f * std::exp (-std::pow ((std::log2 (f / 140.0f)) / 0.75f, 2.0f));

        const float sizeShift = (bodySize == 0) ? -1.4f : (bodySize == 2 ? 2.2f : 0.0f);
        const float shapeLow  = (bodyShape == 2 || bodyShape == 3) ? 2.0f : (bodyShape == 1 ? 1.4f : 0.0f);
        db += (sizeShift + shapeLow) * std::exp (-std::pow ((std::log2 (f / 105.0f)) / 0.7f, 2.0f));

        // 4. Бридж (Jazz Trapeze / String-Thru / Tremolo Steel / Acoustic Pin)
        if (bridgeType == 0) // Jazz Trapeze (воздушный, без гула)
            db += -1.8f * std::exp (-std::pow ((std::log2 (f / 115.0f)) / 0.65f, 2.0f))
                +  2.1f * std::exp (-std::pow ((std::log2 (f / 720.0f)) / 0.65f, 2.0f));
        else if (bridgeType == 1) // String-Thru Tele HH
            db +=  1.8f * std::exp (-std::pow ((std::log2 (f / 130.0f)) / 0.65f, 2.0f))
                +  1.6f * std::exp (-std::pow ((std::log2 (f / 2600.0f)) / 0.65f, 2.0f));
        else if (bridgeType == 2) // Tremolo Steel Block
            db +=  1.5f * std::exp (-std::pow ((std::log2 (f / 4200.0f)) / 0.75f, 2.0f));

        // 5. Материал струн (Nickel, Steel, Flatwound, Bronze, Nylon) и калибр (.009 -> .015)
        if (stringType == 1) db += 2.2f * juce::jlimit (0.0f, 1.0f, (f - 3000.0f) / 6000.0f);
        if (stringType == 2) db += 1.8f * std::exp (-std::pow ((std::log2 (f / 170.0f)) / 0.7f, 2.0f)) - 3.6f * juce::jlimit (0.0f, 1.0f, (f - 2800.0f) / 5500.0f);
        if (stringType == 3) db += 2.6f * std::exp (-std::pow ((std::log2 (f / 7800.0f)) / 0.75f, 2.0f));
        if (stringType == 4) db += 2.4f * std::exp (-std::pow ((std::log2 (f / 260.0f)) / 0.65f, 2.0f)) - 4.8f * juce::jlimit (0.0f, 1.0f, (f - 2400.0f) / 5000.0f);

        db += (gaugeNorm - 0.3f) * (2.6f * std::exp (-std::pow ((std::log2 (f / 135.0f)) / 0.75f, 2.0f))
                                  - 2.2f * juce::jlimit (0.0f, 1.0f, (f - 3800.0f) / 6000.0f));

        // 6. Активные слои (Acoustic / Electric / Bass) и 5-позиционный селектор датчиков
        if (isAcoustic)
            db += 1.8f * std::exp (-std::pow ((std::log2 (f / 105.0f)) / 0.65f, 2.0f))
                + 2.5f * std::exp (-std::pow ((std::log2 (f / 9200.0f)) / 0.8f, 2.0f));

        if (isElectric)
        {
            float pDb = 0.0f;
            if (swPos == 1)      pDb = getPickupCurve (pBridge, f);
            else if (swPos == 2) pDb = 0.5f * (getPickupCurve (pBridge, f) + getPickupCurve (pMid, f)) - 1.3f * std::exp (-std::pow ((std::log2 (f / 1150.0f)) / 0.45f, 2.0f));
            else if (swPos == 3) pDb = getPickupCurve (pMid, f);
            else if (swPos == 4) pDb = 0.5f * (getPickupCurve (pMid, f) + getPickupCurve (pNeck, f)) - 1.3f * std::exp (-std::pow ((std::log2 (f / 950.0f)) / 0.45f, 2.0f));
            else                 pDb = getPickupCurve (pNeck, f);
            db += pDb;
        }

        if (isBass)
            db += 3.8f * std::exp (-std::pow ((std::log2 (f / 68.0f)) / 0.75f, 2.0f))
                + 1.8f * std::exp (-std::pow ((std::log2 (f / 1550.0f)) / 0.65f, 2.0f));

        outCurve[i] = juce::jlimit (-11.0f, 11.0f, db);
    }
}

void AureliaLuthierAudioProcessor::updateERBFilters (bool forceAll)
{
    computeTargetWoodCurve (targetWoodCurveDb);
    const float woodAmt = juce::jlimit (0.0f, 1.5f, apvts.getRawParameterValue ("wood_pct")->load() / 65.0f);

    for (int i = 0; i < kNumBands; ++i)
    {
        float desiredDb = targetWoodCurveDb[i] * woodAmt;

        if (hasCapturedProfile)
        {
            const float pinkRef = -24.0f - 3.8f * std::log2 (erbCenterFreqs[i] / 250.0f);
            const float diff = juce::jlimit (-5.0f, 5.0f, (pinkRef - sourceProfileDb[i]) * 0.35f);
            desiredDb += diff;
        }

        const float scaledDb = juce::jlimit (-9.0f, 9.0f, desiredDb * 0.44f);

        if (forceAll || std::abs (scaledDb - appliedBandGainDb[i]) > 0.10f)
        {
            appliedBandGainDb[i] = scaledDb;
            const float fc = juce::jlimit (30.0f, static_cast<float> (currentSampleRate * 0.45), erbCenterFreqs[i]);
            auto coeffs = IIRCoeffs::makePeakFilter (currentSampleRate, fc, 9.5f, juce::Decibels::decibelsToGain (scaledDb));
            erbFilters[0][i].coefficients = coeffs;
            erbFilters[1][i].coefficients = coeffs;
        }
    }

    const int bodyWood = static_cast<int> (apvts.getRawParameterValue ("body_wood")->load());
    const float woodPct = apvts.getRawParameterValue ("wood_pct")->load();
    const int cfgHash = bodyWood * 1000 + static_cast<int> (woodPct * 2.0f);

    if (forceAll || cfgHash != lastWoodConfigHash)
    {
        lastWoodConfigHash = cfgHash;
        static constexpr float modalFreqs[4][4] = {
            { 118.0f, 248.0f, 495.0f, 980.0f  },
            { 210.0f, 860.0f, 1740.0f, 3550.0f},
            { 92.0f,  195.0f, 1180.0f, 6400.0f},
            { 110.0f, 235.0f, 640.0f,  2950.0f}
        };
        const float modalGainDb = (woodPct / 100.0f) * 3.2f;
        for (int m = 0; m < kNumModalResonators; ++m)
        {
            auto mc = IIRCoeffs::makePeakFilter (currentSampleRate, modalFreqs[bodyWood][m], 14.0f, juce::Decibels::decibelsToGain (modalGainDb));
            woodModalFilters[0][m].coefficients = mc;
            woodModalFilters[1][m].coefficients = mc;
        }
    }
}

void AureliaLuthierAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numChannels = juce::jmin (2, buffer.getNumChannels());
    const int numSamples  = buffer.getNumSamples();
    if (numChannels == 0 || numSamples == 0)
        return;

    const float inGain   = juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("input_db")->load());
    const float volGain  = juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("vol_db")->load());
    const float gatePct  = apvts.getRawParameterValue ("gate_pct")->load();
    const float attPct   = apvts.getRawParameterValue ("attack_pct")->load();
    const float susPct   = apvts.getRawParameterValue ("sustain_pct")->load();
    const float woodPct  = apvts.getRawParameterValue ("wood_pct")->load();
    const float octPct   = apvts.getRawParameterValue ("octaver_pct")->load();

    const bool hpfOn     = apvts.getRawParameterValue ("hpf_on")->load() > 0.5f;
    const bool isBass    = apvts.getRawParameterValue ("layer_bass")->load() > 0.5f;

    if (isBass != lastHpfBassMode)
        updateHPFCoefficients (isBass);

    updateToneAndEqCoefficients (apvts.getRawParameterValue ("tone_pct")->load(),
                                 apvts.getRawParameterValue ("eq_80")->load(),
                                 apvts.getRawParameterValue ("eq_240")->load(),
                                 apvts.getRawParameterValue ("eq_850")->load(),
                                 apvts.getRawParameterValue ("eq_2500")->load(),
                                 apvts.getRawParameterValue ("eq_6500")->load(),
                                 false);

    buffer.applyGain (inGain);

    if (hpfOn)
    {
        for (int ch = 0; ch < numChannels; ++ch)
        {
            juce::dsp::AudioBlock<float> block (buffer.getArrayOfWritePointers() + ch, 1, static_cast<size_t> (numSamples));
            juce::dsp::ProcessContextReplacing<float> ctx (block);
            hpfStage1[ch].process (ctx);
            hpfStage2[ch].process (ctx);
        }
    }

    if (analyzingActive.load())
    {
        const float* readPtr = buffer.getReadPointer (0);
        const int endBand = juce::jmin (kNumBands, analyzeBandCursor + 16);
        for (int b = analyzeBandCursor; b < endBand; ++b)
        {
            const float coeff = goertzelCoeff[b];
            float s1 = 0.0f, s2 = 0.0f;
            for (int n = 0; n < numSamples; ++n)
            {
                float s0 = readPtr[n] + coeff * s1 - s2;
                s2 = s1;
                s1 = s0;
            }
            float power = (s1 * s1 + s2 * s2 - coeff * s1 * s2) / static_cast<float> (numSamples * numSamples + 1);
            accumulatedEnergy[b] += power;
        }
        analyzeBandCursor = endBand;
        if (analyzeBandCursor >= kNumBands)
        {
            analyzeBandCursor = 0;
            analyzeFrameCount++;
        }
        analyzeSamplesRemaining -= numSamples;
        analyzeProgress.store (1.0f - static_cast<float> (juce::jmax (0, analyzeSamplesRemaining)) / static_cast<float> (analyzeTotalSamples));

        if (analyzeSamplesRemaining <= 0)
        {
            analyzingActive.store (false);
            analyzeProgress.store (1.0f);
            if (analyzeFrameCount > 0)
            {
                for (int b = 0; b < kNumBands; ++b)
                    sourceProfileDb[b] = juce::Decibels::gainToDecibels (std::sqrt (accumulatedEnergy[b] / static_cast<float> (analyzeFrameCount)) + 1e-7f);
                hasCapturedProfile = true;
            }
        }
    }

    if (freezeStage.load() != 2)
        updateERBFilters (false);

    for (int ch = 0; ch < numChannels; ++ch)
    {
        juce::dsp::AudioBlock<float> block (buffer.getArrayOfWritePointers() + ch, 1, static_cast<size_t> (numSamples));
        juce::dsp::ProcessContextReplacing<float> ctx (block);
        for (int b = 0; b < kNumBands; ++b)
            erbFilters[ch][b].process (ctx);
        for (int m = 0; m < kNumModalResonators; ++m)
            woodModalFilters[ch][m].process (ctx);
    }

    const float gateThresh = (gatePct <= 0.5f) ? 0.0f : juce::Decibels::decibelsToGain (-72.0f + (gatePct / 100.0f) * 44.0f);
    const float attAmount  = (attPct - 50.0f) / 50.0f;
    const float susAmount  = susPct / 100.0f;
    const float woodHarm   = (woodPct / 100.0f) * 0.14f;

    const float octNorm = octPct / 100.0f;
    const float dryMix  = (octNorm <= 0.5f) ? 1.0f : juce::jmax (0.0f, 1.0f - (octNorm - 0.5f) * 2.0f);
    const float octMix  = (octNorm <= 0.5f) ? (octNorm * 2.0f * 0.85f) : (0.85f + (octNorm - 0.5f) * 0.70f);

    const float fastCoeff = std::exp (-1.0f / (0.0035f * static_cast<float> (currentSampleRate)));
    const float slowCoeff = std::exp (-1.0f / (0.2200f * static_cast<float> (currentSampleRate)));

    for (int n = 0; n < numSamples; ++n)
    {
        float peakSample = 0.0f;
        for (int ch = 0; ch < numChannels; ++ch)
            peakSample = juce::jmax (peakSample, std::abs (buffer.getSample (ch, n)));

        gateEnvelope = (peakSample > gateEnvelope)
                     ? (0.92f * gateEnvelope + 0.08f * peakSample)
                     : (0.9992f * gateEnvelope + 0.0008f * peakSample);

        const float targetGate = (gateThresh <= 0.0f || gateEnvelope >= gateThresh) ? 1.0f : 0.0f;
        gateGainSmoothed += (targetGate - gateGainSmoothed) * (targetGate > gateGainSmoothed ? 0.015f : 0.0008f);

        for (int ch = 0; ch < numChannels; ++ch)
        {
            float x = buffer.getSample (ch, n) * gateGainSmoothed;
            const float absX = std::abs (x);

            fastEnv[ch] = fastCoeff * fastEnv[ch] + (1.0f - fastCoeff) * absX;
            slowEnv[ch] = slowCoeff * slowEnv[ch] + (1.0f - slowCoeff) * absX;

            const float transient = juce::jmax (0.0f, fastEnv[ch] - slowEnv[ch]);
            const float attGain = 1.0f + attAmount * juce::jlimit (-0.5f, 1.6f, transient * 14.0f);

            float susGain = 1.0f;
            if (susAmount > 0.01f && slowEnv[ch] > 0.0012f)
            {
                const float decayRatio = juce::jlimit (0.0f, 1.0f, (slowEnv[ch] - fastEnv[ch]) / (slowEnv[ch] + 1e-5f));
                susGain += susAmount * decayRatio * 1.45f;
            }

            float shaped = x * juce::jlimit (0.35f, 2.8f, attGain * susGain);

            if (woodHarm > 0.001f)
                shaped += woodHarm * (shaped * std::abs (shaped) - 0.25f * shaped * shaped * shaped);

            if (octPct > 0.5f)
            {
                float tracked = octTrackerFilter[ch].processSample (shaped);
                octEnvFollower[ch] = 0.995f * octEnvFollower[ch] + 0.005f * std::abs (tracked);

                if (octPrevSample[ch] <= 0.0f && tracked > 0.0f)
                    octSquareState[ch] = -octSquareState[ch];
                octPrevSample[ch] = tracked;

                float subRaw = octSquareState[ch] * octEnvFollower[ch] * 2.1f;
                float subSmooth = octSmoothFilter[ch].processSample (subRaw);
                shaped = shaped * dryMix + subSmooth * octMix;
            }

            buffer.setSample (ch, n, shaped);
        }
    }

    for (int ch = 0; ch < numChannels; ++ch)
    {
        juce::dsp::AudioBlock<float> block (buffer.getArrayOfWritePointers() + ch, 1, static_cast<size_t> (numSamples));
        juce::dsp::ProcessContextReplacing<float> ctx (block);
        passiveToneFilter[ch].process (ctx);
        eqBand80[ch].process (ctx);
        eqBand240[ch].process (ctx);
        eqBand850[ch].process (ctx);
        eqBand2500[ch].process (ctx);
        eqBand6500[ch].process (ctx);
    }

    buffer.applyGain (volGain);
}

bool AureliaLuthierAudioProcessor::hasEditor() const { return true; }
juce::AudioProcessorEditor* AureliaLuthierAudioProcessor::createEditor() { return new AureliaLuthierAudioProcessorEditor (*this); }
const juce::String AureliaLuthierAudioProcessor::getName() const { return JucePlugin_Name; }
bool AureliaLuthierAudioProcessor::acceptsMidi() const { return false; }
bool AureliaLuthierAudioProcessor::producesMidi() const { return false; }
bool AureliaLuthierAudioProcessor::isMidiEffect() const { return false; }
double AureliaLuthierAudioProcessor::getTailLengthSeconds() const { return 0.0; }
int AureliaLuthierAudioProcessor::getNumPrograms() { return 1; }
int AureliaLuthierAudioProcessor::getCurrentProgram() { return 0; }
void AureliaLuthierAudioProcessor::setCurrentProgram (int) {}
const juce::String AureliaLuthierAudioProcessor::getProgramName (int) { return {}; }
void AureliaLuthierAudioProcessor::changeProgramName (int, const juce::String&) {}

void AureliaLuthierAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void AureliaLuthierAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState (getXmlFromBinary (data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName (apvts.state.getType()))
    {
        apvts.replaceState (juce::ValueTree::fromXml (*xmlState));
        updateERBFilters (true);
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new AureliaLuthierAudioProcessor();
}
