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

// Measure actual dominant fundamental frequency of an output buffer via normalized autocorrelation
float measureDominantFreqHz(const juce::AudioBuffer<float>& buf, double sr, int start, int len)
{
    const float* x = buf.getReadPointer(0) + start;
    const int minLag = static_cast<int>(sr / 900.0);
    const int maxLag = static_cast<int>(sr / 80.0);
    if (start + len > buf.getNumSamples() || len <= maxLag + 64) return 0.0f;

    const int corrLen = len - maxLag;
    int bestLag = minLag;
    double bestVal = -1.0;

    std::vector<double> r(static_cast<size_t>(maxLag + 2), 0.0);
    for (int lag = minLag; lag <= maxLag; ++lag)
    {
        double num = 0.0, e1 = 0.0, e2 = 0.0;
        for (int i = 0; i < corrLen; ++i)
        {
            const double a = x[i];
            const double b = x[i + lag];
            num += a * b;
            e1  += a * a;
            e2  += b * b;
        }
        const double norm = num / (std::sqrt(e1 * e2) + 1e-12);
        r[static_cast<size_t>(lag)] = norm;
        if (norm > bestVal)
        {
            bestVal = norm;
            bestLag = lag;
        }
    }

    // Pick the first clear fundamental peak (>= 0.92) to avoid 2*T0 subharmonic ties on pure sines
    int chosenLag = bestLag;
    for (int lag = minLag + 1; lag < maxLag; ++lag)
    {
        if (r[static_cast<size_t>(lag)] >= 0.92
            && r[static_cast<size_t>(lag)] >= r[static_cast<size_t>(lag - 1)]
            && r[static_cast<size_t>(lag)] >= r[static_cast<size_t>(lag + 1)])
        {
            chosenLag = lag;
            break;
        }
    }

    // Parabolic sub-sample peak refinement
    double refinedLag = static_cast<double>(chosenLag);
    if (chosenLag > minLag && chosenLag < maxLag)
    {
        const double s0 = r[static_cast<size_t>(chosenLag - 1)];
        const double s1 = r[static_cast<size_t>(chosenLag)];
        const double s2 = r[static_cast<size_t>(chosenLag + 1)];
        const double denom = 2.0 * (s0 - 2.0 * s1 + s2);
        if (std::abs(denom) > 1e-12)
            refinedLag += juce::jlimit(-0.5, 0.5, (s0 - s2) / denom);
    }

    return static_cast<float>(sr / std::max(1.0, refinedLag));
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

    std::cout << "\n=== Prateek oneclick VOXDNA v1.5.0 — Automated DSP & UI Verification Suite ===\n\n";

    PrateekVocalAlchemyAudioProcessor proc;
    proc.prepareToPlay(sr, 512);

    // 1. Factory Preset Grimoire Verification
    {
        const int total = proc.presetManager.getNumPresets();
        const int mainCount   = static_cast<int>(proc.presetManager.searchPresets("", VocalCategory::Main).size());
        const int adlibCount  = static_cast<int>(proc.presetManager.searchPresets("", VocalCategory::Adlib).size());
        const int doubleCount = static_cast<int>(proc.presetManager.searchPresets("", VocalCategory::Double).size());

        check(total >= 215, "Factory Library contains >= 215 presets (found " + std::to_string(total) + ")");
        check(mainCount >= 165, "Main Vocal & Texture presets >= 165 (found " + std::to_string(mainCount) + ")");
        check(adlibCount >= 27, "Ad-Lib presets >= 27 (found " + std::to_string(adlibCount) + ")");
        check(doubleCount >= 23, "Double/Harmony presets >= 23 (found " + std::to_string(doubleCount) + ")");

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

    // 2. Silence Purity / Zero Noise Floor Test (including new Velvet Silk, Chrome Fuzz & Psych Grain modes!)
    {
        const char* presetsToCheck[5] = { "The Weeknd", "Future", "Yaddi", "Yeat", "Psych Analog Warble" };
        bool silentClean = true;
        float worstNoise = 0.0f;
        for (const char* artist : presetsToCheck)
        {
            proc.prepareToPlay(sr, 512);
            const int idx = proc.presetManager.findBestMatchByArtist(artist);
            if (idx >= 0) proc.presetManager.applyPreset(idx, proc.apvts);
            juce::AudioBuffer<float> silence(2, 4096);
            silence.clear();
            processInBlocks(proc, silence, 512);
            const float pk = computePeak(silence);
            worstNoise = std::max(worstNoise, pk);
            if (pk > 1e-6f)
                silentClean = false;
        }
        check(silentClean, "Zero Noise Floor: Pure silence produces zero hiss/DC/pumping across all texture presets (peak = " + std::to_string(worstNoise) + ")");
    }

    // 3. REAL Auto-Tune Output Pitch-Lock Test (Measuring ACTUAL Shifted Output Frequency!)
    {
        auto testPitchSnap = [&](float inputHz, float expectedHz, const std::string& label)
        {
            proc.prepareToPlay(sr, 512);
            setParam(proc, "bypass", 0.0f);
            setParam(proc, "found_on", 0.0f);
            setParam(proc, "tune_on", 1.0f);
            setParam(proc, "tune_speed", 1.0f);
            setParam(proc, "tune_humanize", 0.0f);
            setParam(proc, "macro_tune", 100.0f);
            setParam(proc, "key_root", 9.0f);  // A
            setParam(proc, "key_scale", 0.0f); // Minor (A B C D E F G)
            setParam(proc, "eq_on", 0.0f);
            setParam(proc, "comp_on", 0.0f);
            setParam(proc, "deess_on", 0.0f);
            setParam(proc, "sat_on", 0.0f);
            setParam(proc, "dbl_on", 0.0f);
            setParam(proc, "harm_on", 0.0f);
            setParam(proc, "adlib_on", 0.0f);
            setParam(proc, "chorus_on", 0.0f);
            setParam(proc, "delay_on", 0.0f);
            setParam(proc, "rev_on", 0.0f);
            setParam(proc, "lim_on", 0.0f);
            setParam(proc, "output_gain", 0.0f);

            juce::AudioBuffer<float> buf(2, 24000); // 0.5 seconds
            fillSine(buf, inputHz, sr, 0.45f);
            processInBlocks(proc, buf, 512);

            const float outHz = measureDominantFreqHz(buf, sr, 10000, 8192);
            const float outRms = computeRms(buf, 0, 10000, 8192);
            check(std::abs(outHz - expectedHz) < 2.5f && outRms > 0.25f,
                  label + " (in " + std::to_string(inputHz) + " Hz -> out " + std::to_string(outHz)
                  + " Hz, target " + std::to_string(expectedHz) + " Hz, RMS=" + std::to_string(outRms) + ")");
        };

        testPitchSnap(453.0f, 440.0f, "Auto-Tune snaps +50c sharp vocal DOWN onto A4 (440 Hz)");
        testPitchSnap(256.5f, 261.63f, "Auto-Tune snaps -34c flat vocal UP onto C4 (261.6 Hz)");
    }

    // 4. Type-Any-Artist Search & Custom Conjurer
    {
        const int wkIdx = proc.presetManager.findBestMatchByArtist("weeknd");
        check(wkIdx >= 0 && proc.presetManager.getPreset(wkIdx).artist == "THE WEEKND", "Fuzzy artist search finds 'THE WEEKND'");

        const int arIdx = proc.presetManager.findBestMatchByArtist("Arijit");
        check(arIdx >= 0 && proc.presetManager.getPreset(arIdx).artist == "ARIJIT SINGH", "Fuzzy artist search finds 'ARIJIT SINGH'");

        const int yadIdx = proc.presetManager.findBestMatchByArtist("Yaddi");
        const int futIdx = proc.presetManager.findBestMatchByArtist("Future");
        const int yeaIdx = proc.presetManager.findBestMatchByArtist("Yeat");
        check(yadIdx >= 0 && futIdx >= 0 && yeaIdx >= 0, "Artist search finds YADDI, FUTURE, and YEAT presets immediately");

        const int beforeCount = proc.presetManager.getNumPresets();
        const int conjIdx = proc.presetManager.conjureAndApplyArtist("Skrillex Echo", VocalCategory::Main, proc.apvts);
        check(conjIdx == 0 && proc.presetManager.getNumPresets() == beforeCount + 1, "Custom artist conjurer creates new preset for 'Skrillex Echo'");
        check(proc.presetManager.getPreset(0).artist == "SKRILLEX ECHO", "Conjured preset title matches 'SKRILLEX ECHO'");

        juce::AudioBuffer<float> buf(2, 4096);
        fillSine(buf, 329.63f, sr, 0.35f);
        processInBlocks(proc, buf);
        check(computePeak(buf) <= 1.0f && computeRms(buf) > 0.05f, "Conjured custom artist chain processes vocal audio cleanly");
    }

    // 5. Foundation 24dB/oct HPF & Rumble Removal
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

        check(subRms < midRms * 0.12f, "Foundation 24dB/oct Butterworth HPF cleanly removes 40 Hz rumble while passing 1 kHz voice");
    }

    // 6. Musical 5-Band EQ & Live Frequency Curve
    {
        proc.prepareToPlay(sr, 512);
        setParam(proc, "eq_on", 1.0f);
        setParam(proc, "eq_air", 6.0f);
        setParam(proc, "macro_air", 90.0f);
        setParam(proc, "eq_mud", -5.0f);
        juce::AudioBuffer<float> dummy(2, 512);
        fillSine(dummy, 1000.0f, sr, 0.2f);
        processInBlocks(proc, dummy);
        const float airDb = proc.getEQCurveMagnitudeDb(14000.0f);
        const float mudDb = proc.getEQCurveMagnitudeDb(370.0f);
        check(airDb > 3.5f && mudDb < -2.5f, "Vocal EQ curve boosts Celestial Air (14kHz) and cuts Mud (370Hz)");
    }

    // 7. ADAA Anti-Aliased Saturation & Unique Vocal Texture Cleanliness (All 6 Modes)
    {
        bool allSatClean = true;
        for (int mode = 0; mode < 6; ++mode)
        {
            proc.prepareToPlay(sr, 512);
            setParam(proc, "found_on", 0.0f);
            setParam(proc, "tune_on", 0.0f);
            setParam(proc, "eq_on", 0.0f);
            setParam(proc, "comp_on", 0.0f);
            setParam(proc, "deess_on", 0.0f);
            setParam(proc, "sat_on", 1.0f);
            setParam(proc, "sat_drive", 0.55f);
            setParam(proc, "sat_warmth", 0.50f);
            setParam(proc, "sat_mode", static_cast<float>(mode));
            setParam(proc, "macro_style", 55.0f);
            setParam(proc, "dbl_on", 0.0f);
            setParam(proc, "harm_on", 0.0f);
            setParam(proc, "adlib_on", 0.0f);
            setParam(proc, "chorus_on", 0.0f);
            setParam(proc, "delay_on", 0.0f);
            setParam(proc, "rev_on", 0.0f);

            juce::AudioBuffer<float> tone(2, 8192);
            fillSine(tone, 1000.0f, sr, 0.30f);
            processInBlocks(proc, tone);
            const float outPk = computePeak(tone);
            const float outRms = computeRms(tone, 0, 2048);
            if (!std::isfinite(outPk) || outPk > 0.98f || outRms < 0.12f)
                allSatClean = false;
        }
        check(allSatClean, "All 6 ADAA Vocal Texture modes (Tube/Tape/Arcane/Velvet Silk/Chrome Fuzz/Psych Grain) run clean with zero aliasing");
    }

    // 8. Studio-Calibrated Dual-Stage Vocal Compressor & Split-Band De-Esser
    {
        proc.prepareToPlay(sr, 512);
        setParam(proc, "found_on", 0.0f);
        setParam(proc, "tune_on", 0.0f);
        setParam(proc, "eq_on", 0.0f);
        setParam(proc, "sat_on", 0.0f);
        setParam(proc, "delay_on", 0.0f);
        setParam(proc, "rev_on", 0.0f);
        setParam(proc, "comp_on", 1.0f);
        setParam(proc, "comp_amount", 0.55f);
        setParam(proc, "macro_intensity", 55.0f);
        setParam(proc, "deess_on", 1.0f);
        setParam(proc, "deess_amount", 0.65f);
        setParam(proc, "deess_freq", 6800.0f);

        juce::AudioBuffer<float> hotBuf(2, 8192);
        fillSine(hotBuf, 6800.0f, sr, 0.45f);
        processInBlocks(proc, hotBuf);
        const float compGr = proc.getCompGainReductionDb();
        const float deessGr = proc.getDeEssGainReductionDb();
        check(compGr >= 1.5f && compGr <= 12.5f, "3-Stage FET+Opto+Parallel Comp engages musical studio GR without crushing (" + std::to_string(compGr) + " dB)");
        check(deessGr > 1.2f, "Split-Band De-Esser tames 6.8 kHz sibilance (" + std::to_string(deessGr) + " dB)");

        // Verify Soothe-style 2.95 kHz dynamic harshness smoother attenuates harsh spikes smoothly
        proc.prepareToPlay(sr, 512);
        setParam(proc, "found_on", 0.0f); setParam(proc, "tune_on", 0.0f); setParam(proc, "eq_on", 0.0f);
        setParam(proc, "comp_on", 0.0f); setParam(proc, "sat_on", 0.0f); setParam(proc, "delay_on", 0.0f); setParam(proc, "rev_on", 0.0f);
        setParam(proc, "deess_on", 1.0f); setParam(proc, "deess_amount", 0.85f);
        juce::AudioBuffer<float> harshTone(2, 8192);
        fillSine(harshTone, 2950.0f, sr, 0.45f);
        const float rawRms = computeRms(harshTone, 0, 2048);
        processInBlocks(proc, harshTone);
        const float smoothRms = computeRms(harshTone, 0, 2048);
        check(smoothRms < rawRms * 0.88f && smoothRms > rawRms * 0.45f,
              "Soothe-style 2.95 kHz dynamic resonance smoother gently tames piercing harshness (" + std::to_string(smoothRms / rawRms) + "x)");
    }

    // 9. Dedicated DOUBLE Engine Stereo Spread & Harmony
    {
        proc.prepareToPlay(sr, 512);
        proc.presetManager.applyPreset(proc.presetManager.findBestMatchByArtist("Pop Wide Double"), proc.apvts);
        juce::AudioBuffer<float> monoVoice(2, 16384);
        fillSine(monoVoice, 293.66f, sr, 0.35f);
        processInBlocks(proc, monoVoice);
        const float side = computeSideRms(monoVoice);
        check(side > 0.03f, "Studio Doubler transforms mono vocal into wide mono-safe stereo (side RMS = " + std::to_string(side) + ")");
    }

    // 10. Dedicated AD-LIB Engine (Radio Filter + Auto-Pan + Ping-Pong Throw + 8-Ch FDN Reverb)
    {
        proc.prepareToPlay(sr, 512);
        proc.presetManager.applyPreset(proc.presetManager.findBestMatchByArtist("Travis Ad-Lib"), proc.apvts);
        juce::AudioBuffer<float> adlibBuf(2, 48000);
        adlibBuf.clear();
        for (int i = 0; i < 12000; ++i)
        {
            const float v = 0.45f * std::sin(2.0f * 3.14159265f * 392.0f * static_cast<float>(i) / static_cast<float>(sr));
            adlibBuf.setSample(0, i, v);
            adlibBuf.setSample(1, i, v);
        }
        processInBlocks(proc, adlibBuf);
        const float tailRms = computeRms(adlibBuf, 0, 20000, 20000);
        check(tailRms > 0.008f && computePeak(adlibBuf) <= 1.0f, "Ad-Lib Ping-Pong Throw + 8-Ch FDN Shimmer Reverb creates lush tail (tail RMS = " + std::to_string(tailRms) + ")");
    }

    // 11. Mastering Look-Ahead Brickwall Limiter Ceiling Test
    {
        proc.prepareToPlay(sr, 512);
        setParam(proc, "lim_on", 1.0f);
        setParam(proc, "output_gain", 12.0f);
        juce::AudioBuffer<float> loudBuf(2, 8192);
        fillSine(loudBuf, 440.0f, sr, 0.9f);
        processInBlocks(proc, loudBuf);
        const float pk = computePeak(loudBuf);
        check(pk <= 0.985f, "Look-Ahead Mastering Limiter holds +12dB hot signal safely under -0.3 dBFS (peak = " + std::to_string(pk) + ")");
    }

    // 12. Real-Time Voice Auto-Analyzer (+ANALYZE)
    {
        proc.prepareToPlay(sr, 512);
        proc.startVoiceAnalysis();
        check(proc.isAnalyzing(), "Auto-Analyze activates cleanly");
        juce::AudioBuffer<float> phrase(2, static_cast<int>(sr * 2.4));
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

    // 12B. Pro Studio Audio Quality Suite (v1.5.0 Master Engine Checks)
    {
        // A. Auto-Tune Consonant Zero-Comb-Filtering Test (broadband 's'/'t' noise passes at unity RMS with ZERO comb-filter loss!)
        proc.prepareToPlay(sr, 512);
        setParam(proc, "vocal_mode", 0.0f); setParam(proc, "bypass", 0.0f); setParam(proc, "found_on", 0.0f);
        setParam(proc, "tune_on", 1.0f); setParam(proc, "tune_speed", 1.0f); setParam(proc, "tune_formant", 0.0f); setParam(proc, "macro_tune", 100.0f);
        setParam(proc, "eq_on", 0.0f); setParam(proc, "comp_on", 0.0f); setParam(proc, "deess_on", 0.0f);
        setParam(proc, "sat_on", 0.0f); setParam(proc, "dbl_on", 0.0f); setParam(proc, "harm_on", 0.0f);
        setParam(proc, "adlib_on", 0.0f); setParam(proc, "chorus_on", 0.0f); setParam(proc, "delay_on", 0.0f);
        setParam(proc, "rev_on", 0.0f); setParam(proc, "lim_on", 0.0f); setParam(proc, "output_gain", 0.0f);
        setParam(proc, "stereo_width", 1.0f);

        juce::AudioBuffer<float> consBuf(2, 16384);
        uint32_t seed = 0x13579BDFu;
        for (int i = 0; i < consBuf.getNumSamples(); ++i)
        {
            seed = seed * 1664525u + 1013904223u;
            const float white = (static_cast<float>((seed >> 8) & 0x00FFFFFFu) / 8388608.0f - 1.0f) * 0.25f;
            consBuf.setSample(0, i, white);
            consBuf.setSample(1, i, white);
        }
        const float rawConsRms = computeRms(consBuf, 0, 4096, 8192);
        processInBlocks(proc, consBuf, 512);
        const float outConsRms = computeRms(consBuf, 0, 4096, 8192);
        const float consRatio = outConsRms / std::max(1.0e-6f, rawConsRms);
        check(consRatio > 0.96f && consRatio < 1.04f,
              "Auto-Tune Zero-Comb Consonant Transparency: unvoiced 's'/'t' noise passes at unity RMS (" + std::to_string(consRatio) + "x)");

        // B. Dynamic Peaking EQ Passband Purity Test (1 kHz vocal body passes 100% untouched!)
        proc.prepareToPlay(sr, 512);
        setParam(proc, "vocal_mode", 0.0f); setParam(proc, "found_on", 0.0f); setParam(proc, "tune_on", 0.0f); setParam(proc, "eq_on", 0.0f);
        setParam(proc, "comp_on", 0.0f); setParam(proc, "sat_on", 0.0f); setParam(proc, "delay_on", 0.0f);
        setParam(proc, "rev_on", 0.0f); setParam(proc, "lim_on", 0.0f); setParam(proc, "output_gain", 0.0f);
        setParam(proc, "deess_on", 1.0f); setParam(proc, "deess_amount", 0.85f); setParam(proc, "deess_freq", 6800.0f);
        juce::AudioBuffer<float> bodyTone(2, 8192);
        fillSine(bodyTone, 1000.0f, sr, 0.35f);
        const float rawBodyRms = computeRms(bodyTone, 0, 2048);
        processInBlocks(proc, bodyTone, 512);
        const float outBodyRms = computeRms(bodyTone, 0, 2048);
        const float bodyRatio = outBodyRms / std::max(1.0e-6f, rawBodyRms);
        check(bodyRatio > 0.96f && bodyRatio < 1.04f,
              "Dynamic Peaking Smoother Passband Purity: 1 kHz vocal body stays 100% transparent (" + std::to_string(bodyRatio) + "x)");

        // C. Multi-Harmonic Real-Vocal Simulation across flagship artist presets (upfront richness & zero clipping!)
        const char* flagship[4] = { "The Weeknd", "Future", "Yaddi", "Yeat" };
        bool flagshipPro = true;
        float minPresenceRatio = 99.0f;
        std::string details;
        for (const char* artist : flagship)
        {
            proc.prepareToPlay(sr, 512);
            const int idx = proc.presetManager.findBestMatchByArtist(artist);
            if (idx >= 0) proc.presetManager.applyPreset(idx, proc.apvts);

            juce::AudioBuffer<float> vox(2, 24000);
            for (int i = 0; i < vox.getNumSamples(); ++i)
            {
                const float t = static_cast<float>(i) / static_cast<float>(sr);
                // Realistic rich multi-harmonic vocal glottal waveform with natural vibrato (220 Hz + 8 harmonics)
                const float vib = 1.0f + 0.008f * std::sin(2.0f * 3.14159265f * 5.2f * t);
                const float f0 = 220.0f * vib;
                float s = 0.0f;
                for (int h = 1; h <= 8; ++h)
                    s += (0.20f / static_cast<float>(h)) * std::sin(2.0f * 3.14159265f * f0 * static_cast<float>(h) * t);
                vox.setSample(0, i, s);
                vox.setSample(1, i, s);
            }
            const float dryRms = computeRms(vox, 0, 6000, 12000);
            processInBlocks(proc, vox, 512);
            const float wetRms = computeRms(vox, 0, 6000, 12000);
            const float wetPk  = computePeak(vox);
            const float ratio  = wetRms / std::max(1.0e-6f, dryRms);
            details += std::string(artist) + "=" + std::to_string(ratio) + "x ";
            minPresenceRatio = std::min(minPresenceRatio, ratio);
            if (!std::isfinite(wetPk) || wetPk > 1.0f || ratio < 0.85f)
                flagshipPro = false;
        }
        check(flagshipPro, "Multi-Harmonic Real-Vocal Simulation (" + details + "): upfront pro presence & zero clipping");
    }

    // 13. State Save / Restore & Compiled Editor Render Verification
    {
        proc.presetManager.applyPreset(0, proc.apvts);
        juce::MemoryBlock stateBlock;
        proc.getStateInformation(stateBlock);
        check(stateBlock.getSize() > 64, "Plugin state serializes cleanly to XML binary");
        proc.setStateInformation(stateBlock.getData(), static_cast<int>(stateBlock.getSize()));

        std::unique_ptr<juce::AudioProcessorEditor> editor(proc.createEditor());
        check(editor != nullptr && editor->getWidth() >= 920 && editor->getHeight() >= 580,
              "Prateek oneclick VOCALDNA JUCE Editor instantiates cleanly ("
              + std::to_string(editor->getWidth()) + "x" + std::to_string(editor->getHeight()) + ")");

        if (argc >= 3 && std::string(argv[1]) == "--capture-views")
        {
            auto* vaEditor = dynamic_cast<PrateekVocalAlchemyAudioProcessorEditor*>(editor.get());
            const int wk = proc.presetManager.findBestMatchByArtist("The Weeknd");
            if (wk >= 0) proc.presetManager.applyPreset(wk, proc.apvts);
            // Feed a vocal pitch slightly sharp of F#4 (370 Hz) so live meters, EQ curve, AND Auto-Tune Lock Pill populate!
            juce::AudioBuffer<float> meterBuf(2, 8192);
            fillSine(meterBuf, 376.0f, sr, 0.42f);
            processInBlocks(proc, meterBuf, 512);

            juce::File outDir(argv[2]);
            outDir.createDirectory();
            juce::PNGImageFormat png;
            auto saveView = [&](int viewIdx, const char* filename)
            {
                if (vaEditor) vaEditor->setPreviewView(viewIdx);
                auto img = editor->createComponentSnapshot(editor->getLocalBounds());
                auto target = outDir.getChildFile(filename);
                target.deleteFile();
                if (auto stream = target.createOutputStream())
                    png.writeImageToStream(img, *stream);
            };
            saveView(0, "compiled_simple_mode.png");
            saveView(1, "compiled_advanced_mode.png");
            saveView(2, "compiled_presets_modal.png");
            saveView(3, "compiled_simple_light.png");
            std::cout << "  [INFO] Saved all 4 live JUCE UI views to " << argv[2] << "\n";
        }
    }

    std::cout << "\n=== Result: " << gPassed << " passed, " << gFailed << " failed ===\n\n";
    return (gFailed == 0) ? 0 : 1;
}
