#pragma once

#include <cmath>
#include <cstdint>
#include <algorithm>
#include <array>
#include <vector>

namespace VocalAlchemyDSP
{
constexpr float kPi    = 3.14159265358979323846f;
constexpr float kTwoPi = 6.28318530717958647692f;

inline float flushDenormal(float x) noexcept
{
    return (std::abs(x) < 1.0e-20f) ? 0.0f : x;
}

inline float clampf(float x, float lo, float hi) noexcept
{
    return std::max(lo, std::min(hi, x));
}

inline float dbToGain(float db) noexcept
{
    return std::pow(10.0f, db * 0.05f);
}

inline float gainToDb(float g) noexcept
{
    return 20.0f * std::log10(std::max(g, 1.0e-6f));
}

inline float fastTanh(float x) noexcept
{
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

// =============================================================================
// Musical Key & Scale Math (for Astral Auto-Tune, Harmony & Key Detect)
// =============================================================================
enum class ScaleType : int
{
    Minor = 0,
    Major,
    Dorian,
    Phrygian,
    Chromatic
};

inline float freqToMidi(float hz) noexcept
{
    if (hz <= 10.0f) return 0.0f;
    return 69.0f + 12.0f * std::log2(hz / 440.0f);
}

inline float midiToFreq(float midi) noexcept
{
    return 440.0f * std::pow(2.0f, (midi - 69.0f) / 12.0f);
}

inline bool isNoteInScale(int pitchClass, int keyRoot, ScaleType scale) noexcept
{
    static constexpr std::array<std::array<bool, 12>, 5> kScaleMasks {{
        // Natural Minor: 0, 2, 3, 5, 7, 8, 10
        { true, false, true, true, false, true, false, true, true, false, true, false },
        // Major: 0, 2, 4, 5, 7, 9, 11
        { true, false, true, false, true, true, false, true, false, true, false, true },
        // Dorian: 0, 2, 3, 5, 7, 9, 10
        { true, false, true, true, false, true, false, true, false, true, true, false },
        // Phrygian: 0, 1, 3, 5, 7, 8, 10
        { true, true, false, true, false, true, false, true, true, false, true, false },
        // Chromatic: all 12
        { true, true, true, true, true, true, true, true, true, true, true, true }
    }};
    const int rel = ((pitchClass - keyRoot) % 12 + 12) % 12;
    const int sIdx = std::clamp(static_cast<int>(scale), 0, 4);
    return kScaleMasks[static_cast<size_t>(sIdx)][static_cast<size_t>(rel)];
}

inline float quantizeMidiToScale(float midiNote, int keyRoot, ScaleType scale) noexcept
{
    const int base = static_cast<int>(std::round(midiNote));
    float bestNote = static_cast<float>(base);
    float bestDist = 100.0f;

    for (int offset = -2; offset <= 2; ++offset)
    {
        const int candidate = base + offset;
        if (isNoteInScale(candidate, keyRoot, scale))
        {
            const float d = std::abs(static_cast<float>(candidate) - midiNote);
            if (d < bestDist)
            {
                bestDist = d;
                bestNote = static_cast<float>(candidate);
            }
        }
    }
    return bestNote;
}

// =============================================================================
// One-Pole Parameter Smoother (click-free realtime control)
// =============================================================================
class OnePoleSmoother
{
public:
    void prepare(double sampleRate, float timeMs = 15.0f, float initialValue = 0.0f) noexcept
    {
        sr = std::max(8000.0, sampleRate);
        setTimeMs(timeMs);
        current = target = initialValue;
    }

    void setTimeMs(float timeMs) noexcept
    {
        const double tau = std::max(0.0005, static_cast<double>(timeMs) * 0.001);
        coeff = static_cast<float>(1.0 - std::exp(-1.0 / (tau * sr)));
    }

    void setTarget(float t) noexcept { target = t; }
    void snap(float v) noexcept { current = target = v; }

    inline float next() noexcept
    {
        current += (target - current) * coeff;
        return current;
    }

    inline float get() const noexcept { return current; }

private:
    double sr = 44100.0;
    float coeff = 0.01f;
    float current = 0.0f;
    float target = 0.0f;
};

// =============================================================================
// Precision RBJ Biquad Filter (DF-II Transposed + Magnitude Response Query)
// =============================================================================
class BiquadFilter
{
public:
    enum class Type { HighPass, LowPass, BandPass, Peak, LowShelf, HighShelf };

    void reset() noexcept
    {
        z1 = z2 = 0.0f;
    }

    void setCoefficients(Type type, double sampleRate, float freqHz, float q, float gainDb = 0.0f) noexcept
    {
        const double sr = std::max(8000.0, sampleRate);
        const double f  = std::clamp(static_cast<double>(freqHz), 15.0, sr * 0.46);
        const double Q  = std::max(0.15, static_cast<double>(q));
        const double w0 = 2.0 * 3.14159265358979323846 * f / sr;
        const double cs = std::cos(w0);
        const double sn = std::sin(w0);
        const double alpha = sn / (2.0 * Q);
        const double A = std::pow(10.0, static_cast<double>(gainDb) / 40.0);

        double tb0 = 1.0, tb1 = 0.0, tb2 = 0.0;
        double ta0 = 1.0, ta1 = 0.0, ta2 = 0.0;

        switch (type)
        {
            case Type::HighPass:
                tb0 =  (1.0 + cs) * 0.5;
                tb1 = -(1.0 + cs);
                tb2 =  (1.0 + cs) * 0.5;
                ta0 =  1.0 + alpha;
                ta1 = -2.0 * cs;
                ta2 =  1.0 - alpha;
                break;

            case Type::LowPass:
                tb0 = (1.0 - cs) * 0.5;
                tb1 =  1.0 - cs;
                tb2 = (1.0 - cs) * 0.5;
                ta0 =  1.0 + alpha;
                ta1 = -2.0 * cs;
                ta2 =  1.0 - alpha;
                break;

            case Type::BandPass:
                tb0 =  alpha;
                tb1 =  0.0;
                tb2 = -alpha;
                ta0 =  1.0 + alpha;
                ta1 = -2.0 * cs;
                ta2 =  1.0 - alpha;
                break;

            case Type::Peak:
                tb0 = 1.0 + alpha * A;
                tb1 = -2.0 * cs;
                tb2 = 1.0 - alpha * A;
                ta0 = 1.0 + alpha / A;
                ta1 = -2.0 * cs;
                ta2 = 1.0 - alpha / A;
                break;

            case Type::LowShelf:
            {
                const double sqA = std::sqrt(A);
                const double twoSqAAlpha = 2.0 * sqA * alpha;
                tb0 = A * ((A + 1.0) - (A - 1.0) * cs + twoSqAAlpha);
                tb1 = 2.0 * A * ((A - 1.0) - (A + 1.0) * cs);
                tb2 = A * ((A + 1.0) - (A - 1.0) * cs - twoSqAAlpha);
                ta0 = (A + 1.0) + (A - 1.0) * cs + twoSqAAlpha;
                ta1 = -2.0 * ((A - 1.0) + (A + 1.0) * cs);
                ta2 = (A + 1.0) + (A - 1.0) * cs - twoSqAAlpha;
                break;
            }

            case Type::HighShelf:
            {
                const double sqA = std::sqrt(A);
                const double twoSqAAlpha = 2.0 * sqA * alpha;
                tb0 = A * ((A + 1.0) + (A - 1.0) * cs + twoSqAAlpha);
                tb1 = -2.0 * A * ((A - 1.0) + (A + 1.0) * cs);
                tb2 = A * ((A + 1.0) + (A - 1.0) * cs - twoSqAAlpha);
                ta0 = (A + 1.0) - (A - 1.0) * cs + twoSqAAlpha;
                ta1 = 2.0 * ((A - 1.0) - (A + 1.0) * cs);
                ta2 = (A + 1.0) - (A - 1.0) * cs - twoSqAAlpha;
                break;
            }
        }

        const double invA0 = 1.0 / ta0;
        b0 = static_cast<float>(tb0 * invA0);
        b1 = static_cast<float>(tb1 * invA0);
        b2 = static_cast<float>(tb2 * invA0);
        a1 = static_cast<float>(ta1 * invA0);
        a2 = static_cast<float>(ta2 * invA0);
    }

    inline float process(float x) noexcept
    {
        const float y = b0 * x + z1;
        z1 = flushDenormal(b1 * x - a1 * y + z2);
        z2 = flushDenormal(b2 * x - a2 * y);
        return y;
    }

    // Exact magnitude response in dB at any frequency for live EQ curve rendering
    float getMagnitudeDb(double sampleRate, float freqHz) const noexcept
    {
        const double w = 2.0 * 3.14159265358979323846 * static_cast<double>(freqHz) / std::max(8000.0, sampleRate);
        const double cw1 = std::cos(w);
        const double sw1 = std::sin(w);
        const double cw2 = std::cos(2.0 * w);
        const double sw2 = std::sin(2.0 * w);

        const double numRe = b0 + b1 * cw1 + b2 * cw2;
        const double numIm = -(b1 * sw1 + b2 * sw2);
        const double denRe = 1.0 + a1 * cw1 + a2 * cw2;
        const double denIm = -(a1 * sw1 + a2 * sw2);

        const double mag2 = (numRe * numRe + numIm * numIm) / std::max(1.0e-12, denRe * denRe + denIm * denIm);
        return static_cast<float>(10.0 * std::log10(std::max(1.0e-12, mag2)));
    }

private:
    float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f;
    float a1 = 0.0f, a2 = 0.0f;
    float z1 = 0.0f, z2 = 0.0f;
};

// =============================================================================
// Cubic Hermite Interpolated Fractional Delay Line (power-of-two ring buffer)
// =============================================================================
class RingDelayLine
{
public:
    void prepare(int maxSamples)
    {
        int size = 64;
        while (size < maxSamples + 16)
            size <<= 1;
        buffer.assign(static_cast<size_t>(size), 0.0f);
        mask = size - 1;
        writePos = 0;
    }

    void clear() noexcept
    {
        std::fill(buffer.begin(), buffer.end(), 0.0f);
        writePos = 0;
    }

    inline void push(float x) noexcept
    {
        buffer[static_cast<size_t>(writePos)] = x;
        writePos = (writePos + 1) & mask;
    }

    inline float readLinear(float delaySamples) const noexcept
    {
        const float d = clampf(delaySamples, 1.0f, static_cast<float>(mask - 4));
        const int idx = static_cast<int>(d);
        const float frac = d - static_cast<float>(idx);
        const int p0 = (writePos - 1 - idx) & mask;
        const int p1 = (p0 - 1) & mask;
        return buffer[static_cast<size_t>(p0)] + frac * (buffer[static_cast<size_t>(p1)] - buffer[static_cast<size_t>(p0)]);
    }

    inline float readCubic(float delaySamples) const noexcept
    {
        const float d = clampf(delaySamples, 2.0f, static_cast<float>(mask - 4));
        const int idx = static_cast<int>(d);
        const float t = d - static_cast<float>(idx);

        const int p0 = (writePos - 1 - idx) & mask;
        const float ym1 = buffer[static_cast<size_t>((p0 + 1) & mask)];
        const float y0  = buffer[static_cast<size_t>(p0)];
        const float y1  = buffer[static_cast<size_t>((p0 - 1) & mask)];
        const float y2  = buffer[static_cast<size_t>((p0 - 2) & mask)];

        const float c0 = y0;
        const float c1 = 0.5f * (y1 - ym1);
        const float c2 = ym1 - 2.5f * y0 + 2.0f * y1 - 0.5f * y2;
        const float c3 = 0.5f * (y2 - ym1) + 1.5f * (y0 - y1);
        return ((c3 * t + c2) * t + c1) * t + c0;
    }

private:
    std::vector<float> buffer;
    int mask = 63;
    int writePos = 0;
};

// =============================================================================
// Dual-Tap Crossfaded Granular Pitch Shifter (smooth, click-free, low-latency)
// Used by Auto-Tune, Doubler, Harmony, and Shimmer Reverb!
// =============================================================================
class DualTapPitchShifter
{
public:
    void prepare(double sampleRate, float windowMs = 26.0f)
    {
        sr = std::max(8000.0, sampleRate);
        winSamples = clampf(static_cast<float>(sr * windowMs * 0.001), 256.0f, 4096.0f);
        delay.prepare(static_cast<int>(winSamples * 2.5f) + 64);
        phase = 0.0f;
    }

    void reset() noexcept
    {
        delay.clear();
        phase = 0.0f;
    }

    inline float process(float x, float ratio) noexcept
    {
        delay.push(x);

        const float r = clampf(ratio, 0.5f, 2.0f);
        // Phase advances proportionally to (1 - ratio) / windowSize
        const float rate = (1.0f - r) / winSamples;
        phase += rate;
        if (phase >= 1.0f) phase -= 1.0f;
        if (phase < 0.0f)  phase += 1.0f;

        float phase2 = phase + 0.5f;
        if (phase2 >= 1.0f) phase2 -= 1.0f;

        // Raised-cosine (Hann) crossfade weights sum to 1.0 -> constant power & zero clicks
        const float w1 = 0.5f * (1.0f - std::cos(kTwoPi * phase));
        const float w2 = 0.5f * (1.0f - std::cos(kTwoPi * phase2));

        const float d1 = 4.0f + phase  * winSamples;
        const float d2 = 4.0f + phase2 * winSamples;

        return delay.readCubic(d1) * w1 + delay.readCubic(d2) * w2;
    }

private:
    double sr = 44100.0;
    float winSamples = 1150.0f;
    float phase = 0.0f;
    RingDelayLine delay;
};

} // namespace VocalAlchemyDSP
