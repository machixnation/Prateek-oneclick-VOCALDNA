#pragma once

#include <JuceHeader.h>
#include "DSP/VocalDSPCommon.h"
#include "DSP/FoundationAndPitch.h"
#include "DSP/VocalDynamicsAndTone.h"
#include "DSP/DoublerAndAdlibFX.h"
#include "DSP/SpaceAndLimiter.h"
#include "PresetManager.h"

#include <atomic>

class PrateekVocalAlchemyAudioProcessor : public juce::AudioProcessor
{
public:
    PrateekVocalAlchemyAudioProcessor();
    ~PrateekVocalAlchemyAudioProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

   #ifndef JucePlugin_PreferredChannelConfigurations
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
   #endif

    using juce::AudioProcessor::processBlock;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.5; }

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int index, const juce::String& newName) override;

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    juce::AudioProcessorValueTreeState apvts;
    PresetManager presetManager;

    // Voice Auto-Analyze control (MUZE-style +ANALYZE)
    void startVoiceAnalysis();
    void cancelVoiceAnalysis();
    bool isAnalyzing() const noexcept { return analyzeActive.load(); }
    float getAnalyzeProgress() const noexcept { return analyzeProgress.load(); }
    juce::String getLastAnalyzeSummary() const;
    void applyAnalysisResult(const VocalAlchemyDSP::VocalAutoAnalyzer::Result& res);

    // Live UI telemetry (lock-free atomics)
    float getInputLevel() const noexcept        { return meterIn.load(); }
    float getOutputLevel() const noexcept       { return meterOut.load(); }
    float getCompGainReductionDb() const noexcept  { return meterCompGr.load(); }
    float getDeEssGainReductionDb() const noexcept { return meterDeEssGr.load(); }
    float getLimiterGainReductionDb() const noexcept { return meterLimGr.load(); }
    float getDetectedPitchHz() const noexcept   { return meterPitchHz.load(); }
    float getDetectedMidi() const noexcept      { return meterPitchMidi.load(); }
    float getTargetMidi() const noexcept        { return meterTargetMidi.load(); }
    float getCorrectionCents() const noexcept   { return meterPitchCents.load(); }
    float getPitchConfidence() const noexcept   { return meterPitchConf.load(); }

    // Live EQ frequency response curve for UI display
    float getEQCurveMagnitudeDb(float freqHz) const noexcept { return eqStage.getCombinedMagnitudeDb(freqHz); }

private:
    double currentSampleRate = 44100.0;
    double hostBpm = 120.0;

    // 12-Stage Pro Vocal DSP Chain
    VocalAlchemyDSP::FoundationStage        foundationStage;
    VocalAlchemyDSP::AstralPitchStage       pitchStage;
    VocalAlchemyDSP::VocalEQStage           eqStage;
    VocalAlchemyDSP::DualStageVocalComp     compStage;
    VocalAlchemyDSP::SplitBandDeEsser       deEsserStage;
    VocalAlchemyDSP::AlchemicalSaturation   satStage;
    VocalAlchemyDSP::VocalDoublerHarmony    doublerHarmonyStage;
    VocalAlchemyDSP::AdlibSculptorAndChorus adlibChorusStage;
    VocalAlchemyDSP::VocalThrowDelay        delayStage;
    VocalAlchemyDSP::AstralShimmerReverb    reverbStage;
    VocalAlchemyDSP::MasteringVocalLimiter  limiterStage;
    VocalAlchemyDSP::VocalAutoAnalyzer      autoAnalyzer;

    VocalAlchemyDSP::OnePoleSmoother bypassSmoother;

    // Lock-free UI telemetry atomics
    std::atomic<float> meterIn { 0.0f };
    std::atomic<float> meterOut { 0.0f };
    std::atomic<float> meterCompGr { 0.0f };
    std::atomic<float> meterDeEssGr { 0.0f };
    std::atomic<float> meterLimGr { 0.0f };
    std::atomic<float> meterPitchHz { 0.0f };
    std::atomic<float> meterPitchMidi { 0.0f };
    std::atomic<float> meterTargetMidi { 0.0f };
    std::atomic<float> meterPitchCents { 0.0f };
    std::atomic<float> meterPitchConf { 0.0f };

    std::atomic<bool>  analyzeActive { false };
    std::atomic<float> analyzeProgress { 0.0f };
    mutable juce::CriticalSection summaryLock;
    juce::String lastAnalyzeSummary;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PrateekVocalAlchemyAudioProcessor)
};
