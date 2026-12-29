#pragma once

#include "VocalDSPCommon.h"

namespace VocalAlchemyDSP
{

// =============================================================================
// 9. TEMPO-SYNCED PING-PONG & THROW DELAY WITH BUILT-IN VOCAL DUCKING
// =============================================================================
class VocalThrowDelay
{
public:
    enum class SyncDiv : int
    {
        Quarter = 0,
        Eighth = 1,
        DottedEighth = 2,
        Sixteenth = 3,
        Slapback = 4
    };

    void prepare(double sampleRate)
    {
        sr = std::max(8000.0, sampleRate);
        const int maxSamp = static_cast<int>(sr * 2.2) + 64;
        delayL.prepare(maxSamp);
        delayR.prepare(maxSamp);
        timeSmoother.prepare(sr, 45.0f, static_cast<float>(sr * 0.35));
        reset();
        for (int c = 0; c < 2; ++c)
        {
            fbHp[c].setCoefficients(BiquadFilter::Type::HighPass, sr, 280.0f, 0.7071f);
            fbLp[c].setCoefficients(BiquadFilter::Type::LowPass, sr, 3800.0f, 0.7071f);
        }
    }

    void reset() noexcept
    {
        delayL.clear();
        delayR.clear();
        for (int c = 0; c < 2; ++c) { fbHp[c].reset(); fbLp[c].reset(); }
        duckEnv = 0.0f;
    }

    inline void processStereo(float& l, float& r, bool enabled,
                              float mix, float feedback, SyncDiv div,
                              bool pingPong, float duckAmount, double bpm) noexcept
    {
        if (!enabled || mix <= 0.005f) return;

        const double safeBpm = std::clamp(bpm, 50.0, 220.0);
        const double quarterSec = 60.0 / safeBpm;
        double delaySec = quarterSec;
        switch (div)
        {
            case SyncDiv::Quarter:      delaySec = quarterSec; break;
            case SyncDiv::Eighth:       delaySec = quarterSec * 0.5; break;
            case SyncDiv::DottedEighth: delaySec = quarterSec * 0.75; break;
            case SyncDiv::Sixteenth:    delaySec = quarterSec * 0.25; break;
            case SyncDiv::Slapback:     delaySec = 0.095; break;
        }
        delaySec = std::clamp(delaySec, 0.03, 1.9);
        timeSmoother.setTarget(static_cast<float>(delaySec * sr));
        const float dSamp = timeSmoother.next();

        const float tapL = delayL.readCubic(dSamp);
        const float tapR = delayR.readCubic(pingPong ? dSamp : dSamp * 1.018f);

        const float fb = clampf(feedback, 0.0f, 0.82f);
        const float filtL = fbLp[0].process(fbHp[0].process(tapL));
        const float filtR = fbLp[1].process(fbHp[1].process(tapR));

        if (pingPong)
        {
            const float monoIn = 0.5f * (l + r);
            delayL.push(flushDenormal(monoIn + filtR * fb));
            delayR.push(flushDenormal(filtL * fb));
        }
        else
        {
            delayL.push(flushDenormal(l + filtL * fb));
            delayR.push(flushDenormal(r + filtR * fb));
        }

        const float sig = std::max(std::abs(l), std::abs(r));
        const float atk = static_cast<float>(1.0 - std::exp(-1.0 / (0.008 * sr)));
        const float rel = static_cast<float>(1.0 - std::exp(-1.0 / (0.240 * sr)));
        duckEnv += (sig - duckEnv) * (sig > duckEnv ? atk : rel);

        const float duckGain = 1.0f - clampf(duckAmount, 0.0f, 1.0f) * clampf(duckEnv * 4.5f, 0.0f, 0.82f);
        const float wet = clampf(mix, 0.0f, 0.75f) * duckGain * 0.65f;
        l += filtL * wet;
        r += filtR * wet;
    }

private:
    double sr = 44100.0;
    RingDelayLine delayL, delayR;
    BiquadFilter fbHp[2], fbLp[2];
    OnePoleSmoother timeSmoother;
    float duckEnv = 0.0f;
};

// =============================================================================
// 10. LEXICON 480L / DATTORRO STUDIO VOCAL PLATE & HALL REVERB + SILK SHIMMER
//     - 4-stage cascaded stereo all-pass input diffusion (Dattorro prime ratios)
//       turns sharp vocal consonants ('t'/'k'/'p'/'s') into instant liquid silk
//       with ZERO metallic ping or flutter!
//     - Long mutually-coprime 8-channel modulated Householder FDN (42-95 ms)
//     - Abbey Road 320 Hz - 6.5 kHz wet return EQ + post-tank filtered shimmer
// =============================================================================
class AstralShimmerReverb
{
public:
    static constexpr int kN = 8;
    static constexpr int kDiffStages = 4;

    void prepare(double sampleRate)
    {
        sr = std::max(8000.0, sampleRate);
        const double scale44 = sr / 44100.0;
        const double scaleDat = sr / 29761.0; // Classic Dattorro/Lexicon reference rate

        preDelayL.prepare(static_cast<int>(sr * 0.16) + 32);
        preDelayR.prepare(static_cast<int>(sr * 0.16) + 32);

        // 4-stage Dattorro/Lexicon input diffusion primes (decorrelated L/R for wide 3D cloud!)
        static constexpr int diffLenL[kDiffStages] = { 142, 107, 379, 277 };
        static constexpr int diffLenR[kDiffStages] = { 157, 113, 397, 293 };
        for (int i = 0; i < kDiffStages; ++i)
        {
            inDiffLenL[i] = std::max(20.0f, static_cast<float>(diffLenL[i] * scaleDat));
            inDiffLenR[i] = std::max(20.0f, static_cast<float>(diffLenR[i] * scaleDat));
            inDiffL[i].prepare(static_cast<int>(inDiffLenL[i]) + 32);
            inDiffR[i].prepare(static_cast<int>(inDiffLenR[i]) + 32);
        }

        // Longer mutually-coprime Lexicon/Valhalla studio hall lengths (42 - 95 ms -> zero metallic ring!)
        static constexpr int fdnPrimes[kN] = { 1877, 2141, 2437, 2749, 3083, 3449, 3821, 4219 };
        for (int i = 0; i < kN; ++i)
        {
            baseLen[i] = std::max(128.0f, static_cast<float>(fdnPrimes[i] * scale44));
            fdnLines[i].prepare(static_cast<int>(baseLen[i]) + 128);
            dampState[i] = 0.0f;
            hpState[i] = 0.0f;
        }

        shimmerPitchL.prepare(sr, 44.0f);
        shimmerPitchR.prepare(sr, 49.0f);
        shimmerHpL.setCoefficients(BiquadFilter::Type::HighPass, sr, 900.0f, 0.7071f);
        shimmerHpR.setCoefficients(BiquadFilter::Type::HighPass, sr, 900.0f, 0.7071f);
        shimmerLpL.setCoefficients(BiquadFilter::Type::LowPass, sr, 4400.0f, 0.7071f);
        shimmerLpR.setCoefficients(BiquadFilter::Type::LowPass, sr, 4400.0f, 0.7071f);
        // Abbey Road vocal reverb return EQ (320 Hz - 6.5 kHz warm velvet space!)
        wetHpL.setCoefficients(BiquadFilter::Type::HighPass, sr, 320.0f, 0.7071f);
        wetHpR.setCoefficients(BiquadFilter::Type::HighPass, sr, 320.0f, 0.7071f);
        wetLpL.setCoefficients(BiquadFilter::Type::LowPass, sr, 6500.0f, 0.62f);
        wetLpR.setCoefficients(BiquadFilter::Type::LowPass, sr, 6500.0f, 0.62f);
        reset();
    }

    void reset() noexcept
    {
        preDelayL.clear(); preDelayR.clear();
        for (int i = 0; i < kDiffStages; ++i) { inDiffL[i].clear(); inDiffR[i].clear(); }
        for (int i = 0; i < kN; ++i) { fdnLines[i].clear(); dampState[i] = 0.0f; hpState[i] = 0.0f; }
        shimmerPitchL.reset(); shimmerPitchR.reset();
        shimmerHpL.reset(); shimmerHpR.reset();
        shimmerLpL.reset(); shimmerLpR.reset();
        wetHpL.reset(); wetHpR.reset();
        wetLpL.reset(); wetLpR.reset();
        modPhase1 = 0.0f;
        modPhase2 = 1.9f;
        shimmerFbL = shimmerFbR = 0.0f;
        duckEnv = 0.0f;
    }

    inline void processStereo(float& l, float& r, bool enabled,
                              float mix, float decay, float preDelayMs,
                              float shimmerAmount, float duckAmount) noexcept
    {
        if (!enabled || mix <= 0.005f) return;

        preDelayL.push(l);
        preDelayR.push(r);
        const float pdSamp = clampf(static_cast<float>(sr * preDelayMs * 0.001), 2.0f, static_cast<float>(sr * 0.14));
        const float shimAmt = clampf(shimmerAmount, 0.0f, 1.0f);
        // Very subtle diffused shimmer re-injection so tank stays liquid smooth
        float inL = preDelayL.readLinear(pdSamp) + shimmerFbL * (shimAmt * 0.09f);
        float inR = preDelayR.readLinear(pdSamp) + shimmerFbR * (shimAmt * 0.09f);

        // 4-Stage Dattorro/Lexicon Cascaded All-Pass Input Diffusion -> instant silky cloud!
        static constexpr float diffGain[kDiffStages] = { 0.72f, 0.72f, 0.62f, 0.62f };
        for (int i = 0; i < kDiffStages; ++i)
        {
            const float g = diffGain[i];
            const float dL = inDiffL[i].readLinear(inDiffLenL[i]);
            const float vL = inL + dL * g;
            inDiffL[i].push(flushDenormal(vL));
            inL = dL - vL * g;

            const float dR = inDiffR[i].readLinear(inDiffLenR[i]);
            const float vR = inR + dR * g;
            inDiffR[i].push(flushDenormal(vR));
            inR = dR - vR * g;
        }

        // Dual-rate slow Lexicon tank modulation (0.24 Hz & 0.39 Hz -> silky chorus tail, zero wobble!)
        modPhase1 += kTwoPi * 0.24f / static_cast<float>(sr);
        if (modPhase1 >= kTwoPi) modPhase1 -= kTwoPi;
        modPhase2 += kTwoPi * 0.39f / static_cast<float>(sr);
        if (modPhase2 >= kTwoPi) modPhase2 -= kTwoPi;

        float x[kN];
        float sum = 0.0f;
        const float dec = clampf(decay, 0.0f, 1.0f);
        const float damp = 0.58f - shimAmt * 0.14f;
        const float fb   = 0.52f + dec * 0.39f;

        for (int i = 0; i < kN; ++i)
        {
            const float ph = ((i & 1) == 0 ? modPhase1 : modPhase2) + static_cast<float>(i) * 0.7854f;
            const float mod = std::sin(ph) * 7.5f;
            const float raw = fdnLines[i].readCubic(baseLen[i] + mod);
            // Frequency-dependent HF absorption + subtle in-tank DC/low-end bleed removal
            dampState[i] = flushDenormal(raw * (1.0f - damp) + dampState[i] * damp);
            hpState[i]   = flushDenormal(hpState[i] * 0.985f + dampState[i] * 0.015f);
            x[i] = dampState[i] - hpState[i] * 0.35f;
            sum += x[i];
        }

        const float householderTerm = (2.0f / static_cast<float>(kN)) * sum;
        float outL = 0.0f;
        float outR = 0.0f;

        for (int i = 0; i < kN; ++i)
        {
            const float mixed = x[i] - householderTerm;
            const float inject = ((i & 1) == 0 ? inL : inR) * 0.30f;
            fdnLines[i].push(flushDenormal(inject + mixed * fb));

            // Multi-tap decorrelated stereo extraction (Lexicon wide 3D field!)
            const float sL = ((i == 0 || i == 2 || i == 5) ? 1.0f : -1.0f);
            const float sR = ((i == 1 || i == 3 || i == 4) ? 1.0f : -1.0f);
            if ((i & 1) == 0) outL += x[i] * sL;
            else              outR += x[i] * sR;
        }

        outL *= 0.42f;
        outR *= 0.42f;

        // Clean post-tank octave shimmer (band-limited 900 Hz - 4.4 kHz -> celestial velvet glow!)
        if (shimAmt > 0.05f)
        {
            shimmerFbL = shimmerLpL.process(shimmerHpL.process(shimmerPitchL.process(outL, 2.0f)));
            shimmerFbR = shimmerLpR.process(shimmerHpR.process(shimmerPitchR.process(outR, 2.0f)));
        }
        else
        {
            shimmerFbL *= 0.88f;
            shimmerFbR *= 0.88f;
        }

        const float cleanL = wetLpL.process(wetHpL.process(outL + shimmerFbL * (shimAmt * 0.16f)));
        const float cleanR = wetLpR.process(wetHpR.process(outR + shimmerFbR * (shimAmt * 0.16f)));

        const float sig = std::max(std::abs(l), std::abs(r));
        const float atk = static_cast<float>(1.0 - std::exp(-1.0 / (0.010 * sr)));
        const float rel = static_cast<float>(1.0 - std::exp(-1.0 / (0.280 * sr)));
        duckEnv += (sig - duckEnv) * (sig > duckEnv ? atk : rel);

        const float duckGain = 1.0f - clampf(duckAmount, 0.0f, 1.0f) * clampf(duckEnv * 4.5f, 0.0f, 0.78f);
        const float m = clampf(mix, 0.0f, 0.85f);
        // Send-style architecture: keep lead vocal upfront & popping while lush plate blooms behind!
        const float dryScale = 1.0f - m * 0.08f;
        l = l * dryScale + cleanL * (m * 0.78f * duckGain);
        r = r * dryScale + cleanR * (m * 0.78f * duckGain);
    }

private:
    double sr = 44100.0;
    RingDelayLine preDelayL, preDelayR;
    RingDelayLine inDiffL[kDiffStages], inDiffR[kDiffStages];
    float inDiffLenL[kDiffStages] {}, inDiffLenR[kDiffStages] {};
    RingDelayLine fdnLines[kN];
    float baseLen[kN] {};
    float dampState[kN] {};
    float hpState[kN] {};
    DualTapPitchShifter shimmerPitchL, shimmerPitchR;
    BiquadFilter shimmerHpL, shimmerHpR, shimmerLpL, shimmerLpR;
    BiquadFilter wetHpL, wetHpR, wetLpL, wetLpR;
    float modPhase1 = 0.0f, modPhase2 = 1.9f;
    float shimmerFbL = 0.0f, shimmerFbR = 0.0f;
    float duckEnv = 0.0f;
};

// =============================================================================
// 11. LOW-LATENCY 1.5ms LOOK-AHEAD SOFT-KNEE MASTERING VOCAL LIMITER & WIDTH
//     - Soft-knee gain curve + smooth program release keeps loud vocal belts
//       open, thick, and never hard-clipped!
//     - Phase-aligned dry delay buffer keeps DRY/WET A/B 100% click-free!
// =============================================================================
class MasteringVocalLimiter
{
public:
    void prepare(double sampleRate)
    {
        sr = std::max(8000.0, sampleRate);
        lookAheadSamples = std::max(8, static_cast<int>(sr * 0.0015)); // 1.5 ms live-recording friendly!
        laDelayL.prepare(lookAheadSamples + 32);
        laDelayR.prepare(lookAheadSamples + 32);
        dryDelayL.prepare(lookAheadSamples + 32);
        dryDelayR.prepare(lookAheadSamples + 32);
        reset();
    }

    void reset() noexcept
    {
        laDelayL.clear();
        laDelayR.clear();
        dryDelayL.clear();
        dryDelayR.clear();
        env = 1.0f;
        grDb = 0.0f;
    }

    float getGrDb() const noexcept { return grDb; }
    int getLatencySamples() const noexcept { return lookAheadSamples; }

    inline void alignDrySample(float& dryL, float& dryR) noexcept
    {
        dryDelayL.push(dryL);
        dryDelayR.push(dryR);
        dryL = dryDelayL.readLinear(static_cast<float>(lookAheadSamples));
        dryR = dryDelayR.readLinear(static_cast<float>(lookAheadSamples));
    }

    inline void processStereo(float& l, float& r, bool enabled, float width, float outputGainDb, float ceilingDb = -0.3f) noexcept
    {
        const float mid  = 0.5f * (l + r);
        const float side = 0.5f * (l - r) * clampf(width, 0.0f, 1.8f);
        l = mid + side;
        r = mid - side;

        const float outG = dbToGain(clampf(outputGainDb, -18.0f, 12.0f));
        l *= outG;
        r *= outG;

        laDelayL.push(l);
        laDelayR.push(r);

        const float delL = laDelayL.readLinear(static_cast<float>(lookAheadSamples));
        const float delR = laDelayR.readLinear(static_cast<float>(lookAheadSamples));

        if (!enabled)
        {
            l = delL;
            r = delR;
            grDb *= 0.9f;
            return;
        }

        const float ceilLin = dbToGain(clampf(ceilingDb, -6.0f, -0.05f));
        const float kneeLin = ceilLin * 0.86f; // Gentle -1.3 dB soft-knee onset
        const float futurePeak = std::max(std::abs(l), std::abs(r));

        float neededGain = 1.0f;
        if (futurePeak > ceilLin)
        {
            neededGain = ceilLin / futurePeak;
        }
        else if (futurePeak > kneeLin)
        {
            // Smooth quadratic soft-knee limiting avoids hard ceiling pumping
            const float t = (futurePeak - kneeLin) / std::max(1.0e-5f, ceilLin - kneeLin);
            const float targetLevel = kneeLin + (ceilLin - kneeLin) * (t - 0.12f * t * t);
            neededGain = targetLevel / futurePeak;
        }

        const float atk = static_cast<float>(1.0 - std::exp(-1.0 / (0.0005 * sr)));
        const float rel = static_cast<float>(1.0 - std::exp(-1.0 / (0.110 * sr)));
        env += (neededGain - env) * (neededGain < env ? atk : rel);

        // Transparent soft-clip guard catches any single-sample inter-sample peak smoothly
        auto smoothCeil = [ceilLin](float v) noexcept -> float
        {
            const float av = std::abs(v);
            if (av <= ceilLin * 0.98f) return v;
            const float excess = (av - ceilLin * 0.98f) / std::max(1.0e-5f, ceilLin * 0.02f);
            const float soft = ceilLin * (0.98f + 0.02f * std::tanh(excess));
            return (v >= 0.0f) ? soft : -soft;
        };

        l = smoothCeil(delL * env);
        r = smoothCeil(delR * env);
        grDb = -gainToDb(env);
    }

private:
    double sr = 44100.0;
    int lookAheadSamples = 66;
    RingDelayLine laDelayL, laDelayR, dryDelayL, dryDelayR;
    float env = 1.0f;
    float grDb = 0.0f;
};

// =============================================================================
// 12. REAL-TIME AUTO-ANALYZE ENGINE
// =============================================================================
class VocalAutoAnalyzer
{
public:
    struct Result
    {
        bool valid = false;
        int detectedKeyRoot = 6;
        ScaleType detectedScale = ScaleType::Minor;
        float suggestedMudCutDb = -2.0f;
        float suggestedAirDb = 2.8f;
        float suggestedDeEss = 0.45f;
        float suggestedCompAmount = 0.48f;
        float rmsDb = -18.0f;
    };

    void prepare(double sampleRate)
    {
        sr = std::max(8000.0, sampleRate);
        mudBand.setCoefficients(BiquadFilter::Type::BandPass, sr, 260.0f, 1.2f);
        sibBand.setCoefficients(BiquadFilter::Type::BandPass, sr, 6800.0f, 1.3f);
        airBand.setCoefficients(BiquadFilter::Type::HighPass, sr, 9500.0f, 0.7f);
        reset();
    }

    void start() noexcept { reset(); active = true; }
    void cancel() noexcept { active = false; }

    void reset() noexcept
    {
        active = false;
        samplesCollected = 0;
        totalEnergy = mudEnergy = sibEnergy = airEnergy = 0.0;
        pitchHist.fill(0.0f);
        mudBand.reset(); sibBand.reset(); airBand.reset();
    }

    bool isActive() const noexcept { return active; }

    float getProgress() const noexcept
    {
        const double target = sr * 2.2;
        return clampf(static_cast<float>(samplesCollected / std::max(1.0, target)), 0.0f, 1.0f);
    }

    bool pushSample(float mono, float detectedMidi, float pitchConfidence, Result& outResult) noexcept
    {
        if (!active) return false;

        totalEnergy += static_cast<double>(mono * mono);
        const float m = mudBand.process(mono);
        const float s = sibBand.process(mono);
        const float a = airBand.process(mono);
        mudEnergy += static_cast<double>(m * m);
        sibEnergy += static_cast<double>(s * s);
        airEnergy += static_cast<double>(a * a);

        if (pitchConfidence > 0.45f && detectedMidi > 30.0f)
        {
            const int pc = ((static_cast<int>(std::round(detectedMidi)) % 12) + 12) % 12;
            pitchHist[static_cast<size_t>(pc)] += pitchConfidence;
        }

        if (++samplesCollected >= static_cast<uint64_t>(sr * 2.2))
        {
            active = false;
            outResult = computeResult();
            return true;
        }
        return false;
    }

private:
    Result computeResult() const noexcept
    {
        Result res;
        res.valid = true;
        const double n = std::max(1.0, static_cast<double>(samplesCollected));
        const float rms = static_cast<float>(std::sqrt(totalEnergy / n));
        res.rmsDb = gainToDb(rms);

        float pitchSum = 0.0f;
        for (float v : pitchHist) pitchSum += v;

        if (pitchSum > 10.0f)
        {
            float bestScore = -1.0f;
            for (int root = 0; root < 12; ++root)
            {
                for (int sc = 0; sc < 2; ++sc)
                {
                    float score = 0.0f;
                    for (int pc = 0; pc < 12; ++pc)
                    {
                        if (isNoteInScale(pc, root, static_cast<ScaleType>(sc)))
                        {
                            const float weight = (pc == root) ? 1.5f : 1.0f;
                            score += pitchHist[static_cast<size_t>(pc)] * weight;
                        }
                    }
                    if (score > bestScore)
                    {
                        bestScore = score;
                        res.detectedKeyRoot = root;
                        res.detectedScale = static_cast<ScaleType>(sc);
                    }
                }
            }
        }

        if (totalEnergy > 1.0e-7)
        {
            const float mudRatio = static_cast<float>(mudEnergy / totalEnergy);
            const float sibRatio = static_cast<float>(sibEnergy / totalEnergy);
            const float airRatio = static_cast<float>(airEnergy / totalEnergy);

            res.suggestedMudCutDb = -clampf(mudRatio * 12.0f, 0.8f, 4.5f);
            res.suggestedDeEss    = clampf(0.28f + sibRatio * 3.2f, 0.22f, 0.78f);
            res.suggestedAirDb    = clampf(4.2f - airRatio * 20.0f, 1.0f, 5.2f);
            res.suggestedCompAmount = clampf(0.42f + ((-res.rmsDb - 14.0f) * 0.012f), 0.32f, 0.68f);
        }

        return res;
    }

    double sr = 44100.0;
    bool active = false;
    uint64_t samplesCollected = 0;
    double totalEnergy = 0.0, mudEnergy = 0.0, sibEnergy = 0.0, airEnergy = 0.0;
    std::array<float, 12> pitchHist {};
    BiquadFilter mudBand, sibBand, airBand;
};

} // namespace VocalAlchemyDSP
