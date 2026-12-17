#include "PluginEditor.h"

FluxRackAudioProcessorEditor::FluxRackAudioProcessorEditor(FluxRackAudioProcessor& p)
    : AudioProcessorEditor(&p),
      processor(p),
      signalChainBar(p),
      inputTrimKnob(p.getAPVTS(), flux::ParamID::inputGain, "IN GAIN", flux::Palette::textPrimary),
      outputTrimKnob(p.getAPVTS(), flux::ParamID::outputGain, "OUT GAIN", flux::Palette::textPrimary),
      compVisualWindow(p),
      gatePanel(p),
      compPanel(p),
      totalPanel(p),
      echoPanel(p)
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
            signalChainBar.repaint();
        }
    };
    addAndMakeVisible(presetBox);
    addAndMakeVisible(signalChainBar);
    addAndMakeVisible(inputTrimKnob);
    addAndMakeVisible(outputTrimKnob);

    addAndMakeVisible(inputMeter);
    addAndMakeVisible(outputMeter);
    addAndMakeVisible(compVisualWindow);

    addAndMakeVisible(gatePanel);
    addAndMakeVisible(compPanel);
    addAndMakeVisible(totalPanel);
    addAndMakeVisible(echoPanel);

    setResizable(true, true);
    setResizeLimits(1000, 660, 1760, 1100);
    setSize(1200, 760);

    startTimerHz(45);
}

FluxRackAudioProcessorEditor::~FluxRackAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel(nullptr);
}

void FluxRackAudioProcessorEditor::paint(juce::Graphics& g)
{
    // Deep dark studio background with subtle radial sheen
    auto b = getLocalBounds().toFloat();
    juce::ColourGradient bg(flux::Palette::bgPanel.darker(0.35f), b.getCentreX(), 0.0f,
                            flux::Palette::bgDeep, b.getCentreX(), b.getBottom(), false);
    g.setGradientFill(bg);
    g.fillRect(b);

    // Top header strip background
    auto topBar = getLocalBounds().removeFromTop(68).toFloat();
    g.setColour(flux::Palette::bgPanel.darker(0.25f));
    g.fillRect(topBar);
    g.setColour(flux::Palette::borderSubtle);
    g.drawHorizontalLine(static_cast<int>(topBar.getBottom()) - 1, 0.0f, b.getWidth());

    // Brand Logo (top-left)
    auto logoArea = topBar.reduced(14.0f, 8.0f).removeFromLeft(190.0f);
    g.setFont(juce::FontOptions(20.0f, juce::Font::bold));
    g.setColour(flux::Palette::textPrimary);
    g.drawText("FLUX", logoArea.withWidth(56.0f), juce::Justification::centredLeft);
    g.setColour(flux::Palette::accentComp);
    g.drawText("RACK", logoArea.withTrimmedLeft(52.0f), juce::Justification::centredLeft);

    g.setFont(juce::FontOptions(9.0f, juce::Font::bold));
    g.setColour(flux::Palette::textMuted);
    g.drawText("MODULAR DYNAMICS & SPACE", logoArea.withTrimmedTop(26.0f), juce::Justification::centredLeft);

    // Subtle chain label above SignalChainBar
    auto chainLbl = signalChainBar.getBounds().toFloat().translated(0.0f, -13.0f).withHeight(12.0f);
    g.setFont(juce::FontOptions(8.5f, juce::Font::bold));
    g.setColour(flux::Palette::textDim);
    g.drawText("SIGNAL CHAIN ORDER  (Click < > to reorder modules)", chainLbl, juce::Justification::centred);
}

void FluxRackAudioProcessorEditor::resized()
{
    auto area = getLocalBounds();

    // Top Header Bar (68 px)
    auto header = area.removeFromTop(68).reduced(12, 4);
    header.removeFromLeft(194); // Reserved for FLUXRACK logo

    auto rightTrim = header.removeFromRight(136);
    inputTrimKnob.setBounds(rightTrim.removeFromLeft(66));
    outputTrimKnob.setBounds(rightTrim.reduced(2, 0));

    header.removeFromRight(10);
    presetBox.setBounds(header.removeFromRight(185).withSizeKeepingCentre(185, 28));

    header.removeFromRight(12);
    signalChainBar.setBounds(header.withTrimmedTop(14).reduced(2, 4));

    // Main Content Area
    auto mainArea = area.reduced(10, 10);

    // Left & Right Stereo Edge Meters
    inputMeter.setBounds(mainArea.removeFromLeft(36));
    mainArea.removeFromLeft(8);
    outputMeter.setBounds(mainArea.removeFromRight(36));
    mainArea.removeFromRight(8);

    // Top half: Centerpiece Visual Compressor Window (~46% height)
    const int visHeight = juce::jmax(230, static_cast<int>(mainArea.getHeight() * 0.46f));
    compVisualWindow.setBounds(mainArea.removeFromTop(visHeight));
    mainArea.removeFromTop(10);

    // Bottom half: 4 Modular Cards side-by-side
    const int gap = 10;
    const int totalGaps = gap * 3;
    const int availW = mainArea.getWidth() - totalGaps;

    // Slight weight toward Focus Comp (7 knobs) and Echo Delay (6 knobs + tap display)
    const int wGate  = static_cast<int>(availW * 0.24f);
    const int wComp  = static_cast<int>(availW * 0.27f);
    const int wTotal = static_cast<int>(availW * 0.22f);

    gatePanel.setBounds(mainArea.removeFromLeft(wGate));
    mainArea.removeFromLeft(gap);
    compPanel.setBounds(mainArea.removeFromLeft(wComp));
    mainArea.removeFromLeft(gap);
    totalPanel.setBounds(mainArea.removeFromLeft(wTotal));
    mainArea.removeFromLeft(gap);
    echoPanel.setBounds(mainArea);
}

void FluxRackAudioProcessorEditor::timerCallback()
{
    const auto& inM  = processor.getInputMeter();
    const auto& outM = processor.getOutputMeter();

    inputMeter.updateLevels(inM.peakL.load(), inM.peakR.load(), inM.rmsL.load(), inM.rmsR.load());
    outputMeter.updateLevels(outM.peakL.load(), outM.peakR.load(), outM.rmsL.load(), outM.rmsR.load());

    compVisualWindow.updateFromAudio();
    gatePanel.updateMeters();
    compPanel.updateMeters();
    totalPanel.updateMeters();
    echoPanel.updateMeters();
    signalChainBar.repaint();
}
