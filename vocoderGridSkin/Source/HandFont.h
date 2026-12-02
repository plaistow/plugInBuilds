#pragma once
// The user's handwriting font, embedded in the plug-in (assets/HandFontBold.ttf and HandFontMedium.ttf).
//
// Each character exists in three hand-written versions: the normal one, and two alternates stored at
// private-use code points (alt 1 = U+E000 + n, alt 2 = U+E100 + n, where n is the character's place in
// kOrder below). JUCE does not reliably apply OpenType alternate features, so cycled() picks the version
// itself: along a run of letters it goes normal, alt 1, alt 2, normal ... (the same cycle the font's own
// `calt` feature uses in design apps). A space starts a new run.
//
// Two weights, because a fixed extra stroke looks heavier on small text than on big text:
//   Bold   - labels, name plates, section titles, subtitle (about 0.09 em stroke)
//   Medium - the big title (about 0.066 em stroke)
//
// Readouts and the numbers in the grid squares do NOT use this font: they use the system font (see look::sysFont).

#include <juce_graphics/juce_graphics.h>
#include "BinaryData.h"

namespace ui
{
class Hand
{
public:
    enum Weight { Bold, Medium };

    // em = the font size in pixels, as in CSS (JUCE's own height is ascent + descent = 1.32 em for this font)
    // letterSpacingPx = extra space after every letter (CSS letter-spacing)
    static juce::Font font (float em, Weight w = Bold, float letterSpacingPx = 0.0f)
    {
        auto f = juce::Font (juce::FontOptions (typeface (w)).withHeight (em * 1.32f));
        if (letterSpacingPx != 0.0f) f = f.withExtraKerningFactor (letterSpacingPx / (em * 1.32f));
        return f;
    }

    static juce::String cycled (const juce::String& s)
    {
        juce::String out;
        int run = 0;
        for (auto p = s.getCharPointer(); ! p.isEmpty(); )
        {
            const juce::juce_wchar c = p.getAndAdvance();
            const int n = order().indexOfChar (c);
            if (n < 0) { out += juce::String::charToString (c); run = 0; continue; }
            const int v = run % 3;
            out += juce::String::charToString (v == 0 ? c : (juce::juce_wchar) ((v == 1 ? 0xE000 : 0xE100) + n));
            ++run;
        }
        return out;
    }

    // width in pixels of a string at the given size (with optional extra letter spacing in pixels)
    static float width (const juce::String& s, float em, Weight w = Bold, float letterSpacingPx = 0.0f)
    {
        return font (em, w, letterSpacingPx).getStringWidthFloat (cycled (s));
    }

    static void draw (juce::Graphics& g, const juce::String& s, juce::Rectangle<float> area,
                      juce::Justification j, float em, Weight w = Bold, float letterSpacingPx = 0.0f)
    {
        g.setFont (font (em, w, letterSpacingPx));
        g.drawText (cycled (s), area, j, false);
    }

    // text with a 1-pixel highlight (or shadow) offset, used to make lettering look pressed in / raised
    static void drawWithOffset (juce::Graphics& g, const juce::String& s, juce::Rectangle<float> area,
                                juce::Justification j, float em, Weight w,
                                juce::Colour ink, juce::Colour offsetColour, float dx, float dy,
                                float letterSpacingPx = 0.0f)
    {
        g.setColour (offsetColour);
        draw (g, s, area.translated (dx, dy), j, em, w, letterSpacingPx);
        g.setColour (ink);
        draw (g, s, area, j, em, w, letterSpacingPx);
    }

private:
    // the order the characters were written on the template sheets (A-Z, a-z, 0-9, punctuation, degree sign)
    static const juce::String& order()
    {
        static const juce::String o (juce::CharPointer_UTF8 ("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789.,:;-+/%()&'!?>|=~\"#@*\xC2\xB0"));
        return o;
    }

    static juce::Typeface::Ptr typeface (Weight w)
    {
        static juce::Typeface::Ptr bold   = juce::Typeface::createSystemTypefaceFor (BinaryData::HandFontBold_ttf,   (size_t) BinaryData::HandFontBold_ttfSize);
        static juce::Typeface::Ptr medium = juce::Typeface::createSystemTypefaceFor (BinaryData::HandFontMedium_ttf, (size_t) BinaryData::HandFontMedium_ttfSize);
        return w == Medium ? medium : bold;
    }
};
} // namespace ui
