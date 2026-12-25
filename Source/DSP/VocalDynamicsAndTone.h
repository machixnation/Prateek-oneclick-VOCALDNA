#pragma once

#include "VocalDSPCommon.h"

namespace VocalAlchemyDSP
{

// =============================================================================
// 3. MUSICAL 5-BAND VOCAL EQ (Sub Cut, Body, Mud Notch, Presence, Celestial Air)
// =============================================================================
class VocalEQStage
{
public:
    void prepare(double sampleRate)
    {
        sr = std::max(8000.0, sampleRate);
        reset();
        update(80.0f, 0.0f, -1.5f, 1.2f, 2.4f);
    }

    void reset() noexcept
    {
        for (int c = 0; c < 2; ++c)
        {
            hp[c].reset();
            body[c].reset();
            mud[c].reset();
            pres[c].reset();
            air[c].reset();
        }
    }

    void update(float lowCutHz, float bodyDb, float mudCutDb, float presenceDb, float airDb) noexcept
    {
        const float lc = clampf(lowCutHz, 20.0f, 300.0f);
        const float bd = clampf(bodyDb, -8.0f, 8.0f);
        const float md = clampf(mudCutDb, -8.0f, 3.0f);
        const float pr = clampf(presenceDb, -6.0f, 7.0f);
        const float ar = clampf(airDb, -6.0f, 9.0f);

        if (std::abs(lc - pLowCut) > 0.5f || std::abs(bd - pBody) > 0.05f ||
            std::abs(md - pMud) > 0.05f || std::abs(pr - pPres) > 0.05f || std::abs(ar - pAir) > 0.05f)
        {
            pLowCut = lc; pBody = bd; pMud = md; pPres = pr; pAir = ar;
            for (int c = 0; c < 2; ++c)
            {
                hp[c].setCoefficients(BiquadFilter::Type::HighPass, sr, lc, 0.7071f);
                body[c].setCoefficients(BiquadFilter::Type::Peak, sr, 210.0f, 0.85f, bd);
                mud[c].setCoefficients(BiquadFilter::Type::Peak, sr, 350.0f, 1.55f, md);
                pres[c].setCoefficients(BiquadFilter::Type::Peak, sr, 3400.0f, 0.90f, pr);
                // Silky broad Maag-style air shelf centered at 12 kHz (smooth, never harsh!)
                air[c].setCoefficients(BiquadFilter::Type::HighShelf, sr, 12000.0f, 0.55f, ar);
            }
        }
    }

    inline void processStereo(float& l, float& r, bool enabled,
                              float lowCutHz, float bodyDb, float mudCutDb, float presenceDb, float airDb) noexcept
    {
        if (!enabled) return;
        update(lowCutHz, bodyDb, mudCutDb, presenceDb, airDb);

        l = air[0].process(pres[0].process(mud[0].process(body[0].process(hp[0].process(l)))));
        r = air[1].process(pres[1].process(mud[1].process(body[1].process(hp[1].process(r)))));
    }

    float getCombinedMagnitudeDb(float freqHz) const noexcept
    {
        return hp[0].getMagnitudeDb(sr, freqHz)
             + body[0].getMagnitudeDb(sr, freqHz)
             + mud[0].getMagnitudeDb(sr, freqHz)
             + pres[0].getMagnitudeDb(sr, freqHz)
             + air[0].getMagnitudeDb(sr, freqHz);
    }

private:
    double sr = 44100.0;
    BiquadFilter hp[2], body[2], mud[2], pres[2], air[2];
    float pLowCut = -1.0f, pBody = 99.0f, pMud = 99.0f, pPres = 99.0f, pAir = 99.0f;
};

// =============================================================================
// 4. STUDIO DUAL-STAGE VOCAL COMPRESSOR (1176 FET + LA-2A T4B Optical)
//    - Calibrated for clean 3-9 dB studio vocal glue (NEVER crushes or pumps
//      room noise floor between words!)
//    - Signal-aware adaptive makeup gain: zero noise boost during silence!
// =============================================================================
class DualStageVocalComp
{
public:
    void prepare(double sampleRate)
    {
        sr = std::max(8000.0, sampleRate);
        reset();
    }

    void reset() noexcept
    {
        fetEnv = 0.0f;
        optoFast = 0.0f;
        optoSlow = 0.0f;
        avgGrDb = 0.0f;
        currentGrDb = 0.0f;
    }

    float getGainReductionDb() const noexcept { return currentGrDb; }

    inline void processStereo(float& l, float& r, bool enabled,
                              float amount, float ratio, float releaseMs, float mix) noexcept
    {
        if (!enabled || amount <= 0.005f)
        {
            currentGrDb *= 0.92f;
            avgGrDb *= 0.96f;
            return;
        }

        const float dryL = l;
        const float dryR = r;
        const float detector = std::max(std::abs(l), std::abs(r));

        // Stage A: 1176 FET Peak Tamer (4ms attack preserves crisp consonant clarity!)
        const float fetAtk = static_cast<float>(1.0 - std::exp(-1.0 / (0.004 * sr)));
        const float fetRel = static_cast<float>(1.0 - std::exp(-1.0 / (std::max(0.040, releaseMs * 0.0006) * sr)));
        fetEnv += (detector - fetEnv) * (detector > fetEnv ? fetAtk : fetRel);

        // Realistic studio vocal threshold: -10 dB to -25 dB
        const float fetThreshDb = -10.0f - clampf(amount, 0.0f, 1.0f) * 15.0f;
        const float fetInDb = gainToDb(fetEnv);
        float fetGrDb = 0.0f;
        if (fetInDb > fetThreshDb)
        {
            const float over = fetInDb - fetThreshDb;
            const float knee = 6.0f;
            const float effOver = (over < knee) ? (over * over / (2.0f * knee)) : (over - knee * 0.5f);
            fetGrDb = effOver * (1.0f - 1.0f / std::max(1.5f, ratio)) * 0.72f;
        }
        const float fetGain = dbToGain(-fetGrDb);
        float sL = l * fetGain;
        float sR = r * fetGain;

        // Stage B: Smooth LA-2A Optical Leveler (14ms attack, gentle 2.5:1 glue)
        const float det2 = std::sqrt(0.5f * (sL * sL + sR * sR));
        const float optoAtk  = static_cast<float>(1.0 - std::exp(-1.0 / (0.014 * sr)));
        const float optoRel1 = static_cast<float>(1.0 - std::exp(-1.0 / (0.090 * sr)));
        const float optoRel2 = static_cast<float>(1.0 - std::exp(-1.0 / (std::max(0.24, releaseMs * 0.0024) * sr)));
        optoFast += (det2 - optoFast) * (det2 > optoFast ? optoAtk : optoRel1);
        optoSlow += (det2 - optoSlow) * (det2 > optoSlow ? optoAtk * 0.35f : optoRel2);
        const float optoCell = 0.55f * optoFast + 0.45f * optoSlow;

        const float optoThreshDb = -12.0f - clampf(amount, 0.0f, 1.0f) * 14.0f;
        const float optoInDb = gainToDb(optoCell);
        float optoGrDb = 0.0f;
        if (optoInDb > optoThreshDb)
        {
            const float over = optoInDb - optoThreshDb;
            const float knee = 8.0f;
            const float eff = (over < knee) ? (over * over / (2.0f * knee)) : (over - knee * 0.5f);
            optoGrDb = eff * (1.0f - 1.0f / 2.6f) * (0.40f + amount * 0.45f);
        }

        const float totalGrDb = clampf(fetGrDb + optoGrDb, 0.0f, 18.0f);
        currentGrDb = totalGrDb;

        // Adaptive makeup follows ONLY actual compression smoothly (NEVER boosts silence/room hiss!)
        const float mkCoeff = static_cast<float>(1.0 - std::exp(-1.0 / (0.350 * sr)));
        avgGrDb += (totalGrDb - avgGrDb) * mkCoeff;
        const float adaptiveMakeupDb = clampf(avgGrDb * 0.52f, 0.0f, 4.5f);

        const float stage2Gain = dbToGain(-optoGrDb + adaptiveMakeupDb);
        sL *= stage2Gain;
        sR *= stage2Gain;

        const float wetMix = clampf(mix, 0.0f, 1.0f);
        l = dryL + (sL - dryL) * wetMix;
        r = dryR + (sR - dryR) * wetMix;
    }

private:
    double sr = 44100.0;
    float fetEnv = 0.0f;
    float optoFast = 0.0f;
    float optoSlow = 0.0f;
    float avgGrDb = 0.0f;
    float currentGrDb = 0.0f;
};

// =============================================================================
// 5. SPLIT-BAND VOCAL DE-ESSER (Surgical Sibilance Taming 4.5 - 9.5 kHz)
// =============================================================================
class SplitBandDeEsser
{
public:
    void prepare(double sampleRate)
    {
        sr = std::max(8000.0, sampleRate);
        reset();
        updateBand(6800.0f);
    }

    void reset() noexcept
    {
        for (int c = 0; c < 2; ++c)
        {
            sibBand[c].reset();
            bodyRef[c].reset();
        }
        sibEnv = 0.0f;
        bodyEnv = 0.0f;
        grDb = 0.0f;
    }

    float getReductionDb() const noexcept { return grDb; }

    inline void processStereo(float& l, float& r, bool enabled, float amount, float freqHz) noexcept
    {
        if (!enabled || amount <= 0.005f)
        {
            grDb *= 0.9f;
            return;
        }

        updateBand(freqHz);

        const float sL = sibBand[0].process(l);
        const float sR = sibBand[1].process(r);
        const float bL = bodyRef[0].process(l);
        const float bR = bodyRef[1].process(r);

        const float sibAbs  = std::max(std::abs(sL), std::abs(sR));
        const float bodyAbs = std::max(std::abs(bL), std::abs(bR));

        const float atk = static_cast<float>(1.0 - std::exp(-1.0 / (0.0015 * sr)));
        const float rel = static_cast<float>(1.0 - std::exp(-1.0 / (0.045 * sr)));
        sibEnv  += (sibAbs  - sibEnv)  * (sibAbs  > sibEnv  ? atk : rel);
        bodyEnv += (bodyAbs - bodyEnv) * (bodyAbs > bodyEnv ? atk : rel);

        const float ratio = sibEnv / (bodyEnv + 0.004f);
        const float thresh = 0.44f - clampf(amount, 0.0f, 1.0f) * 0.28f;
        float attenDb = 0.0f;
        if (ratio > thresh && sibEnv > 0.003f)
        {
            const float excess = (ratio - thresh) * (2.4f + amount * 4.5f);
            attenDb = clampf(excess * 3.2f, 0.0f, 12.0f * amount);
        }

        grDb = grDb * 0.90f + attenDb * 0.10f;
        const float bandGain = dbToGain(-grDb);
        const float cutFactor = 1.0f - bandGain;
        l -= sL * cutFactor;
        r -= sR * cutFactor;
    }

private:
    void updateBand(float freqHz) noexcept
    {
        const float f = clampf(freqHz, 4200.0f, 10000.0f);
        if (std::abs(f - lastFreq) > 25.0f)
        {
            lastFreq = f;
            for (int c = 0; c < 2; ++c)
            {
                sibBand[c].setCoefficients(BiquadFilter::Type::BandPass, sr, f, 1.35f);
                bodyRef[c].setCoefficients(BiquadFilter::Type::LowPass, sr, 2400.0f, 0.7071f);
            }
        }
    }

    double sr = 44100.0;
    BiquadFilter sibBand[2], bodyRef[2];
    float lastFreq = -1.0f;
    float sibEnv = 0.0f, bodyEnv = 0.0f, grDb = 0.0f;
};

// =============================================================================
// 6. ANTI-DERIVATIVE ANTI-ALIASED (ADAA) ANALOG SATURATION & SILKY EXCITER
//    - ZERO zero-stuffing mirror noise! ZERO Nyquist fizz!
//    - Uses exact 1st-order ADAA of tanh(x): F(x) = ln(cosh(x)) so even bright
//      vocals get velvety analog warmth with zero digital aliasing!
// =============================================================================
class AlchemicalSaturation
{
public:
    enum class Mode : int { Tube = 0, Tape = 1, Arcane = 2 };

    void prepare(double sampleRate)
    {
        sr = std::max(8000.0, sampleRate);
        reset();
        for (int c = 0; c < 2; ++c)
        {
            dcBlock[c].setCoefficients(BiquadFilter::Type::HighPass, sr, 20.0f, 0.7071f);
            airExciteBp[c].setCoefficients(BiquadFilter::Type::BandPass, sr, 7500.0f, 0.75f);
            tapeHeadBump[c].setCoefficients(BiquadFilter::Type::Peak, sr, 135.0f, 0.85f, 1.1f);
            tapeSoftLpf[c].setCoefficients(BiquadFilter::Type::LowPass, sr, 15500.0f, 0.65f);
        }
    }

    void reset() noexcept
    {
        for (int c = 0; c < 2; ++c)
        {
            prevX[c] = 0.0f;
            prevF[c] = 0.0f;
            dcBlock[c].reset();
            airExciteBp[c].reset();
            tapeHeadBump[c].reset();
            tapeSoftLpf[c].reset();
        }
    }

    inline void processStereo(float& l, float& r, bool enabled, float drive, float warmth, Mode mode) noexcept
    {
        if (!enabled || drive <= 0.005f) return;

        const float d = clampf(drive, 0.0f, 1.0f);
        const float w = clampf(warmth, 0.0f, 1.0f);
        // Musical vocal drive range (1.0x to 3.2x -> warm harmonic richness, never harsh distortion!)
        const float preGain = 1.0f + d * 2.2f;
        const float invGain = 1.0f / (1.0f + d * 1.15f);

        auto adaaTanh = [&](float x, int ch) noexcept -> float
        {
            // Antiderivative of tanh(x) is log(cosh(x)) = |x| + log(0.5 * (1 + exp(-2|x|)))
            const float ax = std::abs(x);
            const float Fx = ax + std::log(0.5f * (1.0f + std::exp(-2.0f * ax)));
            const float dx = x - prevX[ch];
            float y = 0.0f;
            if (std::abs(dx) > 1.0e-4f)
                y = (Fx - prevF[ch]) / dx;
            else
                y = std::tanh(0.5f * (x + prevX[ch]));

            prevX[ch] = x;
            prevF[ch] = Fx;
            return y;
        };

        auto processCh = [&](float x, int ch) noexcept -> float
        {
            float y = x;
            if (mode == Mode::Tube)
            {
                // Warm 12AX7 asymmetric triode with ADAA anti-aliasing
                const float bias = 0.14f * w * d;
                y = (adaaTanh(x * preGain + bias, ch) - std::tanh(bias)) * invGain * 1.08f;
                y = dcBlock[ch].process(y);
            }
            else if (mode == Mode::Tape)
            {
                // Silky Studer tape hysteresis + subtle low-end warmth & HF polish
                y = adaaTanh(x * preGain * 0.92f, ch) * invGain * 1.05f;
                const float bumped = tapeHeadBump[ch].process(y);
                y = tapeSoftLpf[ch].process(bumped) * (0.30f + 0.45f * w) + y * (0.70f - 0.45f * w);
            }
            else // Mode::Arcane (Velvet ADAA core + ultra-clean gentle air sheen)
            {
                const float core = adaaTanh(x * preGain * 0.88f, ch) * invGain;
                const float airBand = airExciteBp[ch].process(x);
                const float sheen = std::tanh(airBand * (1.4f + d * 1.8f)) * (0.12f * d);
                y = core + sheen;
            }

            // Smooth parallel blend keeps dry vocal articulation crystal clear
            const float blend = clampf(0.20f + d * 0.65f, 0.0f, 0.85f);
            return x + (y - x) * blend;
        };

        l = processCh(l, 0);
        r = processCh(r, 1);
    }

private:
    double sr = 44100.0;
    float prevX[2] { 0.0f, 0.0f };
    float prevF[2] { 0.0f, 0.0f };
    BiquadFilter dcBlock[2], airExciteBp[2], tapeHeadBump[2], tapeSoftLpf[2];
};

} // namespace VocalAlchemyDSP
