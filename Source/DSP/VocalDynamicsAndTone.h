#pragma once

#include "VocalDSPCommon.h"

namespace VocalAlchemyDSP
{

// =============================================================================
// 3. SPLIT STUDIO VOCAL EQ (Pro Engineering Architecture)
//    - Stage 3A (Pre-Comp Subtractive): HPF + 340Hz Mud Cut + 520Hz Boxiness Notch
//      so the compressor reacts to the voice, NEVER to low-mid mud!
//    - Stage 3B (Post-Comp Additive): 195Hz Body + 3.6kHz Presence + 11.5kHz
//      Maag-style Silky Air Shelf so bright vocals POP without pumping the comp!
// =============================================================================
class VocalEQStage
{
public:
    void prepare(double sampleRate)
    {
        sr = std::max(8000.0, sampleRate);
        reset();
        update(85.0f, 0.0f, -2.0f, 1.5f, 3.0f);
    }

    void reset() noexcept
    {
        for (int c = 0; c < 2; ++c)
        {
            hp[c].reset();
            mud[c].reset();
            box[c].reset();
            body[c].reset();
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
            const float boxCutDb = (md < 0.0f) ? clampf(md * 0.34f, -2.2f, 0.0f) : 0.0f;
            for (int c = 0; c < 2; ++c)
            {
                hp[c].setCoefficients(BiquadFilter::Type::HighPass, sr, lc, 0.7071f);
                mud[c].setCoefficients(BiquadFilter::Type::Peak, sr, 340.0f, 1.45f, md);
                box[c].setCoefficients(BiquadFilter::Type::Peak, sr, 520.0f, 2.00f, boxCutDb);
                body[c].setCoefficients(BiquadFilter::Type::Peak, sr, 195.0f, 0.85f, bd);
                pres[c].setCoefficients(BiquadFilter::Type::Peak, sr, 3600.0f, 0.80f, pr);
                // Silky broad Maag-style air shelf centered at 11.5 kHz (open, popping, never brittle!)
                air[c].setCoefficients(BiquadFilter::Type::HighShelf, sr, 11500.0f, 0.52f, ar);
            }
        }
    }

    // Run BEFORE Compressor: cleans low rumble, 340 Hz mud, and 520 Hz boxiness
    inline void processSubtractive(float& l, float& r, bool enabled,
                                   float lowCutHz, float bodyDb, float mudCutDb, float presenceDb, float airDb) noexcept
    {
        if (!enabled) return;
        update(lowCutHz, bodyDb, mudCutDb, presenceDb, airDb);

        l = box[0].process(mud[0].process(hp[0].process(l)));
        r = box[1].process(mud[1].process(hp[1].process(r)));
    }

    // Run AFTER Compressor: lifts chest body, 3.6 kHz vocal pop, and 11.5 kHz silky air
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
        return hp[0].getMagnitudeDb(sr, freqHz)
             + mud[0].getMagnitudeDb(sr, freqHz)
             + box[0].getMagnitudeDb(sr, freqHz)
             + body[0].getMagnitudeDb(sr, freqHz)
             + pres[0].getMagnitudeDb(sr, freqHz)
             + air[0].getMagnitudeDb(sr, freqHz);
    }

private:
    double sr = 44100.0;
    BiquadFilter hp[2], mud[2], box[2], body[2], pres[2], air[2];
    float pLowCut = -1.0f, pBody = 99.0f, pMud = 99.0f, pPres = 99.0f, pAir = 99.0f;
};

// =============================================================================
// 4. COMMERCIAL 3-STAGE VOCAL DYNAMICS (1176 FET + LA-2A Opto + Parallel Pop Density)
//    - Stage A (1176 FET): fast 3.5ms attack catches sharp spikes (2-5 dB GR)
//    - Stage B (LA-2A T4B): smooth 12ms dual-release opto levels phrases (2-4 dB GR)
//    - Stage C (Parallel NY Density): subtle 12-22% crushed high-passed copy tucked
//      underneath makes every word POP forward like a commercial hit!
//    - Zero noise-floor pumping: adaptive makeup & parallel bus stay 0.0 on silence!
// =============================================================================
class DualStageVocalComp
{
public:
    void prepare(double sampleRate)
    {
        sr = std::max(8000.0, sampleRate);
        for (int c = 0; c < 2; ++c)
            parHp[c].setCoefficients(BiquadFilter::Type::HighPass, sr, 140.0f, 0.7071f);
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
        for (int c = 0; c < 2; ++c) parHp[c].reset();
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
        const float detector = std::max(std::abs(l), std::abs(r));

        // Stage A: 1176 FET Peak Catcher (3.5ms attack preserves crisp consonant snap!)
        const float fetAtk = static_cast<float>(1.0 - std::exp(-1.0 / (0.0035 * sr)));
        const float fetRel = static_cast<float>(1.0 - std::exp(-1.0 / (std::max(0.038, releaseMs * 0.00055) * sr)));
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

        // Signal-aware adaptive makeup: lifts leveled vocal forward cleanly (0 dB during silence!)
        const float mkCoeff = static_cast<float>(1.0 - std::exp(-1.0 / (0.320 * sr)));
        avgGrDb += (totalGrDb - avgGrDb) * mkCoeff;
        const float adaptiveMakeupDb = clampf(avgGrDb * 0.58f, 0.0f, 5.0f);

        const float stage2Gain = dbToGain(-optoGrDb + adaptiveMakeupDb);
        sL *= stage2Gain;
        sR *= stage2Gain;

        // Stage C: Subtle Parallel "New York" Vocal Density Bus (makes every word POP!)
        // Strictly signal-gated above -48 dB so it adds ZERO room hiss or silence noise!
        const float pL = parHp[0].process(dryL);
        const float pR = parHp[1].process(dryR);
        const float pDet = std::max(std::abs(pL), std::abs(pR));
        const float parAtk = static_cast<float>(1.0 - std::exp(-1.0 / (0.0015 * sr)));
        const float parRel = static_cast<float>(1.0 - std::exp(-1.0 / (0.085 * sr)));
        parEnv += (pDet - parEnv) * (pDet > parEnv ? parAtk : parRel);

        const float parInDb = gainToDb(parEnv);
        float parGrDb = 0.0f;
        if (parInDb > -28.0f)
            parGrDb = clampf((parInDb + 28.0f) * 0.85f, 0.0f, 12.0f);

        // Smooth activity gate ensures parallel bus fades smoothly to 0 on quiet room noise
        const float voiceActivity = clampf((parInDb + 46.0f) / 14.0f, 0.0f, 1.0f);
        const float parGain = dbToGain(-parGrDb + 4.5f) * voiceActivity;
        const float parBlend = amt * 0.16f;

        sL = sL * (1.0f - parBlend * 0.35f) + (pL * parGain) * parBlend;
        sR = sR * (1.0f - parBlend * 0.35f) + (pR * parGain) * parBlend;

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
    BiquadFilter parHp[2];
};

// =============================================================================
// 5. SPLIT-BAND DE-ESSER + SOOTHE2-STYLE DYNAMIC RESONANCE SILK SMOOTHER
//    - Band 1 (4.5-9.5 kHz): Surgical sibilance de-esser (tames 'S'/'T' cleanly)
//    - Band 2 (2.9 kHz): Dynamic harshness smoother (eliminates nasal/piercing bite!)
//    - Band 3 (320 Hz): Dynamic boxiness tamer (keeps low-mids silky & tight!)
//    - Strictly subtractive attenuation -> 0.000000 noise floor on silence!
// =============================================================================
class SplitBandDeEsser
{
public:
    void prepare(double sampleRate)
    {
        sr = std::max(8000.0, sampleRate);
        for (int c = 0; c < 2; ++c)
        {
            harshBand[c].setCoefficients(BiquadFilter::Type::BandPass, sr, 2950.0f, 1.35f);
            boxyBand[c].setCoefficients(BiquadFilter::Type::BandPass, sr, 320.0f, 1.25f);
        }
        reset();
        updateBand(6500.0f);
    }

    void reset() noexcept
    {
        for (int c = 0; c < 2; ++c)
        {
            sibBand[c].reset();
            bodyRef[c].reset();
            harshBand[c].reset();
            boxyBand[c].reset();
        }
        sibEnv = 0.0f;
        bodyEnv = 0.0f;
        harshEnv = 0.0f;
        boxyEnv = 0.0f;
        grDb = 0.0f;
        harshGrDb = 0.0f;
        boxyGrDb = 0.0f;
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

        const float sL = sibBand[0].process(l);
        const float sR = sibBand[1].process(r);
        const float bL = bodyRef[0].process(l);
        const float bR = bodyRef[1].process(r);
        const float hL = harshBand[0].process(l);
        const float hR = harshBand[1].process(r);
        const float mL = boxyBand[0].process(l);
        const float mR = boxyBand[1].process(r);

        const float sibAbs   = std::max(std::abs(sL), std::abs(sR));
        const float bodyAbs  = std::max(std::abs(bL), std::abs(bR));
        const float harshAbs = std::max(std::abs(hL), std::abs(hR));
        const float boxyAbs  = std::max(std::abs(mL), std::abs(mR));

        const float atkFast = static_cast<float>(1.0 - std::exp(-1.0 / (0.0015 * sr)));
        const float relFast = static_cast<float>(1.0 - std::exp(-1.0 / (0.045 * sr)));
        const float atkSilk = static_cast<float>(1.0 - std::exp(-1.0 / (0.006 * sr)));
        const float relSilk = static_cast<float>(1.0 - std::exp(-1.0 / (0.080 * sr)));

        sibEnv   += (sibAbs   - sibEnv)   * (sibAbs   > sibEnv   ? atkFast : relFast);
        bodyEnv  += (bodyAbs  - bodyEnv)  * (bodyAbs  > bodyEnv  ? atkFast : relFast);
        harshEnv += (harshAbs - harshEnv) * (harshAbs > harshEnv ? atkSilk : relSilk);
        boxyEnv  += (boxyAbs  - boxyEnv)  * (boxyAbs  > boxyEnv  ? atkSilk : relSilk);

        const float amt = clampf(amount, 0.0f, 1.0f);

        // 1. Surgical Sibilance De-Esser (4.5 - 9.5 kHz)
        const float sibRatio = sibEnv / (bodyEnv + 0.004f);
        const float sibThresh = 0.44f - amt * 0.28f;
        float attenDb = 0.0f;
        if (sibRatio > sibThresh && sibEnv > 0.003f)
        {
            const float excess = (sibRatio - sibThresh) * (2.4f + amt * 4.5f);
            attenDb = clampf(excess * 3.2f, 0.0f, 11.5f * amt);
        }
        grDb = grDb * 0.90f + attenDb * 0.10f;
        const float sibCut = 1.0f - dbToGain(-grDb);

        // 2. Soothe-Style Dynamic Harshness Smoother (2.95 kHz piercing resonance tamer)
        const float harshRatio = harshEnv / (bodyEnv + 0.005f);
        float hAtten = 0.0f;
        if (harshRatio > 0.56f && harshEnv > 0.004f)
            hAtten = clampf((harshRatio - 0.56f) * 4.5f * amt, 0.0f, 3.6f * amt);
        harshGrDb = harshGrDb * 0.92f + hAtten * 0.08f;
        const float harshCut = 1.0f - dbToGain(-harshGrDb);

        // 3. Dynamic Boxiness Stabilizer (320 Hz proximity mud tamer)
        const float boxyRatio = boxyEnv / (bodyEnv + 0.005f);
        float bAtten = 0.0f;
        if (boxyRatio > 0.62f && boxyEnv > 0.005f)
            bAtten = clampf((boxyRatio - 0.62f) * 3.6f * amt, 0.0f, 2.4f * amt);
        boxyGrDb = boxyGrDb * 0.92f + bAtten * 0.08f;
        const float boxyCut = 1.0f - dbToGain(-boxyGrDb);

        l -= (sL * sibCut + hL * harshCut + mL * boxyCut);
        r -= (sR * sibCut + hR * harshCut + mR * boxyCut);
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
    BiquadFilter sibBand[2], bodyRef[2], harshBand[2], boxyBand[2];
    float lastFreq = -1.0f;
    float sibEnv = 0.0f, bodyEnv = 0.0f, harshEnv = 0.0f, boxyEnv = 0.0f;
    float grDb = 0.0f, harshGrDb = 0.0f, boxyGrDb = 0.0f;
};

// =============================================================================
// 6. ANTI-DERIVATIVE ANTI-ALIASED (ADAA) SATURATION & UNIQUE VOCAL TEXTURE ENGINE
//    - 6 Boutique Voicings:
//      0: Tube        - Warm 12AX7 asymmetric triode glow
//      1: Tape        - Smooth 15-IPS Studer tape warmth & HF polish
//      2: Arcane      - Asymmetric harmonic richness + crisp 7.5 kHz air sheen
//      3: Velvet Silk - Psychoacoustic even-harmonic upper-mid/air velvet sheen
//      4: Chrome Fuzz - Band-limited mid-forward rage/trap chrome grit (Yeat/Future)
//      5: Psych Grain - Analog tape micro-flutter + warm psychedelic mid bloom (Yaddi)
//    - ZERO zero-stuffing mirror noise! ZERO noise floor on silence!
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
            airExciteBp[c].setCoefficients(BiquadFilter::Type::BandPass, sr, 7500.0f, 0.75f);
            tapeHeadBump[c].setCoefficients(BiquadFilter::Type::Peak, sr, 135.0f, 0.85f, 1.1f);
            tapeSoftLpf[c].setCoefficients(BiquadFilter::Type::LowPass, sr, 15500.0f, 0.65f);
            silkShelf[c].setCoefficients(BiquadFilter::Type::HighShelf, sr, 5200.0f, 0.65f, 2.4f);
            chromeMidBp[c].setCoefficients(BiquadFilter::Type::BandPass, sr, 1450.0f, 0.85f);
            psychMidPeak[c].setCoefficients(BiquadFilter::Type::Peak, sr, 720.0f, 0.90f, 2.2f);
            psychLpf[c].setCoefficients(BiquadFilter::Type::LowPass, sr, 9800.0f, 0.70f);
        }
        reset();
    }

    void reset() noexcept
    {
        lfoPhase1 = 0.0f;
        lfoPhase2 = 0.37f;
        for (int c = 0; c < 2; ++c)
        {
            prevX[c] = 0.0f;
            prevF[c] = 0.0f;
            flutterDelay[c].clear();
            dcBlock[c].reset();
            airExciteBp[c].reset();
            tapeHeadBump[c].reset();
            tapeSoftLpf[c].reset();
            silkShelf[c].reset();
            chromeMidBp[c].reset();
            psychMidPeak[c].reset();
            psychLpf[c].reset();
        }
    }

    inline void processStereo(float& l, float& r, bool enabled, float drive, float warmth, Mode mode) noexcept
    {
        if (!enabled || drive <= 0.005f) return;

        const float d = clampf(drive, 0.0f, 1.0f);
        const float w = clampf(warmth, 0.0f, 1.0f);
        // Musical vocal drive range (1.0x to 3.4x -> rich harmonics, zero harsh fizz!)
        const float preGain = 1.0f + d * 2.35f;
        const float invGain = 1.0f / (1.0f + d * 1.18f);

        // Advance organic dual-rate flutter LFOs for Psych Grain analog warble
        lfoPhase1 += static_cast<float>(0.85 / sr);
        if (lfoPhase1 >= 1.0f) lfoPhase1 -= 1.0f;
        lfoPhase2 += static_cast<float>(2.90 / sr);
        if (lfoPhase2 >= 1.0f) lfoPhase2 -= 1.0f;

        auto adaaTanh = [&](float x, int ch) noexcept -> float
        {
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
                // Warm 12AX7 asymmetric triode with ADAA anti-aliasing (exact 0.0 on silence!)
                const float u = x * preGain;
                const float evenHarm = (0.14f * w * d) * (u * u) / (1.0f + u * u);
                y = (adaaTanh(u, ch) + evenHarm) * invGain * 1.08f;
                y = dcBlock[ch].process(y);
            }
            else if (mode == Mode::Tape)
            {
                // Silky Studer tape hysteresis + subtle low-end warmth & HF polish
                y = adaaTanh(x * preGain * 0.92f, ch) * invGain * 1.05f;
                const float bumped = tapeHeadBump[ch].process(y);
                y = tapeSoftLpf[ch].process(bumped) * (0.30f + 0.45f * w) + y * (0.70f - 0.45f * w);
            }
            else if (mode == Mode::Arcane)
            {
                // Velvet ADAA core + ultra-clean gentle 7.5 kHz presence sheen
                const float core = adaaTanh(x * preGain * 0.88f, ch) * invGain;
                const float airBand = airExciteBp[ch].process(x);
                const float sheen = std::tanh(airBand * (1.4f + d * 1.8f)) * (0.12f * d);
                y = core + sheen;
            }
            else if (mode == Mode::VelvetSilk)
            {
                // Glossy Pop/R&B Velvet Silk: smooth even-order warmth + airy silk harmonic sheen
                const float u = x * (1.0f + d * 1.55f);
                const float evenSilk = (0.11f * (0.4f + w * 0.6f) * d) * (u * u) / (1.0f + u * u);
                const float warmCore = (adaaTanh(u, ch) + evenSilk) / (1.0f + d * 0.80f);
                const float airBand = airExciteBp[ch].process(x);
                const float silkGlow = std::tanh(airBand * (1.8f + d * 2.2f)) * (0.17f * d);
                y = dcBlock[ch].process(silkShelf[ch].process(warmCore) * 0.55f + warmCore * 0.45f + silkGlow);
            }
            else if (mode == Mode::ChromeFuzz)
            {
                // Yeat / Future / Rage Chrome Grit: tight chest core + band-limited transistor bite
                const float tightCore = adaaTanh(x * (1.0f + d * 2.8f), ch) / (1.0f + d * 1.35f);
                const float midBand = chromeMidBp[ch].process(x);
                const float grit = std::tanh(midBand * (2.6f + d * 4.2f)) * (0.28f * d + 0.08f * (1.0f - w));
                y = dcBlock[ch].process(tightCore * 0.92f + grit);
            }
            else // Mode::PsychGrain (Yaddi / Lil Yachty / Psychedelic Analog Tape Texture)
            {
                // Push dry vocal into subtle zero-noise stereo flutter delay (1.6ms +- 0.45ms)
                flutterDelay[ch].push(x);
                const float phaseOffset = (ch == 0) ? 0.0f : 0.27f;
                const float mod = std::sin(kTwoPi * (lfoPhase1 + phaseOffset)) * 0.72f
                                + std::sin(kTwoPi * (lfoPhase2 + phaseOffset * 1.7f)) * 0.28f;
                const float delayMs = 1.65f + mod * (0.18f + d * 0.42f);
                const float warbled = flutterDelay[ch].readCubic(delayMs * static_cast<float>(sr) * 0.001f);

                const float u = warbled * (1.0f + d * 2.1f);
                const float evenWarm = (0.15f * d) * (u * u) / (1.0f + u * u);
                const float sat = (adaaTanh(u, ch) + evenWarm) / (1.0f + d * 1.05f);
                const float warmMid = psychMidPeak[ch].process(sat);
                const float tapeDark = psychLpf[ch].process(warmMid);
                y = dcBlock[ch].process(tapeDark * (0.45f + 0.35f * w) + warmMid * (0.55f - 0.35f * w));
            }

            // Smooth parallel blend keeps dry vocal articulation crystal clear
            const float blend = clampf(0.22f + d * 0.66f, 0.0f, 0.88f);
            return x + (y - x) * blend;
        };

        l = processCh(l, 0);
        r = processCh(r, 1);
    }

private:
    double sr = 44100.0;
    float lfoPhase1 = 0.0f;
    float lfoPhase2 = 0.37f;
    float prevX[2] { 0.0f, 0.0f };
    float prevF[2] { 0.0f, 0.0f };
    RingDelayLine flutterDelay[2];
    BiquadFilter dcBlock[2], airExciteBp[2], tapeHeadBump[2], tapeSoftLpf[2];
    BiquadFilter silkShelf[2], chromeMidBp[2], psychMidPeak[2], psychLpf[2];
};

} // namespace VocalAlchemyDSP
