#include "PluginProcessor.h"
#include "PluginEditor.h"

FluxRackAudioProcessor::FluxRackAudioProcessor()
    : AudioProcessor(BusesProperties()
                     .withInput("Input", juce::AudioChannelSet::stereo(), true)
                     .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "FluxRackState", flux::createParameterLayout())
{
    pInputGain    = apvts.getRawParameterValue(flux::ParamID::inputGain);
    pOutputGain   = apvts.getRawParameterValue(flux::ParamID::outputGain);

    pGateBypass   = apvts.getRawParameterValue(flux::ParamID::gateBypass);
    pGateThresh   = apvts.getRawParameterValue(flux::ParamID::gateThresh);
    pGateHyst     = apvts.getRawParameterValue(flux::ParamID::gateHyst);
    pGateAttack   = apvts.getRawParameterValue(flux::ParamID::gateAttack);
    pGateHold     = apvts.getRawParameterValue(flux::ParamID::gateHold);
    pGateRelease  = apvts.getRawParameterValue(flux::ParamID::gateRelease);
    pGateRange    = apvts.getRawParameterValue(flux::ParamID::gateRange);

    pCompBypass   = apvts.getRawParameterValue(flux::ParamID::compBypass);
    pCompThresh   = apvts.getRawParameterValue(flux::ParamID::compThresh);
    pCompRatio    = apvts.getRawParameterValue(flux::ParamID::compRatio);
    pCompKnee     = apvts.getRawParameterValue(flux::ParamID::compKnee);
    pCompAttack   = apvts.getRawParameterValue(flux::ParamID::compAttack);
    pCompRelease  = apvts.getRawParameterValue(flux::ParamID::compRelease);
    pCompMakeup   = apvts.getRawParameterValue(flux::ParamID::compMakeup);
    pCompMix      = apvts.getRawParameterValue(flux::ParamID::compMix);
    pCompLowFreq  = apvts.getRawParameterValue(flux::ParamID::compLowFreq);
    pCompHighFreq = apvts.getRawParameterValue(flux::ParamID::compHighFreq);
    pCompBandSolo = apvts.getRawParameterValue(flux::ParamID::compBandSolo);

    pTotalBypass  = apvts.getRawParameterValue(flux::ParamID::totalBypass);
    pTotalSteady  = apvts.getRawParameterValue(flux::ParamID::totalSteady);
    pTotalDrive   = apvts.getRawParameterValue(flux::ParamID::totalDrive);
    pTotalCeiling = apvts.getRawParameterValue(flux::ParamID::totalCeiling);
    pTotalRelease = apvts.getRawParameterValue(flux::ParamID::totalRelease);

    pEchoBypass   = apvts.getRawParameterValue(flux::ParamID::echoBypass);
    pEchoSync     = apvts.getRawParameterValue(flux::ParamID::echoSync);
    pEchoTimeMs   = apvts.getRawParameterValue(flux::ParamID::echoTimeMs);
    pEchoSyncDiv  = apvts.getRawParameterValue(flux::ParamID::echoSyncDiv);
    pEchoFeedback = apvts.getRawParameterValue(flux::ParamID::echoFeedback);
    pEchoMix      = apvts.getRawParameterValue(flux::ParamID::echoMix);
    pEchoPingPong = apvts.getRawParameterValue(flux::ParamID::echoPingPong);
    pEchoLowCut   = apvts.getRawParameterValue(flux::ParamID::echoLowCut);
    pEchoHighCut  = apvts.getRawParameterValue(flux::ParamID::echoHighCut);
    pEchoDuck     = apvts.getRawParameterValue(flux::ParamID::echoDuck);
}

FluxRackAudioProcessor::~FluxRackAudioProcessor() = default;

const juce::String FluxRackAudioProcessor::getName() const { return JucePlugin_Name; }
bool FluxRackAudioProcessor::acceptsMidi() const  { return false; }
bool FluxRackAudioProcessor::producesMidi() const { return false; }
bool FluxRackAudioProcessor::isMidiEffect() const { return false; }
double FluxRackAudioProcessor::getTailLengthSeconds() const { return 2.5; }

int FluxRackAudioProcessor::getNumPrograms()
{
    return static_cast<int>(flux::getFactoryPresets().size());
}

int FluxRackAudioProcessor::getCurrentProgram()
{
    return currentPresetIndex.load(std::memory_order_relaxed);
}

void FluxRackAudioProcessor::setCurrentProgram(int index)
{
    applyFactoryPreset(index);
}

const juce::String FluxRackAudioProcessor::getProgramName(int index)
{
    const auto& presets = flux::getFactoryPresets();
    if (index >= 0 && index < static_cast<int>(presets.size()))
        return presets[static_cast<size_t>(index)].name;
    return "Init";
}

void FluxRackAudioProcessor::changeProgramName(int, const juce::String&) {}

void FluxRackAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    currentSampleRate.store(sampleRate, std::memory_order_relaxed);
    const int numCh = juce::jmax(1, getTotalNumOutputChannels());

    gateModule.prepare(sampleRate, samplesPerBlock, numCh);
    compModule.prepare(sampleRate, samplesPerBlock, numCh);
    totalModule.prepare(sampleRate, samplesPerBlock, numCh);
    echoModule.prepare(sampleRate, samplesPerBlock, numCh);

    smoothedInGain.reset(sampleRate, 0.02);
    smoothedOutGain.reset(sampleRate, 0.02);
    smoothedInGain.setCurrentAndTargetValue(flux::dbToLinearSafe(pInputGain->load()));
    smoothedOutGain.setCurrentAndTargetValue(flux::dbToLinearSafe(pOutputGain->load()));

    setLatencySamples(totalModule.getLatencySamples());
}

void FluxRackAudioProcessor::releaseResources()
{
    gateModule.reset();
    compModule.reset();
    totalModule.reset();
    echoModule.reset();
}

bool FluxRackAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto& mainOut = layouts.getMainOutputChannelSet();
    if (mainOut != juce::AudioChannelSet::mono() && mainOut != juce::AudioChannelSet::stereo())
        return false;

    if (mainOut != layouts.getMainInputChannelSet())
        return false;

    return true;
}

std::array<int, 4> FluxRackAudioProcessor::getChainOrder() const noexcept
{
    return {
        chainOrder[0].load(std::memory_order_relaxed),
        chainOrder[1].load(std::memory_order_relaxed),
        chainOrder[2].load(std::memory_order_relaxed),
        chainOrder[3].load(std::memory_order_relaxed)
    };
}

void FluxRackAudioProcessor::setChainOrder(const std::array<int, 4>& order) noexcept
{
    // Validate permutation of {0, 1, 2, 3}
    std::array<bool, 4> seen { false, false, false, false };
    for (int v : order)
    {
        if (v < 0 || v > 3 || seen[static_cast<size_t>(v)])
            return;
        seen[static_cast<size_t>(v)] = true;
    }
    for (size_t i = 0; i < 4; ++i)
        chainOrder[i].store(order[i], std::memory_order_relaxed);
}

void FluxRackAudioProcessor::moveModuleInChain(flux::ModuleId mod, int delta) noexcept
{
    auto order = getChainOrder();
    const int target = static_cast<int>(mod);
    int pos = -1;
    for (int i = 0; i < 4; ++i)
    {
        if (order[static_cast<size_t>(i)] == target)
        {
            pos = i;
            break;
        }
    }
    if (pos < 0)
        return;

    const int newPos = juce::jlimit(0, 3, pos + delta);
    if (newPos != pos)
    {
        std::swap(order[static_cast<size_t>(pos)], order[static_cast<size_t>(newPos)]);
        setChainOrder(order);
    }
}

void FluxRackAudioProcessor::applyFactoryPreset(int presetIndex)
{
    const auto& presets = flux::getFactoryPresets();
    if (presetIndex < 0 || presetIndex >= static_cast<int>(presets.size()))
        return;

    const auto& preset = presets[static_cast<size_t>(presetIndex)];
    for (const auto& [paramId, value] : preset.values)
    {
        if (auto* param = apvts.getParameter(paramId))
        {
            param->setValueNotifyingHost(param->convertTo0to1(value));
        }
    }
    setChainOrder(preset.chainOrder);
    currentPresetIndex.store(presetIndex, std::memory_order_relaxed);
}

void FluxRackAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused(midiMessages);
    juce::ScopedNoDenormals noDenormals;

    const int totalNumInputChannels  = getTotalNumInputChannels();
    const int totalNumOutputChannels = getTotalNumOutputChannels();
    const int numSamples = buffer.getNumSamples();

    for (int i = totalNumInputChannels; i < totalNumOutputChannels; ++i)
        buffer.clear(i, 0, numSamples);

    if (numSamples <= 0)
        return;

    // Query host tempo if available
    double hostBpm = 120.0;
    if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition())
        {
            if (auto bpm = pos->getBpm())
            {
                if (*bpm > 10.0 && *bpm < 400.0)
                    hostBpm = *bpm;
            }
        }
    }
    lastHostBpm.store(hostBpm, std::memory_order_relaxed);

    // Input gain trim
    smoothedInGain.setTargetValue(flux::dbToLinearSafe(pInputGain->load()));
    for (int i = 0; i < numSamples; ++i)
    {
        const float g = smoothedInGain.getNextValue();
        for (int ch = 0; ch < totalNumOutputChannels; ++ch)
            buffer.setSample(ch, i, buffer.getSample(ch, i) * g);
    }

    inputMeter.updateFromBlock(buffer);

    // Snapshot parameters for each module
    flux::NoiseGateModule::Params gateP;
    gateP.bypass    = pGateBypass->load() > 0.5f;
    gateP.threshDb  = pGateThresh->load();
    gateP.hystDb    = pGateHyst->load();
    gateP.attackMs  = pGateAttack->load();
    gateP.holdMs    = pGateHold->load();
    gateP.releaseMs = pGateRelease->load();
    gateP.rangeDb   = pGateRange->load();

    flux::FocusCompModule::Params compP;
    compP.bypass    = pCompBypass->load() > 0.5f;
    compP.threshDb  = pCompThresh->load();
    compP.ratio     = pCompRatio->load();
    compP.kneeDb    = pCompKnee->load();
    compP.attackMs  = pCompAttack->load();
    compP.releaseMs = pCompRelease->load();
    compP.makeupDb  = pCompMakeup->load();
    compP.mixPct    = pCompMix->load();
    compP.lowFreq   = pCompLowFreq->load();
    compP.highFreq  = pCompHighFreq->load();
    compP.bandSolo  = pCompBandSolo->load() > 0.5f;

    flux::TotalLevelerModule::Params totalP;
    totalP.bypass    = pTotalBypass->load() > 0.5f;
    totalP.steadyPct = pTotalSteady->load();
    totalP.driveDb   = pTotalDrive->load();
    totalP.ceilingDb = pTotalCeiling->load();
    totalP.releaseMs = pTotalRelease->load();

    flux::EchoDelayModule::Params echoP;
    echoP.bypass      = pEchoBypass->load() > 0.5f;
    echoP.tempoSync   = pEchoSync->load() > 0.5f;
    echoP.timeMs      = pEchoTimeMs->load();
    echoP.syncDivIdx  = static_cast<int>(std::round(pEchoSyncDiv->load()));
    echoP.hostBpm     = hostBpm;
    echoP.feedbackPct = pEchoFeedback->load();
    echoP.mixPct      = pEchoMix->load();
    echoP.pingPong    = pEchoPingPong->load() > 0.5f;
    echoP.lowCutHz    = pEchoLowCut->load();
    echoP.highCutHz   = pEchoHighCut->load();
    echoP.duckPct     = pEchoDuck->load();

    // Process modules in user's chosen signal chain order
    const auto order = getChainOrder();
    for (int slot = 0; slot < 4; ++slot)
    {
        switch (static_cast<flux::ModuleId>(order[static_cast<size_t>(slot)]))
        {
            case flux::ModuleId::Gate:
                gateModule.process(buffer, gateP);
                break;
            case flux::ModuleId::FocusComp:
                compModule.process(buffer, compP);
                break;
            case flux::ModuleId::TotalSteady:
                totalModule.process(buffer, totalP);
                break;
            case flux::ModuleId::EchoDelay:
                echoModule.process(buffer, echoP);
                break;
        }
    }

    // Output gain trim + safety NaN/Inf guard
    smoothedOutGain.setTargetValue(flux::dbToLinearSafe(pOutputGain->load()));
    for (int i = 0; i < numSamples; ++i)
    {
        const float g = smoothedOutGain.getNextValue();
        for (int ch = 0; ch < totalNumOutputChannels; ++ch)
        {
            float s = buffer.getSample(ch, i) * g;
            if (!std::isfinite(s)) s = 0.0f;
            buffer.setSample(ch, i, s);
        }
    }

    outputMeter.updateFromBlock(buffer);
}

bool FluxRackAudioProcessor::hasEditor() const { return true; }

juce::AudioProcessorEditor* FluxRackAudioProcessor::createEditor()
{
    return new FluxRackAudioProcessorEditor(*this);
}

void FluxRackAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    const auto order = getChainOrder();
    state.setProperty("chain0", order[0], nullptr);
    state.setProperty("chain1", order[1], nullptr);
    state.setProperty("chain2", order[2], nullptr);
    state.setProperty("chain3", order[3], nullptr);

    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void FluxRackAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName(apvts.state.getType()))
    {
        auto tree = juce::ValueTree::fromXml(*xmlState);
        if (tree.hasProperty("chain0") && tree.hasProperty("chain1")
            && tree.hasProperty("chain2") && tree.hasProperty("chain3"))
        {
            setChainOrder({
                static_cast<int>(tree.getProperty("chain0")),
                static_cast<int>(tree.getProperty("chain1")),
                static_cast<int>(tree.getProperty("chain2")),
                static_cast<int>(tree.getProperty("chain3"))
            });
        }
        apvts.replaceState(tree);
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new FluxRackAudioProcessor();
}
