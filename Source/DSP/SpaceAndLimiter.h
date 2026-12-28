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
// 10. STUDIO 8-CHANNEL HOUSEHOLDER FDN LUSH VOCAL REVERB + SILKY SHIMMER
//     - Pure Lexicon/Valhalla-style dense stereo reverb with zero hiss/grain
//     - Shimmer filtered smoothly (650 Hz - 5.2 kHz) so tails gleam like silk!
// =============================================================================
class AstralShimmerReverb
{
public:
    static constexpr int kN = 8;

    void prepare(double sampleRate)
    {
        sr = std::max(8000.0, sampleRate);
        const double scale = sr / 44100.0;

        preDelayL.prepare(static_cast<int>(sr * 0.16) + 32);
        preDelayR.prepare(static_cast<int>(sr * 0.16) + 32);

        static constexpr int diffLenL[2] = { 149, 317 };
        static constexpr int diffLenR[2] = { 173, 353 };
        for (int i = 0; i < 2; ++i)
        {
            inDiffLenL[i] = std::max(24.0f, static_cast<float>(diffLenL[i] * scale));
            inDiffLenR[i] = std::max(24.0f, static_cast<float>(diffLenR[i] * scale));
            inDiffL[i].prepare(static_cast<int>(inDiffLenL[i]) + 32);
            inDiffR[i].prepare(static_cast<int>(inDiffLenR[i]) + 32);
        }

        static constexpr int fdnPrimes[kN] = { 1237, 1481, 1753, 2029, 2311, 2593, 2857, 3083 };
        for (int i = 0; i < kN; ++i)
        {
            baseLen[i] = std::max(96.0f, static_cast<float>(fdnPrimes[i] * scale));
            fdnLines[i].prepare(static_cast<int>(baseLen[i]) + 128);
            dampState[i] = 0.0f;
        }

        shimmerPitchL.prepare(sr, 42.0f);
        shimmerPitchR.prepare(sr, 47.0f);
        shimmerHpL.setCoefficients(BiquadFilter::Type::HighPass, sr, 650.0f, 0.7071f);
        shimmerHpR.setCoefficients(BiquadFilter::Type::HighPass, sr, 650.0f, 0.7071f);
        shimmerLpL.setCoefficients(BiquadFilter::Type::LowPass, sr, 5200.0f, 0.7071f);
        shimmerLpR.setCoefficients(BiquadFilter::Type::LowPass, sr, 5200.0f, 0.7071f);
        wetHpL.setCoefficients(BiquadFilter::Type::HighPass, sr, 360.0f, 0.7071f);
        wetHpR.setCoefficients(BiquadFilter::Type::HighPass, sr, 360.0f, 0.7071f);
        wetLpL.setCoefficients(BiquadFilter::Type::LowPass, sr, 7200.0f, 0.65f);
        wetLpR.setCoefficients(BiquadFilter::Type::LowPass, sr, 7200.0f, 0.65f);
        reset();
    }

    void reset() noexcept
    {
        preDelayL.clear(); preDelayR.clear();
        for (int i = 0; i < 2; ++i) { inDiffL[i].clear(); inDiffR[i].clear(); }
        for (int i = 0; i < kN; ++i) { fdnLines[i].clear(); dampState[i] = 0.0f; }
        shimmerPitchL.reset(); shimmerPitchR.reset();
        shimmerHpL.reset(); shimmerHpR.reset();
        shimmerLpL.reset(); shimmerLpR.reset();
        wetHpL.reset(); wetHpR.reset();
        wetLpL.reset(); wetLpR.reset();
        modPhase = 0.0f;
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
        float inL = preDelayL.readLinear(pdSamp) + shimmerFbL * (shimAmt * 0.16f);
        float inR = preDelayR.readLinear(pdSamp) + shimmerFbR * (shimAmt * 0.16f);

        for (int i = 0; i < 2; ++i)
        {
            const float dL = inDiffL[i].readLinear(inDiffLenL[i]);
            const float vL = inL + dL * 0.52f;
            inDiffL[i].push(flushDenormal(vL));
            inL = dL - vL * 0.52f;

            const float dR = inDiffR[i].readLinear(inDiffLenR[i]);
            const float vR = inR + dR * 0.52f;
            inDiffR[i].push(flushDenormal(vR));
            inR = dR - vR * 0.52f;
        }

        modPhase += kTwoPi * 0.36f / static_cast<float>(sr);
        if (modPhase >= kTwoPi) modPhase -= kTwoPi;

        float x[kN];
        float sum = 0.0f;
        const float damp = 0.52f - shimAmt * 0.16f;
        const float fb   = 0.54f + clampf(decay, 0.0f, 1.0f) * 0.37f;

        for (int i = 0; i < kN; ++i)
        {
            const float mod = std::sin(modPhase + static_cast<float>(i) * 0.7854f) * 5.0f;
            const float raw = fdnLines[i].readCubic(baseLen[i] + mod);
            dampState[i] = flushDenormal(raw * (1.0f - damp) + dampState[i] * damp);
            x[i] = dampState[i];
            sum += x[i];
        }

        const float householderTerm = (2.0f / static_cast<float>(kN)) * sum;
        float outL = 0.0f;
        float outR = 0.0f;

        for (int i = 0; i < kN; ++i)
        {
            const float mixed = x[i] - householderTerm;
            const float inject = ((i & 1) == 0 ? inL : inR) * 0.32f;
            fdnLines[i].push(flushDenormal(inject + mixed * fb));

            const float sign = ((i & 2) == 0) ? 1.0f : -1.0f;
            if ((i & 1) == 0) outL += x[i] * sign;
            else              outR += x[i] * sign;
        }

        outL *= 0.38f;
        outR *= 0.38f;

        if (shimAmt > 0.04f)
        {
            shimmerFbL = shimmerLpL.process(shimmerHpL.process(shimmerPitchL.process(outL, 2.0f)));
            shimmerFbR = shimmerLpR.process(shimmerHpR.process(shimmerPitchR.process(outR, 2.0f)));
        }
        else
        {
            shimmerFbL *= 0.88f;
            shimmerFbR *= 0.88f;
        }

        const float cleanL = wetLpL.process(wetHpL.process(outL + shimmerFbL * (shimAmt * 0.14f)));
        const float cleanR = wetLpR.process(wetHpR.process(outR + shimmerFbR * (shimAmt * 0.14f)));

        const float sig = std::max(std::abs(l), std::abs(r));
        const float atk = static_cast<float>(1.0 - std::exp(-1.0 / (0.010 * sr)));
        const float rel = static_cast<float>(1.0 - std::exp(-1.0 / (0.280 * sr)));
        duckEnv += (sig - duckEnv) * (sig > duckEnv ? atk : rel);

        const float duckGain = 1.0f - clampf(duckAmount, 0.0f, 1.0f) * clampf(duckEnv * 4.5f, 0.0f, 0.76f);
        const float m = clampf(mix, 0.0f, 0.85f);
        // Send-style architecture: keep lead vocal upfront & popping while space blooms behind!
        const float dryScale = 1.0f - m * 0.10f;
        l = l * dryScale + cleanL * (m * 0.74f * duckGain);
        r = r * dryScale + cleanR * (m * 0.74f * duckGain);
    }

private:
    double sr = 44100.0;
    RingDelayLine preDelayL, preDelayR;
    RingDelayLine inDiffL[2], inDiffR[2];
    float inDiffLenL[2] {}, inDiffLenR[2] {};
    RingDelayLine fdnLines[kN];
    float baseLen[kN] {};
    float dampState[kN] {};
    DualTapPitchShifter shimmerPitchL, shimmerPitchR;
    BiquadFilter shimmerHpL, shimmerHpR, shimmerLpL, shimmerLpR;
    BiquadFilter wetHpL, wetHpR, wetLpL, wetLpR;
    float modPhase = 0.0f;
    float shimmerFbL = 0.0f, shimmerFbR = 0.0f;
    float duckEnv = 0.0f;
};

// =============================================================================
// 11. LOW-LATENCY 1.5ms LOOK-AHEAD MASTERING VOCAL LIMITER & STEREO WIDTH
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
        const float futurePeak = std::max(std::abs(l), std::abs(r));
        const float neededGain = (futurePeak > ceilLin) ? (ceilLin / futurePeak) : 1.0f;

        const float atk = static_cast<float>(1.0 - std::exp(-1.0 / (0.0006 * sr)));
        const float rel = static_cast<float>(1.0 - std::exp(-1.0 / (0.090 * sr)));
        env += (neededGain - env) * (neededGain < env ? atk : rel);

        l = clampf(delL * env, -ceilLin, ceilLin);
        r = clampf(delR * env, -ceilLin, ceilLin);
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
