#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <vector>

namespace flux
{

enum class ModuleId : int
{
    Gate        = 0,
    Eq          = 1,
    FocusComp   = 2,
    GuitarAmp   = 3,
    DeEsser     = 4,
    TotalSteady = 5,
    EchoDelay   = 6,
    Reverb      = 7,
    Count       = 8
};

inline constexpr int kNumModules = static_cast<int>(ModuleId::Count);

inline const char* getModuleShortName(ModuleId id) noexcept
{
    switch (id)
    {
        case ModuleId::Gate:        return "GATE";
        case ModuleId::Eq:          return "EQ";
        case ModuleId::FocusComp:   return "FOCUS COMP";
        case ModuleId::GuitarAmp:   return "GUITAR AMP";
        case ModuleId::DeEsser:     return "DE-ESSER";
        case ModuleId::TotalSteady: return "TOTAL STEADY";
        case ModuleId::EchoDelay:   return "ECHO";
        case ModuleId::Reverb:      return "REVERB";
        default:                    return "MODULE";
    }
}

inline const char* getModuleFullTitle(ModuleId id) noexcept
{
    switch (id)
    {
        case ModuleId::Gate:        return "NOISE GATE  |  Hysteresis Floor Gate";
        case ModuleId::Eq:          return "VISUAL PARAMETRIC EQ  |  5-Band Interactive Spectrum EQ";
        case ModuleId::FocusComp:   return "FOCUS COMPRESSOR  |  Visual Selective-Band Dynamics";
        case ModuleId::GuitarAmp:   return "NEURAL GUITAR AMP  |  NAM (.nam) Capture Player, Tube Preamp & Cab IR";
        case ModuleId::DeEsser:     return "VISUAL DE-ESSER  |  Dynamic Sibilance Suppressor";
        case ModuleId::TotalSteady: return "TOTAL STEADY  |  RMS Auto-Leveler & Brickwall Limiter";
        case ModuleId::EchoDelay:   return "ECHO DELAY  |  Stereo & Ping-Pong Tempo Space";
        case ModuleId::Reverb:      return "SPACE REVERB  |  Lush Algorithmic Plate / Room / Hall";
        default:                    return "MODULE";
    }
}

namespace ParamID
{
    // Global
    inline constexpr const char* inputGain      = "input_gain";
    inline constexpr const char* outputGain     = "output_gain";

    // Module 0: Noise Gate
    inline constexpr const char* gateBypass     = "gate_bypass";
    inline constexpr const char* gateThresh     = "gate_thresh";
    inline constexpr const char* gateHyst       = "gate_hyst";
    inline constexpr const char* gateAttack     = "gate_attack";
    inline constexpr const char* gateHold       = "gate_hold";
    inline constexpr const char* gateRelease    = "gate_release";
    inline constexpr const char* gateRange      = "gate_range";

    // Module 1: Visual Parametric EQ (5 bands: HPF, Low Shelf, Mid 1, Mid 2, High Shelf)
    inline constexpr const char* eqBypass       = "eq_bypass";
    inline constexpr const char* eqHpfFreq      = "eq_hpf_freq";
    inline constexpr const char* eqLowFreq      = "eq_low_freq";
    inline constexpr const char* eqLowGain      = "eq_low_gain";
    inline constexpr const char* eqMid1Freq     = "eq_mid1_freq";
    inline constexpr const char* eqMid1Gain     = "eq_mid1_gain";
    inline constexpr const char* eqMid1Q        = "eq_mid1_q";
    inline constexpr const char* eqMid2Freq     = "eq_mid2_freq";
    inline constexpr const char* eqMid2Gain     = "eq_mid2_gain";
    inline constexpr const char* eqMid2Q        = "eq_mid2_q";
    inline constexpr const char* eqHighFreq     = "eq_high_freq";
    inline constexpr const char* eqHighGain     = "eq_high_gain";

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

    // Module 3: Modern Guitar Amp & Distortion
    inline constexpr const char* ampBypass      = "amp_bypass";
    inline constexpr const char* ampModel       = "amp_model";      // 0=Modern Hi-Gain, 1=Crunch Plexi, 2=Recto Wall, 3=Djent/Fuzz
    inline constexpr const char* ampTight       = "amp_tight";      // 0..100% pre-gain TS tight boost
    inline constexpr const char* ampGain        = "amp_gain";       // 0..100%
    inline constexpr const char* ampBass        = "amp_bass";       // -12..+12 dB
    inline constexpr const char* ampMid         = "amp_mid";        // -12..+12 dB
    inline constexpr const char* ampTreble      = "amp_treble";     // -12..+12 dB
    inline constexpr const char* ampPresence    = "amp_presence";   // -12..+12 dB
    inline constexpr const char* ampSag         = "amp_sag";        // 0..100% power amp dynamic sag
    inline constexpr const char* ampCabType     = "amp_cab_type";   // 0=4x12 V30, 1=4x12 Greenback, 2=2x12 Studio, 3=Bypass, 4=Custom IR
    inline constexpr const char* ampMaster      = "amp_master";     // -24..+12 dB
    inline constexpr const char* ampMix         = "amp_mix";        // 0..100%

    // Module 4: Visual De-Esser
    inline constexpr const char* deessBypass    = "deess_bypass";
    inline constexpr const char* deessFreq      = "deess_freq";     // 2000..12000 Hz
    inline constexpr const char* deessThresh    = "deess_thresh";   // -50..0 dB
    inline constexpr const char* deessRange     = "deess_range";    // 0..24 dB max reduction
    inline constexpr const char* deessListen    = "deess_listen";   // bool

    // Module 5: Overall Compressor / Limiter ("Total Steady")
    inline constexpr const char* totalBypass    = "total_bypass";
    inline constexpr const char* totalSteady    = "total_steady";
    inline constexpr const char* totalDrive     = "total_drive";
    inline constexpr const char* totalCeiling   = "total_ceiling";
    inline constexpr const char* totalRelease   = "total_release";

    // Module 6: Echo Delay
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

    // Module 7: Space Reverb
    inline constexpr const char* revBypass      = "rev_bypass";
    inline constexpr const char* revMode        = "rev_mode";       // 0=Plate, 1=Studio Room, 2=Large Hall
    inline constexpr const char* revDecay       = "rev_decay";      // 0.2..8.0 s
    inline constexpr const char* revPreDelay    = "rev_predelay";   // 0..150 ms
    inline constexpr const char* revDamping     = "rev_damping";    // 1000..16000 Hz
    inline constexpr const char* revLowCut      = "rev_lowcut";     // 20..800 Hz
    inline constexpr const char* revWidth       = "rev_width";      // 0..100%
    inline constexpr const char* revDuck        = "rev_duck";       // 0..100%
    inline constexpr const char* revMix         = "rev_mix";        // 0..100%
}

inline const char* getModuleBypassParamId(ModuleId id) noexcept
{
    switch (id)
    {
        case ModuleId::Gate:        return ParamID::gateBypass;
        case ModuleId::Eq:          return ParamID::eqBypass;
        case ModuleId::FocusComp:   return ParamID::compBypass;
        case ModuleId::GuitarAmp:   return ParamID::ampBypass;
        case ModuleId::DeEsser:     return ParamID::deessBypass;
        case ModuleId::TotalSteady: return ParamID::totalBypass;
        case ModuleId::EchoDelay:   return ParamID::echoBypass;
        case ModuleId::Reverb:      return ParamID::revBypass;
        default:                    return ParamID::gateBypass;
    }
}

inline const char* getModuleQuickMacroParamId(ModuleId id) noexcept
{
    switch (id)
    {
        case ModuleId::Gate:        return ParamID::gateThresh;
        case ModuleId::Eq:          return ParamID::eqHighGain;
        case ModuleId::FocusComp:   return ParamID::compThresh;
        case ModuleId::GuitarAmp:   return ParamID::ampGain;
        case ModuleId::DeEsser:     return ParamID::deessThresh;
        case ModuleId::TotalSteady: return ParamID::totalSteady;
        case ModuleId::EchoDelay:   return ParamID::echoMix;
        case ModuleId::Reverb:      return ParamID::revMix;
        default:                    return ParamID::gateThresh;
    }
}

inline const char* getModuleQuickMacroLabel(ModuleId id) noexcept
{
    switch (id)
    {
        case ModuleId::Gate:        return "Gate Thresh";
        case ModuleId::Eq:          return "EQ Air";
        case ModuleId::FocusComp:   return "Comp Thresh";
        case ModuleId::GuitarAmp:   return "Amp Gain";
        case ModuleId::DeEsser:     return "De-Ess";
        case ModuleId::TotalSteady: return "Steady";
        case ModuleId::EchoDelay:   return "Echo Mix";
        case ModuleId::Reverb:      return "Reverb Mix";
        default:                    return "Macro";
    }
}

inline const juce::StringArray& getSyncDivisionNames()
{
    static const juce::StringArray names {
        "1/16", "1/8 T", "1/8", "1/8 D", "1/4 T", "1/4", "1/4 D", "1/2", "1/1"
    };
    return names;
}

inline const juce::StringArray& getAmpModelNames()
{
    static const juce::StringArray names {
        "NAM Neural Capture (.nam)", "Built-In: Modern 5150", "Built-In: British Plexi", "Built-In: Dual Recto", "Built-In: Clean / Edge"
    };
    return names;
}

inline const juce::StringArray& getCabTypeNames()
{
    static const juce::StringArray names {
        "4x12 V30 Tight Metal", "4x12 Greenback Classic", "2x12 Studio Open", "Cab Bypass (Full Rig .nam)", "Custom WAV IR"
    };
    return names;
}

inline const juce::StringArray& getReverbModeNames()
{
    static const juce::StringArray names {
        "Vocal Plate", "Studio Room", "Lush Hall"
    };
    return names;
}

inline double syncDivisionToBeats(int index)
{
    static constexpr double beats[] = {
        0.25, 1.0 / 3.0, 0.5, 0.75, 2.0 / 3.0, 1.0, 1.5, 2.0, 4.0
    };
    return beats[juce::jlimit(0, 8, index)];
}

inline juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    auto dbString    = [](float v, int) { return (v > 0.05f ? "+" : "") + juce::String(v, 1) + " dB"; };
    auto msString    = [](float v, int)
    {
        if (v >= 1000.0f) return juce::String(v / 1000.0f, 2) + " s";
        if (v >= 100.0f)  return juce::String(v, 0) + " ms";
        return juce::String(v, 1) + " ms";
    };
    auto secString   = [](float v, int) { return juce::String(v, 2) + " s"; };
    auto pctString   = [](float v, int) { return juce::String(v, 0) + " %"; };
    auto hzString    = [](float v, int)
    {
        if (v >= 1000.0f) return juce::String(v / 1000.0f, 2) + " kHz";
        return juce::String(v, 0) + " Hz";
    };
    auto ratioString = [](float v, int) { return juce::String(v, 1) + ":1"; };
    auto qString     = [](float v, int) { return "Q " + juce::String(v, 2); };

    // Global
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::inputGain, 1 }, "Input Gain",
        juce::NormalisableRange<float>(-24.0f, 24.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(dbString)));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::outputGain, 1 }, "Output Gain",
        juce::NormalisableRange<float>(-24.0f, 24.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(dbString)));

    // 0: Noise Gate
    params.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{ ParamID::gateBypass, 1 }, "Gate Bypass", false));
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

    // 1: Visual Parametric EQ
    params.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{ ParamID::eqBypass, 1 }, "EQ Bypass", false));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::eqHpfFreq, 1 }, "EQ Low Cut",
        juce::NormalisableRange<float>(20.0f, 500.0f, 1.0f, 0.35f), 75.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(hzString)));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::eqLowFreq, 1 }, "EQ Low Freq",
        juce::NormalisableRange<float>(40.0f, 600.0f, 1.0f, 0.35f), 140.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(hzString)));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::eqLowGain, 1 }, "EQ Low Gain",
        juce::NormalisableRange<float>(-15.0f, 15.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(dbString)));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::eqMid1Freq, 1 }, "EQ Mid 1 Freq",
        juce::NormalisableRange<float>(150.0f, 3500.0f, 1.0f, 0.35f), 420.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(hzString)));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::eqMid1Gain, 1 }, "EQ Mid 1 Gain",
        juce::NormalisableRange<float>(-15.0f, 15.0f, 0.1f), -1.5f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(dbString)));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::eqMid1Q, 1 }, "EQ Mid 1 Q",
        juce::NormalisableRange<float>(0.3f, 8.0f, 0.05f, 0.45f), 1.2f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(qString)));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::eqMid2Freq, 1 }, "EQ Mid 2 Freq",
        juce::NormalisableRange<float>(600.0f, 10000.0f, 1.0f, 0.35f), 2800.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(hzString)));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::eqMid2Gain, 1 }, "EQ Mid 2 Gain",
        juce::NormalisableRange<float>(-15.0f, 15.0f, 0.1f), 1.5f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(dbString)));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::eqMid2Q, 1 }, "EQ Mid 2 Q",
        juce::NormalisableRange<float>(0.3f, 8.0f, 0.05f, 0.45f), 1.1f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(qString)));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::eqHighFreq, 1 }, "EQ Air Freq",
        juce::NormalisableRange<float>(2000.0f, 18000.0f, 10.0f, 0.4f), 8500.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(hzString)));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::eqHighGain, 1 }, "EQ Air Gain",
        juce::NormalisableRange<float>(-15.0f, 15.0f, 0.1f), 2.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(dbString)));

    // 2: Focus Compressor
    params.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{ ParamID::compBypass, 1 }, "Comp Bypass", false));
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
    params.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{ ParamID::compBandSolo, 1 }, "Comp Band Solo", false));

    // 3: Modern Guitar Amp & Distortion
    params.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{ ParamID::ampBypass, 1 }, "Amp Bypass", false));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{ ParamID::ampModel, 1 }, "Amp Model", getAmpModelNames(), 1));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::ampTight, 1 }, "Amp Tight",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 55.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(pctString)));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::ampGain, 1 }, "Amp Gain",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 68.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(pctString)));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::ampBass, 1 }, "Amp Bass",
        juce::NormalisableRange<float>(-12.0f, 12.0f, 0.1f), 1.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(dbString)));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::ampMid, 1 }, "Amp Mid",
        juce::NormalisableRange<float>(-12.0f, 12.0f, 0.1f), 0.5f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(dbString)));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::ampTreble, 1 }, "Amp Treble",
        juce::NormalisableRange<float>(-12.0f, 12.0f, 0.1f), 2.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(dbString)));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::ampPresence, 1 }, "Amp Presence",
        juce::NormalisableRange<float>(-12.0f, 12.0f, 0.1f), 2.5f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(dbString)));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::ampSag, 1 }, "Amp Sag",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 30.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(pctString)));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{ ParamID::ampCabType, 1 }, "Amp Cabinet", getCabTypeNames(), 0));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::ampMaster, 1 }, "Amp Master",
        juce::NormalisableRange<float>(-24.0f, 12.0f, 0.1f), -2.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(dbString)));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::ampMix, 1 }, "Amp Mix",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 100.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(pctString)));

    // 4: Visual De-Esser
    params.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{ ParamID::deessBypass, 1 }, "De-Esser Bypass", false));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::deessFreq, 1 }, "De-Esser Freq",
        juce::NormalisableRange<float>(2000.0f, 12000.0f, 10.0f, 0.45f), 6500.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(hzString)));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::deessThresh, 1 }, "De-Esser Thresh",
        juce::NormalisableRange<float>(-50.0f, 0.0f, 0.1f), -24.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(dbString)));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::deessRange, 1 }, "De-Esser Max Cut",
        juce::NormalisableRange<float>(0.0f, 24.0f, 0.1f), 9.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(dbString)));
    params.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{ ParamID::deessListen, 1 }, "De-Esser Listen", false));

    // 5: Total Steady
    params.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{ ParamID::totalBypass, 1 }, "Total Bypass", false));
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

    // 6: Echo Delay
    params.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{ ParamID::echoBypass, 1 }, "Echo Bypass", false));
    params.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{ ParamID::echoSync, 1 }, "Echo Tempo Sync", false));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::echoTimeMs, 1 }, "Echo Time",
        juce::NormalisableRange<float>(10.0f, 2000.0f, 1.0f, 0.38f), 320.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(msString)));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{ ParamID::echoSyncDiv, 1 }, "Echo Division", getSyncDivisionNames(), 5));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::echoFeedback, 1 }, "Echo Feedback",
        juce::NormalisableRange<float>(0.0f, 95.0f, 0.5f), 34.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(pctString)));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::echoMix, 1 }, "Echo Mix",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 20.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(pctString)));
    params.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{ ParamID::echoPingPong, 1 }, "Echo Ping-Pong", true));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::echoLowCut, 1 }, "Echo Low Cut",
        juce::NormalisableRange<float>(20.0f, 2000.0f, 1.0f, 0.3f), 150.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(hzString)));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::echoHighCut, 1 }, "Echo High Cut",
        juce::NormalisableRange<float>(1000.0f, 20000.0f, 1.0f, 0.35f), 6200.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(hzString)));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::echoDuck, 1 }, "Echo Ducking",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 25.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(pctString)));

    // 7: Space Reverb
    params.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{ ParamID::revBypass, 1 }, "Reverb Bypass", false));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{ ParamID::revMode, 1 }, "Reverb Mode", getReverbModeNames(), 0));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::revDecay, 1 }, "Reverb Decay",
        juce::NormalisableRange<float>(0.2f, 8.0f, 0.05f, 0.45f), 1.8f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(secString)));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::revPreDelay, 1 }, "Reverb Pre-Delay",
        juce::NormalisableRange<float>(0.0f, 150.0f, 1.0f), 24.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(msString)));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::revDamping, 1 }, "Reverb Damping",
        juce::NormalisableRange<float>(1000.0f, 16000.0f, 10.0f, 0.4f), 6500.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(hzString)));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::revLowCut, 1 }, "Reverb Low Cut",
        juce::NormalisableRange<float>(20.0f, 800.0f, 1.0f, 0.35f), 160.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(hzString)));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::revWidth, 1 }, "Reverb Width",
        juce::NormalisableRange<float>(0.0f, 100.0f, 1.0f), 85.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(pctString)));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::revDuck, 1 }, "Reverb Ducking",
        juce::NormalisableRange<float>(0.0f, 100.0f, 1.0f), 30.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(pctString)));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ ParamID::revMix, 1 }, "Reverb Mix",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 18.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(pctString)));

    return { params.begin(), params.end() };
}

struct FactoryPreset
{
    juce::String name;
    std::vector<ModuleId> rackOrder;
    ModuleId defaultSelected;
    std::vector<std::pair<const char*, float>> values;
};

inline const std::vector<FactoryPreset>& getFactoryPresets()
{
    static const std::vector<FactoryPreset> presets = {
        {
            "Vocal Chain Pro",
            { ModuleId::Gate, ModuleId::Eq, ModuleId::FocusComp, ModuleId::DeEsser, ModuleId::TotalSteady, ModuleId::EchoDelay, ModuleId::Reverb },
            ModuleId::FocusComp,
            {
                { ParamID::inputGain, 0.0f }, { ParamID::outputGain, 0.0f },
                { ParamID::gateBypass, 0.0f }, { ParamID::gateThresh, -46.0f }, { ParamID::gateRange, -60.0f },
                { ParamID::eqBypass, 0.0f }, { ParamID::eqHpfFreq, 85.0f }, { ParamID::eqLowGain, 0.0f }, { ParamID::eqMid1Freq, 380.0f }, { ParamID::eqMid1Gain, -2.0f }, { ParamID::eqMid2Freq, 3000.0f }, { ParamID::eqMid2Gain, 1.8f }, { ParamID::eqHighGain, 2.5f },
                { ParamID::compBypass, 0.0f }, { ParamID::compThresh, -21.0f }, { ParamID::compRatio, 3.8f }, { ParamID::compKnee, 8.0f }, { ParamID::compAttack, 9.0f }, { ParamID::compRelease, 120.0f }, { ParamID::compMakeup, 2.5f }, { ParamID::compMix, 100.0f }, { ParamID::compLowFreq, 20.0f }, { ParamID::compHighFreq, 20000.0f },
                { ParamID::deessBypass, 0.0f }, { ParamID::deessFreq, 6800.0f }, { ParamID::deessThresh, -25.0f }, { ParamID::deessRange, 8.0f },
                { ParamID::totalBypass, 0.0f }, { ParamID::totalSteady, 50.0f }, { ParamID::totalDrive, 3.0f }, { ParamID::totalCeiling, -0.5f },
                { ParamID::echoBypass, 0.0f }, { ParamID::echoTimeMs, 320.0f }, { ParamID::echoFeedback, 32.0f }, { ParamID::echoMix, 16.0f }, { ParamID::echoDuck, 35.0f },
                { ParamID::revBypass, 0.0f }, { ParamID::revMode, 0.0f }, { ParamID::revDecay, 1.9f }, { ParamID::revPreDelay, 28.0f }, { ParamID::revMix, 18.0f }, { ParamID::revDuck, 35.0f }
            }
        },
        {
            "NAM Neural Amp Rig (.nam + Cab IR)",
            { ModuleId::Gate, ModuleId::GuitarAmp, ModuleId::Eq, ModuleId::TotalSteady },
            ModuleId::GuitarAmp,
            {
                { ParamID::inputGain, 0.0f }, { ParamID::outputGain, 0.0f },
                { ParamID::gateBypass, 0.0f }, { ParamID::gateThresh, -48.0f }, { ParamID::gateAttack, 0.4f }, { ParamID::gateHold, 25.0f }, { ParamID::gateRelease, 75.0f }, { ParamID::gateRange, -75.0f },
                { ParamID::ampBypass, 0.0f }, { ParamID::ampModel, 0.0f }, { ParamID::ampTight, 35.0f }, { ParamID::ampGain, 50.0f }, { ParamID::ampBass, 0.0f }, { ParamID::ampMid, 0.0f }, { ParamID::ampTreble, 0.0f }, { ParamID::ampPresence, 0.0f }, { ParamID::ampSag, 15.0f }, { ParamID::ampCabType, 0.0f }, { ParamID::ampMaster, 0.0f }, { ParamID::ampMix, 100.0f },
                { ParamID::eqBypass, 0.0f }, { ParamID::eqHpfFreq, 80.0f }, { ParamID::eqMid1Freq, 400.0f }, { ParamID::eqMid1Gain, -1.5f }, { ParamID::eqMid2Freq, 2500.0f }, { ParamID::eqMid2Gain, 0.5f }, { ParamID::eqHighGain, 0.0f },
                { ParamID::totalBypass, 0.0f }, { ParamID::totalSteady, 25.0f }, { ParamID::totalDrive, 2.0f }, { ParamID::totalCeiling, -0.4f }
            }
        },
        {
            "Modern Hi-Gain Metal Guitar (Built-In 5150)",
            { ModuleId::Gate, ModuleId::GuitarAmp, ModuleId::Eq, ModuleId::FocusComp, ModuleId::TotalSteady },
            ModuleId::GuitarAmp,
            {
                { ParamID::inputGain, 0.0f }, { ParamID::outputGain, 0.0f },
                { ParamID::gateBypass, 0.0f }, { ParamID::gateThresh, -44.0f }, { ParamID::gateAttack, 0.4f }, { ParamID::gateHold, 20.0f }, { ParamID::gateRelease, 65.0f }, { ParamID::gateRange, -75.0f },
                { ParamID::ampBypass, 0.0f }, { ParamID::ampModel, 1.0f }, { ParamID::ampTight, 68.0f }, { ParamID::ampGain, 66.0f }, { ParamID::ampBass, 1.0f }, { ParamID::ampMid, 0.5f }, { ParamID::ampTreble, 1.5f }, { ParamID::ampPresence, 1.5f }, { ParamID::ampSag, 28.0f }, { ParamID::ampCabType, 0.0f }, { ParamID::ampMaster, -2.0f }, { ParamID::ampMix, 100.0f },
                { ParamID::eqBypass, 0.0f }, { ParamID::eqHpfFreq, 80.0f }, { ParamID::eqMid1Freq, 400.0f }, { ParamID::eqMid1Gain, -2.0f }, { ParamID::eqMid2Freq, 2400.0f }, { ParamID::eqMid2Gain, 1.0f }, { ParamID::eqHighGain, 0.0f },
                { ParamID::compBypass, 0.0f }, { ParamID::compThresh, -22.0f }, { ParamID::compRatio, 4.0f }, { ParamID::compLowFreq, 90.0f }, { ParamID::compHighFreq, 300.0f }, { ParamID::compMakeup, 0.0f }, { ParamID::compMix, 100.0f },
                { ParamID::totalBypass, 0.0f }, { ParamID::totalSteady, 30.0f }, { ParamID::totalDrive, 2.5f }, { ParamID::totalCeiling, -0.4f }
            }
        },
        {
            "British Crunch Lead + Space",
            { ModuleId::Gate, ModuleId::GuitarAmp, ModuleId::EchoDelay, ModuleId::Reverb, ModuleId::TotalSteady },
            ModuleId::GuitarAmp,
            {
                { ParamID::inputGain, 0.0f }, { ParamID::outputGain, 0.0f },
                { ParamID::gateBypass, 0.0f }, { ParamID::gateThresh, -48.0f }, { ParamID::gateRange, -60.0f },
                { ParamID::ampBypass, 0.0f }, { ParamID::ampModel, 2.0f }, { ParamID::ampTight, 40.0f }, { ParamID::ampGain, 60.0f }, { ParamID::ampBass, 0.5f }, { ParamID::ampMid, 2.0f }, { ParamID::ampTreble, 1.5f }, { ParamID::ampPresence, 1.0f }, { ParamID::ampSag, 45.0f }, { ParamID::ampCabType, 1.0f }, { ParamID::ampMaster, -2.0f }, { ParamID::ampMix, 100.0f },
                { ParamID::echoBypass, 0.0f }, { ParamID::echoTimeMs, 380.0f }, { ParamID::echoFeedback, 42.0f }, { ParamID::echoMix, 26.0f }, { ParamID::echoPingPong, 1.0f }, { ParamID::echoDuck, 40.0f },
                { ParamID::revBypass, 0.0f }, { ParamID::revMode, 2.0f }, { ParamID::revDecay, 2.4f }, { ParamID::revPreDelay, 35.0f }, { ParamID::revMix, 22.0f },
                { ParamID::totalBypass, 0.0f }, { ParamID::totalSteady, 40.0f }, { ParamID::totalDrive, 2.5f }, { ParamID::totalCeiling, -0.5f }
            }
        },
        {
            "Broadcast Steady Voice",
            { ModuleId::Gate, ModuleId::Eq, ModuleId::FocusComp, ModuleId::DeEsser, ModuleId::TotalSteady },
            ModuleId::TotalSteady,
            {
                { ParamID::inputGain, 0.0f }, { ParamID::outputGain, 0.0f },
                { ParamID::gateBypass, 0.0f }, { ParamID::gateThresh, -42.0f }, { ParamID::gateRange, -52.0f },
                { ParamID::eqBypass, 0.0f }, { ParamID::eqHpfFreq, 90.0f }, { ParamID::eqLowGain, 1.5f }, { ParamID::eqMid1Freq, 350.0f }, { ParamID::eqMid1Gain, -2.5f }, { ParamID::eqMid2Freq, 3200.0f }, { ParamID::eqMid2Gain, 2.0f }, { ParamID::eqHighGain, 2.0f },
                { ParamID::compBypass, 0.0f }, { ParamID::compThresh, -22.0f }, { ParamID::compRatio, 3.5f }, { ParamID::compLowFreq, 120.0f }, { ParamID::compHighFreq, 8500.0f }, { ParamID::compMakeup, 3.5f },
                { ParamID::deessBypass, 0.0f }, { ParamID::deessFreq, 6400.0f }, { ParamID::deessThresh, -26.0f }, { ParamID::deessRange, 10.0f },
                { ParamID::totalBypass, 0.0f }, { ParamID::totalSteady, 78.0f }, { ParamID::totalDrive, 5.0f }, { ParamID::totalCeiling, -1.0f }
            }
        },
        {
            "Classic 4-Module Rack (v1 Layout)",
            { ModuleId::Gate, ModuleId::FocusComp, ModuleId::TotalSteady, ModuleId::EchoDelay },
            ModuleId::FocusComp,
            {
                { ParamID::inputGain, 0.0f }, { ParamID::outputGain, 0.0f },
                { ParamID::gateBypass, 0.0f }, { ParamID::gateThresh, -46.0f }, { ParamID::gateRange, -60.0f },
                { ParamID::compBypass, 0.0f }, { ParamID::compThresh, -20.0f }, { ParamID::compRatio, 4.0f }, { ParamID::compKnee, 6.0f }, { ParamID::compMakeup, 2.0f }, { ParamID::compLowFreq, 20.0f }, { ParamID::compHighFreq, 20000.0f },
                { ParamID::totalBypass, 0.0f }, { ParamID::totalSteady, 45.0f }, { ParamID::totalDrive, 3.0f }, { ParamID::totalCeiling, -0.5f },
                { ParamID::echoBypass, 0.0f }, { ParamID::echoTimeMs, 320.0f }, { ParamID::echoFeedback, 34.0f }, { ParamID::echoMix, 20.0f }
            }
        }
    };
    return presets;
}

} // namespace flux
