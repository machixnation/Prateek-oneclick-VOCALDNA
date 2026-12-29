#pragma once

#include "VocalDSPCommon.h"

namespace VocalAlchemyDSP
{

// =============================================================================
// 1. FOUNDATION STAGE (Smooth Studio 18dB/oct Butterworth HPF + Optional Soft Gate)
//    - 18dB/oct (1st-order + 2nd-order Q=1.0) removes sub-rumble cleanly while
//      preserving rich vocal chest warmth & natural low-mid phase coherence.
//    - Gate defaults to -70 dB (OFF) so breaths and quiet vocal tails stay
//      100% pure with zero chattering or pumping.
// =============================================================================
class FoundationStage
{
public:
    void prepare(double sampleRate)
    {
        sr = std::max(8000.0, sampleRate);
        reset();
        updateFilters(75.0f, 0.20f);
    }

    void reset() noexcept
    {
        for (int c = 0; c < 2; ++c)
        {
            hpf2[c].reset();
            hp1PrevX[c] = 0.0f;
            hp1PrevY[c] = 0.0f;
            proxFilter[c].reset();
        }
        gateEnv = 0.0f;
        gateGain = 1.0f;
        holdCounter = 0;
    }

    void updateFilters(float hpfHz, float cleanAmount) noexcept
    {
        const float f = clampf(hpfHz, 20.0f, 260.0f);
        // Gentle close-mic proximity control at 145 Hz (max -1.6 dB) — leaves 200-350 Hz chest warmth intact!
        const float proxDb = -clampf(cleanAmount, 0.0f, 1.0f) * 1.6f;
        if (std::abs(f - lastHpf) > 0.5f || std::abs(proxDb - lastProxDb) > 0.05f)
        {
            lastHpf = f;
            lastProxDb = proxDb;
            // 1st-order matched pole for 3rd-order (18 dB/oct) Butterworth HPF
            const double w = 2.0 * 3.14159265358979323846 * static_cast<double>(f) / sr;
            const double alpha = std::exp(-w);
            hp1A = static_cast<float>(alpha);
            hp1B = static_cast<float>(0.5 * (1.0 + alpha));
            for (int c = 0; c < 2; ++c)
            {
                hpf2[c].setCoefficients(BiquadFilter::Type::HighPass, sr, f, 1.0f);
                proxFilter[c].setCoefficients(BiquadFilter::Type::Peak, sr, 145.0f, 1.15f, proxDb);
            }
        }
    }

    inline void processStereo(float& l, float& r, bool enabled, float hpfHz, float gateThreshDb, float cleanAmount) noexcept
    {
        if (!enabled) return;

        updateFilters(hpfHz, cleanAmount);

        auto run18dB = [&](float x, int c) noexcept -> float
        {
            const float y1 = flushDenormal(hp1B * (x - hp1PrevX[c]) + hp1A * hp1PrevY[c]);
            hp1PrevX[c] = x;
            hp1PrevY[c] = y1;
            return proxFilter[c].process(hpf2[c].process(y1));
        };

        l = run18dB(l, 0);
        r = run18dB(r, 1);

        if (gateThreshDb > -68.0f)
        {
            const float peak = std::max(std::abs(l), std::abs(r));
            const float atk = static_cast<float>(1.0 - std::exp(-1.0 / (0.002 * sr)));
            const float rel = static_cast<float>(1.0 - std::exp(-1.0 / (0.110 * sr)));
            gateEnv += (peak - gateEnv) * (peak > gateEnv ? atk : rel);

            const float envDb = gainToDb(gateEnv);
            float targetGain = 1.0f;
            if (envDb >= gateThreshDb)
            {
                holdCounter = static_cast<int>(0.090 * sr);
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
                const float attenDb = std::min(28.0f, under * 1.8f);
                targetGain = dbToGain(-attenDb);
            }

            const float gCoeff = (targetGain > gateGain)
                ? static_cast<float>(1.0 - std::exp(-1.0 / (0.003 * sr)))
                : static_cast<float>(1.0 - std::exp(-1.0 / (0.140 * sr)));
            gateGain += (targetGain - gateGain) * gCoeff;
            l *= gateGain;
            r *= gateGain;
        }
    }

private:
    double sr = 44100.0;
    BiquadFilter hpf2[2], proxFilter[2];
    float hp1A = 0.99f, hp1B = 0.995f;
    float hp1PrevX[2] { 0.0f, 0.0f };
    float hp1PrevY[2] { 0.0f, 0.0f };
    float lastHpf = -1.0f, lastProxDb = 99.0f;
    float gateEnv = 0.0f, gateGain = 1.0f;
    int holdCounter = 0;
};

// =============================================================================
// 2. TRUE PERIOD-LOCKED PHASE-COHERENT AUTO-TUNE (Studio Zero-Comb PSOLA)
//    - Full-resolution YIN pitch tracker with parabolic interpolation + ZCR
//      unvoiced consonant detector + +/-22 cent sticky note hysteresis
//    - Period-locked dual-tap crossfader (2*k*T0 window -> 100% phase-coherent
//      splice with ZERO tremolo & ZERO metallic buzz on voiced notes)
//    - CRITICAL PRO FIX: On unvoiced consonants ('s'/'t'/'k'/'p'), breaths, and
//      in-tune notes (|ratio - 1| < 0.0022), smoothly crossfades to a SINGLE
//      clean dry delay tap -> ZERO comb-filtering on EVERY word!
// =============================================================================
class PeriodLockedPitchShifter
{
public:
    void prepare(double sampleRate)
    {
        sr = std::max(8000.0, sampleRate);
        const int maxSamp = static_cast<int>(sr * 0.10) + 128; // up to 100ms buffer
        delay.prepare(maxSamp);
        activeMixSmoother.prepare(sr, 7.0f, 0.0f);
        reset();
    }

    void reset() noexcept
    {
        delay.clear();
        phase = 0.0f;
        period1 = static_cast<float>(sr / 220.0) * 2.0f;
        period2 = period1;
        pendingPeriod = period1;
        hasLockedOnce = false;
        activeMixSmoother.snap(0.0f);
    }

    void setDetectedPeriodSamples(float periodSamples) noexcept
    {
        // Tap 2 is offset by 0.5 * window from Tap 1.
        // Window MUST be an EVEN integer multiple (2*k*T0) of periodSamples so
        // 0.5 * window = k * T0 -> 100% phase-coherent splice with ZERO cancellation!
        if (periodSamples < 20.0f) return;
        const float minWin = static_cast<float>(sr * 0.010);
        const float maxWin = static_cast<float>(sr * 0.044);
        const float twoT0  = periodSamples * 2.0f;

        float win = twoT0;
        while (win < minWin) win += twoT0;
        if (win > maxWin && win > twoT0) win = std::max(twoT0, win - twoT0);
        pendingPeriod = clampf(win, 64.0f, static_cast<float>(sr * 0.080));

        if (!hasLockedOnce)
        {
            period1 = pendingPeriod;
            period2 = pendingPeriod;
            hasLockedOnce = true;
        }
    }

    inline float process(float x, float ratio, bool voiced) noexcept
    {
        delay.push(x);

        const float r = clampf(ratio, 0.5f, 2.0f);
        const bool needsShift = voiced && (std::abs(r - 1.0f) >= 0.0022f);
        activeMixSmoother.setTarget(needsShift ? 1.0f : 0.0f);
        const float wetMix = activeMixSmoother.next();

        // Single-tap pure transparent signal (zero comb filtering on consonants/breaths/in-tune!)
        const float pureTap = delay.readCubic(4.0f);

        if (wetMix < 0.0005f)
        {
            // Keep phase aligned at 0.0 so the next voiced shift starts cleanly with w1=0!
            phase = 0.0f;
            period1 = pendingPeriod;
            period2 = pendingPeriod;
            return pureTap;
        }

        const float prevPhase = phase;
        const float refPeriod = std::max(64.0f, 0.5f * (period1 + period2));
        const float rate = (1.0f - r) / refPeriod;
        phase += rate;

        // Update period1 ONLY when Tap 1 weight w1 == 0 (phase wraps through 0.0) -> ZERO clicks!
        if (phase >= 1.0f)
        {
            phase -= 1.0f;
            period1 = pendingPeriod;
        }
        else if (phase < 0.0f)
        {
            phase += 1.0f;
            period1 = pendingPeriod;
        }
        // Update period2 ONLY when Tap 2 weight w2 == 0 (phase crosses 0.5) -> ZERO clicks!
        else if ((prevPhase < 0.5f && phase >= 0.5f) || (prevPhase > 0.5f && phase <= 0.5f))
        {
            period2 = pendingPeriod;
        }

        float p2 = phase + 0.5f;
        if (p2 >= 1.0f) p2 -= 1.0f;

        // Raised-cosine Hann weights sum identically to 1.0 (constant unity amplitude!)
        const float w1 = 0.5f * (1.0f - std::cos(kTwoPi * phase));
        const float w2 = 1.0f - w1;

        const float d1 = 4.0f + phase * period1;
        const float d2 = 4.0f + p2    * period2;
        const float shifted = delay.readCubic(d1) * w1 + delay.readCubic(d2) * w2;

        return pureTap + (shifted - pureTap) * wetMix;
    }

private:
    double sr = 44100.0;
    RingDelayLine delay;
    OnePoleSmoother activeMixSmoother;
    float phase = 0.0f;
    float period1 = 400.0f;
    float period2 = 400.0f;
    float pendingPeriod = 400.0f;
    bool hasLockedOnce = false;
};

class AstralPitchStage
{
public:
    static constexpr int kFrameSize = 1024;
    static constexpr int kHopSize   = 128; // Fast 2.6ms pitch tracking hop for instant Antares-style lock!

    void prepare(double sampleRate)
    {
        sr = std::max(8000.0, sampleRate);
        shifterL.prepare(sr);
        shifterR.prepare(sr);
        detHp.setCoefficients(BiquadFilter::Type::HighPass, sr, 75.0f, 0.7071f);
        detLp.setCoefficients(BiquadFilter::Type::LowPass, sr, 1200.0f, 0.7071f);
        formantTiltL.reset();
        formantTiltR.reset();
        ratioSmoother.prepare(sr, 12.0f, 1.0f);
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
        zcrCount = 0;
        prevRawMono = 0.0f;
        isVoicedFrame = false;
        lastLockedTargetMidi = 0.0f;
        detectedHz = 0.0f;
        detectedMidi = 0.0f;
        targetMidi = 0.0f;
        correctionCents = 0.0f;
        pitchConfidence = 0.0f;
        prevTau = 0.0f;
        ratioSmoother.snap(1.0f);
    }

    struct Telemetry
    {
        float detectedHz = 0.0f;
        float detectedMidi = 0.0f;
        float targetMidi = 0.0f;
        float correctionCents = 0.0f;
        float confidence = 0.0f;
    };

    Telemetry getTelemetry() const noexcept
    {
        return { detectedHz, detectedMidi, targetMidi, correctionCents, pitchConfidence };
    }

    inline void processStereo(float& l, float& r, bool enabled,
                              int keyRoot, ScaleType scale,
                              float retuneAmount, float humanize, float formantShift) noexcept
    {
        const float monoRaw = 0.5f * (l + r);
        if ((monoRaw >= 0.0f && prevRawMono < 0.0f) || (monoRaw < 0.0f && prevRawMono >= 0.0f))
            ++zcrCount;
        prevRawMono = monoRaw;

        const float detFiltered = detLp.process(detHp.process(monoRaw));
        ring[static_cast<size_t>(ringWrite)] = detFiltered;
        ringWrite = (ringWrite + 1) & (kFrameSize - 1);

        if (++hopCounter >= kHopSize)
        {
            // Zero-crossing frequency estimate for sibilant/fricative consonant detection
            const float zcrHz = (static_cast<float>(zcrCount) * 0.5f) * static_cast<float>(sr) / static_cast<float>(kHopSize);
            zcrCount = 0;
            hopCounter = 0;
            runYinPitchDetection(keyRoot, scale, retuneAmount, humanize, zcrHz);
        }

        if (!enabled || retuneAmount <= 0.01f)
        {
            ratioSmoother.setTarget(1.0f);
            ratioSmoother.next();
            return;
        }

        // Exponential retune response:
        // retuneAmount = 1.00 -> 1.5 ms (instant hard Travis/T-Pain snap!)
        // retuneAmount = 0.70 -> 18 ms  (crisp modern Pop/R&B)
        // retuneAmount = 0.35 -> 65 ms  (natural organic ballad)
        const float inv = 1.0f - clampf(retuneAmount, 0.0f, 1.0f);
        const float smoothMs = 1.5f + inv * inv * 95.0f;
        ratioSmoother.setTimeMs(smoothMs);
        const float ratio = ratioSmoother.next();

        // Period-locked PSOLA when voiced & shifting; pure single-tap dry bypass on consonants!
        l = shifterL.process(l, ratio, isVoicedFrame);
        r = shifterR.process(r, ratio, isVoicedFrame);

        if (std::abs(formantShift) > 0.02f)
        {
            if (std::abs(formantShift - lastFormant) > 0.015f)
            {
                lastFormant = formantShift;
                const float g = clampf(formantShift, -1.0f, 1.0f) * 3.8f;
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

    void runYinPitchDetection(int keyRoot, ScaleType scale, float retuneAmount, float humanize, float zcrHz) noexcept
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
        // Reject silence and unvoiced fricatives/sibilants ('s'/'t'/'sh'/'f' have high ZCR > 2800 Hz!)
        if (rms < 0.0025f || zcrHz > 2800.0f)
        {
            isVoicedFrame = false;
            pitchConfidence *= 0.60f;
            ratioSmoother.setTarget(1.0f);
            correctionCents *= 0.72f;
            if (rms < 0.0012f) lastLockedTargetMidi = 0.0f;
            return;
        }

        // Vocal fundamental range: 80 Hz (E2) to 1050 Hz (C6)
        const int maxLag = std::min(kFrameSize / 2 - 2, static_cast<int>(sr / 80.0));
        const int minLag = std::max(16, static_cast<int>(sr / 1050.0));
        const int W = kFrameSize / 2;

        std::array<float, kFrameSize / 2> cmnd {};
        float runningSum = 0.0f;
        cmnd[0] = 1.0f;

        // Full-resolution YIN CMND (every sample -> rock-solid accuracy on real microphones!)
        for (int tau = 1; tau <= maxLag; ++tau)
        {
            float d = 0.0f;
            for (int j = 0; j < W; ++j)
            {
                const float delta = x[static_cast<size_t>(j)] - x[static_cast<size_t>(j + tau)];
                d += delta * delta;
            }
            runningSum += d;
            cmnd[static_cast<size_t>(tau)] = (runningSum > 1.0e-12f) ? (d * static_cast<float>(tau) / runningSum) : 1.0f;
        }

        // Find first clear periodic minimum below threshold 0.22 (avoids subharmonic octave drops!)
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

        if (bestTau <= minLag || bestTau >= maxLag - 1 || bestVal > 0.34f)
        {
            // Unvoiced consonant / breath -> pure single-tap transparent bypass!
            isVoicedFrame = false;
            pitchConfidence *= 0.60f;
            ratioSmoother.setTarget(1.0f);
            return;
        }

        // Parabolic sub-sample refinement
        const float y0 = cmnd[static_cast<size_t>(bestTau - 1)];
        const float y1 = cmnd[static_cast<size_t>(bestTau)];
        const float y2 = cmnd[static_cast<size_t>(bestTau + 1)];
        const float denom = 2.0f * (2.0f * y1 - y0 - y2);
        float refinedTau = static_cast<float>(bestTau);
        if (std::abs(denom) > 1.0e-7f)
            refinedTau += clampf((y2 - y0) / denom, -0.5f, 0.5f);

        shifterL.setDetectedPeriodSamples(refinedTau);
        shifterR.setDetectedPeriodSamples(refinedTau);
        prevTau = refinedTau;

        const float rawHz = static_cast<float>(sr) / std::max(1.0f, refinedTau);
        if (rawHz < 75.0f || rawHz > 1100.0f)
        {
            isVoicedFrame = false;
            pitchConfidence *= 0.65f;
            ratioSmoother.setTarget(1.0f);
            return;
        }

        const float rawMidi = freqToMidi(rawHz);
        midiHist[static_cast<size_t>(histIdx)] = rawMidi;
        histIdx = (histIdx + 1) % 3;
        const float stableMidi = (midiHist[0] > 20.0f && midiHist[1] > 20.0f && midiHist[2] > 20.0f)
            ? median3(midiHist[0], midiHist[1], midiHist[2])
            : rawMidi;

        isVoicedFrame = true;
        detectedMidi = stableMidi;
        detectedHz = midiToFreq(stableMidi);
        pitchConfidence = clampf(1.0f - bestVal * 2.0f, 0.0f, 1.0f);

        float candidateTarget = quantizeMidiToScale(detectedMidi, keyRoot, scale);
        // Antares-style +/-20 cent sticky note hysteresis prevents rapid warble near semitone boundaries!
        if (lastLockedTargetMidi > 20.0f
            && isNoteInScale(static_cast<int>(std::round(lastLockedTargetMidi)), keyRoot, scale)
            && std::abs(detectedMidi - lastLockedTargetMidi) < 0.70f
            && std::abs(candidateTarget - lastLockedTargetMidi) <= 1.5f)
        {
            // Keep locked on previous note until singer clearly crosses +20 cents past midpoint
            if (std::abs(detectedMidi - candidateTarget) > 0.30f)
                candidateTarget = lastLockedTargetMidi;
        }
        targetMidi = candidateTarget;
        lastLockedTargetMidi = targetMidi;

        float semitoneErr = targetMidi - detectedMidi;

        // Humanize preserves natural gentle vibrato only when retuneAmount < 0.90
        const float effHumanize = clampf(humanize, 0.0f, 1.0f) * clampf((0.96f - retuneAmount) * 2.5f, 0.0f, 1.0f);
        const float humanDeadzone = effHumanize * 0.35f;
        if (std::abs(semitoneErr) < humanDeadzone)
            semitoneErr *= (1.0f - effHumanize * 0.75f);

        // Full correction strength scales cleanly from subtle nudge to 100% locked onto target note!
        const float lockStrength = clampf(retuneAmount * 1.15f, 0.0f, 1.0f);
        const float appliedSemitones = clampf(semitoneErr * lockStrength, -4.0f, 4.0f);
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
    int zcrCount = 0;
    float prevRawMono = 0.0f;
    bool isVoicedFrame = false;
    float lastLockedTargetMidi = 0.0f;
    float prevTau = 0.0f;

    BiquadFilter detHp, detLp;
    PeriodLockedPitchShifter shifterL, shifterR;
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
