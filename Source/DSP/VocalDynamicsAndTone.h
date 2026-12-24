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
        update(80.0f, 0.0f, -1.5f, 1.5f, 3.0f);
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
        const float bd = clampf(bodyDb, -10.0f, 10.0f);
        const float md = clampf(mudCutDb, -10.0f, 4.0f);
        const float pr = clampf(presenceDb, -8.0f, 10.0f);
        const float ar = clampf(airDb, -6.0f, 12.0f);

        if (std::abs(lc - pLowCut) > 0.5f || std::abs(bd - pBody) > 0.05f ||
            std::abs(md - pMud) > 0.05f || std::abs(pr - pPres) > 0.05f || std::abs(ar - pAir) > 0.05f)
        {
            pLowCut = lc; pBody = bd; pMud = md; pPres = pr; pAir = ar;
            for (int c = 0; c < 2; ++c)
            {
                hp[c].setCoefficients(BiquadFilter::Type::HighPass, sr, lc, 0.7071f);
                body[c].setCoefficients(BiquadFilter::Type::Peak, sr, 210.0f, 0.95f, bd);
                mud[c].setCoefficients(BiquadFilter::Type::Peak, sr, 370.0f, 1.6f, md);
                pres[c].setCoefficients(BiquadFilter::Type::Peak, sr, 3300.0f, 1.05f, pr);
                // Maag/Pultec-inspired silky high air band centered at 11.5 kHz
                air[c].setCoefficients(BiquadFilter::Type::HighShelf, sr, 11500.0f, 0.65f, ar);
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
// 4. DUAL-STAGE VOCAL COMPRESSOR (1176 FET Peak Catcher + LA-2A Optical Leveler)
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
        optoEnv = 0.0f;
        currentGrDb = 0.0f;
    }

    float getGainReductionDb() const noexcept { return currentGrDb; }

    // amount: 0..1 (drives threshold & glue seamlessly), ratio: 1.5..10, releaseMs: 30..350, mix: 0..1
    inline void processStereo(float& l, float& r, bool enabled,
                              float amount, float ratio, float releaseMs, float mix) noexcept
    {
        if (!enabled || amount <= 0.005f)
        {
            currentGrDb *= 0.92f;
            return;
        }

        const float dryL = l;
        const float dryR = r;
        const float detector = std::max(std::abs(l), std::abs(r));

        // Stage A: Fast 1176 FET transient catcher (2ms atk / 55ms rel)
        const float fetAtk = static_cast<float>(1.0 - std::exp(-1.0 / (0.002 * sr)));
        const float fetRel = static_cast<float>(1.0 - std::exp(-1.0 / (std::max(0.025, releaseMs * 0.0005) * sr)));
        fetEnv += (detector - fetEnv) * (detector > fetEnv ? fetAtk : fetRel);

        const float fetThreshDb = -6.0f - amount * 24.0f; // -6 to -30 dB
        const float fetInDb = gainToDb(fetEnv);
        float fetGrDb = 0.0f;
        if (fetInDb > fetThreshDb)
        {
            const float over = fetInDb - fetThreshDb;
            const float knee = 4.0f;
            const float effOver = (over < knee) ? (over * over / (2.0f * knee)) : (over - knee * 0.5f);
            fetGrDb = effOver * (1.0f - 1.0f / std::max(1.2f, ratio));
        }
        const float fetGain = dbToGain(-fetGrDb);
        float sL = l * fetGain;
        float sR = r * fetGain;

        // Stage B: Smooth LA-2A optical leveler (12ms atk / 180-350ms program release)
        const float det2 = std::max(std::abs(sL), std::abs(sR));
        const float optoAtk = static_cast<float>(1.0 - std::exp(-1.0 / (0.012 * sr)));
        const float optoRel = static_cast<float>(1.0 - std::exp(-1.0 / (std::max(0.14, releaseMs * 0.0012) * sr)));
        optoEnv += (det2 - optoEnv) * (det2 > optoEnv ? optoAtk : optoRel);

        const float optoThreshDb = -10.0f - amount * 18.0f;
        const float optoInDb = gainToDb(optoEnv);
        float optoGrDb = 0.0f;
        if (optoInDb > optoThreshDb)
        {
            const float over = optoInDb - optoThreshDb;
            optoGrDb = over * (1.0f - 1.0f / 3.0f) * (0.45f + amount * 0.55f);
        }

        const float totalGrDb = clampf(fetGrDb + optoGrDb, 0.0f, 24.0f);
        currentGrDb = totalGrDb;

        // Musical auto-makeup gain keeps vocal loudness locked and upfront
        const float autoMakeupDb = amount * 6.5f;
        const float stage2Gain = dbToGain(-optoGrDb + autoMakeupDb);
        sL *= stage2Gain;
        sR *= stage2Gain;

        const float wetMix = clampf(mix, 0.0f, 1.0f);
        l = dryL + (sL - dryL) * wetMix;
        r = dryR + (sR - dryR) * wetMix;
    }

private:
    double sr = 44100.0;
    float fetEnv = 0.0f;
    float optoEnv = 0.0f;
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
        const float rel = static_cast<float>(1.0 - std::exp(-1.0 / (0.035 * sr)));
        sibEnv  += (sibAbs  - sibEnv)  * (sibAbs  > sibEnv  ? atk : rel);
        bodyEnv += (bodyAbs - bodyEnv) * (bodyAbs > bodyEnv ? atk : rel);

        // Ratio-relative sibilance detection: triggers strongly when HF energy dominates vowels
        const float ratio = sibEnv / (bodyEnv + 0.003f);
        const float thresh = 0.42f - clampf(amount, 0.0f, 1.0f) * 0.30f; // lower thresh = more sensitive
        float attenDb = 0.0f;
        if (ratio > thresh && sibEnv > 0.0025f)
        {
            const float excess = (ratio - thresh) * (2.5f + amount * 5.0f);
            attenDb = clampf(excess * 3.5f, 0.0f, 14.0f * amount);
        }

        grDb = grDb * 0.92f + attenDb * 0.08f;
        const float bandGain = dbToGain(-grDb);

        // Subtract only the attenuated portion of the sibilance band (true split-band transparency!)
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
                sibBand[c].setCoefficients(BiquadFilter::Type::BandPass, sr, f, 1.4f);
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
// 6. ALCHEMICAL SATURATION & HARMONIC EXCITER (Tube / Tape / Arcane)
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
            dcBlock[c].setCoefficients(BiquadFilter::Type::HighPass, sr, 24.0f, 0.7071f);
            airExciteFilter[c].setCoefficients(BiquadFilter::Type::HighPass, sr, 3800.0f, 0.7071f);
            tapeSoftLpf[c].setCoefficients(BiquadFilter::Type::LowPass, sr, 14500.0f, 0.65f);
        }
    }

    void reset() noexcept
    {
        for (int c = 0; c < 2; ++c)
        {
            dcBlock[c].reset();
            airExciteFilter[c].reset();
            tapeSoftLpf[c].reset();
        }
    }

    inline void processStereo(float& l, float& r, bool enabled, float drive, float warmth, Mode mode) noexcept
    {
        if (!enabled || drive <= 0.005f) return;

        const float d = clampf(drive, 0.0f, 1.0f);
        const float w = clampf(warmth, 0.0f, 1.0f);
        const float preGain = 1.0f + d * 4.5f;
        const float compGain = 1.0f / (1.0f + d * 1.15f);

        auto shapeSample = [&](float x, int ch) noexcept -> float
        {
            const float dry = x;
            float driven = x * preGain;
            float y = driven;

            if (mode == Mode::Tube)
            {
                // Asymmetric triode transfer curve (rich warm 2nd harmonics)
                const float bias = 0.16f * w * d;
                y = fastTanh(driven + bias) - fastTanh(bias);
                y = dcBlock[ch].process(y) * compGain * 1.18f;
            }
            else if (mode == Mode::Tape)
            {
                // Smooth symmetric magnetic saturation + subtle HF head glue
                y = fastTanh(driven * 0.92f) * compGain * 1.12f;
                y = tapeSoftLpf[ch].process(y) * (0.4f + 0.6f * w) + y * (0.6f - 0.6f * w);
            }
            else // Mode::Arcane (Dual-Band Warm Body + Sparkling Celestial Exciter)
            {
                const float warmCore = fastTanh(driven * 0.85f) * compGain;
                const float hiBand = airExciteFilter[ch].process(x);
                const float excitedHi = fastTanh(hiBand * (2.0f + d * 5.0f)) * (0.22f * d);
                y = warmCore + excitedHi;
            }

            return dry + (y - dry) * clampf(0.35f + d * 0.65f, 0.0f, 1.0f);
        };

        l = shapeSample(l, 0);
        r = shapeSample(r, 1);
    }

private:
    double sr = 44100.0;
    BiquadFilter dcBlock[2], airExciteFilter[2], tapeSoftLpf[2];
};

} // namespace VocalAlchemyDSP
