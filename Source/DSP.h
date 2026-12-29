#pragma once
#include <juce_dsp/juce_dsp.h>

namespace mt
{
enum class Mode { clean, classic, tube };
enum class Detector { automatic, peak, rms };

// TPT state-variable filter: safe to retune while audio is running.
struct Filter
{
    float g = 0, k = 1.41421356f, a1 = 1, s1 = 0, s2 = 0;
    void set (double fs, float hz, float q = 0.70710678f)
    {
        g = (float) std::tan (juce::MathConstants<double>::pi * juce::jmin ((double) hz, fs * 0.45) / fs);
        k = 1.0f / q;
        a1 = 1.0f / (1.0f + g * (g + k));
    }
    void split (float x, float& bp, float& hp)
    {
        hp = (x - (g + k) * s1 - s2) * a1;
        const float v1 = g * hp;  bp = v1 + s1;  s1 = bp + v1;
        const float v2 = g * bp;  const float lp = v2 + s2;  s2 = lp + v2;
    }
    float highpass (float x) { float b, h; split (x, b, h); return h; }
    float bell (float x, float gain) { float b, h; split (x, b, h); return x + (gain - 1.0f) * k * b; }
    void reset() { s1 = s2 = 0; }
};

// Static curve: gain reduction in dB (positive) with quadratic soft knee.
inline float gainReduction (float levelDb, float thresholdDb, float slope, float kneeDb)
{
    const float over = levelDb - thresholdDb;
    if (2.0f * over <= -kneeDb) return 0.0f;
    if (2.0f * over <   kneeDb) return slope * juce::square (over + kneeDb * 0.5f) / (2.0f * kneeDb);
    return slope * over;
}

// Level detector plus attack/release envelope, smoothed in the dB domain.
struct Envelope
{
    float meanSquare = 0, fast = 0, slow = 0;
    void reset() { meanSquare = fast = slow = 0; }

    float level (float x, bool useRms, float rmsCoeff)
    {
        meanSquare = x * x + rmsCoeff * (meanSquare - x * x);
        // x1.414 so that a sine reads the same in peak and RMS modes
        return useRms ? std::sqrt (2.0f * meanSquare) : std::abs (x);
    }

    // programDependent: a second, slower stage holds part of the reduction after long peaks.
    float follow (float target, float att, float rel, float slowAtt, float slowRel, bool programDependent)
    {
        fast = target + (target > fast ? att : rel) * (fast - target);
        if (! programDependent) { slow = 0; return fast; }
        slow = target + (target > slow ? slowAtt : slowRel) * (slow - target);
        return juce::jmax (fast, slow);
    }
};

// Colour stage. Unity small-signal gain in all modes.
inline float colour (float x, Mode mode)
{
    if (mode == Mode::classic)                    // odd harmonics, transformer-like
        return std::tanh (0.6f * x) / 0.6f;
    if (mode == Mode::tube)                       // asymmetric: even + odd harmonics
    {
        constexpr float drive = 0.9f, bias = 0.25f;
        static const float t0 = std::tanh (bias), norm = drive * (1.0f - t0 * t0);
        return (std::tanh (drive * x + bias) - t0) / norm;
    }
    return x;
}

struct Delay
{
    std::vector<float> data; int pos = 0;
    void prepare (int size) { data.assign ((size_t) size + 1, 0.0f); pos = 0; }
    float process (float x, int samples)
    {
        const int n = (int) data.size();
        data[(size_t) pos] = x;
        const float y = data[(size_t) ((pos - samples + n) % n)];
        pos = (pos + 1) % n;
        return y;
    }
};
}
