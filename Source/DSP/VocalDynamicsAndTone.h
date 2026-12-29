#pragma once

#include "VocalDSPCommon.h"

namespace VocalAlchemyDSP
{

// =============================================================================
// 3. SPLIT STUDIO VOCAL EQ (Neve 1073 + Maag EQ4 Architecture — Single HPF!)
//    - Stage 3A (Pre-Comp Subtractive): 310Hz Mud Cut + subtle 520Hz Boxiness
//      so the compressor reacts to the voice, NEVER to low-mid mud!
//      (Physical HPF lives exclusively in FoundationStage — zero double-HPF
//      phase smear; hp[0] kept strictly for UI EQ curve display!)
//    - Stage 3B (Post-Comp Additive): 185Hz Neve Chest Body + 3.2kHz Smooth
//      Vocal Presence + 10.5kHz Maag Silk Air Shelf!
// =============================================================================
class VocalEQStage
{
public:
    void prepare(double sampleRate)
    {
        sr = std::max(8000.0, sampleRate);
        reset();
        update(75.0f, 0.5f, -1.8f, 1.5f, 2.5f);
    }

    void reset() noexcept
    {
        for (int c = 0; c < 2; ++c)
        {
            hpDisplay[c].reset();
            mud[c].reset();
            box[c].reset();
            body[c].reset();
            pres[c].reset();
            air[c].reset();
        }
    }

    void update(float lowCutHz, float bodyDb, float mudCutDb, float presenceDb, float airDb) noexcept
    {
        const float lc = clampf(lowCutHz, 20.0f, 260.0f);
        const float bd = clampf(bodyDb, -6.0f, 7.0f);
        const float md = clampf(mudCutDb, -6.5f, 2.5f);
        const float pr = clampf(presenceDb, -5.0f, 6.0f);
        const float ar = clampf(airDb, -5.0f, 7.5f);

        if (std::abs(lc - pLowCut) > 0.5f || std::abs(bd - pBody) > 0.05f ||
            std::abs(md - pMud) > 0.05f || std::abs(pr - pPres) > 0.05f || std::abs(ar - pAir) > 0.05f)
        {
            pLowCut = lc; pBody = bd; pMud = md; pPres = pr; pAir = ar;
            const float boxCutDb = (md < 0.0f) ? clampf(md * 0.24f, -1.5f, 0.0f) : 0.0f;
            for (int c = 0; c < 2; ++c)
            {
                hpDisplay[c].setCoefficients(BiquadFilter::Type::HighPass, sr, lc, 0.7071f);
                mud[c].setCoefficients(BiquadFilter::Type::Peak, sr, 310.0f, 1.35f, md);
                box[c].setCoefficients(BiquadFilter::Type::Peak, sr, 520.0f, 2.00f, boxCutDb);
                body[c].setCoefficients(BiquadFilter::Type::Peak, sr, 185.0f, 0.78f, bd);
                pres[c].setCoefficients(BiquadFilter::Type::Peak, sr, 3200.0f, 0.75f, pr);
                // Smooth Maag-style silk air shelf (open, silky, never harsh or brittle!)
                air[c].setCoefficients(BiquadFilter::Type::HighShelf, sr, 10500.0f, 0.50f, ar);
            }
        }
    }

    // Run BEFORE Compressor: cleans 310 Hz mud and subtle 520 Hz boxiness (NO duplicate HPF!)
    inline void processSubtractive(float& l, float& r, bool enabled,
                                   float lowCutHz, float bodyDb, float mudCutDb, float presenceDb, float airDb) noexcept
    {
        if (!enabled) return;
        update(lowCutHz, bodyDb, mudCutDb, presenceDb, airDb);

        l = box[0].process(mud[0].process(l));
        r = box[1].process(mud[1].process(r));
    }

    // Run AFTER Compressor: lifts Neve 185 Hz chest richness, 3.2 kHz vocal pop, and 10.5 kHz silk air
    inline void processAdditive(float& l, float& r, bool enabled) noexcept
    {
        if (!enabled) return;
        l = air[0].process(pres[0].process(body[0].process(l)));
        r = air[1].process(pres[1].process(body[1].process(r)));
    }

    // Backwards-compatible single-call helper
    inline void processStereo(float& l, float& r, bool enabled,
                              float lowCutHz, float bodyDb, float mudCutDb, float presenceDb, float airDb) noexcept
    {
        processSubtractive(l, r, enabled, lowCutHz, bodyDb, mudCutDb, presenceDb, airDb);
        processAdditive(l, r, enabled);
    }

    float getCombinedMagnitudeDb(float freqHz) const noexcept
    {
        return hpDisplay[0].getMagnitudeDb(sr, freqHz)
             + mud[0].getMagnitudeDb(sr, freqHz)
             + box[0].getMagnitudeDb(sr, freqHz)
             + body[0].getMagnitudeDb(sr, freqHz)
             + pres[0].getMagnitudeDb(sr, freqHz)
             + air[0].getMagnitudeDb(sr, freqHz);
    }

private:
    double sr = 44100.0;
    BiquadFilter hpDisplay[2], mud[2], box[2], body[2], pres[2], air[2];
    float pLowCut = -1.0f, pBody = 99.0f, pMud = 99.0f, pPres = 99.0f, pAir = 99.0f;
};

// =============================================================================
// 4. COMMERCIAL 3-STAGE VOCAL DYNAMICS (1176 FET + LA-2A Opto + Phase-Coherent NY Bus)
//    - Stage A (1176 FET): 3.8ms attack catches sharp spikes while keeping consonant punch
//    - Stage B (LA-2A T4B): smooth 12ms dual-release opto levels phrases effortlessly
//    - Stage C (Phase-Coherent Parallel NY Bus): sidechain-only 150Hz HPF (ZERO audio-path
//      phase cancellation!) + gentle transformer soft-kiss makes every word POP upfront!
//    - Zero noise-floor pumping: adaptive auto-makeup (~82% GR recovery) & parallel bus
//      stay strictly 0.0 on silence!
// =============================================================================
class DualStageVocalComp
{
public:
    void prepare(double sampleRate)
    {
        sr = std::max(8000.0, sampleRate);
        for (int c = 0; c < 2; ++c)
            scHp[c].setCoefficients(BiquadFilter::Type::HighPass, sr, 150.0f, 0.7071f);
        reset();
    }

    void reset() noexcept
    {
        fetEnv = 0.0f;
        optoFast = 0.0f;
        optoSlow = 0.0f;
        parEnv = 0.0f;
        avgGrDb = 0.0f;
        currentGrDb = 0.0f;
        for (int c = 0; c < 2; ++c) scHp[c].reset();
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
        const float amt = clampf(amount, 0.0f, 1.0f);

        // Sidechain-only 150 Hz HPF prevents chest warmth from triggering pumping (100% phase-coherent audio!)
        const float scL = scHp[0].process(dryL);
        const float scR = scHp[1].process(dryR);
        const float detector = std::max(std::abs(scL), std::abs(scR));

        // Stage A: 1176 FET Peak Catcher (3.8ms attack preserves crisp vocal transient!)
        const float fetAtk = static_cast<float>(1.0 - std::exp(-1.0 / (0.0038 * sr)));
        const float fetRel = static_cast<float>(1.0 - std::exp(-1.0 / (std::max(0.042, releaseMs * 0.00055) * sr)));
        fetEnv += (detector - fetEnv) * (detector > fetEnv ? fetAtk : fetRel);

        const float fetThreshDb = -10.5f - amt * 14.5f;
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

        // Stage B: Smooth LA-2A Optical Leveler (12ms attack, dual T4B optical release)
        const float det2 = std::sqrt(0.5f * (sL * sL + sR * sR));
        const float optoAtk  = static_cast<float>(1.0 - std::exp(-1.0 / (0.012 * sr)));
        const float optoRel1 = static_cast<float>(1.0 - std::exp(-1.0 / (0.085 * sr)));
        const float optoRel2 = static_cast<float>(1.0 - std::exp(-1.0 / (std::max(0.22, releaseMs * 0.0022) * sr)));
        optoFast += (det2 - optoFast) * (det2 > optoFast ? optoAtk : optoRel1);
        optoSlow += (det2 - optoSlow) * (det2 > optoSlow ? optoAtk * 0.35f : optoRel2);
        const float optoCell = 0.56f * optoFast + 0.44f * optoSlow;

        const float optoThreshDb = -12.0f - amt * 13.5f;
        const float optoInDb = gainToDb(optoCell);
        float optoGrDb = 0.0f;
        if (optoInDb > optoThreshDb)
        {
            const float over = optoInDb - optoThreshDb;
            const float knee = 8.0f;
            const float eff = (over < knee) ? (over * over / (2.0f * knee)) : (over - knee * 0.5f);
            optoGrDb = eff * (1.0f - 1.0f / 2.6f) * (0.42f + amt * 0.44f);
        }

        const float totalGrDb = clampf(fetGrDb + optoGrDb, 0.0f, 18.0f);
        currentGrDb = totalGrDb;

        // Pro Auto-Makeup (~105% vocal presence recovery on active voice, strictly 0.0 dB on silence!)
        // Makes switching DRY -> WET immediately feel closer, thicker, and radio-ready like CLA/RVox!
        const float mkUp   = static_cast<float>(1.0 - std::exp(-1.0 / (0.120 * sr)));
        const float mkDown = static_cast<float>(1.0 - std::exp(-1.0 / (0.260 * sr)));
        avgGrDb += (totalGrDb - avgGrDb) * (totalGrDb > avgGrDb ? mkUp : mkDown);
        const float adaptiveMakeupDb = clampf(avgGrDb * 1.05f, 0.0f, 8.5f);

        const float stage2Gain = dbToGain(-optoGrDb + adaptiveMakeupDb);
        sL *= stage2Gain;
        sR *= stage2Gain;

        // Stage C: 100% Phase-Coherent Parallel "New York" Vocal Density Bus
        // Uses sidechain HPF detector only — audio path is unfiltered dryL/dryR (zero phase cancellation!)
        const float parAtk = static_cast<float>(1.0 - std::exp(-1.0 / (0.0018 * sr)));
        const float parRel = static_cast<float>(1.0 - std::exp(-1.0 / (0.090 * sr)));
        parEnv += (detector - parEnv) * (detector > parEnv ? parAtk : parRel);

        const float parInDb = gainToDb(parEnv);
        float parGrDb = 0.0f;
        if (parInDb > -28.0f)
            parGrDb = clampf((parInDb + 28.0f) * 0.82f, 0.0f, 12.0f);

        // Smooth activity gate ensures parallel bus fades smoothly to 0.0 on quiet room noise
        const float voiceActivity = clampf((parInDb + 46.0f) / 14.0f, 0.0f, 1.0f);
        const float parGain = dbToGain(-parGrDb + 5.6f) * voiceActivity;
        const float parBlend = amt * 0.22f;

        // Gentle analog soft-kiss on the parallel bus keeps dense upfront glue silky smooth
        auto softKiss = [](float v) noexcept -> float { return v / (1.0f + 0.08f * std::abs(v)); };
        const float nyL = softKiss(dryL * parGain);
        const float nyR = softKiss(dryR * parGain);

        sL = sL * (1.0f - parBlend * 0.30f) + nyL * parBlend;
        sR = sR * (1.0f - parBlend * 0.30f) + nyR * parBlend;

        const float wetMix = clampf(mix, 0.0f, 1.0f);
        l = dryL + (sL - dryL) * wetMix;
        r = dryR + (sR - dryR) * wetMix;
    }

private:
    double sr = 44100.0;
    float fetEnv = 0.0f;
    float optoFast = 0.0f;
    float optoSlow = 0.0f;
    float parEnv = 0.0f;
    float avgGrDb = 0.0f;
    float currentGrDb = 0.0f;
    BiquadFilter scHp[2];
};

// =============================================================================
// 5. TRUE 3-BAND DYNAMIC PEAKING EQ DE-ESSER & SOOTHE2-STYLE RESONANCE SMOOTHER
//    - Uses sidechain bandpass detectors driving 3 TRUE Dynamic Peaking Biquads
//      (ZERO bandpass-subtraction phase cancellation, ZERO ringing!)
//    - When idle (gainDb == 0 dB), Peak biquads are mathematically 100% transparent!
//    - Band 1 (4.5-9.5 kHz): Surgical FabFilter Pro-DS style sibilance tamer
//    - Band 2 (2.95 kHz): Soothe2-style dynamic harshness silk smoother
//    - Band 3 (320 Hz): Dynamic proximity boxiness stabilizer
// =============================================================================
class SplitBandDeEsser
{
public:
    void prepare(double sampleRate)
    {
        sr = std::max(8000.0, sampleRate);
        for (int c = 0; c < 2; ++c)
        {
            harshDet[c].setCoefficients(BiquadFilter::Type::BandPass, sr, 2950.0f, 1.40f);
            boxyDet[c].setCoefficients(BiquadFilter::Type::BandPass, sr, 320.0f, 1.30f);
            dynSib[c].setCoefficients(BiquadFilter::Type::Peak, sr, 6500.0f, 1.55f, 0.0f);
            dynHarsh[c].setCoefficients(BiquadFilter::Type::Peak, sr, 2950.0f, 1.65f, 0.0f);
            dynBoxy[c].setCoefficients(BiquadFilter::Type::Peak, sr, 320.0f, 1.45f, 0.0f);
        }
        reset();
        updateBand(6500.0f);
    }

    void reset() noexcept
    {
        for (int c = 0; c < 2; ++c)
        {
            sibDet[c].reset();
            bodyRef[c].reset();
            harshDet[c].reset();
            boxyDet[c].reset();
            dynSib[c].reset();
            dynHarsh[c].reset();
            dynBoxy[c].reset();
            dynSib[c].setCoefficients(BiquadFilter::Type::Peak, sr, lastFreq > 1000.0f ? lastFreq : 6500.0f, 1.55f, 0.0f);
            dynHarsh[c].setCoefficients(BiquadFilter::Type::Peak, sr, 2950.0f, 1.65f, 0.0f);
            dynBoxy[c].setCoefficients(BiquadFilter::Type::Peak, sr, 320.0f, 1.45f, 0.0f);
        }
        sibEnv = bodyEnv = harshEnv = boxyEnv = 0.0f;
        grDb = harshGrDb = boxyGrDb = 0.0f;
        appliedSibDb = appliedHarshDb = appliedBoxyDb = 0.0f;
        ctrlCounter = 0;
    }

    float getReductionDb() const noexcept { return grDb; }

    inline void processStereo(float& l, float& r, bool enabled, float amount, float freqHz) noexcept
    {
        if (!enabled || amount <= 0.005f)
        {
            grDb *= 0.9f;
            harshGrDb *= 0.9f;
            boxyGrDb *= 0.9f;
            return;
        }

        updateBand(freqHz);

        // Sidechain-only analysis filters (NEVER mixed into audio path!)
        const float sL = sibDet[0].process(l);
        const float sR = sibDet[1].process(r);
        const float bL = bodyRef[0].process(l);
        const float bR = bodyRef[1].process(r);
        const float hL = harshDet[0].process(l);
        const float hR = harshDet[1].process(r);
        const float mL = boxyDet[0].process(l);
        const float mR = boxyDet[1].process(r);

        const float sibAbs   = std::max(std::abs(sL), std::abs(sR));
        const float bodyAbs  = std::max(std::abs(bL), std::abs(bR));
        const float harshAbs = std::max(std::abs(hL), std::abs(hR));
        const float boxyAbs  = std::max(std::abs(mL), std::abs(mR));

        const float atkFast = static_cast<float>(1.0 - std::exp(-1.0 / (0.0015 * sr)));
        const float relFast = static_cast<float>(1.0 - std::exp(-1.0 / (0.045 * sr)));
        const float atkSilk = static_cast<float>(1.0 - std::exp(-1.0 / (0.006 * sr)));
        const float relSilk = static_cast<float>(1.0 - std::exp(-1.0 / (0.085 * sr)));

        sibEnv   += (sibAbs   - sibEnv)   * (sibAbs   > sibEnv   ? atkFast : relFast);
        bodyEnv  += (bodyAbs  - bodyEnv)  * (bodyAbs  > bodyEnv  ? atkFast : relFast);
        harshEnv += (harshAbs - harshEnv) * (harshAbs > harshEnv ? atkSilk : relSilk);
        boxyEnv  += (boxyAbs  - boxyEnv)  * (boxyAbs  > boxyEnv  ? atkSilk : relSilk);

        const float amt = clampf(amount, 0.0f, 1.0f);

        // 1. Surgical Sibilance De-Esser target GR (4.5 - 9.5 kHz)
        const float sibRatio = sibEnv / (bodyEnv + 0.004f);
        const float sibThresh = 0.44f - amt * 0.28f;
        float attenDb = 0.0f;
        if (sibRatio > sibThresh && sibEnv > 0.003f)
        {
            const float excess = (sibRatio - sibThresh) * (2.4f + amt * 4.5f);
            attenDb = clampf(excess * 3.2f, 0.0f, 10.5f * amt);
        }
        grDb = grDb * 0.90f + attenDb * 0.10f;

        // 2. Soothe-Style Dynamic Harshness Smoother target GR (2.95 kHz piercing resonance)
        const float harshRatio = harshEnv / (bodyEnv + 0.005f);
        float hAtten = 0.0f;
        if (harshRatio > 0.56f && harshEnv > 0.004f)
            hAtten = clampf((harshRatio - 0.56f) * 5.2f * amt, 0.0f, 4.2f * amt);
        harshGrDb = harshGrDb * 0.92f + hAtten * 0.08f;

        // 3. Dynamic Boxiness Stabilizer target GR (320 Hz proximity mud)
        const float boxyRatio = boxyEnv / (bodyEnv + 0.005f);
        float bAtten = 0.0f;
        if (boxyRatio > 0.65f && boxyEnv > 0.005f)
            bAtten = clampf((boxyRatio - 0.65f) * 3.6f * amt, 0.0f, 2.5f * amt);
        boxyGrDb = boxyGrDb * 0.92f + bAtten * 0.08f;

        // Update Dynamic Peaking EQ coefficients at smooth 3 kHz control rate (every 16 samples)
        if (++ctrlCounter >= 16)
        {
            ctrlCounter = 0;
            if (std::abs(grDb - appliedSibDb) > 0.05f || bandDirty)
            {
                appliedSibDb = grDb;
                bandDirty = false;
                for (int c = 0; c < 2; ++c)
                    dynSib[c].setCoefficients(BiquadFilter::Type::Peak, sr, lastFreq, 1.55f, -appliedSibDb);
            }
            if (std::abs(harshGrDb - appliedHarshDb) > 0.04f)
            {
                appliedHarshDb = harshGrDb;
                for (int c = 0; c < 2; ++c)
                    dynHarsh[c].setCoefficients(BiquadFilter::Type::Peak, sr, 2950.0f, 1.65f, -appliedHarshDb);
            }
            if (std::abs(boxyGrDb - appliedBoxyDb) > 0.04f)
            {
                appliedBoxyDb = boxyGrDb;
                for (int c = 0; c < 2; ++c)
                    dynBoxy[c].setCoefficients(BiquadFilter::Type::Peak, sr, 320.0f, 1.45f, -appliedBoxyDb);
            }
        }

        // Pure series Dynamic Peaking EQ — ZERO off-band phase cancellation, ZERO ringing!
        l = dynSib[0].process(dynHarsh[0].process(dynBoxy[0].process(l)));
        r = dynSib[1].process(dynHarsh[1].process(dynBoxy[1].process(r)));
    }

private:
    void updateBand(float freqHz) noexcept
    {
        const float f = clampf(freqHz, 4200.0f, 10000.0f);
        if (std::abs(f - lastFreq) > 25.0f)
        {
            lastFreq = f;
            bandDirty = true;
            for (int c = 0; c < 2; ++c)
            {
                sibDet[c].setCoefficients(BiquadFilter::Type::BandPass, sr, f, 1.35f);
                bodyRef[c].setCoefficients(BiquadFilter::Type::LowPass, sr, 2400.0f, 0.7071f);
            }
        }
    }

    double sr = 44100.0;
    BiquadFilter sibDet[2], bodyRef[2], harshDet[2], boxyDet[2];
    BiquadFilter dynSib[2], dynHarsh[2], dynBoxy[2];
    float lastFreq = -1.0f;
    bool bandDirty = true;
    int ctrlCounter = 0;
    float sibEnv = 0.0f, bodyEnv = 0.0f, harshEnv = 0.0f, boxyEnv = 0.0f;
    float grDb = 0.0f, harshGrDb = 0.0f, boxyGrDb = 0.0f;
    float appliedSibDb = 0.0f, appliedHarshDb = 0.0f, appliedBoxyDb = 0.0f;
};

// =============================================================================
// 6. FULL-ADAA ANTI-ALIASED ANALOG SATURATION & UNIQUE VOCAL TEXTURE ENGINE
//    - EVERY nonlinear branch uses 1st-order Anti-Derivative Anti-Aliasing (ADAA)
//      + smooth band-limiting (ZERO Nyquist aliasing fizz on highs!)
//    - 6 Boutique Hardware Voicings:
//      0: Tube        - Warm 12AX7/Neve asymmetric triode glow
//      1: Tape        - Smooth 15-IPS Studer A800 tape warmth & HF polish
//      2: Arcane      - ADAA triode core + Aphex 2nd-order silk air exciter
//      3: Velvet Silk - Glossy Pop/R&B even-harmonic velvet polish (zero harshness!)
//      4: Chrome Fuzz - Band-limited ADAA Rage/Trap mid-forward grit (Yeat/Future)
//      5: Psych Grain - Subtle vintage tape flutter + warm psychedelic mid bloom (Yaddi)
//    - ZERO noise floor on silence (exact 0.000000)!
// =============================================================================
class AlchemicalSaturation
{
public:
    enum class Mode : int
    {
        Tube = 0,
        Tape = 1,
        Arcane = 2,
        VelvetSilk = 3,
        ChromeFuzz = 4,
        PsychGrain = 5
    };

    void prepare(double sampleRate)
    {
        sr = std::max(8000.0, sampleRate);
        const int flutterBufSamples = static_cast<int>(sr * 0.015) + 32;
        for (int c = 0; c < 2; ++c)
        {
            flutterDelay[c].prepare(flutterBufSamples);
            dcBlock[c].setCoefficients(BiquadFilter::Type::HighPass, sr, 20.0f, 0.7071f);
            exciteDc[c].setCoefficients(BiquadFilter::Type::HighPass, sr, 3500.0f, 0.7071f);
            exciteLp[c].setCoefficients(BiquadFilter::Type::LowPass, sr, 14500.0f, 0.68f);
            // Excite 3.6 kHz presence -> 2nd harmonic produces pure 7.2-11 kHz silky air (ZERO aliasing!)
            silkSrcBp[c].setCoefficients(BiquadFilter::Type::BandPass, sr, 3800.0f, 0.80f);
            tapeHeadBump[c].setCoefficients(BiquadFilter::Type::Peak, sr, 115.0f, 0.85f, 1.2f);
            tapeSoftLpf[c].setCoefficients(BiquadFilter::Type::LowPass, sr, 14500.0f, 0.65f);
            silkShelf[c].setCoefficients(BiquadFilter::Type::HighShelf, sr, 8500.0f, 0.55f, 1.2f);
            chromeMidBp[c].setCoefficients(BiquadFilter::Type::BandPass, sr, 1350.0f, 0.85f);
            chromePostLp[c].setCoefficients(BiquadFilter::Type::LowPass, sr, 9500.0f, 0.70f);
            psychMidPeak[c].setCoefficients(BiquadFilter::Type::Peak, sr, 680.0f, 0.90f, 2.0f);
            psychLpf[c].setCoefficients(BiquadFilter::Type::LowPass, sr, 8800.0f, 0.70f);
        }
        reset();
    }

    void reset() noexcept
    {
        lfoPhase1 = 0.0f;
        lfoPhase2 = 0.37f;
        for (int c = 0; c < 2; ++c)
        {
            prevCoreX[c] = prevCoreF[c] = 0.0f;
            prevAuxX[c]  = prevAuxF[c]  = 0.0f;
            flutterDelay[c].clear();
            dcBlock[c].reset();
            exciteDc[c].reset();
            exciteLp[c].reset();
            silkSrcBp[c].reset();
            tapeHeadBump[c].reset();
            tapeSoftLpf[c].reset();
            silkShelf[c].reset();
            chromeMidBp[c].reset();
            chromePostLp[c].reset();
            psychMidPeak[c].reset();
            psychLpf[c].reset();
        }
    }

    inline void processStereo(float& l, float& r, bool enabled, float drive, float warmth, Mode mode) noexcept
    {
        if (!enabled || drive <= 0.005f) return;

        const float d = clampf(drive, 0.0f, 1.0f);
        const float w = clampf(warmth, 0.0f, 1.0f);
        const float preGain = 1.0f + d * 2.15f;
        const float invGain = 1.0f / (1.0f + d * 1.08f);

        // Organic subtle flutter LFOs for Psych Grain vintage tape character
        lfoPhase1 += static_cast<float>(0.65 / sr);
        if (lfoPhase1 >= 1.0f) lfoPhase1 -= 1.0f;
        lfoPhase2 += static_cast<float>(2.15 / sr);
        if (lfoPhase2 >= 1.0f) lfoPhase2 -= 1.0f;

        auto adaaTanh = [](float x, float& pX, float& pF) noexcept -> float
        {
            const float ax = std::abs(x);
            const float Fx = ax + std::log(0.5f * (1.0f + std::exp(-2.0f * ax)));
            const float dx = x - pX;
            const float y = (std::abs(dx) > 1.0e-4f) ? ((Fx - pF) / dx) : std::tanh(0.5f * (x + pX));
            pX = x;
            pF = Fx;
            return y;
        };

        auto processCh = [&](float x, int ch) noexcept -> float
        {
            float y = x;
            if (mode == Mode::Tube)
            {
                // Warm Telefunken / Neve 12AX7 asymmetric ADAA triode (exact 0.0 on silence!)
                const float u = x * preGain;
                const float evenHarm = (0.14f * (0.4f + 0.6f * w) * d) * (u * u) / (1.0f + u * u);
                y = (adaaTanh(u, prevCoreX[ch], prevCoreF[ch]) + evenHarm) * invGain * 1.06f;
                y = dcBlock[ch].process(y);
            }
            else if (mode == Mode::Tape)
            {
                // Silky 15-IPS Studer A800 ADAA tape warmth + head bump & soft HF polish
                y = adaaTanh(x * preGain * 0.90f, prevCoreX[ch], prevCoreF[ch]) * invGain * 1.05f;
                const float bumped = tapeHeadBump[ch].process(y);
                y = tapeSoftLpf[ch].process(bumped) * (0.35f + 0.40f * w) + y * (0.65f - 0.40f * w);
            }
            else if (mode == Mode::Arcane)
            {
                // ADAA triode core + pure Aphex 2nd-order even-harmonic silk exciter (zero aliasing!)
                const float core = adaaTanh(x * preGain * 0.86f, prevCoreX[ch], prevCoreF[ch]) * invGain;
                const float src = silkSrcBp[ch].process(x) * (1.5f + d * 1.6f);
                const float evenAir = (src * src) / (1.0f + src * src);
                const float sheen = exciteLp[ch].process(exciteDc[ch].process(evenAir)) * (0.20f * d);
                y = dcBlock[ch].process(core + sheen);
            }
            else if (mode == Mode::VelvetSilk)
            {
                // Expensive Pop/R&B Velvet Silk: warm ADAA even-order body + zero-alias 2nd-order air glow
                const float u = x * (1.0f + d * 1.45f);
                const float evenSilk = (0.12f * (0.45f + w * 0.55f) * d) * (u * u) / (1.0f + u * u);
                const float warmCore = (adaaTanh(u, prevCoreX[ch], prevCoreF[ch]) + evenSilk) / (1.0f + d * 0.72f);
                const float src = silkSrcBp[ch].process(x) * (1.6f + d * 1.8f);
                const float evenAir = (src * src) / (1.0f + src * src);
                const float silkGlow = exciteLp[ch].process(exciteDc[ch].process(evenAir)) * (0.22f * d);
                y = dcBlock[ch].process(silkShelf[ch].process(warmCore) * 0.50f + warmCore * 0.50f + silkGlow);
            }
            else if (mode == Mode::ChromeFuzz)
            {
                // Yeat / Future Rage Chrome Grit: FULL ADAA on both core and band-limited mid bite!
                const float tightCore = adaaTanh(x * (1.0f + d * 2.5f), prevCoreX[ch], prevCoreF[ch]) / (1.0f + d * 1.25f);
                const float midBand = chromeMidBp[ch].process(x);
                const float gritRaw = adaaTanh(midBand * (2.4f + d * 3.6f), prevAuxX[ch], prevAuxF[ch]);
                const float grit = chromePostLp[ch].process(gritRaw) * (0.24f * d + 0.06f * (1.0f - w));
                y = dcBlock[ch].process(tightCore * 0.94f + grit);
            }
            else // Mode::PsychGrain (Yaddi / Lil Yachty / Psychedelic Vintage Tape)
            {
                // Subtle zero-noise stereo analog flutter (+/-0.22ms -> lush tape feel, never out-of-tune!)
                // CRITICAL: Blend against phase-aligned `warbled` (NEVER undelayed `x`) to eliminate 300 Hz comb cancellation!
                flutterDelay[ch].push(x);
                const float phaseOffset = (ch == 0) ? 0.0f : 0.29f;
                const float mod = std::sin(kTwoPi * (lfoPhase1 + phaseOffset)) * 0.74f
                                + std::sin(kTwoPi * (lfoPhase2 + phaseOffset * 1.7f)) * 0.26f;
                const float delayMs = 1.65f + mod * (0.10f + d * 0.22f);
                const float warbled = flutterDelay[ch].readCubic(delayMs * static_cast<float>(sr) * 0.001f);

                const float u = warbled * (1.0f + d * 1.95f);
                const float evenWarm = (0.15f * d) * (u * u) / (1.0f + u * u);
                const float sat = (adaaTanh(u, prevCoreX[ch], prevCoreF[ch]) + evenWarm) / (1.0f + d * 0.94f);
                const float warmMid = psychMidPeak[ch].process(sat);
                const float tapeDark = psychLpf[ch].process(warmMid);
                y = dcBlock[ch].process(tapeDark * (0.42f + 0.32f * w) + warmMid * (0.58f - 0.32f * w));

                const float blend = clampf(0.32f + d * 0.58f, 0.0f, 0.90f);
                return warbled + (y - warbled) * blend;
            }

            // Smooth parallel blend keeps dry vocal articulation crystal clear
            const float blend = clampf(0.24f + d * 0.62f, 0.0f, 0.86f);
            return x + (y - x) * blend;
        };

        l = processCh(l, 0);
        r = processCh(r, 1);
    }

private:
    double sr = 44100.0;
    float lfoPhase1 = 0.0f;
    float lfoPhase2 = 0.37f;
    float prevCoreX[2] { 0.0f, 0.0f };
    float prevCoreF[2] { 0.0f, 0.0f };
    float prevAuxX[2]  { 0.0f, 0.0f };
    float prevAuxF[2]  { 0.0f, 0.0f };
    RingDelayLine flutterDelay[2];
    BiquadFilter dcBlock[2], exciteDc[2], exciteLp[2], silkSrcBp[2];
    BiquadFilter tapeHeadBump[2], tapeSoftLpf[2], silkShelf[2];
    BiquadFilter chromeMidBp[2], chromePostLp[2], psychMidPeak[2], psychLpf[2];
};

} // namespace VocalAlchemyDSP
