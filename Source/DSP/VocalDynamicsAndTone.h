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
                body[c].setCoefficients(BiquadFilter::Type::Peak, sr, 210.0f, 0.90f, bd);
                mud[c].setCoefficients(BiquadFilter::Type::Peak, sr, 365.0f, 1.65f, md);
                pres[c].setCoefficients(BiquadFilter::Type::Peak, sr, 3300.0f, 0.95f, pr);
                // Silky broad Maag/Pultec-inspired air band centered at 11.5 kHz
                air[c].setCoefficients(BiquadFilter::Type::HighShelf, sr, 11500.0f, 0.58f, ar);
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
// 4. DUAL-STAGE VOCAL COMPRESSOR (1176 FET Peak Catcher + LA-2A Opto Leveler)
//    - Hybrid Peak + RMS detection with program-dependent optical release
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
        currentGrDb = 0.0f;
    }

    float getGainReductionDb() const noexcept { return currentGrDb; }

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

        // Stage A: Fast 1176 FET transient catcher (1.5ms atk, musical soft-knee)
        const float fetAtk = static_cast<float>(1.0 - std::exp(-1.0 / (0.0015 * sr)));
        const float fetRel = static_cast<float>(1.0 - std::exp(-1.0 / (std::max(0.025, releaseMs * 0.0005) * sr)));
        fetEnv += (detector - fetEnv) * (detector > fetEnv ? fetAtk : fetRel);

        const float fetThreshDb = -6.0f - amount * 24.0f;
        const float fetInDb = gainToDb(fetEnv);
        float fetGrDb = 0.0f;
        if (fetInDb > fetThreshDb)
        {
            const float over = fetInDb - fetThreshDb;
            const float knee = 5.0f;
            const float effOver = (over < knee) ? (over * over / (2.0f * knee)) : (over - knee * 0.5f);
            fetGrDb = effOver * (1.0f - 1.0f / std::max(1.2f, ratio));
        }
        const float fetGain = dbToGain(-fetGrDb);
        float sL = l * fetGain;
        float sR = r * fetGain;

        // Stage B: True dual-time-constant LA-2A T4B optical cell (fast initial + silky slow memory release)
        const float det2 = std::sqrt(0.5f * (sL * sL + sR * sR));
        const float optoAtk   = static_cast<float>(1.0 - std::exp(-1.0 / (0.010 * sr)));
        const float optoRel1  = static_cast<float>(1.0 - std::exp(-1.0 / (0.070 * sr)));
        const float optoRel2  = static_cast<float>(1.0 - std::exp(-1.0 / (std::max(0.22, releaseMs * 0.0022) * sr)));
        optoFast += (det2 - optoFast) * (det2 > optoFast ? optoAtk : optoRel1);
        optoSlow += (det2 - optoSlow) * (det2 > optoSlow ? optoAtk * 0.4f : optoRel2);
        const float optoCell = 0.55f * optoFast + 0.45f * optoSlow;

        const float optoThreshDb = -11.0f - amount * 17.0f;
        const float optoInDb = gainToDb(optoCell);
        float optoGrDb = 0.0f;
        if (optoInDb > optoThreshDb)
        {
            const float over = optoInDb - optoThreshDb;
            const float knee = 6.0f;
            const float eff = (over < knee) ? (over * over / (2.0f * knee)) : (over - knee * 0.5f);
            optoGrDb = eff * (1.0f - 1.0f / 3.2f) * (0.45f + amount * 0.55f);
        }

        const float totalGrDb = clampf(fetGrDb + optoGrDb, 0.0f, 24.0f);
        currentGrDb = totalGrDb;

        const float autoMakeupDb = amount * 6.2f;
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
    float optoFast = 0.0f;
    float optoSlow = 0.0f;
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

        const float atk = static_cast<float>(1.0 - std::exp(-1.0 / (0.0012 * sr)));
        const float rel = static_cast<float>(1.0 - std::exp(-1.0 / (0.040 * sr)));
        sibEnv  += (sibAbs  - sibEnv)  * (sibAbs  > sibEnv  ? atk : rel);
        bodyEnv += (bodyAbs - bodyEnv) * (bodyAbs > bodyEnv ? atk : rel);

        const float ratio = sibEnv / (bodyEnv + 0.003f);
        const float thresh = 0.40f - clampf(amount, 0.0f, 1.0f) * 0.28f;
        float attenDb = 0.0f;
        if (ratio > thresh && sibEnv > 0.0022f)
        {
            const float excess = (ratio - thresh) * (2.6f + amount * 5.2f);
            attenDb = clampf(excess * 3.5f, 0.0f, 14.0f * amount);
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
// 6. 2X OVERSAMPLED ALCHEMICAL SATURATION & HARMONIC EXCITER
//    - True 2x anti-aliased upsampling + downsampling eliminates harsh aliasing
//      on bright vocals across Tube (12AX7), Tape (Studer), & Arcane Exciter!
// =============================================================================
class AlchemicalSaturation
{
public:
    enum class Mode : int { Tube = 0, Tape = 1, Arcane = 2 };

    void prepare(double sampleRate)
    {
        sr = std::max(8000.0, sampleRate);
        const double osSr = sr * 2.0;
        const float aaCutoff = static_cast<float>(std::min(20000.0, sr * 0.42));

        reset();
        for (int c = 0; c < 2; ++c)
        {
            upFilter[c].setCoefficients(BiquadFilter::Type::LowPass, osSr, aaCutoff, 0.7071f);
            downFilter[c].setCoefficients(BiquadFilter::Type::LowPass, osSr, aaCutoff, 0.7071f);
            dcBlock[c].setCoefficients(BiquadFilter::Type::HighPass, sr, 22.0f, 0.7071f);
            airExciteHp[c].setCoefficients(BiquadFilter::Type::HighPass, osSr, 4200.0f, 0.7071f);
            tapeHeadBump[c].setCoefficients(BiquadFilter::Type::Peak, sr, 130.0f, 0.85f, 1.4f);
            tapeSoftLpf[c].setCoefficients(BiquadFilter::Type::LowPass, sr, 15200.0f, 0.65f);
        }
    }

    void reset() noexcept
    {
        for (int c = 0; c < 2; ++c)
        {
            upFilter[c].reset();
            downFilter[c].reset();
            dcBlock[c].reset();
            airExciteHp[c].reset();
            tapeHeadBump[c].reset();
            tapeSoftLpf[c].reset();
        }
    }

    inline void processStereo(float& l, float& r, bool enabled, float drive, float warmth, Mode mode) noexcept
    {
        if (!enabled || drive <= 0.005f) return;

        const float d = clampf(drive, 0.0f, 1.0f);
        const float w = clampf(warmth, 0.0f, 1.0f);
        const float preGain = 1.0f + d * 4.2f;
        const float compGain = 1.0f / (1.0f + d * 1.12f);

        auto shapeAt2x = [&](float s, int ch) noexcept -> float
        {
            const float driven = s * preGain;
            if (mode == Mode::Tube)
            {
                // Asymmetric 12AX7 triode curve: velvety 2nd harmonics + soft saturation
                const float bias = 0.17f * w * d;
                return (fastTanh(driven + bias) - fastTanh(bias)) * compGain * 1.16f;
            }
            if (mode == Mode::Tape)
            {
                // Smooth symmetric magnetic tape hysteresis soft-clip
                return fastTanh(driven * 0.90f) * compGain * 1.12f;
            }
            // Arcane: warm triode core + crisp 2x anti-aliased upper harmonic exciter
            const float core = fastTanh(driven * 0.86f) * compGain;
            const float hi   = airExciteHp[ch].process(s);
            const float exc  = fastTanh(hi * (2.2f + d * 4.6f)) * (0.20f * d);
            return core + exc;
        };

        auto processCh = [&](float x, int ch) noexcept -> float
        {
            // 2x Zero-stuffed upsample -> anti-alias LPF -> nonlinear shape -> anti-alias LPF -> decimate
            const float u0 = upFilter[ch].process(x * 2.0f);
            const float u1 = upFilter[ch].process(0.0f);

            const float y0 = downFilter[ch].process(shapeAt2x(u0, ch));
            const float y1 = downFilter[ch].process(shapeAt2x(u1, ch));
            (void)y1;

            float y = dcBlock[ch].process(y0);
            if (mode == Mode::Tape)
            {
                const float bumped = tapeHeadBump[ch].process(y);
                y = tapeSoftLpf[ch].process(bumped) * (0.35f + 0.55f * w) + y * (0.65f - 0.55f * w);
            }
            return x + (y - x) * clampf(0.32f + d * 0.68f, 0.0f, 1.0f);
        };

        l = processCh(l, 0);
        r = processCh(r, 1);
    }

private:
    double sr = 44100.0;
    BiquadFilter upFilter[2], downFilter[2];
    BiquadFilter dcBlock[2], airExciteHp[2], tapeHeadBump[2], tapeSoftLpf[2];
};

} // namespace VocalAlchemyDSP
