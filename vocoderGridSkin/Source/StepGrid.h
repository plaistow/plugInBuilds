#pragma once
// 4x4 step grid component bound to one knob. Header-only. (Drawing helpers: Look.h)
//   left-click an active step  -> store the knob's current value in it
//   right-click (or ctrl-click) -> clear it back to blank white
// White = active, grey = unused (turned off by the count box, still reachable). Stored
// values show in green; the square under the playhead gets a yellow wash.
// Squares beyond what the project's meter allows (e.g. 13-16 in 3/4) are drawn as dim glass:
// they do not exist in that bar, and cannot be clicked.

#include <juce_audio_processors/juce_audio_processors.h>
#include <functional>
#include "Steps.h"
#include "Look.h"

namespace ui
{
inline juce::String trimNumber (juce::String s)
{
    if (s.contains ("."))
    {
        while (s.endsWith ("0")) s = s.dropLastCharacters (1);
        if (s.endsWith (".")) s = s.dropLastCharacters (1);
    }
    return s;
}

// Compact text that fits a small grid cell: 82, 394, 3k, 7.5k, 0.65 ...
inline juce::String formatStep (const juce::String& paramID, float v)
{
    if (paramID == "bands") return juce::String ((int) std::lround (v));
    const float a = std::fabs (v);
    if (a >= 1000.0f) return trimNumber (juce::String (v / 1000.0f, 1)) + "k";
    if (a >= 100.0f)  return juce::String ((int) std::lround (v));
    if (a >= 10.0f)   return trimNumber (juce::String (v, 1));
    return trimNumber (juce::String (v, 2));
}

class StepGrid : public juce::Component, private juce::Timer
{
public:
    StepGrid (steps::StepSeq& s, juce::Slider& knobSlider, juce::String id, juce::Colour accentColour,
              std::function<int()> playStepFn, std::function<int()> meterFn, std::function<void()> editedFn)
        : seq (s), knob (knobSlider), paramID (std::move (id)), accent (accentColour),
          playStep (std::move (playStepFn)), meter (std::move (meterFn)), edited (std::move (editedFn))
    {
        startTimerHz (30);
    }

    // While the count box is being scrubbed the grid shows the number live (not yet applied).
    void setPreviewCount (int c) { previewCount = c; repaint(); }

    // 4 x 4 raised keys in a dark well: 104 x 104 px, keys 21 px with 4 px gaps.
    // Up = a square that is on and empty; Set = a stored value (pressed in, green number); Off = turned off by
    // the count box (dark, low); Glass = beyond the project's meter. A switched-off grid is drawn at 7%
    // so it melts into the panel.
    static constexpr float kPad = 4.0f, kKey = 21.0f, kPitch = 25.0f;

    static juce::Rectangle<float> keyRect (int i)
    {
        return { kPad + (float) (i % 4) * kPitch, kPad + (float) (i / 4) * kPitch, kKey, kKey };
    }

    void paint (juce::Graphics& g) override
    {
        const bool en = isEnabled();
        if (! en) g.beginTransparencyLayer (0.07f);

        look::drawWell (g, getLocalBounds().toFloat().withTrimmedBottom (1.0f));

        const int n = previewCount >= 0 ? juce::jmin (previewCount, steps::kMaxSteps) : seq.getCount();
        const int playing = playStep ? playStep() : -1;
        const int m = meterSteps();

        for (int i = 0; i < steps::kMaxSteps; ++i)
        {
            const auto cell = keyRect (i);

            if (i >= m) { look::drawKey (g, cell, look::Key::Glass); continue; }

            const bool active = i < n;
            const bool stored = seq.isSet (i);
            const auto kind = ! active ? look::Key::Off : (stored ? look::Key::Set : look::Key::Up);
            look::drawKey (g, cell, kind);

            // the step under the playhead: yellow glow and wash (the number stays readable on top)
            if (en && active && i == playing)
                look::drawPlayWash (g, cell, stored);

            if (stored)
            {
                const auto txt = formatStep (paramID, seq.v[i].load());
                g.setColour (active ? juce::Colour (0xff2f8a50) : juce::Colour (0xff3d444f));
                g.setFont (look::sysFont (txt.length() >= 5 ? 9.0f : 11.0f, true));
                const float drop = kind == look::Key::Set ? 2.0f : (kind == look::Key::Off ? 1.0f : 0.0f);
                g.drawText (txt, cell.translated (0.0f, drop), juce::Justification::centred, false);
            }
        }

        if (! en) g.endTransparencyLayer();
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (!isEnabled()) return;
        const int col = juce::jlimit (0, 3, (int) ((e.position.x - kPad) / kPitch));
        const int row = juce::jlimit (0, 3, (int) ((e.position.y - kPad) / kPitch));
        const int i = row * 4 + col;
        if (i >= seq.getCount() || i >= meterSteps()) return;   // grey boxes and glass boxes are inactive

        if (e.mods.isPopupMenu())
            seq.clear (i);
        else
        {
            float val = (float) knob.getValue();
            if (paramID == "bands") val = std::round (val);
            seq.set (i, val);
        }
        repaint();
        if (edited) edited();
    }

    steps::StepSeq& getSeq() { return seq; }

private:
    void timerCallback() override
    {
        const int p = playStep ? playStep() : -1;
        const int m = meterSteps();
        if (p != lastPlay || m != lastMeter) { lastPlay = p; lastMeter = m; repaint(); }
    }

    int meterSteps() const
    {
        const int m = meter ? meter() : steps::kMaxSteps;
        return m < 1 ? 1 : (m > steps::kMaxSteps ? steps::kMaxSteps : m);
    }

    steps::StepSeq& seq;
    juce::Slider& knob;
    juce::String paramID;
    juce::Colour accent;
    std::function<int()> playStep;
    std::function<int()> meter;
    std::function<void()> edited;
    int lastPlay = -2, lastMeter = -2;
    int previewCount = -1;
};
} // namespace ui
