#pragma once
// Step data for one knob: up to 16 steps (a 4x4 grid), each either unset (NaN) or holding
// a parameter value. JUCE-free so the logic can be unit tested.
//
// Rules (as specified):
//  - Active steps are the first `count` steps in reading order.
//  - An unset step plays the most recent set step before it (wrapping round the pattern).
//  - If no active step is set, the pattern does nothing and the knob's own value is used.
//  - Step index follows the host playhead in sixteenth notes (see lockedStep()), or, in
//    "free" mode, simply carries on from the last square played (see Follower).
//  - The default step count follows the project's time signature (meterSixteenths()).

#include <atomic>
#include <cmath>
#include <cstdlib>
#include <cstdio>
#include <limits>
#include <string>

namespace steps
{
constexpr int kMaxSteps = 16;

inline float unsetValue() { return std::numeric_limits<float>::quiet_NaN(); }

struct StepSeq
{
    std::atomic<float> v[kMaxSteps];
    std::atomic<int> count { 16 };
    std::atomic<bool> freeRun { false };   // false: locked to the playhead, true: free-run
    std::atomic<bool> gridOn { false };    // false: grid hidden and ignored (the knob plays as normal)

    StepSeq() { for (auto& x : v) x.store (unsetValue()); }

    int getCount() const { const int c = count.load(); return c < 1 ? 1 : (c > kMaxSteps ? kMaxSteps : c); }
    void setCount (int c) { count.store (c < 1 ? 1 : (c > kMaxSteps ? kMaxSteps : c)); }

    bool isSet (int i) const { return !std::isnan (v[i].load()); }
    void set (int i, float value) { v[i].store (value); }
    void clear (int i) { v[i].store (unsetValue()); }
    void clearAll() { for (auto& x : v) x.store (unsetValue()); count.store (16); }

    bool hasAny() const
    {
        const int n = getCount();
        for (int i = 0; i < n; ++i) if (isSet (i)) return true;
        return false;
    }

    // Value that plays at `step`: that step if set, otherwise the nearest set step
    // before it, wrapping. Returns NaN only if nothing is set.
    float resolve (int step) const
    {
        const int n = getCount();
        for (int k = 0; k < n; ++k)
        {
            const int idx = (((step - k) % n) + n) % n;
            const float f = v[idx].load();
            if (!std::isnan (f)) return f;
        }
        return unsetValue();
    }

    // "count;v0,v1,...,v15" with "-" for unset steps.
    std::string serialize() const
    {
        std::string s = std::to_string (getCount()) + ";";
        for (int i = 0; i < kMaxSteps; ++i)
        {
            if (i) s += ",";
            const float f = v[i].load();
            if (std::isnan (f)) s += "-";
            else { char b[32]; std::snprintf (b, sizeof b, "%.7g", (double) f); s += b; }
        }
        return s;
    }

    void deserialize (const std::string& s)
    {
        clearAll();
        const auto semi = s.find (';');
        if (semi == std::string::npos) return;
        setCount (std::atoi (s.substr (0, semi).c_str()));
        size_t pos = semi + 1;
        for (int i = 0; i < kMaxSteps && pos <= s.size(); ++i)
        {
            const auto comma = s.find (',', pos);
            const std::string tok = s.substr (pos, comma == std::string::npos ? std::string::npos : comma - pos);
            if (!tok.empty() && tok != "-") v[i].store ((float) std::atof (tok.c_str()));
            if (comma == std::string::npos) break;
            pos = comma + 1;
        }
    }
};

// Absolute sixteenth-note number for a host position in quarter notes (ppq).
inline long long absSixteenth (double ppq) { return (long long) std::floor (ppq / 0.25); }

// Wrap an absolute sixteenth number to a step in an n-step grid.
inline int wrapStep (long long abs16, int n)
{
    long long m = abs16 % n;
    if (m < 0) m += n;
    return (int) m;
}

// Sixteenth-note step for a host position in quarter notes (ppq), wrapped to n steps.
inline int stepIndex (double ppq, int n) { return wrapStep (absSixteenth (ppq), n); }

// ---- meter ----------------------------------------------------------------------------
// Sixteenth notes in one bar of num/den, capped at the grid size (16).
//   4/4 -> 16, 3/4 -> 12, 6/8 -> 12, 7/8 -> 14, 5/4 -> 16 (20 really, capped), 9/8 -> 16
inline int meterSixteenthsRaw (int num, int den)
{
    if (num < 1 || den < 1) return 16;
    return (int) std::lround (16.0 * (double) num / (double) den);
}
inline int meterSixteenths (int num, int den)
{
    const int r = meterSixteenthsRaw (num, den);
    return r < 1 ? 1 : (r > kMaxSteps ? kMaxSteps : r);
}

// Sixteenth within the current bar (0 = beat 1) for a host position, given the ppq where
// that bar began. A tiny epsilon keeps exact sixteenth boundaries from rounding down.
inline long long sixteenthInBar (double ppq, double barStartPpq)
{
    const double d = (ppq - barStartPpq) / 0.25 + 1e-6;
    const long long f = (long long) std::floor (d);
    return f < 0 ? 0 : f;
}

// Bar start for a position, given the host's most recent bar start (or 0 if unknown) and
// the bar length in quarter notes. Works for positions later in the same block too.
inline double barStartFor (double ppq, double hostBarStart, double barLenQuarters)
{
    if (!(barLenQuarters > 0.0)) return hostBarStart;
    return hostBarStart + std::floor ((ppq - hostBarStart) / barLenQuarters + 1e-9) * barLenQuarters;
}

// Square under the playhead when locked to it.
//  - A grid at least as long as the bar's sixteenths (default: count == meter) re-syncs on
//    beat 1 of every bar. In a 5/4 bar (20 sixteenths) a 16-square grid runs 0..15, then
//    0..3, and starts again at 0 on the next bar.
//  - A shorter grid just keeps cycling against the song (drifting polyrhythm).
inline int lockedStep (long long abs16, long long inBar16, int count, int meterCount)
{
    return count >= meterCount ? wrapStep (inBar16, count) : wrapStep (abs16, count);
}

// Tracks which square is playing for one grid.
//  - locked: the square follows the playhead (lockedStep).
//  - free:   when play is pressed it carries on from the square after the one played last
//            (the first time: square 0), then moves on one square per sixteenth note,
//            wherever the playhead happens to be.
// Switching between the two modes while playing carries on from the current square.
struct Follower
{
    int cur = 0;                 // square playing now / most recently
    bool hasCur = false;
    bool wasPlaying = false;
    long long curAbs = std::numeric_limits<long long>::min();

    void reset() { cur = 0; hasCur = false; wasPlaying = false; curAbs = std::numeric_limits<long long>::min(); }

    // Returns the square to play, or -1 when the transport is stopped.
    int update (bool playing, bool freeRun, int count, long long abs16, int lockedSq)
    {
        if (!playing) { wasPlaying = false; return -1; }

        if (!wasPlaying)                               // transport just started
        {
            cur = freeRun ? (hasCur ? (cur + 1) % count : 0) : lockedSq;
            curAbs = abs16; hasCur = true; wasPlaying = true;
        }
        else if (freeRun)
        {
            if (abs16 != curAbs) { cur = (cur + 1) % count; curAbs = abs16; }   // a new sixteenth began
        }
        else
        {
            cur = lockedSq; curAbs = abs16;
        }
        if (cur >= count) cur %= count;                // the count box was lowered
        return cur;
    }
};

// Decides what value one knob should play right now (per control chunk).
//  - No step set          -> the knob.
//  - Knob engaged (held by the user, or just touched) -> the knob, live. When it is let go
//    that value keeps playing, over blank steps, until playback reaches the next step that
//    has a value assigned; then the grid takes over again.
//  - Otherwise            -> the grid (blank steps hold the last set step).
//  - Transport stopped    -> keep whatever was playing when it stopped.
struct Resolver
{
    static constexpr long long kNone = std::numeric_limits<long long>::min();

    bool ovActive = false;       // knob value is overriding the grid
    float ovValue = 0.0f;
    long long ovAbs = kNone;     // sixteenth at which the override was last refreshed
    float held = 0.0f;
    bool heldValid = false;

    void reset() { ovActive = false; ovAbs = kNone; heldValid = false; }

    // `absIdx` identifies the current sixteenth (it changes once per sixteenth); `step` is the
    // square that is playing in it.
    float update (const StepSeq& sq, bool playing, long long absIdx, int step, float knob, bool engaged, bool touched)
    {
        if (!sq.hasAny()) { ovActive = false; heldValid = false; return knob; }

        const long long here = playing ? absIdx : kNone;

        if (engaged || touched)
        {
            ovActive = true; ovValue = knob; ovAbs = here;
        }
        else if (ovActive && playing && absIdx != ovAbs && sq.isSet (step))
        {
            ovActive = false;   // reached a square with its own value: grid takes over
        }

        float t;
        if (ovActive)            t = ovValue;
        else if (playing)        t = sq.resolve (step);
        else
        {
            if (!heldValid) held = sq.resolve (0);
            t = held;
        }
        if (ovActive || playing) { held = t; heldValid = true; }
        return t;
    }

    // Convenience: square = sixteenth wrapped to the grid (grid locked to a 4/4-style playhead).
    float update (const StepSeq& sq, bool playing, long long absIdx, float knob, bool engaged, bool touched)
    {
        return update (sq, playing, absIdx, wrapStep (absIdx, sq.getCount()), knob, engaged, touched);
    }
};
} // namespace steps
