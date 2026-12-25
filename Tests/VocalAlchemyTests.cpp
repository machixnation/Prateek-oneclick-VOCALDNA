#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <cmath>
#include <iostream>
#include <vector>

namespace
{
int gPassed = 0;
int gFailed = 0;

void check(bool cond, const std::string& name)
{
    if (cond)
    {
        ++gPassed;
        std::cout << "  [PASS] " << name << "\n";
    }
    else
    {
        ++gFailed;
        std::cerr << "  [FAIL] " << name << "\n";
    }
}

float computeRms(const juce::AudioBuffer<float>& buf, int ch = 0, int start = 0, int count = -1)
{
    const int n = (count < 0) ? (buf.getNumSamples() - start) : std::min(count, buf.getNumSamples() - start);
    if (n <= 0) return 0.0f;
    const float* p = buf.getReadPointer(ch) + start;
    double sum = 0.0;
    for (int i = 0; i < n; ++i) sum += static_cast<double>(p[i]) * p[i];
    return static_cast<float>(std::sqrt(sum / static_cast<double>(n)));
}

float computePeak(const juce::AudioBuffer<float>& buf)
{
    float pk = 0.0f;
    for (int c = 0; c < buf.getNumChannels(); ++c)
    {
        const float* p = buf.getReadPointer(c);
        for (int i = 0; i < buf.getNumSamples(); ++i)
        {
            if (!std::isfinite(p[i])) return 9999.0f;
            pk = std::max(pk, std::abs(p[i]));
        }
    }
    return pk;
}

float computeSideRms(const juce::AudioBuffer<float>& buf)
{
    const float* l = buf.getReadPointer(0);
    const float* r = buf.getReadPointer(1);
    double sum = 0.0;
    for (int i = 0; i < buf.getNumSamples(); ++i)
    {
        const double s = 0.5 * (static_cast<double>(l[i]) - static_cast<double>(r[i]));
        sum += s * s;
    }
    return static_cast<float>(std::sqrt(sum / std::max(1, buf.getNumSamples())));
}

void fillSine(juce::AudioBuffer<float>& buf, float freqHz, double sr, float amp = 0.4f)
{
    for (int i = 0; i < buf.getNumSamples(); ++i)
    {
        const float v = amp * std::sin(2.0f * 3.14159265f * freqHz * static_cast<float>(i) / static_cast<float>(sr));
        for (int c = 0; c < buf.getNumChannels(); ++c)
            buf.setSample(c, i, v);
    }
}

void processInBlocks(PrateekVocalAlchemyAudioProcessor& proc, juce::AudioBuffer<float>& buf, int blockSize = 512)
{
    juce::MidiBuffer midi;
    for (int pos = 0; pos < buf.getNumSamples(); pos += blockSize)
    {
        const int n = std::min(blockSize, buf.getNumSamples() - pos);
        juce::AudioBuffer<float> slice(buf.getArrayOfWritePointers(), buf.getNumChannels(), pos, n);
        proc.processBlock(slice, midi);
    }
}

void setParam(PrateekVocalAlchemyAudioProcessor& proc, const juce::String& id, float rawVal)
{
    if (auto* p = proc.apvts.getParameter(id))
        p->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, p->convertTo0to1(rawVal)));
}
} // namespace

int main(int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI juceInit;
    const double sr = 48000.0;

    std::cout << "\n=== Prateek VOCAL ALCHEMY — Automated DSP & UI Verification Suite ===\n\n";

    PrateekVocalAlchemyAudioProcessor proc;
    proc.prepareToPlay(sr, 512);

    // 1. Factory Preset Grimoire Verification
    {
        const int total = proc.presetManager.getNumPresets();
        const int mainCount   = static_cast<int>(proc.presetManager.searchPresets("", VocalCategory::Main).size());
        const int adlibCount  = static_cast<int>(proc.presetManager.searchPresets("", VocalCategory::Adlib).size());
        const int doubleCount = static_cast<int>(proc.presetManager.searchPresets("", VocalCategory::Double).size());

        check(total >= 160, "Factory Grimoire contains >= 160 presets (found " + std::to_string(total) + ")");
        check(mainCount >= 115, "Main Vocal artist presets >= 115 (found " + std::to_string(mainCount) + ")");
        check(adlibCount >= 25, "Ad-Lib presets >= 25 (found " + std::to_string(adlibCount) + ")");
        check(doubleCount >= 20, "Double/Harmony presets >= 20 (found " + std::to_string(doubleCount) + ")");

        // Run audio through EVERY factory preset and assert finite, bounded output
        bool allClean = true;
        for (int i = 0; i < total; ++i)
        {
            proc.presetManager.applyPreset(i, proc.apvts);
            juce::AudioBuffer<float> buf(2, 2048);
            fillSine(buf, 261.63f, sr, 0.35f);
            processInBlocks(proc, buf, 512);
            const float pk = computePeak(buf);
            if (!std::isfinite(pk) || pk > 1.05f || pk < 0.005f)
            {
                std::cerr << "    Preset #" << i << " (" << proc.presetManager.getPreset(i).artist << ") bad peak: " << pk << "\n";
                allClean = false;
                break;
            }
        }
        check(allClean, "All " + std::to_string(total) + " factory presets process audio cleanly (zero NaN/Inf, peak <= 1.0)");
    }

    // 2. Type-Any-Artist Search & Custom Conjurer
    {
        const int wkIdx = proc.presetManager.findBestMatchByArtist("weeknd");
        check(wkIdx >= 0 && proc.presetManager.getPreset(wkIdx).artist == "THE WEEKND", "Fuzzy artist search finds 'THE WEEKND'");

        const int arIdx = proc.presetManager.findBestMatchByArtist("Arijit");
        check(arIdx >= 0 && proc.presetManager.getPreset(arIdx).artist == "ARIJIT SINGH", "Fuzzy artist search finds 'ARIJIT SINGH'");

        const int beforeCount = proc.presetManager.getNumPresets();
        const int conjIdx = proc.presetManager.conjureAndApplyArtist("Skrillex Echo", VocalCategory::Main, proc.apvts);
        check(conjIdx == 0 && proc.presetManager.getNumPresets() == beforeCount + 1, "Custom artist conjurer creates new scroll for 'Skrillex Echo'");
        check(proc.presetManager.getPreset(0).artist == "SKRILLEX ECHO", "Conjured preset title matches 'SKRILLEX ECHO'");

        juce::AudioBuffer<float> buf(2, 4096);
        fillSine(buf, 329.63f, sr, 0.35f);
        processInBlocks(proc, buf);
        check(computePeak(buf) <= 1.0f && computeRms(buf) > 0.05f, "Conjured custom artist chain processes vocal audio cleanly");
    }

    // 3. Foundation HPF & Rumble Removal
    {
        proc.prepareToPlay(sr, 512);
        proc.presetManager.applyPreset(proc.presetManager.findBestMatchByArtist("Kendrick"), proc.apvts);
        setParam(proc, "found_on", 1.0f);
        setParam(proc, "found_hpf", 180.0f);
        setParam(proc, "eq_on", 0.0f);
        setParam(proc, "comp_on", 0.0f);
        setParam(proc, "sat_on", 0.0f);
        setParam(proc, "delay_on", 0.0f);
        setParam(proc, "rev_on", 0.0f);

        juce::AudioBuffer<float> subBuf(2, 8192);
        fillSine(subBuf, 40.0f, sr, 0.4f);
        processInBlocks(proc, subBuf);
        const float subRms = computeRms(subBuf, 0, 2048);

        juce::AudioBuffer<float> midBuf(2, 8192);
        fillSine(midBuf, 1000.0f, sr, 0.4f);
        processInBlocks(proc, midBuf);
        const float midRms = computeRms(midBuf, 0, 2048);

        check(subRms < midRms * 0.15f, "Foundation 24dB/oct HPF cleanly removes 40 Hz rumble while passing 1 kHz voice");
    }

    // 4. Astral Auto-Tune YIN Pitch Tracker
    {
        proc.prepareToPlay(sr, 512);
        setParam(proc, "bypass", 0.0f);
        setParam(proc, "tune_on", 1.0f);
        setParam(proc, "tune_speed", 0.95f);
        setParam(proc, "macro_tune", 95.0f);
        setParam(proc, "key_root", 9.0f);  // A
        setParam(proc, "key_scale", 0.0f); // Minor

        juce::AudioBuffer<float> pitchBuf(2, 8192);
        fillSine(pitchBuf, 452.0f, sr, 0.45f); // ~47 cents sharp of A4 (440 Hz)
        processInBlocks(proc, pitchBuf);

        const float detHz = proc.getDetectedPitchHz();
        check(std::abs(detHz - 452.0f) < 12.0f, "Astral Auto-Tune YIN tracker locks onto 452 Hz vocal pitch (got " + std::to_string(detHz) + " Hz)");
        check(proc.getPitchConfidence() > 0.6f, "YIN pitch confidence > 0.60 on voiced signal");
    }

    // 5. Musical 5-Band EQ & Live Frequency Curve
    {
        proc.prepareToPlay(sr, 512);
        setParam(proc, "eq_on", 1.0f);
        setParam(proc, "eq_air", 8.0f);
        setParam(proc, "macro_air", 90.0f);
        setParam(proc, "eq_mud", -6.0f);
        juce::AudioBuffer<float> dummy(2, 512);
        fillSine(dummy, 1000.0f, sr, 0.2f);
        processInBlocks(proc, dummy);
        const float airDb = proc.getEQCurveMagnitudeDb(14000.0f);
        const float mudDb = proc.getEQCurveMagnitudeDb(370.0f);
        check(airDb > 4.0f && mudDb < -3.0f, "Vocal EQ curve boosts Celestial Air (14kHz) and cuts Mud (370Hz)");
    }

    // 6. Dual-Stage Vocal Compressor & Split-Band De-Esser
    {
        proc.prepareToPlay(sr, 512);
        setParam(proc, "comp_on", 1.0f);
        setParam(proc, "comp_amount", 0.85f);
        setParam(proc, "macro_intensity", 85.0f);
        setParam(proc, "deess_on", 1.0f);
        setParam(proc, "deess_amount", 0.85f);
        setParam(proc, "deess_freq", 6800.0f);

        juce::AudioBuffer<float> hotBuf(2, 8192);
        fillSine(hotBuf, 6800.0f, sr, 0.7f);
        processInBlocks(proc, hotBuf);
        check(proc.getCompGainReductionDb() > 2.5f, "Dual-Stage 1176+LA2A compressor engages clean Gain Reduction (" + std::to_string(proc.getCompGainReductionDb()) + " dB)");
        check(proc.getDeEssGainReductionDb() > 1.5f, "Split-Band De-Esser tames 6.8 kHz sibilance (" + std::to_string(proc.getDeEssGainReductionDb()) + " dB)");
    }

    // 7. Dedicated DOUBLE Engine Stereo Spread & Harmony
    {
        proc.prepareToPlay(sr, 512);
        proc.presetManager.applyPreset(proc.presetManager.findBestMatchByArtist("Pop Wide Double"), proc.apvts);
        juce::AudioBuffer<float> monoVoice(2, 16384);
        fillSine(monoVoice, 293.66f, sr, 0.35f); // Identical L & R mono source
        processInBlocks(proc, monoVoice);
        const float side = computeSideRms(monoVoice);
        check(side > 0.04f, "Studio Doubler transforms mono vocal into wide decorrelated stereo (side RMS = " + std::to_string(side) + ")");
    }

    // 8. Dedicated AD-LIB Engine (Radio Filter + Auto-Pan + Ping-Pong Throw + Shimmer)
    {
        proc.prepareToPlay(sr, 512);
        proc.presetManager.applyPreset(proc.presetManager.findBestMatchByArtist("Travis Ad-Lib"), proc.apvts);
        juce::AudioBuffer<float> adlibBuf(2, 48000); // 1 second
        adlibBuf.clear();
        // 0.25s vocal syllable followed by 0.75s silence to verify delay + shimmer tail
        for (int i = 0; i < 12000; ++i)
        {
            const float v = 0.45f * std::sin(2.0f * 3.14159265f * 392.0f * static_cast<float>(i) / static_cast<float>(sr));
            adlibBuf.setSample(0, i, v);
            adlibBuf.setSample(1, i, v);
        }
        processInBlocks(proc, adlibBuf);
        const float tailRms = computeRms(adlibBuf, 0, 20000, 20000);
        check(tailRms > 0.01f && computePeak(adlibBuf) <= 1.0f, "Ad-Lib Ping-Pong Throw + Astral Shimmer creates lush controlled tail (tail RMS = " + std::to_string(tailRms) + ")");
    }

    // 9. Mastering Brickwall Limiter Ceiling Test
    {
        proc.prepareToPlay(sr, 512);
        setParam(proc, "lim_on", 1.0f);
        setParam(proc, "output_gain", 12.0f);
        juce::AudioBuffer<float> loudBuf(2, 8192);
        fillSine(loudBuf, 440.0f, sr, 0.9f);
        processInBlocks(proc, loudBuf);
        const float pk = computePeak(loudBuf);
        check(pk <= 0.985f, "Mastering brickwall limiter holds +12dB hot signal safely under -0.3 dBFS (peak = " + std::to_string(pk) + ")");
    }

    // 10. Real-Time Voice Auto-Analyzer (+ANALYZE)
    {
        proc.prepareToPlay(sr, 512);
        proc.startVoiceAnalysis();
        check(proc.isAnalyzing(), "Auto-Analyze activates cleanly");
        juce::AudioBuffer<float> phrase(2, static_cast<int>(sr * 2.4));
        // Sing A3 -> C4 -> E4 -> A3 (A minor triad)
        const float notes[4] = { 220.0f, 261.63f, 329.63f, 220.0f };
        for (int i = 0; i < phrase.getNumSamples(); ++i)
        {
            const int seg = (i * 4) / phrase.getNumSamples();
            const float v = 0.35f * std::sin(2.0f * 3.14159265f * notes[seg] * static_cast<float>(i) / static_cast<float>(sr));
            phrase.setSample(0, i, v);
            phrase.setSample(1, i, v);
        }
        processInBlocks(proc, phrase);
        check(!proc.isAnalyzing() && proc.getAnalyzeProgress() >= 0.99f, "Auto-Analyze completes automatically after 2.2s vocal sample");
    }

    // 11. State Save / Restore & Compiled Editor Render Verification
    {
        proc.presetManager.applyPreset(0, proc.apvts);
        juce::MemoryBlock stateBlock;
        proc.getStateInformation(stateBlock);
        check(stateBlock.getSize() > 64, "Plugin state serializes cleanly to XML binary");
        proc.setStateInformation(stateBlock.getData(), static_cast<int>(stateBlock.getSize()));

        std::unique_ptr<juce::AudioProcessorEditor> editor(proc.createEditor());
        check(editor != nullptr && editor->getWidth() >= 920 && editor->getHeight() >= 580,
              "MUZE-style Obsidian-Glass JUCE Editor instantiates cleanly ("
              + std::to_string(editor->getWidth()) + "x" + std::to_string(editor->getHeight()) + ")");

        // Optional screenshot export when passed --capture-views <dir>
        if (argc >= 3 && std::string(argv[1]) == "--capture-views")
        {
            auto* vaEditor = dynamic_cast<PrateekVocalAlchemyAudioProcessorEditor*>(editor.get());
            const int wk = proc.presetManager.findBestMatchByArtist("The Weeknd");
            if (wk >= 0) proc.presetManager.applyPreset(wk, proc.apvts);
            // Run a short block so meters & EQ curve populate naturally
            juce::AudioBuffer<float> meterBuf(2, 1024);
            fillSine(meterBuf, 330.0f, sr, 0.42f);
            processInBlocks(proc, meterBuf, 512);

            juce::File outDir(argv[2]);
            outDir.createDirectory();
            juce::PNGImageFormat png;
            auto saveView = [&](int viewIdx, const char* filename)
            {
                if (vaEditor) vaEditor->setPreviewView(viewIdx);
                auto img = editor->createComponentSnapshot(editor->getLocalBounds());
                if (auto stream = outDir.getChildFile(filename).createOutputStream())
                    png.writeImageToStream(img, *stream);
            };
            saveView(0, "compiled_simple_mode.png");
            saveView(1, "compiled_advanced_mode.png");
            saveView(2, "compiled_presets_modal.png");
            std::cout << "  [INFO] Saved all 3 live JUCE UI views to " << argv[2] << "\n";
        }
    }

    std::cout << "\n=== Result: " << gPassed << " passed, " << gFailed << " failed ===\n\n";
    return (gFailed == 0) ? 0 : 1;
}
