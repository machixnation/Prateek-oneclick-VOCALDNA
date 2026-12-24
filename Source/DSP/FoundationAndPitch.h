#pragma once

#include "VocalDSPCommon.h"

namespace VocalAlchemyDSP
{

// =============================================================================
// 1. FOUNDATION STAGE (Rumble HPF + Smooth Vocal Noise Gate + Proximity Clean)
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
                // 24 dB/oct Linkwitz-Riley-like cascade for clean rumble removal
                hpf1[c].setCoefficients(BiquadFilter::Type::HighPass, sr, f, 0.7071f);
                hpf2[c].setCoefficients(BiquadFilter::Type::HighPass, sr, f, 0.7071f);
                mudFilter[c].setCoefficients(BiquadFilter::Type::Peak, sr, 240.0f, 1.4f, mudDb);
            }
        }
    }

    inline void processStereo(float& l, float& r, bool enabled, float hpfHz, float gateThreshDb, float cleanAmount) noexcept
    {
        if (!enabled) return;

        updateFilters(hpfHz, cleanAmount);

        l = mudFilter[0].process(hpf2[0].process(hpf1[0].process(l)));
        r = mudFilter[1].process(hpf2[1].process(hpf1[1].process(r)));

        // Smooth soft-knee vocal noise gate (disabled when threshold <= -68 dB)
        if (gateThreshDb > -68.0f)
        {
            const float peak = std::max(std::abs(l), std::abs(r));
            const float atk = static_cast<float>(1.0 - std::exp(-1.0 / (0.002 * sr)));
            const float rel = static_cast<float>(1.0 - std::exp(-1.0 / (0.080 * sr)));
            gateEnv += (peak - gateEnv) * (peak > gateEnv ? atk : rel);

            const float envDb = gainToDb(gateEnv);
            float targetGain = 1.0f;
            if (envDb >= gateThreshDb)
            {
                holdCounter = static_cast<int>(0.065 * sr); // 65ms vocal syllable hold
                targetGain = 1.0f;
            }
            else if (holdCounter > 0)
            {
                --holdCounter;
                targetGain = 1.0f;
            }
            else
            {
                // Soft 12dB knee downward expansion (keeps room tone natural)
                const float under = gateThreshDb - envDb;
                const float attenDb = std::min(36.0f, under * 2.2f);
                targetGain = dbToGain(-attenDb);
            }

            const float gCoeff = (targetGain > gateGain)
                ? static_cast<float>(1.0 - std::exp(-1.0 / (0.003 * sr)))
                : static_cast<float>(1.0 - std::exp(-1.0 / (0.110 * sr)));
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
// 2. ASTRAL AUTO-TUNE / PITCH CORRECTION STAGE
//    - Real-time YIN pitch detector with parabolic sub-sample interpolation
//    - Musical scale quantizer (12 keys x 5 scales)
//    - Smooth Retune Speed, Humanize (vibrato retention), & Formant Tone Tilt
// =============================================================================
class AstralPitchStage
{
public:
    static constexpr int kFrameSize = 1024;
    static constexpr int kHopSize   = 256;

    void prepare(double sampleRate)
    {
        sr = std::max(8000.0, sampleRate);
        shifterL.prepare(sr, 24.0f);
        shifterR.prepare(sr, 24.0f);
        formantTiltL.reset();
        formantTiltR.reset();
        ratioSmoother.prepare(sr, 22.0f, 1.0f);
        reset();
    }

    void reset() noexcept
    {
        shifterL.reset();
        shifterR.reset();
        ring.fill(0.0f);
        ringWrite = 0;
        hopCounter = 0;
        detectedHz = 0.0f;
        detectedMidi = 0.0f;
        targetMidi = 0.0f;
        correctionCents = 0.0f;
        pitchConfidence = 0.0f;
        ratioSmoother.snap(1.0f);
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

    // retuneAmount: 0..1 (0 = subtle/off, 1 = 0ms hard snap)
    // humanize: 0..1 (preserves natural vibrato/micro-pitch)
    // formantShift: -1..+1 (darker chest resonance <-> brighter airier formant)
    inline void processStereo(float& l, float& r, bool enabled,
                              int keyRoot, ScaleType scale,
                              float retuneAmount, float humanize, float formantShift) noexcept
    {
        const float mono = 0.5f * (l + r);
        ring[static_cast<size_t>(ringWrite)] = mono;
        ringWrite = (ringWrite + 1) & (kFrameSize - 1);

        if (++hopCounter >= kHopSize)
        {
            hopCounter = 0;
            runYinPitchDetection(keyRoot, scale, retuneAmount, humanize);
        }

        if (!enabled || retuneAmount <= 0.005f)
        {
            ratioSmoother.setTarget(1.0f);
            ratioSmoother.next();
            return;
        }

        // Smooth retune time: retuneAmount=1 -> 1.5ms hard lock; 0.3 -> 65ms gentle glide
        const float smoothMs = 1.5f + (1.0f - clampf(retuneAmount, 0.0f, 1.0f)) * 75.0f;
        ratioSmoother.setTimeMs(smoothMs);
        const float ratio = ratioSmoother.next();

        const float wetL = shifterL.process(l, ratio);
        const float wetR = shifterR.process(r, ratio);

        // Subtle blend toward wet proportional to confidence + retuneAmount (avoids unvoiced consonant artifacts!)
        const float activeMix = clampf(pitchConfidence * clampf(retuneAmount * 1.4f, 0.0f, 1.0f), 0.0f, 1.0f);
        l = l + (wetL - l) * activeMix;
        r = r + (wetR - r) * activeMix;

        // Formant / vocal character tilt filter (-6 to +6 dB spectral pivot at 1.4 kHz)
        if (std::abs(formantShift) > 0.02f)
        {
            if (std::abs(formantShift - lastFormant) > 0.02f)
            {
                lastFormant = formantShift;
                const float g = clampf(formantShift, -1.0f, 1.0f) * 5.0f;
                formantTiltL.setCoefficients(BiquadFilter::Type::HighShelf, sr, 1450.0f, 0.7f, g);
                formantTiltR.setCoefficients(BiquadFilter::Type::HighShelf, sr, 1450.0f, 0.7f, g);
            }
            l = formantTiltL.process(l);
            r = formantTiltR.process(r);
        }
    }

private:
    void runYinPitchDetection(int keyRoot, ScaleType scale, float retuneAmount, float humanize) noexcept
    {
        // Copy linearized frame from ring buffer
        std::array<float, kFrameSize> x {};
        float energy = 0.0f;
        for (int i = 0; i < kFrameSize; ++i)
        {
            const float s = ring[static_cast<size_t>((ringWrite + i) & (kFrameSize - 1))];
            x[static_cast<size_t>(i)] = s;
            energy += s * s;
        }

        const float rms = std::sqrt(energy / static_cast<float>(kFrameSize));
        if (rms < 0.004f)
        {
            pitchConfidence *= 0.7f;
            ratioSmoother.setTarget(1.0f);
            correctionCents *= 0.8f;
            return;
        }

        // Vocal pitch range: ~75 Hz to ~950 Hz
        const int maxLag = std::min(kFrameSize / 2 - 2, static_cast<int>(sr / 75.0));
        const int minLag = std::max(16, static_cast<int>(sr / 950.0));
        const int W = kFrameSize / 2;

        std::array<float, kFrameSize / 2> diff {};
        std::array<float, kFrameSize / 2> cmnd {};

        float runningSum = 0.0f;
        cmnd[0] = 1.0f;

        // Compute YIN difference & cumulative mean normalized difference (step 2 for fast realtime CPU)
        for (int tau = 1; tau <= maxLag; ++tau)
        {
            float d = 0.0f;
            for (int j = 0; j < W; j += 2)
            {
                const float delta = x[static_cast<size_t>(j)] - x[static_cast<size_t>(j + tau)];
                d += delta * delta;
            }
            diff[static_cast<size_t>(tau)] = d;
            runningSum += d;
            cmnd[static_cast<size_t>(tau)] = (runningSum > 1.0e-12f) ? (d * static_cast<float>(tau) / runningSum) : 1.0f;
        }

        // Absolute threshold search for first dip below 0.22
        int bestTau = -1;
        float bestVal = 1.0f;
        for (int tau = minLag; tau < maxLag - 1; ++tau)
        {
            const float v = cmnd[static_cast<size_t>(tau)];
            if (v < 0.22f)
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

        if (bestTau <= minLag || bestTau >= maxLag - 1 || bestVal > 0.36f)
        {
            pitchConfidence *= 0.75f;
            ratioSmoother.setTarget(1.0f);
            return;
        }

        // Parabolic interpolation around bestTau for sub-cent pitch precision
        const float y0 = cmnd[static_cast<size_t>(bestTau - 1)];
        const float y1 = cmnd[static_cast<size_t>(bestTau)];
        const float y2 = cmnd[static_cast<size_t>(bestTau + 1)];
        const float denom = 2.0f * (2.0f * y1 - y0 - y2);
        float refinedTau = static_cast<float>(bestTau);
        if (std::abs(denom) > 1.0e-7f)
            refinedTau += clampf((y2 - y0) / denom, -0.5f, 0.5f);

        const float hz = static_cast<float>(sr) / std::max(1.0f, refinedTau);
        if (hz < 70.0f || hz > 1000.0f)
        {
            pitchConfidence *= 0.75f;
            return;
        }

        detectedHz = hz;
        detectedMidi = freqToMidi(hz);
        pitchConfidence = clampf(1.0f - bestVal * 2.2f, 0.0f, 1.0f);

        targetMidi = quantizeMidiToScale(detectedMidi, keyRoot, scale);
        float semitoneErr = targetMidi - detectedMidi;

        // Humanize preserves small natural vibrato (< 35 cents) while still fixing bigger pitch errors
        const float humanDeadzone = clampf(humanize, 0.0f, 1.0f) * 0.35f;
        if (std::abs(semitoneErr) < humanDeadzone)
        {
            semitoneErr *= (1.0f - humanize * 0.75f);
        }

        const float strength = clampf(retuneAmount, 0.0f, 1.0f);
        const float appliedSemitones = clampf(semitoneErr * strength, -4.0f, 4.0f);
        correctionCents = appliedSemitones * 100.0f;

        const float targetRatio = std::pow(2.0f, appliedSemitones / 12.0f);
        ratioSmoother.setTarget(clampf(targetRatio, 0.75f, 1.35f));
    }

    double sr = 44100.0;
    std::array<float, kFrameSize> ring {};
    int ringWrite = 0;
    int hopCounter = 0;

    DualTapPitchShifter shifterL, shifterR;
    BiquadFilter formantTiltL, formantTiltR;
    OnePoleSmoother ratioSmoother;

    float lastFormant = 0.0f;
    float detectedHz = 0.0f;
    float detectedMidi = 0.0f;
    float targetMidi = 0.0f;
    float correctionCents = 0.0f;
    float pitchConfidence = 0.0f;
};

} // namespace VocalAlchemyDSP
