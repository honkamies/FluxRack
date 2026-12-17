#include "PluginEditor.h"

FluxRackAudioProcessorEditor::FluxRackAudioProcessorEditor(FluxRackAudioProcessor& p)
    : AudioProcessorEditor(&p),
      processor(p),
      inputTrimKnob(p.getAPVTS(), flux::ParamID::inputGain, "IN GAIN", flux::Palette::textPrimary),
      outputTrimKnob(p.getAPVTS(), flux::ParamID::outputGain, "OUT GAIN", flux::Palette::textPrimary),
      signalRail(p),
      quickMixStrip(p)
{
    setLookAndFeel(&lookAndFeel);

    // Preset selector
    const auto& presets = flux::getFactoryPresets();
    for (size_t i = 0; i < presets.size(); ++i)
        presetBox.addItem(presets[i].name, static_cast<int>(i) + 1);
    presetBox.setSelectedId(processor.getCurrentPresetIndex() + 1, juce::dontSendNotification);
    presetBox.onChange = [this]()
    {
        const int idx = presetBox.getSelectedId() - 1;
        if (idx >= 0)
        {
            processor.applyFactoryPreset(idx);
            primaryStageId = processor.getSelectedModule();
            syncStageVisibility();
            signalRail.refresh();
            quickMixStrip.refresh();
            resized();
        }
    };
    addAndMakeVisible(presetBox);

    // Split Stage button (pin 2 modules side-by-side!)
    splitStageBtn.setClickingTogglesState(true);
    splitStageBtn.setColour(juce::TextButton::buttonOnColourId, flux::Palette::accentComp.withAlpha(0.28f));
    splitStageBtn.setColour(juce::TextButton::textColourOnId, flux::Palette::accentComp.brighter(0.25f));
    splitStageBtn.setTooltip("Pin two modules side-by-side in the Hero Stage");
    splitStageBtn.onClick = [this]()
    {
        splitStageEnabled = splitStageBtn.getToggleState();
        syncStageVisibility();
        resized();
    };
    addAndMakeVisible(splitStageBtn);

    addAndMakeVisible(inputTrimKnob);
    addAndMakeVisible(outputTrimKnob);
    addAndMakeVisible(inputMeter);
    addAndMakeVisible(outputMeter);
    addAndMakeVisible(signalRail);
    addAndMakeVisible(quickMixStrip);

    // Instantiate all 8 Morphing Hero Stages
    stages[static_cast<size_t>(flux::ModuleId::Gate)]        = std::make_unique<flux::GateStage>(p);
    stages[static_cast<size_t>(flux::ModuleId::Eq)]          = std::make_unique<flux::EqStage>(p);
    stages[static_cast<size_t>(flux::ModuleId::FocusComp)]   = std::make_unique<flux::FocusCompStage>(p);
    stages[static_cast<size_t>(flux::ModuleId::GuitarAmp)]   = std::make_unique<flux::GuitarAmpStage>(p);
    stages[static_cast<size_t>(flux::ModuleId::DeEsser)]     = std::make_unique<flux::DeEsserStage>(p);
    stages[static_cast<size_t>(flux::ModuleId::TotalSteady)] = std::make_unique<flux::TotalSteadyStage>(p);
    stages[static_cast<size_t>(flux::ModuleId::EchoDelay)]   = std::make_unique<flux::EchoStage>(p);
    stages[static_cast<size_t>(flux::ModuleId::Reverb)]      = std::make_unique<flux::ReverbStage>(p);

    for (auto& st : stages)
        addChildComponent(*st);

    primaryStageId = processor.getSelectedModule();

    signalRail.onModuleSelected = [this](flux::ModuleId id)
    {
        if (id != primaryStageId)
            secondaryStageId = primaryStageId;
        primaryStageId = id;
        syncStageVisibility();
        resized();
    };
    signalRail.onRackChanged = [this]()
    {
        primaryStageId = processor.getSelectedModule();
        syncStageVisibility();
        signalRail.refresh();
        quickMixStrip.refresh();
        resized();
    };

    syncStageVisibility();

    setResizable(true, true);
    setResizeLimits(1040, 660, 1800, 1100);
    setSize(1240, 760);

    startTimerHz(45);
}

FluxRackAudioProcessorEditor::~FluxRackAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel(nullptr);
}

void FluxRackAudioProcessorEditor::syncStageVisibility()
{
    const auto rack = processor.getActiveRack();
    if (!processor.isModuleInRack(primaryStageId) && !rack.empty())
        primaryStageId = rack.front();

    if (secondaryStageId == primaryStageId || !processor.isModuleInRack(secondaryStageId))
    {
        for (auto m : rack)
        {
            if (m != primaryStageId) { secondaryStageId = m; break; }
        }
    }

    const bool showTwo = splitStageEnabled && (secondaryStageId != primaryStageId);
    for (int i = 0; i < flux::kNumModules; ++i)
    {
        const auto id = static_cast<flux::ModuleId>(i);
        const bool vis = (id == primaryStageId) || (showTwo && id == secondaryStageId);
        stages[static_cast<size_t>(i)]->setVisible(vis);
    }
}

void FluxRackAudioProcessorEditor::paint(juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    juce::ColourGradient bg(flux::Palette::bgPanel.darker(0.32f), b.getCentreX(), 0.0f,
                            flux::Palette::bgDeep, b.getCentreX(), b.getBottom(), false);
    g.setGradientFill(bg);
    g.fillRect(b);

    // Top Header Bar
    auto topBar = getLocalBounds().removeFromTop(60).toFloat();
    g.setColour(flux::Palette::bgPanel.darker(0.22f));
    g.fillRect(topBar);
    g.setColour(flux::Palette::borderSubtle);
    g.drawHorizontalLine(static_cast<int>(topBar.getBottom()) - 1, 0.0f, b.getWidth());

    // Brand Logo
    auto logo = topBar.reduced(14.0f, 6.0f).removeFromLeft(220.0f);
    g.setFont(juce::FontOptions(20.0f, juce::Font::bold));
    g.setColour(flux::Palette::textPrimary);
    g.drawText("FLUX", logo.withWidth(54.0f), juce::Justification::centredLeft);
    g.setColour(flux::Palette::accentComp);
    g.drawText("RACK", logo.withTrimmedLeft(51.0f).withWidth(60.0f), juce::Justification::centredLeft);
    g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
    g.setColour(flux::Palette::accentAmp);
    g.drawText("2.0", logo.withTrimmedLeft(112.0f).withWidth(32.0f), juce::Justification::centredLeft);

    g.setFont(juce::FontOptions(8.5f, juce::Font::bold));
    g.setColour(flux::Palette::textMuted);
    g.drawText("EXPANDABLE MODULAR STUDIO RACK", logo.withTrimmedTop(28.0f), juce::Justification::centredLeft);
}

void FluxRackAudioProcessorEditor::resized()
{
    auto area = getLocalBounds();

    // 1. Header Bar (60 px)
    auto hdr = area.removeFromTop(60).reduced(12, 4);
    hdr.removeFromLeft(220); // Logo

    auto trimBox = hdr.removeFromRight(132);
    inputTrimKnob.setBounds(trimBox.removeFromLeft(64));
    outputTrimKnob.setBounds(trimBox.reduced(2, 0));

    hdr.removeFromRight(10);
    splitStageBtn.setBounds(hdr.removeFromRight(106).withSizeKeepingCentre(106, 28));
    hdr.removeFromRight(10);
    presetBox.setBounds(hdr.removeFromRight(230).withSizeKeepingCentre(230, 28));

    auto body = area.reduced(10, 8);

    // 2. Left & Right Edge Stereo Meters
    inputMeter.setBounds(body.removeFromLeft(34));
    body.removeFromLeft(8);
    outputMeter.setBounds(body.removeFromRight(34));
    body.removeFromRight(8);

    // 3. Expandable Signal Rail (66 px)
    signalRail.setBounds(body.removeFromTop(66));
    body.removeFromTop(4);

    // 4. Bottom Quick Mix Strip (64 px)
    quickMixStrip.setBounds(body.removeFromBottom(64));
    body.removeFromBottom(8);

    // 5. Center Morphing Hero Stage (Full width OR 2-Module Split Stage!)
    const bool showTwo = splitStageEnabled && (secondaryStageId != primaryStageId);
    if (showTwo)
    {
        const int halfW = (body.getWidth() - 10) / 2;
        stages[static_cast<size_t>(primaryStageId)]->setBounds(body.removeFromLeft(halfW));
        body.removeFromLeft(10);
        stages[static_cast<size_t>(secondaryStageId)]->setBounds(body);
    }
    else
    {
        stages[static_cast<size_t>(primaryStageId)]->setBounds(body);
    }
}

void FluxRackAudioProcessorEditor::timerCallback()
{
    const auto& inM  = processor.getInputMeter();
    const auto& outM = processor.getOutputMeter();
    inputMeter.updateLevels(inM.peakL.load(), inM.peakR.load(), inM.rmsL.load(), inM.rmsR.load());
    outputMeter.updateLevels(outM.peakL.load(), outM.peakR.load(), outM.rmsL.load(), outM.rmsR.load());

    signalRail.refresh();
    quickMixStrip.refresh();

    if (stages[static_cast<size_t>(primaryStageId)]->isVisible())
        stages[static_cast<size_t>(primaryStageId)]->updateLiveVisuals();
    if (splitStageEnabled && secondaryStageId != primaryStageId
        && stages[static_cast<size_t>(secondaryStageId)]->isVisible())
        stages[static_cast<size_t>(secondaryStageId)]->updateLiveVisuals();
}
