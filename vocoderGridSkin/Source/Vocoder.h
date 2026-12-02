#pragma once
// Classic channel vocoder: modulator (voice) -> bandpass bank -> envelope followers
// control a matching bandpass bank applied to the carrier (sidechain input and/or
// built-in synth + noise). A high-passed "unvoiced" noise path keeps consonants clear.
// Pure C++ (no JUCE) so it can be tested standalone.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace voc
{
constexpr float kPi = 3.14159265358979f;

// Two cascaded TPT state-variable bandpass stages, normalised to unity peak gain.
struct Svf2
{
    float a1 = 0, a2 = 0, a3 = 0, k = 1;
    float ic1[2] { 0, 0 }, ic2[2] { 0, 0 };
    bool primed = false;

    void set (float freq, float q, float sr)
    {
        freq = std::min (std::max (freq, 20.0f), 0.45f * sr);
        const float g = std::tan (kPi * freq / sr);
        const float newK = 1.0f / q;
        if (primed && newK > k)
        {
            // Q dropped: the stored state is sized for the old, higher Q and the output scale (k)
            // is about to rise, which would give a loud burst. Shrink the state to match.
            // (When Q rises the output just dips briefly and rings up, so nothing to do.)
            const float r = k / newK;
            for (int s = 0; s < 2; ++s) { ic1[s] *= r; ic2[s] *= r; }
        }
        k = newK;
        primed = true;
        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }
    inline float process (float x)
    {
        for (int s = 0; s < 2; ++s)
        {
            const float v3 = x - ic2[s];
            const float v1 = a1 * ic1[s] + a2 * v3;
            const float v2 = ic2[s] + a2 * ic1[s] + a3 * v3;
            ic1[s] = 2.0f * v1 - ic1[s];
            ic2[s] = 2.0f * v2 - ic2[s];
            x = k * v1;
        }
        return x;
    }
    void reset() { ic1[0] = ic1[1] = ic2[0] = ic2[1] = 0.0f; }
};

inline float polyBlep (float t, float dt)
{
    if (t < dt)       { t /= dt;           return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt){ t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}

struct Rng
{
    uint32_t s = 0x12345678u;
    inline float next() // -1..1
    {
        s ^= s << 13; s ^= s >> 17; s ^= s << 5;
        return (float) (int32_t) s * (1.0f / 2147483648.0f);
    }
};

// Detuned two-oscillator PolyBLEP saw; 8 MIDI voices + one optional "drone" voice.
class Synth
{
public:
    void prepare (float sampleRate) { sr = sampleRate; ampCoef = 1.0f - std::exp (-1.0f / (0.004f * sr)); reset(); }
    void reset() { for (auto& v : voices) v = Voice(); drone = Voice(); }
    void setDetune (float cents) { detune = cents; }
    void setDrone (bool on, float note)
    {
        droneOn = on;
        drone.note = (int) std::lround (note);
        drone.f = noteToHz (note);
        drone.target = on ? 1.0f : 0.0f;
    }
    void noteOn (int note)
    {
        Voice* v = nullptr;
        for (auto& x : voices) if (!x.gate && x.amp < 0.001f) { v = &x; break; }
        if (!v) { v = &voices[0]; for (auto& x : voices) if (x.age > v->age) v = &x; } // steal oldest
        for (auto& x : voices) x.age++;
        v->note = note; v->f = noteToHz ((float) note); v->gate = true; v->target = 1.0f; v->age = 0;
    }
    void noteOff (int note) { for (auto& x : voices) if (x.gate && x.note == note) { x.gate = false; x.target = 0.0f; } }
    void allNotesOff() { for (auto& x : voices) { x.gate = false; x.target = 0.0f; } }

    inline float next()
    {
        float out = render (drone);
        for (auto& v : voices) out += render (v);
        return out * 0.3f;
    }

private:
    struct Voice { float f = 0, p1 = 0, p2 = 0, amp = 0, target = 0; int note = -1, age = 0; bool gate = false; };

    static float noteToHz (float n) { return 440.0f * std::pow (2.0f, (n - 69.0f) / 12.0f); }

    inline float render (Voice& v)
    {
        v.amp += (v.target - v.amp) * ampCoef;
        if (v.amp < 1e-5f && v.target == 0.0f) return 0.0f;
        const float d = std::pow (2.0f, detune / 2400.0f);
        const float f1 = v.f / d, f2 = v.f * d;
        const float dt1 = f1 / sr, dt2 = f2 / sr;
        v.p1 += dt1; if (v.p1 >= 1.0f) v.p1 -= 1.0f;
        v.p2 += dt2; if (v.p2 >= 1.0f) v.p2 -= 1.0f;
        const float s1 = 2.0f * v.p1 - 1.0f - polyBlep (v.p1, dt1);
        const float s2 = 2.0f * v.p2 - 1.0f - polyBlep (v.p2, dt2);
        return 0.5f * (s1 + s2) * v.amp;
    }

    float sr = 44100.0f, ampCoef = 0.01f, detune = 10.0f;
    bool droneOn = false;
    Voice voices[8], drone;
};

struct Params
{
    int   bands = 16;          // 4..16
    float lowHz = 100.0f;      // 60..400
    float highHz = 8000.0f;    // 3000..12000
    float sharp = 1.0f;        // 0.4..3  (band Q multiplier)
    float attackMs = 3.0f;
    float releaseMs = 60.0f;
    float formant = 1.0f;      // 0.5..2  shifts the carrier bands relative to the voice bands
    float sibilance = 0.5f;    // 0..1    unvoiced noise path
    float scLevel = 1.0f;      // sidechain carrier level
    float synthLevel = 0.7f;   // built-in synth level
    float noiseLevel = 0.0f;   // built-in noise carrier level
    float pitchNote = 48.0f;   // drone pitch (MIDI note)
    float detuneCents = 12.0f;
    float width = 0.7f;        // 0..1
    float dry = 0.0f;          // dry voice level
    float gainDb = 0.0f;
};

class Vocoder
{
public:
    static constexpr int MaxBands = 16;

    void prepare (double sampleRate)
    {
        sr = (float) sampleRate;
        synth.prepare (sr);
        reset();
        dirty = true;
        formantS = p.formant;
        updateCoefs();
        levelS = levelComp;
    }

    void reset()
    {
        for (auto& f : ana) f.reset();
        for (auto& f : syn) f.reset();
        env.fill (0.0f);
        activeBands = 0;
        sibLp1 = sibLp2 = nzLp1 = nzLp2 = sibEnv = 0.0f;
        synth.reset();
    }

    void setParams (const Params& np)
    {
        if (np.bands != p.bands || np.lowHz != p.lowHz || np.highHz != p.highHz || np.sharp != p.sharp
            || np.attackMs != p.attackMs || np.releaseMs != p.releaseMs || np.width != p.width)
            dirty = true;
        p = np;
        synth.setDetune (p.detuneCents);
    }

    void setDrone (bool on) { droneOn = on; }
    void noteOn (int n)  { synth.noteOn (n); }
    void noteOff (int n) { synth.noteOff (n); }
    void allNotesOff()   { synth.allNotesOff(); }

    // mod: voice (mono). sc: sidechain carrier (mono) or nullptr. Writes stereo out.
    void process (const float* mod, const float* sc, float* outL, float* outR, int n)
    {
        // block-rate smoothing of formant (avoids zipper), then refresh filter coefficients
        formantS += (p.formant - formantS) * 0.35f;
        synth.setDrone (droneOn, p.pitchNote);
        updateCoefs();

        const int nb = std::min (std::max (p.bands, 4), MaxBands);
        const float userGain = std::pow (10.0f, p.gainDb / 20.0f);
        const float gain = userGain * kOutScale;   // vocoder bands only; the sibilance path is already unity-scaled

        for (int s = 0; s < n; ++s)
        {
            const float m = mod[s];

            float c = synth.next() * p.synthLevel + rng.next() * 0.5f * p.noiseLevel;
            if (sc) c += sc[s] * p.scLevel;

            float l = 0.0f, r = 0.0f;
            for (int i = 0; i < nb; ++i)
            {
                const float a = std::fabs (ana[i].process (m));
                env[i] += (a > env[i] ? atk : rel) * (a - env[i]);
                const float y = syn[i].process (c) * env[i];
                l += y * panL[i];
                r += y * panR[i];
            }

            // unvoiced / sibilance path: high-passed voice envelope gates high-passed noise
            sibLp1 += sibK * (m - sibLp1);
            const float h1 = m - sibLp1;
            sibLp2 += sibK * (h1 - sibLp2);
            const float h2 = h1 - sibLp2;
            const float ha = std::fabs (h2);
            sibEnv += (ha > sibEnv ? sibAtk : sibRel) * (ha - sibEnv);
            const float nz = rng.next();
            nzLp1 += nzK * (nz - nzLp1);
            const float n1 = nz - nzLp1;
            nzLp2 += nzK * (n1 - nzLp2);
            const float n2 = n1 - nzLp2;
            const float sib = n2 * sibEnv * p.sibilance * 3.0f;

            levelS += (levelComp - levelS) * 0.01f;   // ~2 ms ramp so step changes don't click
            outL[s] = l * gain * levelS + sib * userGain + m * p.dry;
            outR[s] = r * gain * levelS + sib * userGain + m * p.dry;
        }
    }

private:
    static constexpr float kOutScale = 70.0f; // level calibration: voice-like input ~ unity loudness

    void updateCoefs()
    {
        const int nb = std::min (std::max (p.bands, 4), MaxBands);
        for (int i = activeBands; i < nb; ++i)   // bands newly switched on start clean
        {
            ana[i].reset(); syn[i].reset(); env[i] = 0.0f;
        }
        activeBands = nb;

        const float lo = p.lowHz, hi = std::max (p.highHz, lo * 2.0f);
        const float r = std::pow (hi / lo, 1.0f / (float) (nb - 1));
        const float baseQ = 1.0f / (std::sqrt (r) - 1.0f / std::sqrt (r));
        const float q = std::min (std::max (baseQ * p.sharp, 1.0f), 40.0f);
        // Output level falls roughly as Q^-0.8 (fewer/wider bands are louder). Compensate so
        // Bands / Sharpness changes (and steps) don't jump in volume. 3.4 = default Q.
        levelComp = std::pow (q / 3.4f, 0.75f);
        for (int i = 0; i < nb; ++i)
        {
            const float f = lo * std::pow (r, (float) i);
            ana[i].set (f, q, sr);
            syn[i].set (f * formantS, q, sr);
            const float sgn = (i & 1) ? 1.0f : -1.0f;
            const float pos = 0.5f + 0.5f * p.width * sgn * 0.8f;
            panL[i] = std::cos (pos * kPi * 0.5f) * 1.4142f;
            panR[i] = std::sin (pos * kPi * 0.5f) * 1.4142f;
        }
        atk = 1.0f - std::exp (-1.0f / (std::max (p.attackMs, 0.1f) * 0.001f * sr));
        rel = 1.0f - std::exp (-1.0f / (std::max (p.releaseMs, 1.0f) * 0.001f * sr));
        sibAtk = 1.0f - std::exp (-1.0f / (0.001f * sr));
        sibRel = 1.0f - std::exp (-1.0f / (0.015f * sr));
        sibK = 1.0f - std::exp (-kPi * 2.0f * 5000.0f / sr);
        nzK  = 1.0f - std::exp (-kPi * 2.0f * 3500.0f / sr);
        dirty = false;
    }

    float sr = 44100.0f;
    Params p;
    bool dirty = true, droneOn = true;
    int activeBands = 0;
    float formantS = 1.0f;
    float levelComp = 1.0f, levelS = 1.0f;

    std::array<Svf2, MaxBands> ana, syn;
    std::array<float, MaxBands> env {}, panL {}, panR {};
    float atk = 0.01f, rel = 0.001f, sibAtk = 0.01f, sibRel = 0.001f, sibK = 0.5f, nzK = 0.4f;
    float sibLp1 = 0, sibLp2 = 0, nzLp1 = 0, nzLp2 = 0, sibEnv = 0;
    Synth synth;
    Rng rng;
};
} // namespace voc
