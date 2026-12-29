#include "PluginProcessor.h"
#include "PluginEditor.h"

PrateekVocalAlchemyAudioProcessor::PrateekVocalAlchemyAudioProcessor()
    : AudioProcessor(BusesProperties()
                     .withInput("Input", juce::AudioChannelSet::stereo(), true)
                     .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "VOCAL_ALCHEMY_STATE", createParameterLayout())
{
    // Load the signature opening preset (The Weeknd  |  Midnight Halo)
    presetManager.applyPreset(0, apvts);
}

PrateekVocalAlchemyAudioProcessor::~PrateekVocalAlchemyAudioProcessor() = default;

juce::AudioProcessorValueTreeState::ParameterLayout PrateekVocalAlchemyAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    auto pctRange  = juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f);
    auto unitRange = juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f);

    // ---- 6 Hero Macros ----
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("macro_style", 1),     "Style",     pctRange, 66.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("macro_intensity", 1), "Intensity", pctRange, 66.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("macro_air", 1),       "Air",       pctRange, 76.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("macro_body", 1),      "Body",      pctRange, 58.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("macro_space", 1),     "Space",     pctRange, 56.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("macro_tune", 1),      "Tune",      pctRange, 68.0f));

    // ---- Global Controls ----
    params.push_back(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID("vocal_mode", 1), "Vocal Mode",
        juce::StringArray{ "Main Vocal", "Ad-Libs", "Double" }, 0));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID("key_root", 1), "Key Root",
        juce::StringArray{ "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" }, 6));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID("key_scale", 1), "Key Scale",
        juce::StringArray{ "Minor", "Major", "Dorian", "Phrygian", "Chromatic" }, 0));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("output_gain", 1), "Output Gain",
        juce::NormalisableRange<float>(-18.0f, 12.0f, 0.1f), 0.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("stereo_width", 1), "Stereo Width",
        juce::NormalisableRange<float>(0.0f, 1.8f, 0.01f), 1.05f));
    params.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID("bypass", 1), "Bypass", false));

    // ---- 1. Foundation ----
    params.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID("found_on", 1), "Foundation On", true));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("found_hpf", 1), "Low Cut Hz",
        juce::NormalisableRange<float>(20.0f, 300.0f, 1.0f, 0.5f), 85.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("found_gate", 1), "Noise Gate dB",
        juce::NormalisableRange<float>(-70.0f, -20.0f, 0.5f), -58.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("found_clean", 1), "Mud Clean", unitRange, 0.32f));

    // ---- 2. Auto-Tune ----
    params.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID("tune_on", 1), "Auto-Tune On", true));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("tune_speed", 1), "Retune Speed", unitRange, 0.68f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("tune_humanize", 1), "Humanize", unitRange, 0.38f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("tune_formant", 1), "Formant Tilt",
        juce::NormalisableRange<float>(-1.0f, 1.0f, 0.01f), 0.0f));

    // ---- 3. EQ ----
    params.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID("eq_on", 1), "EQ On", true));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("eq_body", 1), "EQ Body dB",
        juce::NormalisableRange<float>(-8.0f, 8.0f, 0.1f), 0.8f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("eq_mud", 1), "EQ Mud dB",
        juce::NormalisableRange<float>(-8.0f, 3.0f, 0.1f), -1.8f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("eq_presence", 1), "EQ Presence dB",
        juce::NormalisableRange<float>(-6.0f, 8.0f, 0.1f), 1.8f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("eq_air", 1), "EQ Air dB",
        juce::NormalisableRange<float>(-6.0f, 10.0f, 0.1f), 3.6f));

    // ---- 4. Dual Compressor ----
    params.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID("comp_on", 1), "Compressor On", true));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("comp_amount", 1), "Comp Amount", unitRange, 0.58f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("comp_ratio", 1), "Comp Ratio",
        juce::NormalisableRange<float>(1.5f, 10.0f, 0.1f), 4.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("comp_release", 1), "Comp Release ms",
        juce::NormalisableRange<float>(30.0f, 350.0f, 1.0f), 110.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("comp_mix", 1), "Comp Mix", unitRange, 0.92f));

    // ---- 5. De-Esser ----
    params.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID("deess_on", 1), "De-Esser On", true));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("deess_amount", 1), "De-Ess Amount", unitRange, 0.52f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("deess_freq", 1), "De-Ess Freq Hz",
        juce::NormalisableRange<float>(4500.0f, 9500.0f, 10.0f), 6800.0f));

    // ---- 6. Saturation & Unique Vocal Texture ----
    params.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID("sat_on", 1), "Texture & Sat On", true));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("sat_drive", 1), "Texture Drive", unitRange, 0.36f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("sat_warmth", 1), "Texture Warmth", unitRange, 0.58f));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID("sat_mode", 1), "Vocal Texture",
        juce::StringArray{ "Tube", "Tape", "Arcane", "Velvet Silk", "Chrome Fuzz", "Psych Grain" }, 0));

    // ---- 7. Doubler ----
    params.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID("dbl_on", 1), "Doubler On", false));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("dbl_mix", 1), "Doubler Mix", unitRange, 0.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("dbl_detune", 1), "Doubler Detune", unitRange, 0.38f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("dbl_width", 1), "Doubler Width", unitRange, 0.90f));

    // ---- 8. Harmony ----
    params.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID("harm_on", 1), "Harmony On", false));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("harm_mix", 1), "Harmony Mix", unitRange, 0.0f));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID("harm_mode", 1), "Harmony Mode",
        juce::StringArray{ "Sub -12st", "High +12st", "Fifth +7st", "Octave Stack" }, 1));

    // ---- 9. Ad-Lib Sculptor ----
    params.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID("adlib_on", 1), "Ad-Lib FX On", false));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("adlib_radio", 1), "Radio Filter", unitRange, 0.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("adlib_pan_depth", 1), "Auto-Pan Depth", unitRange, 0.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("adlib_pan_rate", 1), "Auto-Pan Rate",
        juce::NormalisableRange<float>(0.15f, 4.0f, 0.01f), 0.55f));

    // ---- 10. Dimension Chorus ----
    params.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID("chorus_on", 1), "Chorus On", false));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("chorus_mix", 1), "Chorus Mix", unitRange, 0.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("chorus_depth", 1), "Chorus Depth", unitRange, 0.40f));

    // ---- 11. Throw Delay ----
    params.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID("delay_on", 1), "Delay On", true));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("delay_mix", 1), "Delay Mix", unitRange, 0.22f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("delay_fb", 1), "Delay Feedback",
        juce::NormalisableRange<float>(0.0f, 0.85f, 0.01f), 0.34f));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID("delay_div", 1), "Delay Sync",
        juce::StringArray{ "1/4", "1/8", "1/8D", "1/16", "Slap" }, 2));
    params.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID("delay_pingpong", 1), "Ping-Pong", true));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("delay_duck", 1), "Delay Ducking", unitRange, 0.65f));

    // ---- 12. Astral Shimmer Reverb ----
    params.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID("rev_on", 1), "Reverb On", true));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("rev_mix", 1), "Reverb Mix", unitRange, 0.28f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("rev_decay", 1), "Reverb Decay", unitRange, 0.56f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("rev_predelay", 1), "Pre-Delay ms",
        juce::NormalisableRange<float>(0.0f, 120.0f, 1.0f), 28.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("rev_shimmer", 1), "Astral Shimmer", unitRange, 0.20f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("rev_duck", 1), "Reverb Ducking", unitRange, 0.55f));

    // ---- Limiter ----
    params.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID("lim_on", 1), "Limiter On", true));

    return { params.begin(), params.end() };
}

void PrateekVocalAlchemyAudioProcessor::prepareToPlay(double sampleRate, int /*samplesPerBlock*/)
{
    currentSampleRate = std::max(8000.0, sampleRate);
    foundationStage.prepare(currentSampleRate);
    pitchStage.prepare(currentSampleRate);
    eqStage.prepare(currentSampleRate);
    compStage.prepare(currentSampleRate);
    deEsserStage.prepare(currentSampleRate);
    satStage.prepare(currentSampleRate);
    doublerHarmonyStage.prepare(currentSampleRate);
    adlibChorusStage.prepare(currentSampleRate);
    delayStage.prepare(currentSampleRate);
    reverbStage.prepare(currentSampleRate);
    limiterStage.prepare(currentSampleRate);
    autoAnalyzer.prepare(currentSampleRate);
    bypassSmoother.prepare(currentSampleRate, 10.0f, 1.0f);
    setLatencySamples(limiterStage.getLatencySamples());
}

void PrateekVocalAlchemyAudioProcessor::releaseResources() {}

#ifndef JucePlugin_PreferredChannelConfigurations
bool PrateekVocalAlchemyAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    const auto in  = layouts.getMainInputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    if (in != juce::AudioChannelSet::mono() && in != juce::AudioChannelSet::stereo())
        return false;
    return true;
}
#endif

void PrateekVocalAlchemyAudioProcessor::startVoiceAnalysis()
{
    autoAnalyzer.start();
    analyzeActive.store(true);
    analyzeProgress.store(0.0f);
}

void PrateekVocalAlchemyAudioProcessor::cancelVoiceAnalysis()
{
    autoAnalyzer.cancel();
    analyzeActive.store(false);
    analyzeProgress.store(0.0f);
}

juce::String PrateekVocalAlchemyAudioProcessor::getLastAnalyzeSummary() const
{
    const juce::ScopedLock sl(summaryLock);
    return lastAnalyzeSummary;
}

void PrateekVocalAlchemyAudioProcessor::applyAnalysisResult(const VocalAlchemyDSP::VocalAutoAnalyzer::Result& res)
{
    if (!res.valid) return;

    auto setParam = [&](const juce::String& id, float rawVal)
    {
        if (auto* p = apvts.getParameter(id))
            p->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, p->convertTo0to1(rawVal)));
    };

    setParam("key_root", static_cast<float>(res.detectedKeyRoot));
    setParam("key_scale", static_cast<float>(res.detectedScale));
    setParam("eq_mud", res.suggestedMudCutDb);
    setParam("eq_air", res.suggestedAirDb);
    setParam("deess_amount", res.suggestedDeEss);
    setParam("comp_amount", res.suggestedCompAmount);
    setParam("macro_air", juce::jlimit(0.0f, 100.0f, 45.0f + res.suggestedAirDb * 7.0f));
    setParam("macro_intensity", juce::jlimit(0.0f, 100.0f, res.suggestedCompAmount * 100.0f));

    const juce::String keyStr = PresetManager::getKeyName(res.detectedKeyRoot, static_cast<int>(res.detectedScale));
    const juce::String msg = "Key " + keyStr
        + "   |   Mud " + juce::String(res.suggestedMudCutDb, 1) + " dB"
        + "   |   Air +" + juce::String(res.suggestedAirDb, 1) + " dB"
        + "   |   De-Ess " + juce::String(static_cast<int>(res.suggestedDeEss * 100.0f)) + "%";

    {
        const juce::ScopedLock sl(summaryLock);
        lastAnalyzeSummary = msg;
    }
}

void PrateekVocalAlchemyAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples  = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();
    if (numSamples <= 0 || numChannels <= 0) return;

    // Fetch host BPM if available
    if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition())
            if (auto bpmOpt = pos->getBpm())
                if (*bpmOpt >= 40.0 && *bpmOpt <= 240.0)
                    hostBpm = *bpmOpt;
    }

    auto loadF = [&](const char* id) noexcept -> float
    {
        if (auto* p = apvts.getRawParameterValue(id))
            return p->load();
        return 0.0f;
    };

    // Read Global & Macro Parameters
    const bool bypassed = loadF("bypass") > 0.5f;
    bypassSmoother.setTarget(bypassed ? 0.0f : 1.0f);

    const int vocalMode = static_cast<int>(std::round(loadF("vocal_mode"))); // 0=Main, 1=Ad-Lib, 2=Double
    const int keyRoot   = static_cast<int>(std::round(loadF("key_root")));
    const auto keyScale = static_cast<VocalAlchemyDSP::ScaleType>(static_cast<int>(std::round(loadF("key_scale"))));

    // 6 Hero Macros normalized (-0.5 .. +0.5 bias around 50%, plus absolute 0..1)
    const float mStyle     = loadF("macro_style") * 0.01f;
    const float mIntensity = loadF("macro_intensity") * 0.01f;
    const float mAir       = loadF("macro_air") * 0.01f;
    const float mBody      = loadF("macro_body") * 0.01f;
    const float mSpace     = loadF("macro_space") * 0.01f;
    const float mTune      = loadF("macro_tune") * 0.01f;

    // Studio-calibrated macro synergy (ZERO double-stacking when preset loads!):
    // - TUNE macro: 0% cleanly disables Auto-Tune, matching value = exact preset speed, 100% hard-locks!
    // - SPACE macro: 0% = 100% dry, 50% = exact calibrated studio space, 100% = lush atmospheric bloom!
    const bool foundOn     = loadF("found_on") > 0.5f;
    const float foundHpf   = loadF("found_hpf") + (vocalMode == 1 ? 45.0f : 0.0f);
    const float foundGate  = loadF("found_gate");
    const float foundClean = loadF("found_clean");

    const float rawTuneSpd  = loadF("tune_speed");
    const bool tuneOn       = (loadF("tune_on") > 0.5f) && (mTune > 0.02f) && (rawTuneSpd > 0.01f || mTune > 0.05f);
    const float tuneSpeed   = (mTune <= 0.02f) ? 0.0f
        : VocalAlchemyDSP::clampf(rawTuneSpd * 0.60f + mTune * 0.40f + (mTune > 0.92f ? (mTune - 0.92f) * 4.5f : 0.0f), 0.0f, 1.0f);
    const float tuneHuman   = loadF("tune_humanize");
    const float tuneFormant = loadF("tune_formant");

    const bool eqOn         = loadF("eq_on") > 0.5f;
    const float eqBody      = VocalAlchemyDSP::clampf(loadF("eq_body") + (mBody - 0.55f) * 3.5f, -5.5f, 6.5f);
    const float eqMud       = loadF("eq_mud");
    const float eqPresence  = VocalAlchemyDSP::clampf(loadF("eq_presence") + (mIntensity - 0.60f) * 2.0f, -4.5f, 5.5f);
    const float eqAir       = VocalAlchemyDSP::clampf(loadF("eq_air") + (mAir - 0.65f) * 3.8f, -5.0f, 7.2f);

    const bool compOn       = loadF("comp_on") > 0.5f;
    const float compAmt     = VocalAlchemyDSP::clampf(loadF("comp_amount") * 0.75f + mIntensity * 0.25f, 0.0f, 0.88f);
    const float compRatio   = loadF("comp_ratio");
    const float compRel     = loadF("comp_release");
    const float compMix     = loadF("comp_mix");

    const bool deessOn      = loadF("deess_on") > 0.5f;
    const float deessAmt    = loadF("deess_amount");
    const float deessFreq   = loadF("deess_freq");

    const bool satOn        = loadF("sat_on") > 0.5f;
    const float satDrive    = VocalAlchemyDSP::clampf(loadF("sat_drive") * 0.78f + mIntensity * 0.14f, 0.0f, 0.65f);
    const float satWarmth   = VocalAlchemyDSP::clampf(loadF("sat_warmth") * 0.70f + mBody * 0.30f, 0.0f, 1.0f);
    const auto satMode      = static_cast<VocalAlchemyDSP::AlchemicalSaturation::Mode>(juce::jlimit(0, 5, static_cast<int>(std::round(loadF("sat_mode")))));

    // Mode-aware Doubler / Ad-Lib enhancement
    const bool dblOn        = (loadF("dbl_on") > 0.5f) || (vocalMode == 2);
    const float dblMix      = VocalAlchemyDSP::clampf(loadF("dbl_mix") + (vocalMode == 2 && loadF("dbl_mix") < 0.25f ? 0.64f : 0.0f), 0.0f, 1.0f);
    const float dblDetune   = loadF("dbl_detune");
    const float dblWidth    = loadF("dbl_width");

    const bool harmOn       = loadF("harm_on") > 0.5f;
    const float harmMix     = loadF("harm_mix");
    const auto harmMode     = static_cast<VocalAlchemyDSP::VocalDoublerHarmony::HarmonyMode>(static_cast<int>(std::round(loadF("harm_mode"))));

    const bool adlibOn      = (loadF("adlib_on") > 0.5f) || (vocalMode == 1);
    const float adlibRadio  = VocalAlchemyDSP::clampf(loadF("adlib_radio") + (vocalMode == 1 && loadF("adlib_radio") < 0.05f ? 0.26f : 0.0f), 0.0f, 1.0f);
    const float adlibPanD   = VocalAlchemyDSP::clampf(loadF("adlib_pan_depth") + (vocalMode == 1 && loadF("adlib_pan_depth") < 0.05f ? 0.32f : 0.0f), 0.0f, 1.0f);
    const float adlibPanR   = loadF("adlib_pan_rate");

    const bool chorusOn     = loadF("chorus_on") > 0.5f;
    const float chorusMix   = VocalAlchemyDSP::clampf(loadF("chorus_mix") + (mStyle - 0.60f) * 0.08f, 0.0f, 0.65f);
    const float chorusDepth = loadF("chorus_depth");

    const bool delayOn      = loadF("delay_on") > 0.5f;
    const float spaceScale  = VocalAlchemyDSP::clampf(mSpace * 1.95f, 0.0f, 1.85f);
    const float delayMix    = VocalAlchemyDSP::clampf(loadF("delay_mix") * spaceScale + (vocalMode == 1 ? 0.10f : 0.0f), 0.0f, 0.62f);
    const float delayFb     = loadF("delay_fb");
    const auto delayDiv     = static_cast<VocalAlchemyDSP::VocalThrowDelay::SyncDiv>(static_cast<int>(std::round(loadF("delay_div"))));
    const bool delayPP      = loadF("delay_pingpong") > 0.5f;
    const float delayDuck   = loadF("delay_duck");

    const bool revOn        = loadF("rev_on") > 0.5f;
    const float revMix      = VocalAlchemyDSP::clampf(loadF("rev_mix") * spaceScale + (vocalMode == 1 ? 0.08f : 0.0f), 0.0f, 0.70f);
    const float revDecay    = VocalAlchemyDSP::clampf(loadF("rev_decay") * 0.82f + mSpace * 0.18f, 0.0f, 0.94f);
    const float revPreDelay = loadF("rev_predelay");
    const float revShimmer  = VocalAlchemyDSP::clampf(loadF("rev_shimmer") * (0.45f + mStyle * 0.55f), 0.0f, 0.68f);
    const float revDuck     = loadF("rev_duck");

    const bool limOn        = loadF("lim_on") > 0.5f;
    const float width       = VocalAlchemyDSP::clampf(loadF("stereo_width") + (vocalMode == 2 ? 0.22f : (vocalMode == 1 ? 0.15f : 0.0f)), 0.0f, 1.75f);
    const float outGainDb   = loadF("output_gain");

    float* chL = buffer.getWritePointer(0);
    float* chR = (numChannels > 1) ? buffer.getWritePointer(1) : nullptr;

    float peakIn = 0.0f;
    float peakOut = 0.0f;
    bool analysisFinished = false;
    VocalAlchemyDSP::VocalAutoAnalyzer::Result completedResult;

    for (int i = 0; i < numSamples; ++i)
    {
        float dryL = chL[i];
        float dryR = chR ? chR[i] : dryL;
        peakIn = std::max(peakIn, std::max(std::abs(dryL), std::abs(dryR)));

        float l = dryL;
        float r = dryR;

        // 1. Period-Locked Phase-Coherent Auto-Tune FIRST (cleanest pitch detection & lock before FX!)
        pitchStage.processStereo(l, r, tuneOn, keyRoot, keyScale, tuneSpeed, tuneHuman, tuneFormant);

        // 2. Foundation (24dB/oct Rumble HPF + Optional Vocal Gate + Proximity Clean)
        foundationStage.processStereo(l, r, foundOn, foundHpf, foundGate, foundClean);

        // Feed Voice Auto-Analyzer with clean vocal + live pitch telemetry
        if (autoAnalyzer.isActive())
        {
            const auto pt = pitchStage.getTelemetry();
            if (autoAnalyzer.pushSample(0.5f * (dryL + dryR), pt.detectedMidi, pt.confidence, completedResult))
                analysisFinished = true;
        }

        // 3A. Pre-Comp Subtractive EQ (HPF + 340Hz Mud + 520Hz Boxiness — cleans voice BEFORE compressor!)
        eqStage.processSubtractive(l, r, eqOn, foundHpf, eqBody, eqMud, eqPresence, eqAir);

        // 4. Commercial 3-Stage Vocal Dynamics (1176 FET + LA-2A Opto + Parallel Pop Density)
        compStage.processStereo(l, r, compOn, compAmt, compRatio, compRel, compMix);

        // 3B. Post-Comp Additive Polish EQ (195Hz Body + 3.6kHz Vocal Pop + 11.5kHz Maag Air Shelf!)
        eqStage.processAdditive(l, r, eqOn);

        // 5. Split-Band Sibilance De-Esser + Soothe-Style Dynamic Harshness & Boxiness Smoother
        deEsserStage.processStereo(l, r, deessOn, deessAmt, deessFreq);

        // 6. ADAA Anti-Aliased Analog Saturation (Tube / Tape / Arcane)
        satStage.processStereo(l, r, satOn, satDrive, satWarmth, satMode);

        // 7 & 8. Studio Stereo Doubler + Astral Harmony/Octave Engine
        doublerHarmonyStage.processStereo(l, r, dblOn, dblMix, dblDetune, dblWidth, harmOn, harmMix, harmMode);

        // 9 & 10. Ad-Lib Radio/Auto-Pan Sculptor + 4-Voice Dimension Chorus
        adlibChorusStage.processStereo(l, r, adlibOn, adlibRadio, adlibPanD, adlibPanR, chorusOn, chorusMix, chorusDepth);

        // 11. Tempo-Synced Ping-Pong Ducking Throw Delay
        delayStage.processStereo(l, r, delayOn, delayMix, delayFb, delayDiv, delayPP, delayDuck, hostBpm);

        // 12. 8-Channel Householder FDN Shimmer Reverb with Ducking
        reverbStage.processStereo(l, r, revOn, revMix, revDecay, revPreDelay, revShimmer, revDuck);

        // Final 1.5ms Look-Ahead Mastering Limiter & Phase-Aligned Dry Bypass
        limiterStage.alignDrySample(dryL, dryR);
        limiterStage.processStereo(l, r, limOn, width, outGainDb, -0.3f);

        const float activeMix = bypassSmoother.next();
        const float outL = dryL + (l - dryL) * activeMix;
        const float outR = dryR + (r - dryR) * activeMix;

        chL[i] = std::isfinite(outL) ? outL : 0.0f;
        if (chR)
            chR[i] = std::isfinite(outR) ? outR : 0.0f;

        peakOut = std::max(peakOut, std::max(std::abs(chL[i]), chR ? std::abs(chR[i]) : 0.0f));
    }

    const float prevIn = meterIn.load();
    const float prevOut = meterOut.load();
    meterIn.store(peakIn > prevIn ? peakIn : prevIn * 0.86f + peakIn * 0.14f);
    meterOut.store(peakOut > prevOut ? peakOut : prevOut * 0.86f + peakOut * 0.14f);
    meterCompGr.store(compStage.getGainReductionDb());
    meterDeEssGr.store(deEsserStage.getReductionDb());
    meterLimGr.store(limiterStage.getGrDb());

    const auto pt = pitchStage.getTelemetry();
    meterPitchHz.store(pt.detectedHz);
    meterPitchMidi.store(pt.detectedMidi);
    meterTargetMidi.store(pt.targetMidi);
    meterPitchCents.store(pt.correctionCents);
    meterPitchConf.store(pt.confidence);

    if (autoAnalyzer.isActive())
        analyzeProgress.store(autoAnalyzer.getProgress());

    if (analysisFinished)
    {
        analyzeProgress.store(1.0f);
        analyzeActive.store(false);
        if (auto* mm = juce::MessageManager::getInstanceWithoutCreating())
        {
            juce::ignoreUnused(mm);
            juce::MessageManager::callAsync([this, completedResult]() { applyAnalysisResult(completedResult); });
        }
        else
        {
            applyAnalysisResult(completedResult);
        }
    }
}

juce::AudioProcessorEditor* PrateekVocalAlchemyAudioProcessor::createEditor()
{
    return new PrateekVocalAlchemyAudioProcessorEditor(*this);
}

int PrateekVocalAlchemyAudioProcessor::getNumPrograms() { return std::max(1, presetManager.getNumPresets()); }
int PrateekVocalAlchemyAudioProcessor::getCurrentProgram() { return presetManager.getCurrentPresetIndex(); }
void PrateekVocalAlchemyAudioProcessor::setCurrentProgram(int index) { presetManager.applyPreset(index, apvts); }
const juce::String PrateekVocalAlchemyAudioProcessor::getProgramName(int index)
{
    const auto& p = presetManager.getPreset(index);
    return p.artist + " - " + p.scrollName;
}
void PrateekVocalAlchemyAudioProcessor::changeProgramName(int, const juce::String&) {}

void PrateekVocalAlchemyAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    xml->setAttribute("currentPresetId", presetManager.getCurrentPreset().id);
    copyXmlToBinary(*xml, destData);
}

void PrateekVocalAlchemyAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState && xmlState->hasTagName(apvts.state.getType()))
    {
        apvts.replaceState(juce::ValueTree::fromXml(*xmlState));
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PrateekVocalAlchemyAudioProcessor();
}
