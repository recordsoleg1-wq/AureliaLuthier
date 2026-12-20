#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include <array>

class LuthierLookAndFeel : public juce::LookAndFeel_V4
{
public:
    LuthierLookAndFeel() = default;

    void drawRotarySlider (juce::Graphics& g,
                           int x, int y, int width, int height,
                           float sliderPosProportional,
                           float rotaryStartAngle,
                           float rotaryEndAngle,
                           juce::Slider& slider) override;

    void drawButtonBackground (juce::Graphics& g,
                               juce::Button& button,
                               const juce::Colour& backgroundColour,
                               bool shouldDrawButtonAsHighlighted,
                               bool shouldDrawButtonAsDown) override;

    void drawComboBox (juce::Graphics& g,
                       int width, int height,
                       bool isButtonDown,
                       int buttonX, int buttonY, int buttonW, int buttonH,
                       juce::ComboBox& box) override;
};

class AureliaLuthierAudioProcessorEditor : public juce::AudioProcessorEditor,
                                           private juce::Timer
{
public:
    explicit AureliaLuthierAudioProcessorEditor (AureliaLuthierAudioProcessor&);
    ~AureliaLuthierAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void syncUiFromParameters();
    void refreshPresetCombo (const juce::String& selectName = {});
    void setIntParam (const juce::String& paramID, int value);
    void toggleBoolParam (const juce::String& paramID);

    AureliaLuthierAudioProcessor& audioProcessor;
    LuthierLookAndFeel lookAndFeel;

    // Верхняя панель: служебные, 3 независимых слоя, пресеты
    juce::TextButton analyzeBtn { "ANALYZE" };
    juce::TextButton freezeBtn  { "FREEZE" };
    juce::TextButton hpfBtn     { "80/35 HPF" };

    juce::TextButton acousticBtn { "ACOUSTIC" };
    juce::TextButton electricBtn { "ELECTRIC" };
    juce::TextButton bassBtn     { "BASS" };

    juce::ComboBox presetBox;
    juce::TextButton savePresetBtn { "SAVE" };
    juce::TextButton delPresetBtn  { "DEL" };

    // Блок 1: Гриф и накладка
    std::array<juce::TextButton, 4> jointBtns {
        juce::TextButton { "BOLT-ON" }, juce::TextButton { "SET-NECK" },
        juce::TextButton { "NECK-THRU" }, juce::TextButton { "DOVETAIL" }
    };
    std::array<juce::TextButton, 2> neckWoodBtns {
        juce::TextButton { "MAPLE" }, juce::TextButton { "MAHOGANY" }
    };
    std::array<juce::TextButton, 2> boardBtns {
        juce::TextButton { "ROSEWOOD" }, juce::TextButton { "EBONY" }
    };

    // Блок 2: Корпус и дека
    std::array<juce::TextButton, 4> shapeBtns {
        juce::TextButton { "STRAT" }, juce::TextButton { "LES PAUL" },
        juce::TextButton { "DREAD" }, juce::TextButton { "ARCHTOP" }
    };
    std::array<juce::TextButton, 3> sizeBtns {
        juce::TextButton { "COMPACT" }, juce::TextButton { "STANDARD" }, juce::TextButton { "JUMBO" }
    };
    std::array<juce::TextButton, 4> bodyWoodBtns {
        juce::TextButton { "MAHOGANY" }, juce::TextButton { "MAPLE" },
        juce::TextButton { "ROSEWOOD" }, juce::TextButton { "SPRUCE" }
    };

    // Блок 3: Бридж, струны (включая NYLON) + 4 кнопки характера (FAT, GLASS, MODERN, VINTAGE)
    std::array<juce::TextButton, 4> bridgeBtns {
        juce::TextButton { "JAZZ TRAPEZE" }, juce::TextButton { "STRING-THRU (TELE)" },
        juce::TextButton { "TREMOLO STEEL" }, juce::TextButton { "ACOUSTIC PIN" }
    };
    std::array<juce::TextButton, 5> stringBtns {
        juce::TextButton { "NICKEL" }, juce::TextButton { "STEEL" },
        juce::TextButton { "FLATWOUND" }, juce::TextButton { "BRONZE" },
        juce::TextButton { "NYLON (CLASSICAL)" }
    };
    std::array<juce::TextButton, 4> charBtns {
        juce::TextButton { "FAT" }, juce::TextButton { "GLASS" },
        juce::TextButton { "MODERN" }, juce::TextButton { "VINTAGE" }
    };

    // Центр: 3 слота датчиков, горизонтальный 5-позиционник, 2 полноразмерные ручки на деке (VOL и TONE)
    juce::ComboBox neckPickupBox;
    juce::ComboBox midPickupBox;
    juce::ComboBox bridgePickupBox;
    std::array<juce::TextButton, 5> switchBtns {
        juce::TextButton { "1" }, juce::TextButton { "2" }, juce::TextButton { "3" },
        juce::TextButton { "4" }, juce::TextButton { "5" }
    };
    juce::Slider volSlider;
    juce::Slider toneSlider;

    // Блок 4: Физика струны, динамика и стереобаза (8 ручек в 2 ряда по 4)
    juce::Slider inputSlider;
    juce::Slider gateSlider;
    juce::Slider gaugeSlider;
    juce::Slider attackSlider;
    juce::Slider sustainSlider;
    juce::Slider woodSlider;
    juce::Slider octaverSlider;
    juce::Slider stereoSlider;

    // Блок 5: 5-полосный выходной эквалайзер
    juce::Slider eq80Slider;
    juce::Slider eq240Slider;
    juce::Slider eq850Slider;
    juce::Slider eq2500Slider;
    juce::Slider eq6500Slider;

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    std::unique_ptr<SliderAttachment> volAtt, toneAtt;
    std::unique_ptr<SliderAttachment> inputAtt, gateAtt, gaugeAtt, attackAtt, sustainAtt, woodAtt, octaverAtt, stereoAtt;
    std::unique_ptr<SliderAttachment> eq80Att, eq240Att, eq850Att, eq2500Att, eq6500Att;

    void drawTripleGoldFrame (juce::Graphics& g, juce::Rectangle<float> area);
    void drawSectionBox (juce::Graphics& g, juce::Rectangle<float> area, const juce::String& title);
    void drawGuitarVisual (juce::Graphics& g, juce::Rectangle<float> area);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AureliaLuthierAudioProcessorEditor)
};
