#pragma once

#include "VocalDSPCommon.h"

namespace VocalAlchemyDSP
{

// =============================================================================
// 7. STUDIO VOCAL DOUBLER & ASTRAL HARMONY ENGINE
//    - Dedicated DOUBLE engine: dual independent micro-pitched + asymmetric
//      delayed L/R voices with quadrature organic LFO drift (mono-safe!)
//    - Dedicated HARMONY engine: sub-octave (-12st), celestial shimmer (+12st),
//      or musical fifth (+7st) / octave stack!
// =============================================================================
class VocalDoublerHarmony
{
public:
    enum class HarmonyMode : int
    {
        SubOctave = 0,   // -12 semitones (thick dark chest octave)
        HighOctave = 1,  // +12 semitones (angelic/celestial pop layer)
        Fifth = 2,       // +7 semitones (epic anthem fifth)
        OctaveStack = 3  // Both -12 and +12 blended!
    };

    void prepare(double sampleRate)
    {
        sr = std::max(8000.0, sampleRate);
        dblPitchL.prepare(sr, 28.0f);
        dblPitchR.prepare(sr, 31.0f);
        dblDelayL.prepare(static_cast<int>(sr * 0.08) + 32);
        dblDelayR.prepare(static_cast<int>(sr * 0.08) + 32);

        harmLow.prepare(sr, 36.0f);
        harmHigh.prepare(sr, 28.0f);
        harmHpL.setCoefficients(BiquadFilter::Type::HighPass, sr, 180.0f, 0.7071f);
        harmHpR.setCoefficients(BiquadFilter::Type::HighPass, sr, 180.0f, 0.7071f);
        harmToneL.setCoefficients(BiquadFilter::Type::LowPass, sr, 5800.0f, 0.70f);
        harmToneR.setCoefficients(BiquadFilter::Type::LowPass, sr, 5800.0f, 0.70f);
        dblHpL.setCoefficients(BiquadFilter::Type::HighPass, sr, 180.0f, 0.7071f);
        dblHpR.setCoefficients(BiquadFilter::Type::HighPass, sr, 180.0f, 0.7071f);
        dblLpL.setCoefficients(BiquadFilter::Type::LowPass, sr, 9500.0f, 0.70f);
        dblLpR.setCoefficients(BiquadFilter::Type::LowPass, sr, 9500.0f, 0.70f);
        reset();
    }

    void reset() noexcept
    {
        dblPitchL.reset();
        dblPitchR.reset();
        dblDelayL.clear();
        dblDelayR.clear();
        harmLow.reset();
        harmHigh.reset();
        harmHpL.reset();
        harmHpR.reset();
        harmToneL.reset();
        harmToneR.reset();
        dblHpL.reset();
        dblHpR.reset();
        dblLpL.reset();
        dblLpR.reset();
        lfoPhaseL = 0.0f;
        lfoPhaseR = 1.5707963f; // 90 deg quadrature offset
    }

    inline void processStereo(float& l, float& r,
                              bool doublerEnabled, float dblMix, float dblDetune, float dblWidth,
                              bool harmonyEnabled, float harmMix, HarmonyMode harmMode) noexcept
    {
        const float dryL = l;
        const float dryR = r;
        const float mono = 0.5f * (l + r);

        float addL = 0.0f;
        float addR = 0.0f;

        // 1. STUDIO VOCAL DOUBLER (MicroShift / ADT style wide lush L/R double with zero warble!)
        if (doublerEnabled && dblMix > 0.005f)
        {
            const float incL = kTwoPi * 0.38f / static_cast<float>(sr);
            const float incR = kTwoPi * 0.53f / static_cast<float>(sr);
            lfoPhaseL += incL; if (lfoPhaseL >= kTwoPi) lfoPhaseL -= kTwoPi;
            lfoPhaseR += incR; if (lfoPhaseR >= kTwoPi) lfoPhaseR -= kTwoPi;

            const float modL = std::sin(lfoPhaseL);
            const float modR = std::sin(lfoPhaseR);

            // Musical studio MicroShift detune +/- 4 to +/- 13 cents (thick, never out of tune!)
            const float cents = 4.0f + clampf(dblDetune, 0.0f, 1.0f) * 9.0f;
            const float ratioL = std::pow(2.0f, ( cents + modL * 1.4f) / 1200.0f);
            const float ratioR = std::pow(2.0f, (-cents + modR * 1.4f) / 1200.0f);

            const float pL = dblPitchL.process(mono, ratioL);
            const float pR = dblPitchR.process(mono, ratioR);

            dblDelayL.push(dblLpL.process(dblHpL.process(pL)));
            dblDelayR.push(dblLpR.process(dblHpR.process(pR)));

            // Asymmetric Haas micro-delays (11ms L / 19ms R) + subtle organic drift
            const float spread = 0.5f + clampf(dblWidth, 0.0f, 1.0f) * 0.85f;
            const float dSamplesL = static_cast<float>(sr * (0.0110 + 0.0010 * modL) * spread);
            const float dSamplesR = static_cast<float>(sr * (0.0190 + 0.0012 * modR) * spread);

            const float voiceL = dblDelayL.readCubic(dSamplesL);
            const float voiceR = dblDelayR.readCubic(dSamplesR);

            const float w = clampf(dblWidth, 0.0f, 1.0f);
            const float outL = voiceL * (0.5f + 0.5f * w) + voiceR * (0.5f - 0.5f * w);
            const float outR = voiceR * (0.5f + 0.5f * w) + voiceL * (0.5f - 0.5f * w);

            const float m = clampf(dblMix, 0.0f, 1.0f);
            const float dryScale = 1.0f - std::max(0.0f, m - 0.68f) * 0.55f;
            l = dryL * dryScale + outL * (m * 0.64f);
            r = dryR * dryScale + outR * (m * 0.64f);
        }

        // 2. ASTRAL HARMONY / OCTAVE ENGINE (cleanly tucked behind lead with 180Hz-5.8kHz window)
        if (harmonyEnabled && harmMix > 0.005f)
        {
            float hL = 0.0f;
            float hR = 0.0f;

            switch (harmMode)
            {
                case HarmonyMode::SubOctave:
                {
                    const float sub = harmLow.process(mono, 0.5f);
                    hL = sub;
                    hR = sub;
                    break;
                }
                case HarmonyMode::HighOctave:
                {
                    const float hi = harmHigh.process(mono, 2.0f);
                    hL = hi;
                    hR = hi;
                    break;
                }
                case HarmonyMode::Fifth:
                {
                    const float fifth = harmHigh.process(mono, 1.498307f); // 2^(7/12)
                    hL = fifth * 0.92f;
                    hR = fifth * 1.08f;
                    break;
                }
                case HarmonyMode::OctaveStack:
                {
                    const float sub = harmLow.process(mono, 0.5f);
                    const float hi  = harmHigh.process(mono, 2.0f);
                    hL = sub * 0.65f + hi * 0.45f;
                    hR = sub * 0.55f + hi * 0.55f;
                    break;
                }
            }

            addL = harmToneL.process(harmHpL.process(hL)) * clampf(harmMix, 0.0f, 1.0f) * 0.68f;
            addR = harmToneR.process(harmHpR.process(hR)) * clampf(harmMix, 0.0f, 1.0f) * 0.68f;
            l += addL;
            r += addR;
        }
    }

private:
    double sr = 44100.0;
    DualTapPitchShifter dblPitchL, dblPitchR;
    RingDelayLine dblDelayL, dblDelayR;
    DualTapPitchShifter harmLow, harmHigh;
    BiquadFilter harmHpL, harmHpR, harmToneL, harmToneR;
    BiquadFilter dblHpL, dblHpR, dblLpL, dblLpR;
    float lfoPhaseL = 0.0f, lfoPhaseR = 1.5707963f;
};

// =============================================================================
// 8. UNIQUE AD-LIB SCULPTOR & AUTHENTIC ROLAND DIMENSION-D STEREO CHORUS
//    - Telephone / Radio / Megaphone morphable bandpass + vintage grit
//    - Astral Auto-Pan Orbit (hypnotic L-R spatial movement for ad-libs!)
//    - Authentic Roland Dimension-D 4-Voice Stereo Micro-Chorus (0.35-1.20 ms
//      depth @ 0.25-0.60 Hz + 180Hz-8.5kHz wet polish -> glossy 3D width with
//      ZERO seasick pitch wobble!)
// =============================================================================
class AdlibSculptorAndChorus
{
public:
    void prepare(double sampleRate)
    {
        sr = std::max(8000.0, sampleRate);
        for (int i = 0; i < 4; ++i)
            chorusDelay[i].prepare(static_cast<int>(sr * 0.04) + 32);
        for (int c = 0; c < 2; ++c)
        {
            chorusHp[c].setCoefficients(BiquadFilter::Type::HighPass, sr, 180.0f, 0.7071f);
            chorusLp[c].setCoefficients(BiquadFilter::Type::LowPass, sr, 8500.0f, 0.70f);
        }
        reset();
        updateFilter(0.0f);
    }

    void reset() noexcept
    {
        for (int c = 0; c < 2; ++c)
        {
            radioHp[c].reset();
            radioLp[c].reset();
            radioPeak[c].reset();
            chorusHp[c].reset();
            chorusLp[c].reset();
        }
        for (int i = 0; i < 4; ++i)
            chorusDelay[i].clear();
        panPhase = 0.0f;
        chorusPhase = 0.0f;
    }

    // radioAmount: 0..1 (clean -> telephone/megaphone bandpass + grit)
    // autoPanDepth: 0..1, autoPanHz: 0.15..6.0 Hz
    // chorusMix: 0..1, chorusDepth: 0..1
    inline void processStereo(float& l, float& r,
                              bool adlibFxEnabled, float radioAmount, float autoPanDepth, float autoPanHz,
                              bool chorusEnabled, float chorusMix, float chorusDepth) noexcept
    {
        // A. AD-LIB RADIO / TELEPHONE FILTER + AUTO-PAN ORBIT
        if (adlibFxEnabled)
        {
            if (radioAmount > 0.005f)
            {
                updateFilter(radioAmount);
                const float fL = radioPeak[0].process(radioLp[0].process(radioHp[0].process(l)));
                const float fR = radioPeak[1].process(radioLp[1].process(radioHp[1].process(r)));

                // Subtle megaphone overdrive as radioAmount increases
                const float grit = 1.0f + radioAmount * 2.6f;
                const float shapedL = fastTanh(fL * grit) / (1.0f + radioAmount * 0.7f);
                const float shapedR = fastTanh(fR * grit) / (1.0f + radioAmount * 0.7f);

                const float blend = clampf(radioAmount, 0.0f, 1.0f);
                l = l + (shapedL - l) * blend;
                r = r + (shapedR - r) * blend;
            }

            if (autoPanDepth > 0.005f)
            {
                panPhase += kTwoPi * clampf(autoPanHz, 0.1f, 8.0f) / static_cast<float>(sr);
                if (panPhase >= kTwoPi) panPhase -= kTwoPi;
                const float pan = std::sin(panPhase) * clampf(autoPanDepth, 0.0f, 1.0f); // -1..+1
                // Constant-power pan law
                const float angle = (pan * 0.5f + 0.5f) * (kPi * 0.5f);
                const float gL = std::cos(angle) * 1.4142135f;
                const float gR = std::sin(angle) * 1.4142135f;
                l *= gL;
                r *= gR;
            }
        }

        // B. AUTHENTIC ROLAND DIMENSION-D 4-VOICE STEREO CHORUS (zero pitch wobble!)
        if (chorusEnabled && chorusMix > 0.005f)
        {
            // True Dimension-D slow rate (0.25 - 0.60 Hz) & micro-depth (0.35 - 1.20 ms -> <= 6 cents!)
            const float rateHz = 0.25f + clampf(chorusDepth, 0.0f, 1.0f) * 0.35f;
            chorusPhase += kTwoPi * rateHz / static_cast<float>(sr);
            if (chorusPhase >= kTwoPi) chorusPhase -= kTwoPi;

            static constexpr float baseMs[4] = { 5.4f, 8.7f, 11.9f, 15.3f };
            static constexpr float phOff[4]  = { 0.0f, 1.5708f, 3.1416f, 4.7124f };
            const float depthMs = 0.35f + clampf(chorusDepth, 0.0f, 1.0f) * 0.85f;

            float wetL = 0.0f;
            float wetR = 0.0f;
            for (int v = 0; v < 4; ++v)
            {
                const float inSample = (v % 2 == 0) ? l : r;
                chorusDelay[v].push(inSample);
                const float mod = std::sin(chorusPhase + phOff[v]);
                const float dSamp = static_cast<float>(sr * (baseMs[v] + mod * depthMs) * 0.001);
                const float tap = chorusDelay[v].readCubic(dSamp);
                // Cross-coupled stereo spread with opposite phase pairs for wide Dimension-D bloom
                if (v == 0)      wetL += tap * 0.55f;
                else if (v == 1) wetR += tap * 0.55f;
                else if (v == 2) wetL -= tap * 0.45f;
                else             wetR -= tap * 0.45f;
            }

            wetL = chorusLp[0].process(chorusHp[0].process(wetL));
            wetR = chorusLp[1].process(chorusHp[1].process(wetR));

            const float m = clampf(chorusMix, 0.0f, 1.0f) * 0.55f;
            l = l * (1.0f - m * 0.20f) + wetL * m;
            r = r * (1.0f - m * 0.20f) + wetR * m;
        }
    }

private:
    void updateFilter(float radioAmount) noexcept
    {
        if (std::abs(radioAmount - lastRadio) > 0.015f)
        {
            lastRadio = radioAmount;
            const float hpFreq = 120.0f + radioAmount * 460.0f;   // up to 580 Hz
            const float lpFreq = 12000.0f - radioAmount * 9100.0f; // down to 2900 Hz
            for (int c = 0; c < 2; ++c)
            {
                radioHp[c].setCoefficients(BiquadFilter::Type::HighPass, sr, hpFreq, 0.9f);
                radioLp[c].setCoefficients(BiquadFilter::Type::LowPass, sr, lpFreq, 0.9f);
                radioPeak[c].setCoefficients(BiquadFilter::Type::Peak, sr, 1450.0f, 1.8f, radioAmount * 5.5f);
            }
        }
    }

    double sr = 44100.0;
    BiquadFilter radioHp[2], radioLp[2], radioPeak[2];
    BiquadFilter chorusHp[2], chorusLp[2];
    RingDelayLine chorusDelay[4];
    float lastRadio = -1.0f;
    float panPhase = 0.0f;
    float chorusPhase = 0.0f;
};

} // namespace VocalAlchemyDSP
