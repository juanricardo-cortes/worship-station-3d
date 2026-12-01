#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <cmath>
#include <vector>

namespace spacefx
{
//==============================================================================
// The ambient reverb types of the REVERB pedals (Keys, Synth, Orchestra); type 0 = the pack's classic reverb. Three characters:
//   Bloom   - a diffuse hall that builds up after each note, sits back while you play and swells into the gaps
//   Shimmer - a bright hall with an octave-up voice fed back into the tail
//   Cloud   - a huge, dark, slowly moving wash (diffusion inside the tank, deep modulation, long pre-delay)
// Switching type morphs between the characters (no clicks). Type 0 stops feeding the tank and lets the tail ring out
// (trails, like a real pedal), then costs no CPU.
class SpaceReverb
{
public:
    enum Type { off, bloom, shimmer, cloud, numTypes };
    static inline const juce::StringArray typeNames { "Classic", "Bloom", "Shimmer", "Cloud" }; // 0 = the pack's own reverb

    void prepare (double newSr)
    {
        sr = newSr;
        pre.init ((int) (0.12 * sr));
        for (int a = 0; a < numDiff; ++a) diff[a].init ((int) (diffMs[a] * cloudDiffScale * 0.001 * sr) + 8);
        for (int a = 0; a < numBloom; ++a) bloomAp[a].init ((int) (bloomMs[a] * 0.001 * sr) + 4);
        for (int k = 0; k < N; ++k)
        {
            lines[k].init ((int) (baseMs[k] * maxSize * 0.001 * sr + maxModMs * 0.001 * sr) + 8);
            loopAp[k].init ((int) (loopApMs[k] * 0.001 * sr) + 4);
            auto rate = modHz[k] * juce::MathConstants<double>::twoPi / sr;
            rotC[k] = (float) std::cos (rate);
            rotS[k] = (float) std::sin (rate);
        }
        shifter.prepare (sr);
        hpCoef = onePole (120.0);
        wetHpCoef = onePole (150.0);
        shHpCoef = onePole (400.0);
        shLpCoef = onePole (7000.0);
        envAtt = 1.0f - std::exp (-1.0f / (0.015f * (float) sr));
        rampCoef = 1.0f - std::exp (-1.0f / (0.04f * (float) sr));
        envRel = 1.0f - std::exp (-1.0f / (0.5f * (float) sr));
        reset();
    }

    void reset()
    {
        pre.clear();
        for (auto& d : diff) d.clear();
        for (auto& d : bloomAp) d.clear();
        for (auto& d : lines) d.clear();
        for (auto& d : loopAp) d.clear();
        shifter.d.clear();
        for (int k = 0; k < N; ++k) { damp[k] = 0; modX[k] = std::cos ((float) k); modY[k] = std::sin ((float) k); }
        hpZ = shimmerFb = bloomFb = env = shHpZ = shLpZ = 0;
        wetHpZ[0] = wetHpZ[1] = 0;
        cur = voiceFor (bloom);
        snapLengths = true;
        mixCur = inCur = 0;
    }

    // type: Type, mix 0..1, decay in seconds. Adds the reverb to L / R in place, or, given wetL / wetR, adds just the
    // wet signal there and leaves L / R alone (SpaceSwitcher runs two tanks side by side that way).
    void process (float* L, float* R, int n, int type, float mix, float decaySeconds, float* wetL = nullptr, float* wetR = nullptr)
    {
        // Off: the input fades out and the tail rings on at the last mix until it has died away.
        if (type != off) heldMix = juce::jlimit (0.0f, 1.0f, mix);
        auto mixTarget = heldMix;
        auto inTarget = type == off || heldMix <= 0.0f ? 0.0f : 1.0f;
        if (idle)
        {
            if (inTarget <= 0.0f) return;
            reset(); // coming back from Off: start from a clean tank
            idle = false;
        }
        else if (inTarget <= 0.0f && inCur < 1.0e-4f && tailPeak < 1.0e-5f)
        {
            idle = true;
            mixCur = inCur = 0;
            return;
        }
        if (type != off) target = voiceFor (type);
        if (snapLengths) cur = target;

        // Per-block smoothing of the character (~60 ms), per-sample smoothing of the delay lengths.
        auto k = 1.0f - std::exp (-(float) n / (0.06f * (float) sr));
        cur.morphTowards (target, k);

        auto fs = (float) sr;
        auto decay = juce::jlimit (0.5f, 30.0f, decaySeconds) * cur.decayMul;
        float lenTarget[N], apL[N], fb[N];
        for (int i = 0; i < N; ++i)
        {
            lenTarget[i] = baseMs[i] * cur.size * 0.001f * fs;
            apL[i] = loopApMs[i] * 0.001f * fs;
            fb[i] = std::pow (10.0f, -3.0f * (lenTarget[i] + apL[i]) / (decay * fs));
        }
        float diffTarget[numDiff];
        for (int a = 0; a < numDiff; ++a)
            diffTarget[a] = diffMs[a] * (1.0f + (cloudDiffScale - 1.0f) * cur.cloudness) * 0.001f * fs;
        if (snapLengths)
        {
            std::copy (lenTarget, lenTarget + N, len);
            std::copy (diffTarget, diffTarget + numDiff, diffLen);
            snapLengths = false;
        }

        auto preSamples = juce::jmax (1.0f, cur.preMs * 0.001f * fs);
        auto dampCoef = onePole (cur.dampHz);
        auto modDepth = cur.modMs * 0.001f * fs;
        float peak = 0;
        for (int j = 0; j < N; ++j) // keep the rotating LFOs at unit length
        {
            auto r = 1.0f / std::sqrt (modX[j] * modX[j] + modY[j] * modY[j] + 1.0e-12f);
            modX[j] *= r;
            modY[j] *= r;
        }
        constexpr float bloomAmt = 0.62f; // build-up loop feedback

        for (int i = 0; i < n; ++i)
        {
            for (int j = 0; j < N; ++j) len[j] += (lenTarget[j] - len[j]) * 0.0004f;
            for (int a = 0; a < numDiff; ++a) diffLen[a] += (diffTarget[a] - diffLen[a]) * 0.0004f;
            mixCur += rampCoef * (mixTarget - mixCur);
            inCur += rampCoef * (inTarget - inCur);

            auto dry = 0.5f * (L[i] + R[i]);
            auto mag = std::abs (dry);
            env += (mag > env ? envAtt : envRel) * (mag - env);

            hpZ += hpCoef * (dry - hpZ);
            pre.push ((dry - hpZ) * inCur);
            auto x = pre.read (preSamples);

            // Bloom: a ring of long allpasses ahead of the tank, so the reverb keeps getting denser and
            // louder for the first second instead of hitting at once.
            if (cur.bloom > 0.001f)
            {
                auto y = x + bloomAmt * bloomFb;
                for (int a = 0; a < numBloom; ++a) y = bloomAp[a].allpass (y, bloomMs[a] * 0.001f * fs, 0.5f);
                bloomFb = y;
                x += cur.bloom * (0.55f * y - x);
            }
            else
                bloomFb = 0;

            x += shimmerFb;
            for (int a = 0; a < numDiff; ++a)
                x = diff[a].allpass (x, diffLen[a], cur.diffG);

            float d[N], sum = 0;
            for (int j = 0; j < N; ++j)
            {
                auto mx = modX[j] * rotC[j] - modY[j] * rotS[j]; // slow quadrature LFO per line
                modY[j] = modX[j] * rotS[j] + modY[j] * rotC[j];
                modX[j] = mx;
                auto v = lines[j].read (len[j] + modDepth * (1.0f + mx));
                damp[j] += dampCoef * (v - damp[j]);
                // In-loop diffusion: a pure delay at g = 0 (Bloom / Shimmer), a smearing allpass for Cloud.
                d[j] = loopAp[j].allpass (damp[j], apL[j], cur.loopG);
                sum += d[j];
            }
            sum *= 2.0f / (float) N; // Householder reflection
            for (int j = 0; j < N; ++j)
                lines[j].push ((d[j] - sum) * fb[j] + ((j & 1) ? -x : x) * 0.5f);

            auto wl = (d[0] - d[2] + d[4] - d[6]) * 0.5f;
            auto wr = (d[1] - d[3] + d[5] - d[7]) * 0.5f;

            if (cur.shimmer > 0.001f)
            {
                auto sh = shifter.process (0.5f * (wl + wr));
                shHpZ += shHpCoef * (sh - shHpZ);
                sh -= shHpZ;
                shLpZ += shLpCoef * (sh - shLpZ);
                sh = shLpZ;
                shimmerFb = std::tanh (sh * cur.shimmer * 1.1f) * 0.75f;
                wl += sh * cur.shimmer * 0.5f;
                wr += sh * cur.shimmer * 0.5f;
            }
            else
                shimmerFb = 0;

            wetHpZ[0] += wetHpCoef * (wl - wetHpZ[0]);
            wetHpZ[1] += wetHpCoef * (wr - wetHpZ[1]);
            wl -= wetHpZ[0];
            wr -= wetHpZ[1];

            // Bloom ducks itself under what you play and swells back up when you lift off.
            auto duck = 1.0f - cur.duck * juce::jmin (1.0f, env * 5.0f);
            auto g = mixCur * cur.wet * duck * 3.0f; // the tank's taps sit ~10 dB under the input
            if (wetL != nullptr)
            {
                wetL[i] += wl * g;
                wetR[i] += wr * g;
            }
            else
            {
                auto dryG = 1.0f - 0.15f * mixCur * inCur; // the dry dip follows the input, so a switch never steps the level
                L[i] = L[i] * dryG + wl * g;
                R[i] = R[i] * dryG + wr * g;
            }
            peak = juce::jmax (peak, std::abs (wl * g), std::abs (wr * g));
        }
        tailPeak = peak;
    }

private:
    struct Line
    {
        std::vector<float> buf;
        int w = 0;

        void init (int size) { buf.assign ((size_t) juce::jmax (4, size), 0.0f); w = 0; }
        void clear() { std::fill (buf.begin(), buf.end(), 0.0f); }
        void push (float x) { buf[(size_t) w] = x; if (++w >= (int) buf.size()) w = 0; }

        float read (float delay) const // delay = 1 is the newest sample
        {
            auto size = (int) buf.size();
            auto rp = (float) w - juce::jlimit (1.0f, (float) (size - 2), delay);
            if (rp < 0.0f) rp += (float) size;
            auto i0 = (int) rp;
            if (i0 >= size) { i0 -= size; rp -= (float) size; }
            auto f = rp - (float) i0;
            auto i1 = i0 + 1 >= size ? 0 : i0 + 1;
            return buf[(size_t) i0] + f * (buf[(size_t) i1] - buf[(size_t) i0]);
        }

        float allpass (float x, float delay, float g)
        {
            auto delayed = read (delay);
            auto v = x - g * delayed;
            push (v);
            return delayed + g * v;
        }
    };

    struct OctaveUp // two-head granular pitch shifter, +12 semitones
    {
        Line d;
        float window = 2000, phase = 0;

        void prepare (double s) { window = (float) (0.07 * s); d.init ((int) window + 16); phase = 0; }

        float process (float x)
        {
            d.push (x);
            float out = 0;
            for (auto offset : { 0.0f, 0.5f })
            {
                auto p = phase + offset;
                if (p >= 1.0f) p -= 1.0f;
                auto w = std::sin (juce::MathConstants<float>::pi * p);
                out += w * w * d.read (2.0f + (1.0f - p) * window);
            }
            phase += 1.0f / window;
            if (phase >= 1.0f) phase -= 1.0f;
            return out;
        }
    };

    struct Voice
    {
        float size, decayMul, dampHz, modMs, diffG, loopG, preMs, shimmer, bloom, duck, wet, cloudness;

        void morphTowards (const Voice& t, float k)
        {
            for (auto [a, b] : { std::pair<float*, float> { &size, t.size }, { &decayMul, t.decayMul }, { &dampHz, t.dampHz },
                                 { &modMs, t.modMs }, { &diffG, t.diffG }, { &loopG, t.loopG }, { &preMs, t.preMs },
                                 { &shimmer, t.shimmer }, { &bloom, t.bloom }, { &duck, t.duck }, { &wet, t.wet },
                                 { &cloudness, t.cloudness } })
                *a += k * (b - *a);
        }
    };

    static Voice voiceFor (int type)
    {
        //                 size  decay damp   mod  diffG loopG pre  shim  bloom duck  wet   cloud
        switch (type)
        {
            case shimmer: return { 1.15f, 1.0f, 9000, 0.6f, 0.60f, 0.0f, 20, 0.5f, 0.0f, 0.0f, 0.60f, 0.0f };
            case cloud:   return { 1.85f, 1.5f, 3600, 2.6f, 0.72f, 0.5f, 45, 0.0f, 0.0f, 0.0f, 1.10f, 1.0f };
            default:      return { 1.35f, 1.0f, 5500, 0.9f, 0.62f, 0.0f, 12, 0.0f, 1.0f, 0.5f, 1.00f, 0.0f };
        }
    }

    float onePole (double hz) const { return 1.0f - (float) std::exp (-juce::MathConstants<double>::twoPi * hz / sr); }

    static constexpr int N = 8, numDiff = 4, numBloom = 3;
    static constexpr float maxSize = 1.9f, maxModMs = 6.0f, cloudDiffScale = 2.6f;
    static constexpr float baseMs[N] = { 29.7f, 37.1f, 41.1f, 43.7f, 53.1f, 59.9f, 67.7f, 73.3f };
    static constexpr float loopApMs[N] = { 7.1f, 9.3f, 11.7f, 13.9f, 5.3f, 8.9f, 10.3f, 12.1f };
    static constexpr float diffMs[numDiff] = { 4.77f, 3.59f, 12.73f, 9.31f };
    static constexpr float bloomMs[numBloom] = { 71.0f, 97.0f, 131.0f };
    static constexpr float modHz[N] = { 0.11f, 0.23f, 0.17f, 0.31f, 0.13f, 0.27f, 0.19f, 0.37f };

    double sr = 44100;
    Line pre, diff[numDiff], bloomAp[numBloom], lines[N], loopAp[N];
    OctaveUp shifter;
    Voice cur = voiceFor (bloom), target = voiceFor (bloom);
    float len[N] {}, diffLen[numDiff] {}, damp[N] {}, modX[N] {}, modY[N] {}, rotC[N] {}, rotS[N] {};
    float hpCoef = 0, wetHpCoef = 0, shHpCoef = 0, shLpCoef = 0, envAtt = 0, envRel = 0;
    float hpZ = 0, shimmerFb = 0, bloomFb = 0, env = 0, shHpZ = 0, shLpZ = 0, wetHpZ[2] {}, mixCur = 0, inCur = 0, heldMix = 0, rampCoef = 0.001f, tailPeak = 0;
    bool snapLengths = true, idle = true;
};
//==============================================================================
// What the REVERB pedals actually run: two tanks. Switching type never re-tunes a ringing tank (gliding its delay
// lengths to a new size bends the pitch of the tail, which is audible as a warble): the old tank keeps its character,
// stops taking input and rings out, while the other one starts clean with the new type and fades in. Classic (off)
// lets the active tank ring out the same way.
class SpaceSwitcher
{
public:
    void prepare (double sr, int maxBlock = 4096)
    {
        for (auto& t : tank) t.prepare (sr);
        wl.assign ((size_t) juce::jmax (maxBlock, 64), 0.0f);
        wr.assign (wl.size(), 0.0f);
        dipCoef = 1.0f - std::exp (-1.0f / (0.04f * (float) sr));
        dip = 0;
        active = 0;
        activeType = SpaceReverb::off;
    }

    void process (float* L, float* R, int n, int type, float mix, float decaySeconds)
    {
        if (type != activeType)
        {
            if (activeType != SpaceReverb::off) active ^= 1; // the ringing tank keeps its type; the other one takes over
            activeType = type;
        }
        if ((size_t) n > wl.size()) { wl.resize ((size_t) n); wr.resize ((size_t) n); }
        std::fill (wl.begin(), wl.begin() + n, 0.0f);
        std::fill (wr.begin(), wr.begin() + n, 0.0f);
        for (int k = 0; k < 2; ++k)
        {
            auto t = k == active ? type : (int) SpaceReverb::off;
            tank[k].process (L, R, n, t, k == active ? mix : lastMix[k], decaySeconds, wl.data(), wr.data());
            if (k == active && type != SpaceReverb::off) lastMix[k] = mix;
        }
        auto dipTarget = type != SpaceReverb::off ? 0.15f * juce::jlimit (0.0f, 1.0f, mix) : 0.0f;
        for (int i = 0; i < n; ++i)
        {
            dip += dipCoef * (dipTarget - dip);
            L[i] = L[i] * (1.0f - dip) + wl[(size_t) i];
            R[i] = R[i] * (1.0f - dip) + wr[(size_t) i];
        }
    }

private:
    SpaceReverb tank[2];
    std::vector<float> wl, wr;
    float lastMix[2] {}, dip = 0, dipCoef = 0.001f;
    int active = 0, activeType = SpaceReverb::off;
};

//==============================================================================
// Last thing on the station output: does nothing below -1 dBFS, holds peaks there (instant attack, 120 ms release),
// with a soft clip behind it for anything faster. Keeps a long Shimmer at full mix out of the red on a live rig.
class SafetyLimiter
{
public:
    void prepare (double sr) { release = 1.0f - std::exp (-1.0f / (0.12f * (float) sr)); gain = 1.0f; }

    void process (float* L, float* R, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            auto peak = juce::jmax (std::abs (L[i]), std::abs (R[i]));
            auto target = peak > threshold ? threshold / peak : 1.0f;
            gain = target < gain ? target : gain + release * (target - gain);
            L[i] = clip (L[i] * gain);
            R[i] = clip (R[i] * gain);
        }
    }

private:
    static float clip (float x) { return std::abs (x) < 0.95f ? x : std::copysign (0.95f + 0.05f * std::tanh ((std::abs (x) - 0.95f) * 20.0f), x); }

    static constexpr float threshold = 0.891f; // -1 dBFS
    float gain = 1.0f, release = 0.001f;
};
} // namespace spacefx
