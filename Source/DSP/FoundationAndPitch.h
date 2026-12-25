#pragma once

#include "VocalDSPCommon.h"

namespace VocalAlchemyDSP
{

// =============================================================================
// 1. FOUNDATION STAGE (24dB/oct Rumble HPF + Soft-Knee Vocal Gate + Mud Clean)
// =============================================================================
class FoundationStage
{
public:
    void prepare(double sampleRate)
    {
        sr = std::max(8000.0, sampleRate);
        reset();
        updateFilters(85.0f, 0.35f);
    }

    void reset() noexcept
    {
        for (int c = 0; c < 2; ++c)
        {
            hpf1[c].reset();
            hpf2[c].reset();
            mudFilter[c].reset();
        }
        gateEnv = 0.0f;
        gateGain = 1.0f;
        holdCounter = 0;
    }

    void updateFilters(float hpfHz, float cleanAmount) noexcept
    {
        const float f = clampf(hpfHz, 20.0f, 320.0f);
        const float mudDb = -clampf(cleanAmount, 0.0f, 1.0f) * 4.5f;
        if (std::abs(f - lastHpf) > 0.5f || std::abs(mudDb - lastMudDb) > 0.05f)
        {
            lastHpf = f;
            lastMudDb = mudDb;
            for (int c = 0; c < 2; ++c)
            {
                // True 4th-order Butterworth (24 dB/oct) Q stages: 0.5412 & 1.3066
                hpf1[c].setCoefficients(BiquadFilter::Type::HighPass, sr, f, 0.5412f);
                hpf2[c].setCoefficients(BiquadFilter::Type::HighPass, sr, f, 1.3066f);
                mudFilter[c].setCoefficients(BiquadFilter::Type::Peak, sr, 235.0f, 1.35f, mudDb);
            }
        }
    }

    inline void processStereo(float& l, float& r, bool enabled, float hpfHz, float gateThreshDb, float cleanAmount) noexcept
    {
        if (!enabled) return;

        updateFilters(hpfHz, cleanAmount);

        l = mudFilter[0].process(hpf2[0].process(hpf1[0].process(l)));
        r = mudFilter[1].process(hpf2[1].process(hpf1[1].process(r)));

        if (gateThreshDb > -68.0f)
        {
            const float peak = std::max(std::abs(l), std::abs(r));
            const float atk = static_cast<float>(1.0 - std::exp(-1.0 / (0.0018 * sr)));
            const float rel = static_cast<float>(1.0 - std::exp(-1.0 / (0.095 * sr)));
            gateEnv += (peak - gateEnv) * (peak > gateEnv ? atk : rel);

            const float envDb = gainToDb(gateEnv);
            float targetGain = 1.0f;
            if (envDb >= gateThreshDb)
            {
                holdCounter = static_cast<int>(0.075 * sr); // 75ms natural syllable tail hold
                targetGain = 1.0f;
            }
            else if (holdCounter > 0)
            {
                --holdCounter;
                targetGain = 1.0f;
            }
            else
            {
                const float under = gateThreshDb - envDb;
                const float attenDb = std::min(32.0f, under * 2.0f);
                targetGain = dbToGain(-attenDb);
            }

            const float gCoeff = (targetGain > gateGain)
                ? static_cast<float>(1.0 - std::exp(-1.0 / (0.0025 * sr)))
                : static_cast<float>(1.0 - std::exp(-1.0 / (0.125 * sr)));
            gateGain += (targetGain - gateGain) * gCoeff;
            l *= gateGain;
            r *= gateGain;
        }
    }

private:
    double sr = 44100.0;
    BiquadFilter hpf1[2], hpf2[2], mudFilter[2];
    float lastHpf = -1.0f, lastMudDb = 99.0f;
    float gateEnv = 0.0f, gateGain = 1.0f;
    int holdCounter = 0;
};

// =============================================================================
// 2. HIGH-QUALITY ASTRAL AUTO-TUNE / PITCH CORRECTION STAGE
//    - Pre-filtered YIN tracker with parabolic interpolation + 3-frame median
//      octave-jump rejection (eliminates false triggers on breath/plosives!)
//    - Voiced/unvoiced consonant preservation (keeps S/T/P razor-clean)
//    - Phase-smooth dual-tap pitch shifter + Formant Tilt sculpt
// =============================================================================
class AstralPitchStage
{
public:
    static constexpr int kFrameSize = 1024;
    static constexpr int kHopSize   = 256;

    void prepare(double sampleRate)
    {
        sr = std::max(8000.0, sampleRate);
        shifterL.prepare(sr, 26.0f);
        shifterR.prepare(sr, 26.0f);
        // Band-limit detector input (75 Hz - 1100 Hz) so sibilance/rumble never fool pitch tracking
        detHp.setCoefficients(BiquadFilter::Type::HighPass, sr, 75.0f, 0.7071f);
        detLp.setCoefficients(BiquadFilter::Type::LowPass, sr, 1150.0f, 0.7071f);
        formantTiltL.reset();
        formantTiltR.reset();
        ratioSmoother.prepare(sr, 18.0f, 1.0f);
        mixSmoother.prepare(sr, 14.0f, 0.0f);
        reset();
    }

    void reset() noexcept
    {
        shifterL.reset();
        shifterR.reset();
        detHp.reset();
        detLp.reset();
        ring.fill(0.0f);
        midiHist.fill(0.0f);
        histIdx = 0;
        ringWrite = 0;
        hopCounter = 0;
        detectedHz = 0.0f;
        detectedMidi = 0.0f;
        targetMidi = 0.0f;
        correctionCents = 0.0f;
        pitchConfidence = 0.0f;
        ratioSmoother.snap(1.0f);
        mixSmoother.snap(0.0f);
    }

    struct Telemetry
    {
        float detectedHz = 0.0f;
        float detectedMidi = 0.0f;
        float correctionCents = 0.0f;
        float confidence = 0.0f;
    };

    Telemetry getTelemetry() const noexcept
    {
        return { detectedHz, detectedMidi, correctionCents, pitchConfidence };
    }

    inline void processStereo(float& l, float& r, bool enabled,
                              int keyRoot, ScaleType scale,
                              float retuneAmount, float humanize, float formantShift) noexcept
    {
        const float monoRaw = 0.5f * (l + r);
        const float detFiltered = detLp.process(detHp.process(monoRaw));
        ring[static_cast<size_t>(ringWrite)] = detFiltered;
        ringWrite = (ringWrite + 1) & (kFrameSize - 1);

        if (++hopCounter >= kHopSize)
        {
            hopCounter = 0;
            runYinPitchDetection(keyRoot, scale, retuneAmount, humanize);
        }

        if (!enabled || retuneAmount <= 0.005f)
        {
            ratioSmoother.setTarget(1.0f);
            mixSmoother.setTarget(0.0f);
            ratioSmoother.next();
            mixSmoother.next();
            return;
        }

        // Smooth retune glide: retuneAmount=1 -> 1.2ms crisp lock; 0.3 -> 72ms natural ballad
        const float smoothMs = 1.2f + (1.0f - clampf(retuneAmount, 0.0f, 1.0f)) * 72.0f;
        ratioSmoother.setTimeMs(smoothMs);
        const float ratio = ratioSmoother.next();

        const float wetL = shifterL.process(l, ratio);
        const float wetR = shifterR.process(r, ratio);

        // Smooth voiced/unvoiced crossfade keeps consonants crisp with zero glitching
        const float targetMix = (pitchConfidence > 0.32f)
            ? clampf((pitchConfidence - 0.25f) * 1.6f * clampf(retuneAmount * 1.45f, 0.0f, 1.0f), 0.0f, 1.0f)
            : 0.0f;
        mixSmoother.setTarget(targetMix);
        const float activeMix = mixSmoother.next();

        l = l + (wetL - l) * activeMix;
        r = r + (wetR - r) * activeMix;

        if (std::abs(formantShift) > 0.02f)
        {
            if (std::abs(formantShift - lastFormant) > 0.015f)
            {
                lastFormant = formantShift;
                const float g = clampf(formantShift, -1.0f, 1.0f) * 5.2f;
                formantTiltL.setCoefficients(BiquadFilter::Type::HighShelf, sr, 1500.0f, 0.68f, g);
                formantTiltR.setCoefficients(BiquadFilter::Type::HighShelf, sr, 1500.0f, 0.68f, g);
            }
            l = formantTiltL.process(l);
            r = formantTiltR.process(r);
        }
    }

private:
    static float median3(float a, float b, float c) noexcept
    {
        if (a > b) std::swap(a, b);
        if (b > c) std::swap(b, c);
        if (a > b) std::swap(a, b);
        return b;
    }

    void runYinPitchDetection(int keyRoot, ScaleType scale, float retuneAmount, float humanize) noexcept
    {
        std::array<float, kFrameSize> x {};
        float energy = 0.0f;
        for (int i = 0; i < kFrameSize; ++i)
        {
            const float s = ring[static_cast<size_t>((ringWrite + i) & (kFrameSize - 1))];
            x[static_cast<size_t>(i)] = s;
            energy += s * s;
        }

        const float rms = std::sqrt(energy / static_cast<float>(kFrameSize));
        if (rms < 0.0035f)
        {
            pitchConfidence *= 0.68f;
            ratioSmoother.setTarget(1.0f);
            correctionCents *= 0.8f;
            return;
        }

        const int maxLag = std::min(kFrameSize / 2 - 2, static_cast<int>(sr / 75.0));
        const int minLag = std::max(16, static_cast<int>(sr / 980.0));
        const int W = kFrameSize / 2;

        std::array<float, kFrameSize / 2> cmnd {};
        float runningSum = 0.0f;
        cmnd[0] = 1.0f;

        for (int tau = 1; tau <= maxLag; ++tau)
        {
            float d = 0.0f;
            for (int j = 0; j < W; j += 2)
            {
                const float delta = x[static_cast<size_t>(j)] - x[static_cast<size_t>(j + tau)];
                d += delta * delta;
            }
            runningSum += d;
            cmnd[static_cast<size_t>(tau)] = (runningSum > 1.0e-12f) ? (d * static_cast<float>(tau) / runningSum) : 1.0f;
        }

        int bestTau = -1;
        float bestVal = 1.0f;
        for (int tau = minLag; tau < maxLag - 1; ++tau)
        {
            const float v = cmnd[static_cast<size_t>(tau)];
            if (v < 0.18f)
            {
                while (tau + 1 < maxLag && cmnd[static_cast<size_t>(tau + 1)] < cmnd[static_cast<size_t>(tau)])
                    ++tau;
                bestTau = tau;
                bestVal = cmnd[static_cast<size_t>(tau)];
                break;
            }
            if (v < bestVal)
            {
                bestVal = v;
                bestTau = tau;
            }
        }

        if (bestTau <= minLag || bestTau >= maxLag - 1 || bestVal > 0.34f)
        {
            pitchConfidence *= 0.72f;
            ratioSmoother.setTarget(1.0f);
            return;
        }

        const float y0 = cmnd[static_cast<size_t>(bestTau - 1)];
        const float y1 = cmnd[static_cast<size_t>(bestTau)];
        const float y2 = cmnd[static_cast<size_t>(bestTau + 1)];
        const float denom = 2.0f * (2.0f * y1 - y0 - y2);
        float refinedTau = static_cast<float>(bestTau);
        if (std::abs(denom) > 1.0e-7f)
            refinedTau += clampf((y2 - y0) / denom, -0.5f, 0.5f);

        const float rawHz = static_cast<float>(sr) / std::max(1.0f, refinedTau);
        if (rawHz < 72.0f || rawHz > 1000.0f)
        {
            pitchConfidence *= 0.72f;
            return;
        }

        const float rawMidi = freqToMidi(rawHz);

        // 3-frame median filter eliminates single-frame octave glitches cleanly
        midiHist[static_cast<size_t>(histIdx)] = rawMidi;
        histIdx = (histIdx + 1) % 3;
        const float stableMidi = (midiHist[0] > 20.0f && midiHist[1] > 20.0f && midiHist[2] > 20.0f)
            ? median3(midiHist[0], midiHist[1], midiHist[2])
            : rawMidi;

        detectedMidi = stableMidi;
        detectedHz = midiToFreq(stableMidi);
        pitchConfidence = clampf(1.0f - bestVal * 2.1f, 0.0f, 1.0f);

        targetMidi = quantizeMidiToScale(detectedMidi, keyRoot, scale);
        float semitoneErr = targetMidi - detectedMidi;

        // Vibrato-preserving Humanize deadzone
        const float humanDeadzone = clampf(humanize, 0.0f, 1.0f) * 0.38f;
        if (std::abs(semitoneErr) < humanDeadzone)
            semitoneErr *= (1.0f - humanize * 0.78f);

        const float strength = clampf(retuneAmount, 0.0f, 1.0f);
        const float appliedSemitones = clampf(semitoneErr * strength, -4.0f, 4.0f);
        correctionCents = appliedSemitones * 100.0f;

        const float targetRatio = std::pow(2.0f, appliedSemitones / 12.0f);
        ratioSmoother.setTarget(clampf(targetRatio, 0.75f, 1.35f));
    }

    double sr = 44100.0;
    std::array<float, kFrameSize> ring {};
    std::array<float, 3> midiHist {};
    int histIdx = 0;
    int ringWrite = 0;
    int hopCounter = 0;

    BiquadFilter detHp, detLp;
    DualTapPitchShifter shifterL, shifterR;
    BiquadFilter formantTiltL, formantTiltR;
    OnePoleSmoother ratioSmoother, mixSmoother;

    float lastFormant = 0.0f;
    float detectedHz = 0.0f;
    float detectedMidi = 0.0f;
    float targetMidi = 0.0f;
    float correctionCents = 0.0f;
    float pitchConfidence = 0.0f;
};

} // namespace VocalAlchemyDSP
