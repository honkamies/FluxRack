#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <vector>

namespace flux
{

enum class ModuleId : int
{
    Gate = 0,
    FocusComp = 1,
    TotalSteady = 2,
    EchoDelay = 3
};

namespace ParamID
{
    // Global
    inline constexpr const char* inputGain      = "input_gain";
    inline constexpr const char* outputGain     = "output_gain";
    inline constexpr const char* chainPreset    = "chain_order";

    // Module 1: Noise Gate
    inline constexpr const char* gateBypass     = "gate_bypass";
    inline constexpr const char* gateThresh     = "gate_thresh";
    inline constexpr const char* gateHyst       = "gate_hyst";
    inline constexpr const char* gateAttack     = "gate_attack";
    inline constexpr const char* gateHold       = "gate_hold";
    inline constexpr const char* gateRelease    = "gate_release";
    inline constexpr const char* gateRange      = "gate_range";

    // Module 2: Focus Visual Compressor
    inline constexpr const char* compBypass     = "comp_bypass";
    inline constexpr const char* compThresh     = "comp_thresh";
    inline constexpr const char* compRatio      = "comp_ratio";
    inline constexpr const char* compKnee       = "comp_knee";
    inline constexpr const char* compAttack     = "comp_attack";
    inline constexpr const char* compRelease    = "comp_release";
    inline constexpr const char* compMakeup     = "comp_makeup";
    inline constexpr const char* compMix        = "comp_mix";
    inline constexpr const char* compLowFreq    = "comp_low_freq";
    inline constexpr const char* compHighFreq   = "comp_high_freq";
    inline constexpr const char* compBandSolo   = "comp_band_solo";

    // Module 3: Overall Compressor / Limiter ("Total Steady")
    inline constexpr const char* totalBypass    = "total_bypass";
    inline constexpr const char* totalSteady    = "total_steady";
    inline constexpr const char* totalDrive     = "total_drive";
    inline constexpr const char* totalCeiling   = "total_ceiling";
    inline constexpr const char* totalRelease   = "total_release";

    // Module 4: Echo Delay
    inline constexpr const char* echoBypass     = "echo_bypass";
    inline constexpr const char* echoSync       = "echo_sync";
    inline constexpr const char* echoTimeMs     = "echo_time_ms";
    inline constexpr const char* echoSyncDiv    = "echo_sync_div";
    inline constexpr const char* echoFeedback   = "echo_feedback";
    inline constexpr const char* echoMix        = "echo_mix";
    inline constexpr const char* echoPingPong   = "echo_pingpong";
    inline constexpr const char* echoLowCut     = "echo_lowcut";
    inline constexpr const char* echoHighCut    = "echo_highcut";
    inline constexpr const char* echoDuck       = "echo_duck";
}

inline const juce::StringArray& getSyncDivisionNames()
{
    static const juce::StringArray names {
        "1/16", "1/8 T", "1/8", "1/8 D", "1/4 T", "1/4", "1/4 D", "1/2", "1/1"
    };
    return names;
}

inline double syncDivisionToBeats(int index)
{
    static constexpr double beats[] = {
        0.25,          // 1/16
        1.0 / 3.0,     // 1/8 T
        0.5,           // 1/8
        0.75,          // 1/8 D
        2.0 / 3.0,     // 1/4 T
        1.0,           // 1/4
        1.5,           // 1/4 D
        2.0,           // 1/2
        4.0            // 1/1
    };
    return beats[juce::jlimit(0, 8, index)];
}

inline juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    auto dbString = [](float v, int) { return juce::String(v, 1) + " dB"; };
    auto msString = [](float v, int)
    {
        if (v >= 1000.0f) return juce::String(v / 1000.0f, 2) + " s";
        if (v >= 100.0f)  return juce::String(v, 0) + " ms";
        return juce::String(v, 1) + " ms";
    };
    auto pctString = [](float v, int) { return juce::String(v, 0) + " %"; };
    auto hzString = [](float v, int)
    {
        if (v >= 1000.0f) return juce::String(v / 1000.0f, 2) + " kHz";
        return juce::String(v, 0) + " Hz";
    };
    auto ratioString = [](float v, int) { return juce::String(v, 1) + ":1"; };

    // Global
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::inputGain, 1 }, "Input Gain",
        juce::NormalisableRange<float>(-24.0f, 24.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(dbString)));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::outputGain, 1 }, "Output Gain",
        juce::NormalisableRange<float>(-24.0f, 24.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(dbString)));

    // Module 1: Noise Gate
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{ ParamID::gateBypass, 1 }, "Gate Bypass", false));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::gateThresh, 1 }, "Gate Threshold",
        juce::NormalisableRange<float>(-80.0f, 0.0f, 0.1f), -46.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(dbString)));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::gateHyst, 1 }, "Gate Hysteresis",
        juce::NormalisableRange<float>(0.0f, 12.0f, 0.1f), 4.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(dbString)));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::gateAttack, 1 }, "Gate Attack",
        juce::NormalisableRange<float>(0.1f, 50.0f, 0.1f, 0.4f), 1.5f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(msString)));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::gateHold, 1 }, "Gate Hold",
        juce::NormalisableRange<float>(0.0f, 500.0f, 1.0f, 0.5f), 60.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(msString)));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::gateRelease, 1 }, "Gate Release",
        juce::NormalisableRange<float>(10.0f, 1000.0f, 1.0f, 0.45f), 180.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(msString)));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::gateRange, 1 }, "Gate Floor",
        juce::NormalisableRange<float>(-80.0f, 0.0f, 0.5f), -60.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(dbString)));

    // Module 2: Focus Compressor
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{ ParamID::compBypass, 1 }, "Comp Bypass", false));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::compThresh, 1 }, "Comp Threshold",
        juce::NormalisableRange<float>(-60.0f, 0.0f, 0.1f), -20.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(dbString)));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::compRatio, 1 }, "Comp Ratio",
        juce::NormalisableRange<float>(1.0f, 20.0f, 0.1f, 0.45f), 4.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(ratioString)));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::compKnee, 1 }, "Comp Knee",
        juce::NormalisableRange<float>(0.0f, 24.0f, 0.1f), 6.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(dbString)));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::compAttack, 1 }, "Comp Attack",
        juce::NormalisableRange<float>(0.1f, 100.0f, 0.1f, 0.35f), 8.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(msString)));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::compRelease, 1 }, "Comp Release",
        juce::NormalisableRange<float>(10.0f, 1000.0f, 1.0f, 0.4f), 120.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(msString)));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::compMakeup, 1 }, "Comp Makeup",
        juce::NormalisableRange<float>(-12.0f, 24.0f, 0.1f), 2.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(dbString)));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::compMix, 1 }, "Comp Mix",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 100.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(pctString)));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::compLowFreq, 1 }, "Comp Low Freq",
        juce::NormalisableRange<float>(20.0f, 16000.0f, 1.0f, 0.25f), 20.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(hzString)));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::compHighFreq, 1 }, "Comp High Freq",
        juce::NormalisableRange<float>(60.0f, 20000.0f, 1.0f, 0.25f), 20000.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(hzString)));

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{ ParamID::compBandSolo, 1 }, "Comp Band Solo", false));

    // Module 3: Overall Compressor / Limiter ("Total Steady")
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{ ParamID::totalBypass, 1 }, "Total Bypass", false));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::totalSteady, 1 }, "Steady Leveler",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 45.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(pctString)));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::totalDrive, 1 }, "Total Drive",
        juce::NormalisableRange<float>(0.0f, 24.0f, 0.1f), 3.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(dbString)));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::totalCeiling, 1 }, "Total Ceiling",
        juce::NormalisableRange<float>(-12.0f, -0.1f, 0.1f), -0.5f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(dbString)));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::totalRelease, 1 }, "Total Release",
        juce::NormalisableRange<float>(10.0f, 500.0f, 1.0f, 0.45f), 80.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(msString)));

    // Module 4: Echo Delay
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{ ParamID::echoBypass, 1 }, "Echo Bypass", false));

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{ ParamID::echoSync, 1 }, "Echo Tempo Sync", false));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::echoTimeMs, 1 }, "Echo Time",
        juce::NormalisableRange<float>(10.0f, 2000.0f, 1.0f, 0.38f), 320.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(msString)));

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ ParamID::echoSyncDiv, 1 }, "Echo Division",
        getSyncDivisionNames(), 5)); // 1/4 note

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::echoFeedback, 1 }, "Echo Feedback",
        juce::NormalisableRange<float>(0.0f, 95.0f, 0.5f), 36.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(pctString)));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::echoMix, 1 }, "Echo Mix",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 22.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(pctString)));

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{ ParamID::echoPingPong, 1 }, "Echo Ping-Pong", true));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::echoLowCut, 1 }, "Echo Low Cut",
        juce::NormalisableRange<float>(20.0f, 2000.0f, 1.0f, 0.3f), 140.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(hzString)));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::echoHighCut, 1 }, "Echo High Cut",
        juce::NormalisableRange<float>(1000.0f, 20000.0f, 1.0f, 0.35f), 6500.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(hzString)));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::echoDuck, 1 }, "Echo Ducking",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 25.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(pctString)));

    return { params.begin(), params.end() };
}

struct FactoryPreset
{
    juce::String name;
    std::vector<std::pair<const char*, float>> values;
    std::array<int, 4> chainOrder;
};

inline const std::vector<FactoryPreset>& getFactoryPresets()
{
    static const std::vector<FactoryPreset> presets = {
        {
            "Init / Clean Vocal",
            {
                { ParamID::inputGain, 0.0f }, { ParamID::outputGain, 0.0f },
                { ParamID::gateBypass, 0.0f }, { ParamID::gateThresh, -46.0f }, { ParamID::gateHyst, 4.0f },
                { ParamID::gateAttack, 1.5f }, { ParamID::gateHold, 60.0f }, { ParamID::gateRelease, 180.0f }, { ParamID::gateRange, -60.0f },
                { ParamID::compBypass, 0.0f }, { ParamID::compThresh, -20.0f }, { ParamID::compRatio, 4.0f },
                { ParamID::compKnee, 6.0f }, { ParamID::compAttack, 8.0f }, { ParamID::compRelease, 120.0f },
                { ParamID::compMakeup, 2.0f }, { ParamID::compMix, 100.0f }, { ParamID::compLowFreq, 20.0f }, { ParamID::compHighFreq, 20000.0f }, { ParamID::compBandSolo, 0.0f },
                { ParamID::totalBypass, 0.0f }, { ParamID::totalSteady, 45.0f }, { ParamID::totalDrive, 3.0f }, { ParamID::totalCeiling, -0.5f }, { ParamID::totalRelease, 80.0f },
                { ParamID::echoBypass, 0.0f }, { ParamID::echoSync, 0.0f }, { ParamID::echoTimeMs, 320.0f }, { ParamID::echoSyncDiv, 5.0f },
                { ParamID::echoFeedback, 34.0f }, { ParamID::echoMix, 20.0f }, { ParamID::echoPingPong, 1.0f },
                { ParamID::echoLowCut, 160.0f }, { ParamID::echoHighCut, 6000.0f }, { ParamID::echoDuck, 30.0f }
            },
            { 0, 1, 2, 3 }
        },
        {
            "Broadcast Steady Voice",
            {
                { ParamID::inputGain, 0.0f }, { ParamID::outputGain, 0.0f },
                { ParamID::gateBypass, 0.0f }, { ParamID::gateThresh, -42.0f }, { ParamID::gateHyst, 5.0f },
                { ParamID::gateAttack, 1.0f }, { ParamID::gateHold, 90.0f }, { ParamID::gateRelease, 200.0f }, { ParamID::gateRange, -50.0f },
                { ParamID::compBypass, 0.0f }, { ParamID::compThresh, -22.0f }, { ParamID::compRatio, 3.5f },
                { ParamID::compKnee, 8.0f }, { ParamID::compAttack, 10.0f }, { ParamID::compRelease, 140.0f },
                { ParamID::compMakeup, 3.5f }, { ParamID::compMix, 100.0f }, { ParamID::compLowFreq, 120.0f }, { ParamID::compHighFreq, 8500.0f }, { ParamID::compBandSolo, 0.0f },
                { ParamID::totalBypass, 0.0f }, { ParamID::totalSteady, 75.0f }, { ParamID::totalDrive, 5.0f }, { ParamID::totalCeiling, -1.0f }, { ParamID::totalRelease, 95.0f },
                { ParamID::echoBypass, 1.0f }, { ParamID::echoSync, 0.0f }, { ParamID::echoTimeMs, 240.0f }, { ParamID::echoSyncDiv, 5.0f },
                { ParamID::echoFeedback, 20.0f }, { ParamID::echoMix, 0.0f }, { ParamID::echoPingPong, 0.0f },
                { ParamID::echoLowCut, 200.0f }, { ParamID::echoHighCut, 5000.0f }, { ParamID::echoDuck, 40.0f }
            },
            { 0, 1, 2, 3 }
        },
        {
            "De-Harsh Vocal Mid Focus",
            {
                { ParamID::inputGain, 0.0f }, { ParamID::outputGain, 0.0f },
                { ParamID::gateBypass, 0.0f }, { ParamID::gateThresh, -48.0f }, { ParamID::gateHyst, 4.0f },
                { ParamID::gateAttack, 1.5f }, { ParamID::gateHold, 70.0f }, { ParamID::gateRelease, 180.0f }, { ParamID::gateRange, -45.0f },
                { ParamID::compBypass, 0.0f }, { ParamID::compThresh, -26.0f }, { ParamID::compRatio, 5.5f },
                { ParamID::compKnee, 6.0f }, { ParamID::compAttack, 3.0f }, { ParamID::compRelease, 85.0f },
                { ParamID::compMakeup, 0.0f }, { ParamID::compMix, 100.0f }, { ParamID::compLowFreq, 1800.0f }, { ParamID::compHighFreq, 7500.0f }, { ParamID::compBandSolo, 0.0f },
                { ParamID::totalBypass, 0.0f }, { ParamID::totalSteady, 55.0f }, { ParamID::totalDrive, 3.5f }, { ParamID::totalCeiling, -0.5f }, { ParamID::totalRelease, 75.0f },
                { ParamID::echoBypass, 0.0f }, { ParamID::echoSync, 1.0f }, { ParamID::echoTimeMs, 350.0f }, { ParamID::echoSyncDiv, 3.0f },
                { ParamID::echoFeedback, 40.0f }, { ParamID::echoMix, 24.0f }, { ParamID::echoPingPong, 1.0f },
                { ParamID::echoLowCut, 220.0f }, { ParamID::echoHighCut, 4500.0f }, { ParamID::echoDuck, 45.0f }
            },
            { 0, 1, 2, 3 }
        },
        {
            "Punchy Drum Bus",
            {
                { ParamID::inputGain, 0.0f }, { ParamID::outputGain, 0.0f },
                { ParamID::gateBypass, 0.0f }, { ParamID::gateThresh, -52.0f }, { ParamID::gateHyst, 3.0f },
                { ParamID::gateAttack, 0.4f }, { ParamID::gateHold, 40.0f }, { ParamID::gateRelease, 120.0f }, { ParamID::gateRange, -24.0f },
                { ParamID::compBypass, 0.0f }, { ParamID::compThresh, -18.0f }, { ParamID::compRatio, 6.0f },
                { ParamID::compKnee, 3.0f }, { ParamID::compAttack, 22.0f }, { ParamID::compRelease, 90.0f },
                { ParamID::compMakeup, 4.0f }, { ParamID::compMix, 65.0f }, { ParamID::compLowFreq, 80.0f }, { ParamID::compHighFreq, 20000.0f }, { ParamID::compBandSolo, 0.0f },
                { ParamID::totalBypass, 0.0f }, { ParamID::totalSteady, 35.0f }, { ParamID::totalDrive, 4.5f }, { ParamID::totalCeiling, -0.3f }, { ParamID::totalRelease, 50.0f },
                { ParamID::echoBypass, 1.0f }, { ParamID::echoSync, 1.0f }, { ParamID::echoTimeMs, 250.0f }, { ParamID::echoSyncDiv, 2.0f },
                { ParamID::echoFeedback, 25.0f }, { ParamID::echoMix, 12.0f }, { ParamID::echoPingPong, 1.0f },
                { ParamID::echoLowCut, 300.0f }, { ParamID::echoHighCut, 5500.0f }, { ParamID::echoDuck, 30.0f }
            },
            { 0, 1, 2, 3 }
        },
        {
            "Lush Ping-Pong Echo Lead",
            {
                { ParamID::inputGain, 0.0f }, { ParamID::outputGain, 0.0f },
                { ParamID::gateBypass, 0.0f }, { ParamID::gateThresh, -50.0f }, { ParamID::gateHyst, 4.0f },
                { ParamID::gateAttack, 2.0f }, { ParamID::gateHold, 80.0f }, { ParamID::gateRelease, 220.0f }, { ParamID::gateRange, -60.0f },
                { ParamID::compBypass, 0.0f }, { ParamID::compThresh, -19.0f }, { ParamID::compRatio, 3.5f },
                { ParamID::compKnee, 8.0f }, { ParamID::compAttack, 12.0f }, { ParamID::compRelease, 140.0f },
                { ParamID::compMakeup, 2.5f }, { ParamID::compMix, 100.0f }, { ParamID::compLowFreq, 20.0f }, { ParamID::compHighFreq, 20000.0f }, { ParamID::compBandSolo, 0.0f },
                { ParamID::totalBypass, 0.0f }, { ParamID::totalSteady, 50.0f }, { ParamID::totalDrive, 3.0f }, { ParamID::totalCeiling, -0.5f }, { ParamID::totalRelease, 90.0f },
                { ParamID::echoBypass, 0.0f }, { ParamID::echoSync, 1.0f }, { ParamID::echoTimeMs, 375.0f }, { ParamID::echoSyncDiv, 3.0f },
                { ParamID::echoFeedback, 54.0f }, { ParamID::echoMix, 36.0f }, { ParamID::echoPingPong, 1.0f },
                { ParamID::echoLowCut, 180.0f }, { ParamID::echoHighCut, 4200.0f }, { ParamID::echoDuck, 50.0f }
            },
            { 0, 1, 2, 3 }
        },
        {
            "Tight Bass Low-End Lock",
            {
                { ParamID::inputGain, 0.0f }, { ParamID::outputGain, 0.0f },
                { ParamID::gateBypass, 1.0f }, { ParamID::gateThresh, -55.0f }, { ParamID::gateHyst, 4.0f },
                { ParamID::gateAttack, 2.0f }, { ParamID::gateHold, 60.0f }, { ParamID::gateRelease, 150.0f }, { ParamID::gateRange, -40.0f },
                { ParamID::compBypass, 0.0f }, { ParamID::compThresh, -22.0f }, { ParamID::compRatio, 6.5f },
                { ParamID::compKnee, 4.0f }, { ParamID::compAttack, 14.0f }, { ParamID::compRelease, 110.0f },
                { ParamID::compMakeup, 2.5f }, { ParamID::compMix, 100.0f }, { ParamID::compLowFreq, 20.0f }, { ParamID::compHighFreq, 260.0f }, { ParamID::compBandSolo, 0.0f },
                { ParamID::totalBypass, 0.0f }, { ParamID::totalSteady, 65.0f }, { ParamID::totalDrive, 4.0f }, { ParamID::totalCeiling, -0.4f }, { ParamID::totalRelease, 85.0f },
                { ParamID::echoBypass, 1.0f }, { ParamID::echoSync, 0.0f }, { ParamID::echoTimeMs, 300.0f }, { ParamID::echoSyncDiv, 5.0f },
                { ParamID::echoFeedback, 20.0f }, { ParamID::echoMix, 0.0f }, { ParamID::echoPingPong, 0.0f },
                { ParamID::echoLowCut, 250.0f }, { ParamID::echoHighCut, 5000.0f }, { ParamID::echoDuck, 20.0f }
            },
            { 0, 1, 2, 3 }
        }
    };
    return presets;
}

} // namespace flux
