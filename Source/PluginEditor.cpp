#include "PluginEditor.h"
#include <cmath>

void LuthierLookAndFeel::drawRotarySlider (juce::Graphics& g,
                                           int x, int y, int width, int height,
                                           float sliderPosProportional,
                                           float rotaryStartAngle,
                                           float rotaryEndAngle,
                                           juce::Slider&)
{
    const auto bounds = juce::Rectangle<float> (static_cast<float> (x), static_cast<float> (y),
                                                static_cast<float> (width), static_cast<float> (height));
    const auto centre = bounds.getCentre();
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f - 3.0f;
    const float angle = rotaryStartAngle + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);

    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillEllipse (centre.x - radius, centre.y - radius + 2.0f, radius * 2.0f, radius * 2.0f);

    juce::ColourGradient knobGrad (juce::Colour (0xff1E2430), centre.x - radius * 0.4f, centre.y - radius * 0.5f,
                                   juce::Colour (0xff0B0E14), centre.x + radius * 0.5f, centre.y + radius * 0.6f, false);
    g.setGradientFill (knobGrad);
    g.fillEllipse (centre.x - radius, centre.y - radius, radius * 2.0f, radius * 2.0f);

    g.setColour (juce::Colour (0xffE5C365));
    g.drawEllipse (centre.x - radius, centre.y - radius, radius * 2.0f, radius * 2.0f, 1.7f);

    const float p1 = radius * 0.28f;
    const float p2 = radius * 0.84f;
    g.setColour (juce::Colour (0xffF5F2E8));
    g.drawLine (centre.x + std::sin (angle) * p1, centre.y - std::cos (angle) * p1,
                centre.x + std::sin (angle) * p2, centre.y - std::cos (angle) * p2, 2.2f);
}

void LuthierLookAndFeel::drawButtonBackground (juce::Graphics& g,
                                               juce::Button& button,
                                               const juce::Colour&,
                                               bool shouldDrawButtonAsHighlighted,
                                               bool)
{
    const auto bounds = button.getLocalBounds().toFloat().reduced (0.5f);
    const bool isActive = button.getToggleState();

    juce::Colour fill = isActive ? juce::Colour (0xffD92B2B) : juce::Colour (0xffF2EFE9);
    if (shouldDrawButtonAsHighlighted)
        fill = fill.brighter (0.08f);

    g.setColour (fill);
    g.fillRoundedRectangle (bounds, 4.0f);

    g.setColour (isActive ? juce::Colour (0xffFF9A9A) : juce::Colour (0xffC9A43B));
    g.drawRoundedRectangle (bounds, 4.0f, 1.1f);
}

void LuthierLookAndFeel::drawComboBox (juce::Graphics& g,
                                       int width, int height,
                                       bool,
                                       int, int, int, int,
                                       juce::ComboBox&)
{
    const auto bounds = juce::Rectangle<float> (0.0f, 0.0f, static_cast<float> (width), static_cast<float> (height)).reduced (0.5f);
    g.setColour (juce::Colour (0xff0B0E14));
    g.fillRoundedRectangle (bounds, 4.0f);
    g.setColour (juce::Colour (0xffC9A43B));
    g.drawRoundedRectangle (bounds, 4.0f, 1.1f);
}

AureliaLuthierAudioProcessorEditor::AureliaLuthierAudioProcessorEditor (AureliaLuthierAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    setLookAndFeel (&lookAndFeel);

    auto setupBtn = [this] (juce::TextButton& b)
    {
        b.setColour (juce::TextButton::textColourOffId, juce::Colour (0xff121215));
        b.setColour (juce::TextButton::textColourOnId,  juce::Colours::white);
        b.setClickingTogglesState (false);
        addAndMakeVisible (b);
    };

    setupBtn (analyzeBtn);
    setupBtn (freezeBtn);
    setupBtn (hpfBtn);
    setupBtn (acousticBtn);
    setupBtn (electricBtn);
    setupBtn (bassBtn);
    setupBtn (savePresetBtn);
    setupBtn (delPresetBtn);

    analyzeBtn.onClick  = [this] { audioProcessor.triggerAnalyze(); };
    freezeBtn.onClick   = [this] { audioProcessor.toggleFreeze(); };
    hpfBtn.onClick      = [this] { toggleBoolParam ("hpf_on"); };
    acousticBtn.onClick = [this] { toggleBoolParam ("layer_acoustic"); };
    electricBtn.onClick = [this] { toggleBoolParam ("layer_electric"); };
    bassBtn.onClick     = [this] { toggleBoolParam ("layer_bass"); };

    presetBox.setColour (juce::ComboBox::textColourId, juce::Colour (0xffE5C365));
    presetBox.setColour (juce::ComboBox::arrowColourId, juce::Colour (0xffE5C365));
    addAndMakeVisible (presetBox);
    refreshPresetCombo();

    presetBox.onChange = [this]
    {
        if (presetBox.getSelectedId() > 0)
            audioProcessor.loadUserPreset (presetBox.getText());
    };

    savePresetBtn.onClick = [this]
    {
        auto* aw = new juce::AlertWindow ("SAVE LUTHIER PRESET", "Enter custom instrument preset name:", juce::MessageBoxIconType::NoIcon);
        aw->addTextEditor ("name", "Custom Luthier Rig", "Preset Name:");
        aw->addButton ("SAVE", 1, juce::KeyPress (juce::KeyPress::returnKey));
        aw->addButton ("CANCEL", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        aw->enterModalState (true, juce::ModalCallbackFunction::create ([this, aw] (int res)
        {
            if (res == 1)
            {
                auto name = aw->getTextEditorContents ("name");
                if (audioProcessor.saveUserPreset (name))
                    refreshPresetCombo (name);
            }
            delete aw;
        }));
    };

    delPresetBtn.onClick = [this]
    {
        if (presetBox.getSelectedId() > 0 && audioProcessor.deleteUserPreset (presetBox.getText()))
            refreshPresetCombo();
    };

    for (int i = 0; i < 4; ++i) { setupBtn (jointBtns[i]);    jointBtns[i].onClick    = [this, i] { setIntParam ("neck_joint", i); }; }
    for (int i = 0; i < 2; ++i) { setupBtn (neckWoodBtns[i]); neckWoodBtns[i].onClick = [this, i] { setIntParam ("neck_wood", i); }; }
    for (int i = 0; i < 2; ++i) { setupBtn (boardBtns[i]);    boardBtns[i].onClick    = [this, i] { setIntParam ("fretboard", i); }; }

    for (int i = 0; i < 4; ++i) { setupBtn (shapeBtns[i]);    shapeBtns[i].onClick    = [this, i] { setIntParam ("body_shape", i); }; }
    for (int i = 0; i < 3; ++i) { setupBtn (sizeBtns[i]);     sizeBtns[i].onClick     = [this, i] { setIntParam ("body_size", i); }; }
    for (int i = 0; i < 4; ++i) { setupBtn (bodyWoodBtns[i]); bodyWoodBtns[i].onClick = [this, i] { setIntParam ("body_wood", i); }; }

    for (int i = 0; i < 4; ++i) { setupBtn (bridgeBtns[i]); bridgeBtns[i].onClick = [this, i] { setIntParam ("bridge_type", i); }; }
    for (int i = 0; i < 5; ++i) { setupBtn (stringBtns[i]); stringBtns[i].onClick = [this, i] { setIntParam ("string_type", i); }; }

    const char* charIds[4] = { "char_fat", "char_glass", "char_modern", "char_vintage" };
    for (int i = 0; i < 4; ++i)
    {
        setupBtn (charBtns[i]);
        charBtns[i].onClick = [this, id = charIds[i]] { toggleBoolParam (id); };
    }

    auto setupPickupBox = [this] (juce::ComboBox& cb, const juce::String& paramID)
    {
        cb.addItem ("PAF", 1);
        cb.addItem ("P-90", 2);
        cb.addItem ("SINGLE", 3);
        cb.addItem ("PIEZO", 4);
        cb.addItem ("OFF", 5);
        cb.setColour (juce::ComboBox::textColourId, juce::Colours::white);
        cb.setColour (juce::ComboBox::arrowColourId, juce::Colour (0xffE5C365));
        addAndMakeVisible (cb);
        cb.onChange = [this, &cb, paramID]
        {
            if (cb.getSelectedId() > 0)
                setIntParam (paramID, cb.getSelectedId() - 1);
        };
    };

    setupPickupBox (neckPickupBox,   "pickup_neck");
    setupPickupBox (midPickupBox,    "pickup_mid");
    setupPickupBox (bridgePickupBox, "pickup_bridge");

    for (int i = 0; i < 5; ++i)
    {
        setupBtn (switchBtns[i]);
        switchBtns[i].onClick = [this, i] { setIntParam ("pickup_switch", i + 1); };
    }

    auto setupKnob = [this] (juce::Slider& s, double defVal)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        s.setDoubleClickReturnValue (true, defVal);
        addAndMakeVisible (s);
    };

    setupKnob (volSlider, 0.0);
    setupKnob (toneSlider, 100.0);
    setupKnob (inputSlider, 0.0);
    setupKnob (gateSlider, 15.0);
    setupKnob (gaugeSlider, 10.5);
    setupKnob (attackSlider, 50.0);
    setupKnob (sustainSlider, 35.0);
    setupKnob (woodSlider, 50.0);
    setupKnob (octaverSlider, 0.0);
    setupKnob (stereoSlider, 35.0);
    setupKnob (eq80Slider, 0.0);
    setupKnob (eq240Slider, 0.0);
    setupKnob (eq850Slider, 0.0);
    setupKnob (eq2500Slider, 0.0);
    setupKnob (eq6500Slider, 0.0);

    volAtt     = std::make_unique<SliderAttachment> (audioProcessor.apvts, "vol_db", volSlider);
    toneAtt    = std::make_unique<SliderAttachment> (audioProcessor.apvts, "tone_pct", toneSlider);
    inputAtt   = std::make_unique<SliderAttachment> (audioProcessor.apvts, "input_db", inputSlider);
    gateAtt    = std::make_unique<SliderAttachment> (audioProcessor.apvts, "gate_pct", gateSlider);
    gaugeAtt   = std::make_unique<SliderAttachment> (audioProcessor.apvts, "gauge_val", gaugeSlider);
    attackAtt  = std::make_unique<SliderAttachment> (audioProcessor.apvts, "attack_pct", attackSlider);
    sustainAtt = std::make_unique<SliderAttachment> (audioProcessor.apvts, "sustain_pct", sustainSlider);
    woodAtt    = std::make_unique<SliderAttachment> (audioProcessor.apvts, "wood_pct", woodSlider);
    octaverAtt = std::make_unique<SliderAttachment> (audioProcessor.apvts, "octaver_pct", octaverSlider);
    stereoAtt  = std::make_unique<SliderAttachment> (audioProcessor.apvts, "stereo_width", stereoSlider);

    eq80Att   = std::make_unique<SliderAttachment> (audioProcessor.apvts, "eq_80", eq80Slider);
    eq240Att  = std::make_unique<SliderAttachment> (audioProcessor.apvts, "eq_240", eq240Slider);
    eq850Att  = std::make_unique<SliderAttachment> (audioProcessor.apvts, "eq_850", eq850Slider);
    eq2500Att = std::make_unique<SliderAttachment> (audioProcessor.apvts, "eq_2500", eq2500Slider);
    eq6500Att = std::make_unique<SliderAttachment> (audioProcessor.apvts, "eq_6500", eq6500Slider);

    syncUiFromParameters();
    startTimerHz (15);
    setSize (1040, 740);
}

AureliaLuthierAudioProcessorEditor::~AureliaLuthierAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void AureliaLuthierAudioProcessorEditor::setIntParam (const juce::String& paramID, int value)
{
    if (auto* p = audioProcessor.apvts.getParameter (paramID))
        p->setValueNotifyingHost (p->convertTo0to1 (static_cast<float> (value)));
    syncUiFromParameters();
    repaint();
}

void AureliaLuthierAudioProcessorEditor::toggleBoolParam (const juce::String& paramID)
{
    if (auto* p = audioProcessor.apvts.getParameter (paramID))
    {
        const bool next = p->getValue() < 0.5f;
        p->setValueNotifyingHost (next ? 1.0f : 0.0f);
    }
    syncUiFromParameters();
    repaint();
}

void AureliaLuthierAudioProcessorEditor::refreshPresetCombo (const juce::String& selectName)
{
    presetBox.clear (juce::dontSendNotification);
    auto names = audioProcessor.getSavedPresetNames();
    int idToSelect = 0;
    for (int i = 0; i < names.size(); ++i)
    {
        presetBox.addItem (names[i], i + 1);
        if (selectName.isNotEmpty() && names[i] == selectName)
            idToSelect = i + 1;
    }
    if (idToSelect > 0)
        presetBox.setSelectedId (idToSelect, juce::dontSendNotification);
    else if (names.isEmpty())
        presetBox.setTextWhenNothingSelected ("-- User Presets (Save) --");
}

void AureliaLuthierAudioProcessorEditor::timerCallback()
{
    syncUiFromParameters();
    if (audioProcessor.isAnalyzing())
        repaint();
}

void AureliaLuthierAudioProcessorEditor::syncUiFromParameters()
{
    analyzeBtn.setToggleState (audioProcessor.isAnalyzing(), juce::dontSendNotification);
    analyzeBtn.setButtonText (audioProcessor.isAnalyzing()
        ? ("SCAN " + juce::String (static_cast<int> (audioProcessor.getAnalyzeProgress() * 100.0f)) + "%")
        : "ANALYZE");

    const int fz = audioProcessor.getFreezeStage();
    freezeBtn.setToggleState (fz > 0, juce::dontSendNotification);
    freezeBtn.setButtonText (fz == 0 ? "FREEZE" : (fz == 1 ? "FRZ: SRC" : "FRZ: ALL"));

    hpfBtn.setToggleState      (audioProcessor.apvts.getRawParameterValue ("hpf_on")->load() > 0.5f, juce::dontSendNotification);
    acousticBtn.setToggleState (audioProcessor.apvts.getRawParameterValue ("layer_acoustic")->load() > 0.5f, juce::dontSendNotification);
    electricBtn.setToggleState (audioProcessor.apvts.getRawParameterValue ("layer_electric")->load() > 0.5f, juce::dontSendNotification);
    bassBtn.setToggleState     (audioProcessor.apvts.getRawParameterValue ("layer_bass")->load() > 0.5f, juce::dontSendNotification);

    const char* charIds[4] = { "char_fat", "char_glass", "char_modern", "char_vintage" };
    for (int i = 0; i < 4; ++i)
        charBtns[i].setToggleState (audioProcessor.apvts.getRawParameterValue (charIds[i])->load() > 0.5f, juce::dontSendNotification);

    const int joint   = static_cast<int> (audioProcessor.apvts.getRawParameterValue ("neck_joint")->load());
    const int nWood   = static_cast<int> (audioProcessor.apvts.getRawParameterValue ("neck_wood")->load());
    const int board   = static_cast<int> (audioProcessor.apvts.getRawParameterValue ("fretboard")->load());
    const int shape   = static_cast<int> (audioProcessor.apvts.getRawParameterValue ("body_shape")->load());
    const int size    = static_cast<int> (audioProcessor.apvts.getRawParameterValue ("body_size")->load());
    const int bWood   = static_cast<int> (audioProcessor.apvts.getRawParameterValue ("body_wood")->load());
    const int bridge  = static_cast<int> (audioProcessor.apvts.getRawParameterValue ("bridge_type")->load());
    const int strType = static_cast<int> (audioProcessor.apvts.getRawParameterValue ("string_type")->load());
    const int swPos   = static_cast<int> (audioProcessor.apvts.getRawParameterValue ("pickup_switch")->load());

    for (int i = 0; i < 4; ++i) jointBtns[i].setToggleState    (i == joint, juce::dontSendNotification);
    for (int i = 0; i < 2; ++i) neckWoodBtns[i].setToggleState (i == nWood, juce::dontSendNotification);
    for (int i = 0; i < 2; ++i) boardBtns[i].setToggleState    (i == board, juce::dontSendNotification);
    for (int i = 0; i < 4; ++i) shapeBtns[i].setToggleState    (i == shape, juce::dontSendNotification);
    for (int i = 0; i < 3; ++i) sizeBtns[i].setToggleState     (i == size,  juce::dontSendNotification);
    for (int i = 0; i < 4; ++i) bodyWoodBtns[i].setToggleState (i == bWood, juce::dontSendNotification);
    for (int i = 0; i < 4; ++i) bridgeBtns[i].setToggleState   (i == bridge, juce::dontSendNotification);
    for (int i = 0; i < 5; ++i) stringBtns[i].setToggleState   (i == strType, juce::dontSendNotification);
    for (int i = 0; i < 5; ++i) switchBtns[i].setToggleState   ((i + 1) == swPos, juce::dontSendNotification);

    neckPickupBox.setSelectedId   (static_cast<int> (audioProcessor.apvts.getRawParameterValue ("pickup_neck")->load()) + 1, juce::dontSendNotification);
    midPickupBox.setSelectedId    (static_cast<int> (audioProcessor.apvts.getRawParameterValue ("pickup_mid")->load()) + 1, juce::dontSendNotification);
    bridgePickupBox.setSelectedId (static_cast<int> (audioProcessor.apvts.getRawParameterValue ("pickup_bridge")->load()) + 1, juce::dontSendNotification);
}

void AureliaLuthierAudioProcessorEditor::drawTripleGoldFrame (juce::Graphics& g, juce::Rectangle<float> area)
{
    g.setColour (juce::Colour (0xff9E7B2F));
    g.drawRoundedRectangle (area.reduced (6.0f), 14.0f, 1.8f);
    g.setColour (juce::Colour (0xffE5C365));
    g.drawRoundedRectangle (area.reduced (11.5f), 11.0f, 2.4f);
    g.setColour (juce::Colour (0xff6E5319));
    g.drawRoundedRectangle (area.reduced (16.5f), 8.0f, 1.4f);
}

void AureliaLuthierAudioProcessorEditor::drawSectionBox (juce::Graphics& g, juce::Rectangle<float> area, const juce::String& title)
{
    g.setColour (juce::Colour (0xff0C1018).withAlpha (0.94f));
    g.fillRoundedRectangle (area, 7.0f);
    g.setColour (juce::Colour (0xff8C6D27));
    g.drawRoundedRectangle (area, 7.0f, 1.2f);

    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.setColour (juce::Colour (0xffE5C365));
    g.drawText (title, area.reduced (10.0f, 4.0f).removeFromTop (18.0f), juce::Justification::centredLeft, false);

    g.setColour (juce::Colour (0xff4A3812));
    g.drawLine (area.getX() + 8.0f, area.getY() + 23.0f, area.getRight() - 8.0f, area.getY() + 23.0f, 1.0f);
}

void AureliaLuthierAudioProcessorEditor::drawGuitarVisual (juce::Graphics& g, juce::Rectangle<float> area)
{
    g.setColour (juce::Colour (0xff0A0E15));
    g.fillRoundedRectangle (area, 9.0f);
    g.setColour (juce::Colour (0xff6E5319));
    g.drawRoundedRectangle (area, 9.0f, 1.2f);

    const int bWood   = static_cast<int> (audioProcessor.apvts.getRawParameterValue ("body_wood")->load());
    const int strType = static_cast<int> (audioProcessor.apvts.getRawParameterValue ("string_type")->load());
    const float gauge = audioProcessor.apvts.getRawParameterValue ("gauge_val")->load();

    juce::Colour woodCol (0xff4A1F14);
    if (bWood == 1) woodCol = juce::Colour (0xff7A5226);
    if (bWood == 2) woodCol = juce::Colour (0xff2D1612);
    if (bWood == 3) woodCol = juce::Colour (0xff8A6838);

    const auto bodyRect = area.reduced (18.0f, 18.0f).withTrimmedBottom (26.0f);
    g.setColour (woodCol);
    g.fillRoundedRectangle (bodyRect, 44.0f);
    g.setColour (juce::Colour (0xffE5C365));
    g.drawRoundedRectangle (bodyRect, 44.0f, 2.2f);

    const auto pgRect = bodyRect.reduced (22.0f, 18.0f);
    g.setColour (juce::Colour (0xff131720));
    g.fillRoundedRectangle (pgRect, 28.0f);
    g.setColour (juce::Colour (0xff8C6D27));
    g.drawRoundedRectangle (pgRect, 28.0f, 1.2f);
    // 6 струн через деку (меняют толщину от GAUGE и цвет для NYLON)
    const float strThick = 0.9f + ((gauge - 9.0f) / 6.0f) * 1.2f;
    g.setColour (strType == 4 ? juce::Colour (0xffF5C96B) : juce::Colour (0xffE6E2D6).withAlpha (0.72f));
    for (int s = 0; s < 6; ++s)
    {
        const float sy = bodyRect.getY() + 34.0f + static_cast<float> (s) * 4.5f;
        g.drawLine (bodyRect.getX() + 24.0f, sy, bodyRect.getRight() - 24.0f, sy, strThick);
    }

    // Подписи над 3 слотами датчиков
    g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
    g.setColour (juce::Colour (0xffE5C365));
    g.drawText ("NECK SLOT",   neckPickupBox.getX() - 4,   neckPickupBox.getY() - 16,   neckPickupBox.getWidth() + 8,   14, juce::Justification::centred, false);
    g.drawText ("MIDDLE SLOT", midPickupBox.getX() - 4,    midPickupBox.getY() - 16,    midPickupBox.getWidth() + 8,    14, juce::Justification::centred, false);
    g.drawText ("BRIDGE SLOT", bridgePickupBox.getX() - 4, bridgePickupBox.getY() - 16, bridgePickupBox.getWidth() + 8, 14, juce::Justification::centred, false);

    // Подпись над 5-позиционником
    g.drawText ("5-WAY PICKUP SELECTOR", switchBtns[0].getX(), switchBtns[0].getY() - 16,
                switchBtns[4].getRight() - switchBtns[0].getX(), 14, juce::Justification::centred, false);

    // Подписи полноразмерных ручек VOL и TONE на деке
    g.drawText ("VOL",  volSlider.getX() - 4,  volSlider.getBottom() + 2,  volSlider.getWidth() + 8,  14, juce::Justification::centred, false);
    g.drawText ("TONE", toneSlider.getX() - 4, toneSlider.getBottom() + 2, toneSlider.getWidth() + 8, 14, juce::Justification::centred, false);

    // Строка статуса активной конфигурации внизу деки
    const bool ac = audioProcessor.apvts.getRawParameterValue ("layer_acoustic")->load() > 0.5f;
    const bool el = audioProcessor.apvts.getRawParameterValue ("layer_electric")->load() > 0.5f;
    const bool ba = audioProcessor.apvts.getRawParameterValue ("layer_bass")->load() > 0.5f;
    juce::StringArray layers;
    if (ac) layers.add ("ACOUSTIC");
    if (el) layers.add ("ELECTRIC");
    if (ba) layers.add ("BASS");
    const juce::String layerStr = layers.isEmpty() ? "DRY BYPASS" : layers.joinIntoString (" + ");

    const int sw = static_cast<int> (audioProcessor.apvts.getRawParameterValue ("pickup_switch")->load());
    const juce::String statusText = "LAYERS: " + layerStr + "  |  5-WAY POS: " + juce::String (sw) + "  |  GAUGE: ." + juce::String (gauge, 1);

    const auto statusRect = juce::Rectangle<float> (area.getX() + 14.0f, area.getBottom() - 28.0f, area.getWidth() - 28.0f, 20.0f);
    g.setColour (juce::Colour (0xff07090E));
    g.fillRoundedRectangle (statusRect, 4.0f);
    g.setColour (juce::Colour (0xff4A3812));
    g.drawRoundedRectangle (statusRect, 4.0f, 1.0f);
    g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
    g.setColour (juce::Colour (0xffE5C365));
    g.drawText (statusText, statusRect, juce::Justification::centred, false);
}

void AureliaLuthierAudioProcessorEditor::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();

    juce::ColourGradient bg (juce::Colour (0xff101520), bounds.getCentreX(), bounds.getHeight() * 0.42f,
                             juce::Colour (0xff06070A), 0.0f, 0.0f, true);
    g.setGradientFill (bg);
    g.fillAll();

    drawTripleGoldFrame (g, bounds);

    // Логотип на бэкграунде по центру
    g.setFont (juce::FontOptions ("Georgia", 23.0f, juce::Font::bold));
    g.setColour (juce::Colour (0xffE5C365));
    g.drawText ("AURELIA LUTHIER", 300, 56, 440, 26, juce::Justification::centred, false);

    g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
    g.setColour (juce::Colour (0xffF0D38C));
    g.drawText ("O L G E R T   P L U G I N", 300, 82, 440, 16, juce::Justification::centred, false);

    // Инженерные рамки-блоки
    drawSectionBox (g, { 26.0f, 106.0f, 240.0f, 166.0f }, "1. NECK & FRETBOARD");
    drawSectionBox (g, { 26.0f, 280.0f, 240.0f, 212.0f }, "2. BODY CONSTRUCTION");
    drawGuitarVisual (g, { 276.0f, 106.0f, 488.0f, 386.0f });
    drawSectionBox (g, { 774.0f, 106.0f, 240.0f, 386.0f }, "3. BRIDGE, STRINGS & TONE");
    drawSectionBox (g, { 26.0f, 502.0f, 610.0f, 212.0f }, "4. STRING PHYSICS, DYNAMICS & STEREO");
    drawSectionBox (g, { 646.0f, 502.0f, 368.0f, 212.0f }, "5. OUTPUT 5-BAND EQ");

    // Подписи крутилок Блока 4 (8 ручек в 2 ряда по 4)
    g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
    g.setColour (juce::Colour (0xffF2EFE9));
    auto drawKnobLabel = [&] (juce::Slider& s, const juce::String& name, const juce::String& sub)
    {
        g.drawText (name, s.getX() - 6, s.getBottom() + 2, s.getWidth() + 12, 14, juce::Justification::centred, false);
        g.setColour (juce::Colour (0xffC9A43B));
        g.drawText (sub, s.getX() - 8, s.getBottom() + 15, s.getWidth() + 16, 12, juce::Justification::centred, false);
        g.setColour (juce::Colour (0xffF2EFE9));
    };

    drawKnobLabel (inputSlider,   "INPUT",   "-18..+18dB");
    drawKnobLabel (gateSlider,    "GATE",    "FLOOR");
    drawKnobLabel (gaugeSlider,   "GAUGE",   ".009-.015");
    drawKnobLabel (attackSlider,  "ATTACK",  "TRANSIENT");
    drawKnobLabel (sustainSlider, "SUSTAIN", "ENVELOPE");
    drawKnobLabel (woodSlider,    "WOOD",    "OVERTONE x2");
    drawKnobLabel (octaverSlider, "OCTAVER", "-1 OCT");
    drawKnobLabel (stereoSlider,  "STEREO",  "WIDE BASE");

    // Подписи 5-полосного выходного EQ
    drawKnobLabel (eq80Slider,   "80 Hz",   "SUB/LOW");
    drawKnobLabel (eq240Slider,  "240 Hz",  "BODY");
    drawKnobLabel (eq850Slider,  "850 Hz",  "MID");
    drawKnobLabel (eq2500Slider, "2.5 kHz", "PRESENCE");
    drawKnobLabel (eq6500Slider, "6.5 kHz", "AIR");
}

void AureliaLuthierAudioProcessorEditor::resized()
{
    // Верхняя панель
    analyzeBtn.setBounds (28, 24, 74, 24);
    freezeBtn.setBounds  (108, 24, 72, 24);
    hpfBtn.setBounds     (186, 24, 80, 24);

    acousticBtn.setBounds (370, 24, 92, 24);
    electricBtn.setBounds (468, 24, 92, 24);
    bassBtn.setBounds     (566, 24, 82, 24);

    presetBox.setBounds     (724, 24, 186, 24);
    savePresetBtn.setBounds (916, 24, 48, 24);
    delPresetBtn.setBounds  (970, 24, 42, 24);

    // Блок 1: Гриф и накладка
    for (int i = 0; i < 4; ++i)
        jointBtns[i].setBounds (36 + (i % 2) * 112, 138 + (i / 2) * 26, 106, 21);
    for (int i = 0; i < 2; ++i)
        neckWoodBtns[i].setBounds (36 + i * 112, 198, 106, 21);
    for (int i = 0; i < 2; ++i)
        boardBtns[i].setBounds (36 + i * 112, 232, 106, 21);

    // Блок 2: Корпус и дека
    for (int i = 0; i < 4; ++i)
        shapeBtns[i].setBounds (36 + (i % 2) * 112, 312 + (i / 2) * 26, 106, 21);
    for (int i = 0; i < 3; ++i)
        sizeBtns[i].setBounds (36 + i * 74, 374, 70, 21);
    for (int i = 0; i < 4; ++i)
        bodyWoodBtns[i].setBounds (36 + (i % 2) * 112, 408 + (i / 2) * 26, 106, 21);

    // Блок 3: Бридж, струны (включая NYLON) + 4 кнопки характера (FAT, GLASS, MODERN, VINTAGE)
    for (int i = 0; i < 4; ++i)
        bridgeBtns[i].setBounds (786, 136 + i * 26, 216, 22);
    for (int i = 0; i < 4; ++i)
        stringBtns[i].setBounds (786 + (i % 2) * 110, 250 + (i / 2) * 26, 106, 22);
    stringBtns[4].setBounds (786, 302, 216, 23); // NYLON (CLASSICAL)

    for (int i = 0; i < 4; ++i)
        charBtns[i].setBounds (786 + (i % 2) * 110, 344 + (i / 2) * 28, 106, 24);

    // Центр: 3 слота датчиков, крупный горизонтальный 5-позиционник, 2 полноразмерные ручки (44x44) VOL и TONE
    neckPickupBox.setBounds   (338, 186, 104, 26);
    midPickupBox.setBounds    (468, 186, 104, 26);
    bridgePickupBox.setBounds (598, 186, 104, 26);

    for (int i = 0; i < 5; ++i)
        switchBtns[i].setBounds (338 + i * 36, 282, 30, 30);

    volSlider.setBounds  (568, 274, 44, 44);
    toneSlider.setBounds (644, 274, 44, 44);

    // Блок 4: 8 ручек физики, динамики и стереобазы (2 ряда по 4)
    const int kSize = 44;
    inputSlider.setBounds   (68,  536, kSize, kSize);
    gateSlider.setBounds    (216, 536, kSize, kSize);
    gaugeSlider.setBounds   (364, 536, kSize, kSize);
    attackSlider.setBounds  (512, 536, kSize, kSize);

    sustainSlider.setBounds (68,  626, kSize, kSize);
    woodSlider.setBounds    (216, 626, kSize, kSize);
    octaverSlider.setBounds (364, 626, kSize, kSize);
    stereoSlider.setBounds  (512, 626, kSize, kSize);

    // Блок 5: 5-полосный выходной EQ
    const int eqSize = 44;
    eq80Slider.setBounds   (686, 536, eqSize, eqSize);
    eq240Slider.setBounds  (808, 536, eqSize, eqSize);
    eq850Slider.setBounds  (930, 536, eqSize, eqSize);
    eq2500Slider.setBounds (746, 626, eqSize, eqSize);
    eq6500Slider.setBounds (868, 626, eqSize, eqSize);
}
