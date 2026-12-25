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
        harmToneL.setCoefficients(BiquadFilter::Type::LowPass, sr, 6200.0f, 0.7f);
        harmToneR.setCoefficients(BiquadFilter::Type::LowPass, sr, 6200.0f, 0.7f);
        dblHpL.setCoefficients(BiquadFilter::Type::HighPass, sr, 165.0f, 0.7071f);
        dblHpR.setCoefficients(BiquadFilter::Type::HighPass, sr, 165.0f, 0.7071f);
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
        harmToneL.reset();
        harmToneR.reset();
        dblHpL.reset();
        dblHpR.reset();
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

        // 1. STUDIO VOCAL DOUBLER (wide lush L/R vocal double with organic drift)
        if (doublerEnabled && dblMix > 0.005f)
        {
            const float incL = kTwoPi * 0.55f / static_cast<float>(sr);
            const float incR = kTwoPi * 0.77f / static_cast<float>(sr);
            lfoPhaseL += incL; if (lfoPhaseL >= kTwoPi) lfoPhaseL -= kTwoPi;
            lfoPhaseR += incR; if (lfoPhaseR >= kTwoPi) lfoPhaseR -= kTwoPi;

            const float modL = std::sin(lfoPhaseL);
            const float modR = std::sin(lfoPhaseR);

            // Subtle natural detune +/- 5 to +/- 18 cents (musical, never warbly!)
            const float cents = 5.0f + clampf(dblDetune, 0.0f, 1.0f) * 13.0f;
            const float ratioL = std::pow(2.0f, ( cents + modL * 2.2f) / 1200.0f);
            const float ratioR = std::pow(2.0f, (-cents + modR * 2.2f) / 1200.0f);

            const float pL = dblPitchL.process(mono, ratioL);
            const float pR = dblPitchR.process(mono, ratioR);

            dblDelayL.push(dblHpL.process(pL));
            dblDelayR.push(dblHpR.process(pR));

            // Asymmetric Haas micro-delays (10ms L / 18ms R) + gentle drift
            const float spread = 0.5f + clampf(dblWidth, 0.0f, 1.0f) * 0.85f;
            const float dSamplesL = static_cast<float>(sr * (0.0100 + 0.0016 * modL) * spread);
            const float dSamplesR = static_cast<float>(sr * (0.0185 + 0.0020 * modR) * spread);

            const float voiceL = dblDelayL.readCubic(dSamplesL);
            const float voiceR = dblDelayR.readCubic(dSamplesR);

            const float w = clampf(dblWidth, 0.0f, 1.0f);
            const float outL = voiceL * (0.5f + 0.5f * w) + voiceR * (0.5f - 0.5f * w);
            const float outR = voiceR * (0.5f + 0.5f * w) + voiceL * (0.5f - 0.5f * w);

            const float m = clampf(dblMix, 0.0f, 1.0f);
            const float dryScale = 1.0f - std::max(0.0f, m - 0.65f) * 0.65f;
            l = dryL * dryScale + outL * (m * 0.68f);
            r = dryR * dryScale + outR * (m * 0.68f);
        }

        // 2. ASTRAL HARMONY / OCTAVE ENGINE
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

            addL = harmToneL.process(hL) * clampf(harmMix, 0.0f, 1.0f) * 0.72f;
            addR = harmToneR.process(hR) * clampf(harmMix, 0.0f, 1.0f) * 0.72f;
            l += addL;
            r += addR;
        }
    }

private:
    double sr = 44100.0;
    DualTapPitchShifter dblPitchL, dblPitchR;
    RingDelayLine dblDelayL, dblDelayR;
    DualTapPitchShifter harmLow, harmHigh;
    BiquadFilter harmToneL, harmToneR;
    BiquadFilter dblHpL, dblHpR;
    float lfoPhaseL = 0.0f, lfoPhaseR = 1.5707963f;
};

// =============================================================================
// 8. UNIQUE AD-LIB SCULPTOR & DIMENSION CHORUS
//    - Telephone / Radio / Megaphone morphable bandpass + vintage grit
//    - Astral Auto-Pan Orbit (hypnotic L-R spatial movement for ad-libs!)
//    - 4-Voice Roland Dimension-D style Stereo Micro-Chorus
// =============================================================================
class AdlibSculptorAndChorus
{
public:
    void prepare(double sampleRate)
    {
        sr = std::max(8000.0, sampleRate);
        for (int i = 0; i < 4; ++i)
            chorusDelay[i].prepare(static_cast<int>(sr * 0.04) + 32);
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
                const float grit = 1.0f + radioAmount * 2.8f;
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

        // B. 4-VOICE DIMENSION CHORUS (silky stereo vocal width)
        if (chorusEnabled && chorusMix > 0.005f)
        {
            const float rateHz = 0.45f + clampf(chorusDepth, 0.0f, 1.0f) * 1.35f;
            chorusPhase += kTwoPi * rateHz / static_cast<float>(sr);
            if (chorusPhase >= kTwoPi) chorusPhase -= kTwoPi;

            static constexpr float baseMs[4] = { 6.2f, 9.4f, 12.8f, 16.5f };
            static constexpr float phOff[4]  = { 0.0f, 1.5708f, 3.1416f, 4.7124f };
            const float depthMs = 1.4f + clampf(chorusDepth, 0.0f, 1.0f) * 4.2f;

            float wetL = 0.0f;
            float wetR = 0.0f;
            for (int v = 0; v < 4; ++v)
            {
                const float inSample = (v % 2 == 0) ? l : r;
                chorusDelay[v].push(inSample);
                const float mod = std::sin(chorusPhase + phOff[v]);
                const float dSamp = static_cast<float>(sr * (baseMs[v] + mod * depthMs) * 0.001);
                const float tap = chorusDelay[v].readCubic(dSamp);
                if (v == 0 || v == 2) wetL += tap * 0.5f;
                else                  wetR += tap * 0.5f;
            }

            const float m = clampf(chorusMix, 0.0f, 1.0f) * 0.65f;
            l = l * (1.0f - m * 0.35f) + wetL * m;
            r = r * (1.0f - m * 0.35f) + wetR * m;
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
    RingDelayLine chorusDelay[4];
    float lastRadio = -1.0f;
    float panPhase = 0.0f;
    float chorusPhase = 0.0f;
};

} // namespace VocalAlchemyDSP
