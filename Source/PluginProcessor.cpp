#include "PluginProcessor.h"
#include "PluginEditor.h"

FluxRackAudioProcessor::FluxRackAudioProcessor()
    : AudioProcessor(BusesProperties()
                     .withInput("Input", juce::AudioChannelSet::stereo(), true)
                     .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "FluxRackState", flux::createParameterLayout())
{
    pInputGain   = apvts.getRawParameterValue(flux::ParamID::inputGain);
    pOutputGain  = apvts.getRawParameterValue(flux::ParamID::outputGain);

    pGateBypass  = apvts.getRawParameterValue(flux::ParamID::gateBypass);
    pGateThresh  = apvts.getRawParameterValue(flux::ParamID::gateThresh);
    pGateHyst    = apvts.getRawParameterValue(flux::ParamID::gateHyst);
    pGateAttack  = apvts.getRawParameterValue(flux::ParamID::gateAttack);
    pGateHold    = apvts.getRawParameterValue(flux::ParamID::gateHold);
    pGateRelease = apvts.getRawParameterValue(flux::ParamID::gateRelease);
    pGateRange   = apvts.getRawParameterValue(flux::ParamID::gateRange);

    pEqBypass = apvts.getRawParameterValue(flux::ParamID::eqBypass);
    pEqHpf    = apvts.getRawParameterValue(flux::ParamID::eqHpfFreq);
    pEqLowF   = apvts.getRawParameterValue(flux::ParamID::eqLowFreq);
    pEqLowG   = apvts.getRawParameterValue(flux::ParamID::eqLowGain);
    pEqM1F    = apvts.getRawParameterValue(flux::ParamID::eqMid1Freq);
    pEqM1G    = apvts.getRawParameterValue(flux::ParamID::eqMid1Gain);
    pEqM1Q    = apvts.getRawParameterValue(flux::ParamID::eqMid1Q);
    pEqM2F    = apvts.getRawParameterValue(flux::ParamID::eqMid2Freq);
    pEqM2G    = apvts.getRawParameterValue(flux::ParamID::eqMid2Gain);
    pEqM2Q    = apvts.getRawParameterValue(flux::ParamID::eqMid2Q);
    pEqHiF    = apvts.getRawParameterValue(flux::ParamID::eqHighFreq);
    pEqHiG    = apvts.getRawParameterValue(flux::ParamID::eqHighGain);

    pCompBypass  = apvts.getRawParameterValue(flux::ParamID::compBypass);
    pCompThresh  = apvts.getRawParameterValue(flux::ParamID::compThresh);
    pCompRatio   = apvts.getRawParameterValue(flux::ParamID::compRatio);
    pCompKnee    = apvts.getRawParameterValue(flux::ParamID::compKnee);
    pCompAttack  = apvts.getRawParameterValue(flux::ParamID::compAttack);
    pCompRelease = apvts.getRawParameterValue(flux::ParamID::compRelease);
    pCompMakeup  = apvts.getRawParameterValue(flux::ParamID::compMakeup);
    pCompMix     = apvts.getRawParameterValue(flux::ParamID::compMix);
    pCompLowF    = apvts.getRawParameterValue(flux::ParamID::compLowFreq);
    pCompHighF   = apvts.getRawParameterValue(flux::ParamID::compHighFreq);
    pCompSolo    = apvts.getRawParameterValue(flux::ParamID::compBandSolo);

    pAmpBypass = apvts.getRawParameterValue(flux::ParamID::ampBypass);
    pAmpModel  = apvts.getRawParameterValue(flux::ParamID::ampModel);
    pAmpTight  = apvts.getRawParameterValue(flux::ParamID::ampTight);
    pAmpGain   = apvts.getRawParameterValue(flux::ParamID::ampGain);
    pAmpBass   = apvts.getRawParameterValue(flux::ParamID::ampBass);
    pAmpMid    = apvts.getRawParameterValue(flux::ParamID::ampMid);
    pAmpTreble = apvts.getRawParameterValue(flux::ParamID::ampTreble);
    pAmpPres   = apvts.getRawParameterValue(flux::ParamID::ampPresence);
    pAmpSag    = apvts.getRawParameterValue(flux::ParamID::ampSag);
    pAmpCab    = apvts.getRawParameterValue(flux::ParamID::ampCabType);
    pAmpMaster = apvts.getRawParameterValue(flux::ParamID::ampMaster);
    pAmpMix    = apvts.getRawParameterValue(flux::ParamID::ampMix);

    pDeBypass = apvts.getRawParameterValue(flux::ParamID::deessBypass);
    pDeFreq   = apvts.getRawParameterValue(flux::ParamID::deessFreq);
    pDeThresh = apvts.getRawParameterValue(flux::ParamID::deessThresh);
    pDeRange  = apvts.getRawParameterValue(flux::ParamID::deessRange);
    pDeListen = apvts.getRawParameterValue(flux::ParamID::deessListen);

    pTotalBypass  = apvts.getRawParameterValue(flux::ParamID::totalBypass);
    pTotalSteady  = apvts.getRawParameterValue(flux::ParamID::totalSteady);
    pTotalDrive   = apvts.getRawParameterValue(flux::ParamID::totalDrive);
    pTotalCeiling = apvts.getRawParameterValue(flux::ParamID::totalCeiling);
    pTotalRelease = apvts.getRawParameterValue(flux::ParamID::totalRelease);

    pEchoBypass  = apvts.getRawParameterValue(flux::ParamID::echoBypass);
    pEchoSync    = apvts.getRawParameterValue(flux::ParamID::echoSync);
    pEchoTimeMs  = apvts.getRawParameterValue(flux::ParamID::echoTimeMs);
    pEchoSyncDiv = apvts.getRawParameterValue(flux::ParamID::echoSyncDiv);
    pEchoFb      = apvts.getRawParameterValue(flux::ParamID::echoFeedback);
    pEchoMix     = apvts.getRawParameterValue(flux::ParamID::echoMix);
    pEchoPP      = apvts.getRawParameterValue(flux::ParamID::echoPingPong);
    pEchoLoCut   = apvts.getRawParameterValue(flux::ParamID::echoLowCut);
    pEchoHiCut   = apvts.getRawParameterValue(flux::ParamID::echoHighCut);
    pEchoDuck    = apvts.getRawParameterValue(flux::ParamID::echoDuck);

    pRevBypass = apvts.getRawParameterValue(flux::ParamID::revBypass);
    pRevMode   = apvts.getRawParameterValue(flux::ParamID::revMode);
    pRevDecay  = apvts.getRawParameterValue(flux::ParamID::revDecay);
    pRevPre    = apvts.getRawParameterValue(flux::ParamID::revPreDelay);
    pRevDamp   = apvts.getRawParameterValue(flux::ParamID::revDamping);
    pRevLoCut  = apvts.getRawParameterValue(flux::ParamID::revLowCut);
    pRevWidth  = apvts.getRawParameterValue(flux::ParamID::revWidth);
    pRevDuck   = apvts.getRawParameterValue(flux::ParamID::revDuck);
    pRevMix    = apvts.getRawParameterValue(flux::ParamID::revMix);

    // Default active rack: Vocal Chain Pro
    applyFactoryPreset(0);
}

FluxRackAudioProcessor::~FluxRackAudioProcessor() = default;

const juce::String FluxRackAudioProcessor::getName() const { return JucePlugin_Name; }
bool FluxRackAudioProcessor::acceptsMidi() const  { return false; }
bool FluxRackAudioProcessor::producesMidi() const { return false; }
bool FluxRackAudioProcessor::isMidiEffect() const { return false; }
double FluxRackAudioProcessor::getTailLengthSeconds() const { return 4.0; }

int FluxRackAudioProcessor::getNumPrograms() { return static_cast<int>(flux::getFactoryPresets().size()); }
int FluxRackAudioProcessor::getCurrentProgram() { return currentPresetIndex.load(std::memory_order_relaxed); }
void FluxRackAudioProcessor::setCurrentProgram(int index) { applyFactoryPreset(index); }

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
    eqModule.prepare(sampleRate, samplesPerBlock, numCh);
    compModule.prepare(sampleRate, samplesPerBlock, numCh);
    ampModule.prepare(sampleRate, samplesPerBlock, numCh);
    deEssModule.prepare(sampleRate, samplesPerBlock, numCh);
    totalModule.prepare(sampleRate, samplesPerBlock, numCh);
    echoModule.prepare(sampleRate, samplesPerBlock, numCh);
    revModule.prepare(sampleRate, samplesPerBlock, numCh);

    smoothedInGain.reset(sampleRate, 0.02);
    smoothedOutGain.reset(sampleRate, 0.02);
    smoothedInGain.setCurrentAndTargetValue(flux::dbToLinearSafe(pInputGain->load()));
    smoothedOutGain.setCurrentAndTargetValue(flux::dbToLinearSafe(pOutputGain->load()));

    setLatencySamples(totalModule.getLatencySamples());
}

void FluxRackAudioProcessor::releaseResources()
{
    gateModule.reset();
    eqModule.reset();
    compModule.reset();
    ampModule.reset();
    deEssModule.reset();
    totalModule.reset();
    echoModule.reset();
    revModule.reset();
}

bool FluxRackAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto& mainOut = layouts.getMainOutputChannelSet();
    if (mainOut != juce::AudioChannelSet::mono() && mainOut != juce::AudioChannelSet::stereo())
        return false;
    return (mainOut == layouts.getMainInputChannelSet());
}

std::vector<flux::ModuleId> FluxRackAudioProcessor::getActiveRack() const
{
    const int n = juce::jlimit(0, flux::kNumModules, rackCount.load(std::memory_order_acquire));
    std::vector<flux::ModuleId> res;
    res.reserve(static_cast<size_t>(n));
    for (int i = 0; i < n; ++i)
        res.push_back(static_cast<flux::ModuleId>(rackSlots[static_cast<size_t>(i)].load(std::memory_order_relaxed)));
    return res;
}

void FluxRackAudioProcessor::setActiveRack(const std::vector<flux::ModuleId>& modules)
{
    std::array<bool, flux::kNumModules> seen {};
    int count = 0;
    for (auto m : modules)
    {
        const int idx = static_cast<int>(m);
        if (idx >= 0 && idx < flux::kNumModules && !seen[static_cast<size_t>(idx)])
        {
            seen[static_cast<size_t>(idx)] = true;
            rackSlots[static_cast<size_t>(count++)].store(idx, std::memory_order_relaxed);
        }
    }
    if (count == 0)
    {
        rackSlots[0].store(static_cast<int>(flux::ModuleId::FocusComp), std::memory_order_relaxed);
        count = 1;
    }
    rackCount.store(count, std::memory_order_release);

    // Ensure selectedModule is inside active rack
    if (!isModuleInRack(getSelectedModule()))
        setSelectedModule(static_cast<flux::ModuleId>(rackSlots[0].load(std::memory_order_relaxed)));

    rackRevision.fetch_add(1, std::memory_order_relaxed);
}

bool FluxRackAudioProcessor::isModuleInRack(flux::ModuleId id) const
{
    const auto list = getActiveRack();
    return std::find(list.begin(), list.end(), id) != list.end();
}

void FluxRackAudioProcessor::addModuleToRack(flux::ModuleId id)
{
    auto list = getActiveRack();
    if (std::find(list.begin(), list.end(), id) != list.end())
    {
        setSelectedModule(id);
        return;
    }
    list.push_back(id);
    setActiveRack(list);
    setSelectedModule(id);
    // Automatically un-bypass when freshly added
    if (auto* p = apvts.getParameter(flux::getModuleBypassParamId(id)))
        p->setValueNotifyingHost(0.0f);
}

void FluxRackAudioProcessor::removeModuleFromRack(flux::ModuleId id)
{
    auto list = getActiveRack();
    if (list.size() <= 1) return; // Always keep at least 1 module in rack
    list.erase(std::remove(list.begin(), list.end(), id), list.end());
    setActiveRack(list);
}

void FluxRackAudioProcessor::moveModuleInRack(flux::ModuleId id, int delta)
{
    auto list = getActiveRack();
    auto it = std::find(list.begin(), list.end(), id);
    if (it == list.end()) return;
    const int pos = static_cast<int>(std::distance(list.begin(), it));
    const int newPos = juce::jlimit(0, static_cast<int>(list.size()) - 1, pos + delta);
    if (newPos != pos)
    {
        std::swap(list[static_cast<size_t>(pos)], list[static_cast<size_t>(newPos)]);
        setActiveRack(list);
    }
}

bool FluxRackAudioProcessor::loadCustomNamModel(const juce::File& namFile)
{
    if (!ampModule.loadNamModelFile(namFile))
        return false;
    if (auto* p = apvts.getParameter(flux::ParamID::ampModel))
        p->setValueNotifyingHost(p->convertTo0to1(0.0f)); // Switch automatically to NAM Neural Capture (.nam)!
    if (auto* g = apvts.getParameter(flux::ParamID::ampGain))
        g->setValueNotifyingHost(g->convertTo0to1(50.0f)); // Reset Input Drive to calibrated 0 dB (50%)!
    return true;
}

void FluxRackAudioProcessor::clearCustomNamModel()
{
    ampModule.clearNamModel();
}

bool FluxRackAudioProcessor::loadCustomAmpIr(const juce::File& irFile)
{
    if (!ampModule.loadCustomIrFile(irFile))
        return false;
    if (auto* p = apvts.getParameter(flux::ParamID::ampCabType))
        p->setValueNotifyingHost(p->convertTo0to1(4.0f)); // Switch to Custom WAV IR
    return true;
}

void FluxRackAudioProcessor::switchABSlot(int targetSlot)
{
    const int cur = activeABSlot.load(std::memory_order_relaxed);
    const int dst = juce::jlimit(0, 1, targetSlot);
    if (cur == dst) return;

    abSnapshots[cur] = captureFullStateTree();
    abInitialized[cur] = true;

    if (abInitialized[dst])
        applyFullStateTree(abSnapshots[dst]);
    else
    {
        abSnapshots[dst] = abSnapshots[cur].createCopy();
        abInitialized[dst] = true;
    }

    activeABSlot.store(dst, std::memory_order_relaxed);
    rackRevision.fetch_add(1, std::memory_order_relaxed);
}

void FluxRackAudioProcessor::copyAtoB()
{
    const int cur = activeABSlot.load(std::memory_order_relaxed);
    const int other = 1 - cur;
    abSnapshots[other] = captureFullStateTree();
    abInitialized[other] = true;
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
            param->setValueNotifyingHost(param->convertTo0to1(value));
    }
    setActiveRack(preset.rackOrder);
    setSelectedModule(preset.defaultSelected);
    currentPresetIndex.store(presetIndex, std::memory_order_relaxed);
}

void FluxRackAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused(midiMessages);
    juce::ScopedNoDenormals noDenormals;

    const int totalIn  = getTotalNumInputChannels();
    const int totalOut = getTotalNumOutputChannels();
    const int numSamples = buffer.getNumSamples();

    for (int i = totalIn; i < totalOut; ++i)
        buffer.clear(i, 0, numSamples);
    if (numSamples <= 0)
        return;

    // Query host BPM
    double hostBpm = 120.0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto bpm = pos->getBpm())
                if (*bpm > 10.0 && *bpm < 400.0)
                    hostBpm = *bpm;
    lastHostBpm.store(hostBpm, std::memory_order_relaxed);

    // Input trim
    smoothedInGain.setTargetValue(flux::dbToLinearSafe(pInputGain->load()));
    for (int i = 0; i < numSamples; ++i)
    {
        const float g = smoothedInGain.getNextValue();
        for (int ch = 0; ch < totalOut; ++ch)
            buffer.setSample(ch, i, buffer.getSample(ch, i) * g);
    }
    inputMeter.updateFromBlock(buffer);

    // Process ONLY the active modules in the user's chosen dynamic rack order!
    const int count = juce::jlimit(0, flux::kNumModules, rackCount.load(std::memory_order_acquire));
    for (int slot = 0; slot < count; ++slot)
    {
        const auto mod = static_cast<flux::ModuleId>(rackSlots[static_cast<size_t>(slot)].load(std::memory_order_relaxed));
        switch (mod)
        {
            case flux::ModuleId::Gate:
            {
                flux::NoiseGateModule::Params p {
                    pGateBypass->load() > 0.5f, pGateThresh->load(), pGateHyst->load(),
                    pGateAttack->load(), pGateHold->load(), pGateRelease->load(), pGateRange->load()
                };
                gateModule.process(buffer, p);
                break;
            }
            case flux::ModuleId::Eq:
            {
                flux::ParametricEqModule::Params p {
                    pEqBypass->load() > 0.5f, pEqHpf->load(), pEqLowF->load(), pEqLowG->load(),
                    pEqM1F->load(), pEqM1G->load(), pEqM1Q->load(),
                    pEqM2F->load(), pEqM2G->load(), pEqM2Q->load(),
                    pEqHiF->load(), pEqHiG->load()
                };
                eqModule.process(buffer, p);
                break;
            }
            case flux::ModuleId::FocusComp:
            {
                flux::FocusCompModule::Params p {
                    pCompBypass->load() > 0.5f, pCompThresh->load(), pCompRatio->load(), pCompKnee->load(),
                    pCompAttack->load(), pCompRelease->load(), pCompMakeup->load(), pCompMix->load(),
                    pCompLowF->load(), pCompHighF->load(), pCompSolo->load() > 0.5f
                };
                compModule.process(buffer, p);
                break;
            }
            case flux::ModuleId::GuitarAmp:
            {
                flux::GuitarAmpModule::Params p {
                    pAmpBypass->load() > 0.5f, static_cast<int>(std::round(pAmpModel->load())),
                    pAmpTight->load(), pAmpGain->load(), pAmpBass->load(), pAmpMid->load(),
                    pAmpTreble->load(), pAmpPres->load(), pAmpSag->load(),
                    static_cast<int>(std::round(pAmpCab->load())), pAmpMaster->load(), pAmpMix->load()
                };
                ampModule.process(buffer, p);
                break;
            }
            case flux::ModuleId::DeEsser:
            {
                flux::DeEsserModule::Params p {
                    pDeBypass->load() > 0.5f, pDeFreq->load(), pDeThresh->load(), pDeRange->load(), pDeListen->load() > 0.5f
                };
                deEssModule.process(buffer, p);
                break;
            }
            case flux::ModuleId::TotalSteady:
            {
                flux::TotalLevelerModule::Params p {
                    pTotalBypass->load() > 0.5f, pTotalSteady->load(), pTotalDrive->load(),
                    pTotalCeiling->load(), pTotalRelease->load()
                };
                totalModule.process(buffer, p);
                break;
            }
            case flux::ModuleId::EchoDelay:
            {
                flux::EchoDelayModule::Params p {
                    pEchoBypass->load() > 0.5f, pEchoSync->load() > 0.5f, pEchoTimeMs->load(),
                    static_cast<int>(std::round(pEchoSyncDiv->load())), hostBpm,
                    pEchoFb->load(), pEchoMix->load(), pEchoPP->load() > 0.5f,
                    pEchoLoCut->load(), pEchoHiCut->load(), pEchoDuck->load()
                };
                echoModule.process(buffer, p);
                break;
            }
            case flux::ModuleId::Reverb:
            {
                flux::SpaceReverbModule::Params p {
                    pRevBypass->load() > 0.5f, static_cast<int>(std::round(pRevMode->load())),
                    pRevDecay->load(), pRevPre->load(), pRevDamp->load(), pRevLoCut->load(),
                    pRevWidth->load(), pRevDuck->load(), pRevMix->load()
                };
                revModule.process(buffer, p);
                break;
            }
            default: break;
        }
    }

    // Output trim + safety NaN guard
    smoothedOutGain.setTargetValue(flux::dbToLinearSafe(pOutputGain->load()));
    for (int i = 0; i < numSamples; ++i)
    {
        const float g = smoothedOutGain.getNextValue();
        for (int ch = 0; ch < totalOut; ++ch)
        {
            float s = buffer.getSample(ch, i) * g;
            if (!std::isfinite(s)) s = 0.0f;
            buffer.setSample(ch, i, s);
        }
    }
    outputMeter.updateFromBlock(buffer);
}

bool FluxRackAudioProcessor::hasEditor() const { return true; }
juce::AudioProcessorEditor* FluxRackAudioProcessor::createEditor() { return new FluxRackAudioProcessorEditor(*this); }

juce::ValueTree FluxRackAudioProcessor::captureFullStateTree()
{
    auto state = apvts.copyState();
    const auto list = getActiveRack();
    juce::String csv;
    for (size_t i = 0; i < list.size(); ++i)
    {
        if (i > 0) csv << ",";
        csv << static_cast<int>(list[i]);
    }
    state.setProperty("activeRackCsv", csv, nullptr);
    state.setProperty("selectedModule", static_cast<int>(getSelectedModule()), nullptr);
    state.setProperty("selectedTheme", getSelectedThemeIndex(), nullptr);
    state.setProperty("customNamPath", ampModule.getNamModelPath(), nullptr);
    state.setProperty("customIrPath",  ampModule.getCustomIrPath(), nullptr);
    return state;
}

void FluxRackAudioProcessor::applyFullStateTree(const juce::ValueTree& tree)
{
    if (!tree.isValid()) return;
    if (tree.hasProperty("activeRackCsv"))
    {
        juce::StringArray tokens;
        tokens.addTokens(tree.getProperty("activeRackCsv").toString(), ",", "");
        std::vector<flux::ModuleId> list;
        for (const auto& t : tokens)
        {
            const int v = t.getIntValue();
            if (v >= 0 && v < flux::kNumModules)
                list.push_back(static_cast<flux::ModuleId>(v));
        }
        if (!list.empty())
            setActiveRack(list);
    }
    if (tree.hasProperty("selectedModule"))
        setSelectedModule(static_cast<flux::ModuleId>(static_cast<int>(tree.getProperty("selectedModule"))));
    if (tree.hasProperty("selectedTheme"))
        setSelectedThemeIndex(static_cast<int>(tree.getProperty("selectedTheme")));

    apvts.replaceState(tree);

    if (tree.hasProperty("customNamPath"))
    {
        const auto p = tree.getProperty("customNamPath").toString();
        if (p.isNotEmpty())
        {
            juce::File f(p);
            if (f.existsAsFile())
                ampModule.loadNamModelFile(f);
        }
    }
    if (tree.hasProperty("customIrPath"))
    {
        const auto p = tree.getProperty("customIrPath").toString();
        if (p.isNotEmpty())
        {
            juce::File f(p);
            if (f.existsAsFile())
                ampModule.loadCustomIrFile(f);
        }
    }
}

void FluxRackAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = captureFullStateTree();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void FluxRackAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName(apvts.state.getType()))
        applyFullStateTree(juce::ValueTree::fromXml(*xmlState));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new FluxRackAudioProcessor();
}
