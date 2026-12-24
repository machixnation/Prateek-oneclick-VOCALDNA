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
        Quarter = 0,     // 1/4 note
        Eighth = 1,      // 1/8 note
        DottedEighth = 2,// 1/8D note (classic vocal throw!)
        Sixteenth = 3,   // 1/16 note
        Slapback = 4     // 95ms vintage slapback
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
            fbHp[c].setCoefficients(BiquadFilter::Type::HighPass, sr, 260.0f, 0.7071f);
            fbLp[c].setCoefficients(BiquadFilter::Type::LowPass, sr, 4200.0f, 0.7071f);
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

        const float fb = clampf(feedback, 0.0f, 0.86f);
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

        // Pro vocal ducking: dips delay while singer is singing, swells cleanly between words!
        const float sig = std::max(std::abs(l), std::abs(r));
        const float atk = static_cast<float>(1.0 - std::exp(-1.0 / (0.008 * sr)));
        const float rel = static_cast<float>(1.0 - std::exp(-1.0 / (0.220 * sr)));
        duckEnv += (sig - duckEnv) * (sig > duckEnv ? atk : rel);

        const float duckGain = 1.0f - clampf(duckAmount, 0.0f, 1.0f) * clampf(duckEnv * 4.5f, 0.0f, 0.82f);
        const float wet = clampf(mix, 0.0f, 1.0f) * duckGain * 0.85f;
        l += tapL * wet;
        r += tapR * wet;
    }

private:
    double sr = 44100.0;
    RingDelayLine delayL, delayR;
    BiquadFilter fbHp[2], fbLp[2];
    OnePoleSmoother timeSmoother;
    float duckEnv = 0.0f;
};

// =============================================================================
// 10. ASTRAL SHIMMER REVERB (Modulated Stereo Plate/Hall + Celestial Octave Halo)
// =============================================================================
class AstralShimmerReverb
{
public:
    static constexpr int kNumCombs = 4;

    void prepare(double sampleRate)
    {
        sr = std::max(8000.0, sampleRate);
        const double scale = sr / 44100.0;

        preDelayL.prepare(static_cast<int>(sr * 0.16) + 32);
        preDelayR.prepare(static_cast<int>(sr * 0.16) + 32);

        // Prime-spaced stereo comb & allpass lengths for silky metallic-free density
        static constexpr int combLenL[kNumCombs] = { 1557, 1617, 1491, 1422 };
        static constexpr int combLenR[kNumCombs] = { 1583, 1637, 1511, 1447 };
        static constexpr int apLenL[2] = { 225, 556 };
        static constexpr int apLenR[2] = { 241, 577 };

        for (int i = 0; i < kNumCombs; ++i)
        {
            baseCombL[i] = std::max(64.0f, static_cast<float>(combLenL[i] * scale));
            baseCombR[i] = std::max(64.0f, static_cast<float>(combLenR[i] * scale));
            combL[i].prepare(static_cast<int>(baseCombL[i]) + 128);
            combR[i].prepare(static_cast<int>(baseCombR[i]) + 128);
            dampL[i] = dampR[i] = 0.0f;
        }
        for (int i = 0; i < 2; ++i)
        {
            apLenScaledL[i] = std::max(32.0f, static_cast<float>(apLenL[i] * scale));
            apLenScaledR[i] = std::max(32.0f, static_cast<float>(apLenR[i] * scale));
            apL[i].prepare(static_cast<int>(apLenScaledL[i]) + 32);
            apR[i].prepare(static_cast<int>(apLenScaledR[i]) + 32);
        }

        shimmerPitchL.prepare(sr, 30.0f);
        shimmerPitchR.prepare(sr, 33.0f);
        wetHpL.setCoefficients(BiquadFilter::Type::HighPass, sr, 240.0f, 0.7071f);
        wetHpR.setCoefficients(BiquadFilter::Type::HighPass, sr, 240.0f, 0.7071f);
        reset();
    }

    void reset() noexcept
    {
        preDelayL.clear(); preDelayR.clear();
        for (int i = 0; i < kNumCombs; ++i)
        {
            combL[i].clear(); combR[i].clear();
            dampL[i] = dampR[i] = 0.0f;
        }
        for (int i = 0; i < 2; ++i) { apL[i].clear(); apR[i].clear(); }
        shimmerPitchL.reset(); shimmerPitchR.reset();
        wetHpL.reset(); wetHpR.reset();
        modPhase = 0.0f;
        shimmerFbL = shimmerFbR = 0.0f;
        duckEnv = 0.0f;
    }

    inline void processStereo(float& l, float& r, bool enabled,
                              float mix, float decay, float preDelayMs,
                              float shimmerAmount, float duckAmount) noexcept
    {
        if (!enabled || mix <= 0.005f) return;

        // Pre-delay keeps the dry vocal consonant attack upfront and intelligible
        preDelayL.push(l);
        preDelayR.push(r);
        const float pdSamp = clampf(static_cast<float>(sr * preDelayMs * 0.001), 2.0f, static_cast<float>(sr * 0.14));
        const float inL = preDelayL.readLinear(pdSamp) + shimmerFbL * (shimmerAmount * 0.34f);
        const float inR = preDelayR.readLinear(pdSamp) + shimmerFbR * (shimmerAmount * 0.34f);

        modPhase += kTwoPi * 0.52f / static_cast<float>(sr);
        if (modPhase >= kTwoPi) modPhase -= kTwoPi;

        // Decay maps smoothly from tight room (0.72) to massive cathedral (0.945)
        const float fb = 0.70f + clampf(decay, 0.0f, 1.0f) * 0.245f;
        const float damp = 0.38f - clampf(shimmerAmount, 0.0f, 1.0f) * 0.18f;

        float sumL = 0.0f, sumR = 0.0f;
        for (int i = 0; i < kNumCombs; ++i)
        {
            const float mod = std::sin(modPhase + static_cast<float>(i) * 1.45f) * 6.5f;
            const float outL = combL[i].readLinear(baseCombL[i] + mod);
            const float outR = combR[i].readLinear(baseCombR[i] - mod);

            dampL[i] = flushDenormal(outL * (1.0f - damp) + dampL[i] * damp);
            dampR[i] = flushDenormal(outR * (1.0f - damp) + dampR[i] * damp);

            combL[i].push(flushDenormal(inL * 0.26f + dampL[i] * fb));
            combR[i].push(flushDenormal(inR * 0.26f + dampR[i] * fb));

            sumL += outL;
            sumR += outR;
        }

        // 2-stage allpass diffusion for velvety reverb tail
        float diffL = sumL * 0.42f;
        float diffR = sumR * 0.42f;
        for (int i = 0; i < 2; ++i)
        {
            const float dL = apL[i].readLinear(apLenScaledL[i]);
            const float dR = apR[i].readLinear(apLenScaledR[i]);
            const float vL = diffL + dL * 0.52f;
            const float vR = diffR + dR * 0.52f;
            apL[i].push(flushDenormal(vL));
            apR[i].push(flushDenormal(vR));
            diffL = dL - vL * 0.52f;
            diffR = dR - vR * 0.52f;
        }

        // Celestial +12 semitone shimmer halo fed softly back into tank
        if (shimmerAmount > 0.01f)
        {
            shimmerFbL = fastTanh(shimmerPitchL.process(diffL, 2.0f) * 0.85f);
            shimmerFbR = fastTanh(shimmerPitchR.process(diffR, 2.0f) * 0.85f);
        }
        else
        {
            shimmerFbL *= 0.9f;
            shimmerFbR *= 0.9f;
        }

        const float cleanL = wetHpL.process(diffL + shimmerFbL * (shimmerAmount * 0.25f));
        const float cleanR = wetHpR.process(diffR + shimmerFbR * (shimmerAmount * 0.25f));

        // Vocal ducking keeps leads clean while letting reverb bloom in gaps
        const float sig = std::max(std::abs(l), std::abs(r));
        const float atk = static_cast<float>(1.0 - std::exp(-1.0 / (0.010 * sr)));
        const float rel = static_cast<float>(1.0 - std::exp(-1.0 / (0.260 * sr)));
        duckEnv += (sig - duckEnv) * (sig > duckEnv ? atk : rel);

        const float duckGain = 1.0f - clampf(duckAmount, 0.0f, 1.0f) * clampf(duckEnv * 4.2f, 0.0f, 0.72f);
        const float m = clampf(mix, 0.0f, 1.0f);
        const float dryScale = 1.0f - m * 0.28f;
        l = l * dryScale + cleanL * (m * duckGain);
        r = r * dryScale + cleanR * (m * duckGain);
    }

private:
    double sr = 44100.0;
    RingDelayLine preDelayL, preDelayR;
    RingDelayLine combL[kNumCombs], combR[kNumCombs];
    RingDelayLine apL[2], apR[2];
    float baseCombL[kNumCombs] {}, baseCombR[kNumCombs] {};
    float apLenScaledL[2] {}, apLenScaledR[2] {};
    float dampL[kNumCombs] {}, dampR[kNumCombs] {};
    DualTapPitchShifter shimmerPitchL, shimmerPitchR;
    BiquadFilter wetHpL, wetHpR;
    float modPhase = 0.0f;
    float shimmerFbL = 0.0f, shimmerFbR = 0.0f;
    float duckEnv = 0.0f;
};

// =============================================================================
// 11. FINAL MASTERING LIMITER & STEREO WIDTH STAGE
// =============================================================================
class MasteringVocalLimiter
{
public:
    void prepare(double sampleRate)
    {
        sr = std::max(8000.0, sampleRate);
        reset();
    }

    void reset() noexcept
    {
        env = 1.0f;
        grDb = 0.0f;
    }

    float getGrDb() const noexcept { return grDb; }

    inline void processStereo(float& l, float& r, bool enabled, float width, float outputGainDb, float ceilingDb = -0.3f) noexcept
    {
        // Mid/Side Stereo Width (0 = mono, 1 = natural, 1.8 = wide astral)
        const float mid  = 0.5f * (l + r);
        const float side = 0.5f * (l - r) * clampf(width, 0.0f, 2.0f);
        l = mid + side;
        r = mid - side;

        const float outG = dbToGain(clampf(outputGainDb, -18.0f, 12.0f));
        l *= outG;
        r *= outG;

        if (!enabled)
        {
            grDb *= 0.9f;
            return;
        }

        const float ceilLin = dbToGain(clampf(ceilingDb, -6.0f, -0.05f));
        const float peak = std::max(std::abs(l), std::abs(r));
        const float neededGain = (peak > ceilLin) ? (ceilLin / peak) : 1.0f;

        const float atk = static_cast<float>(1.0 - std::exp(-1.0 / (0.0005 * sr)));
        const float rel = static_cast<float>(1.0 - std::exp(-1.0 / (0.075 * sr)));
        env += (neededGain - env) * (neededGain < env ? atk : rel);

        l = clampf(l * env, -ceilLin, ceilLin);
        r = clampf(r * env, -ceilLin, ceilLin);
        grDb = -gainToDb(env);
    }

private:
    double sr = 44100.0;
    float env = 1.0f;
    float grDb = 0.0f;
};

// =============================================================================
// 12. REAL-TIME AUTO-ANALYZE ENGINE (MUZE-style Voice Divination)
//     Measures incoming vocal pitch class histogram, mud, sibilance, air & RMS
// =============================================================================
class VocalAutoAnalyzer
{
public:
    struct Result
    {
        bool valid = false;
        int detectedKeyRoot = 6; // F#
        ScaleType detectedScale = ScaleType::Minor;
        float suggestedMudCutDb = -2.2f;
        float suggestedAirDb = 3.2f;
        float suggestedDeEss = 0.55f;
        float suggestedCompAmount = 0.58f;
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

    void start() noexcept
    {
        reset();
        active = true;
    }

    void cancel() noexcept
    {
        active = false;
    }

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

    // Returns true on the exact block when analysis completes!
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

        // Estimate best Key & Major/Minor scale via Krumhansl-inspired pitch-class fit
        float pitchSum = 0.0f;
        for (float v : pitchHist) pitchSum += v;

        if (pitchSum > 10.0f)
        {
            float bestScore = -1.0f;
            for (int root = 0; root < 12; ++root)
            {
                for (int sc = 0; sc < 2; ++sc) // Minor / Major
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

            res.suggestedMudCutDb = -clampf(mudRatio * 14.0f, 0.8f, 5.5f);
            res.suggestedDeEss    = clampf(0.32f + sibRatio * 3.8f, 0.25f, 0.88f);
            res.suggestedAirDb    = clampf(5.5f - airRatio * 24.0f, 1.2f, 6.5f);
            res.suggestedCompAmount = clampf(0.45f + ((-res.rmsDb - 14.0f) * 0.015f), 0.35f, 0.78f);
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
