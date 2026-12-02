#pragma once
// Drawing helpers for the new look (Bi-Phase-style raised plates, keycaps and recessed windows).
// Only juce_graphics is needed here, so these can be tried out without a plug-in host.
//
// Coordinates are in pixels. Raised things are drawn as: a soft shadow, two hard darker "edges" stacked
// below the face (that is the 3D thickness), then the face itself with a light top edge. Pressed things
// sit 2 px lower with almost no thickness left.

#include <juce_graphics/juce_graphics.h>

namespace ui
{
namespace look
{
using juce::Colour;
using juce::ColourGradient;
using juce::Graphics;
using juce::Rectangle;

// The system UI font (San Francisco on macOS, the same one Logic uses). ".AppleSystemUIFont" is the
// name CoreText knows it by; on other systems JUCE falls back to its default sans font.
inline juce::Font sysFont (float height, bool bold = false)
{
    #if JUCE_WINDOWS
    return juce::Font (juce::FontOptions ("Segoe UI", height, bold ? juce::Font::bold : juce::Font::plain));
   #else
    return juce::Font (juce::FontOptions (".AppleSystemUIFont", height, bold ? juce::Font::bold : juce::Font::plain));
   #endif
}

inline Colour rgba (int r, int g, int b, float a) { return Colour ((juce::uint8) r, (juce::uint8) g, (juce::uint8) b, a); }

inline void fillV (Graphics& g, Rectangle<float> r, Colour top, Colour bottom, float radius)
{
    g.setGradientFill (ColourGradient (top, r.getX(), r.getY(), bottom, r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle (r, radius);
}

inline void fillV3 (Graphics& g, Rectangle<float> r, Colour top, Colour mid, Colour bottom, float midPos, float radius)
{
    ColourGradient gr (top, r.getX(), r.getY(), bottom, r.getX(), r.getBottom(), false);
    gr.addColour ((double) midPos, mid);
    g.setGradientFill (gr);
    g.fillRoundedRectangle (r, radius);
}

struct RaisedStyle
{
    Colour top, mid, bottom;       // face gradient (mid is at 45-55%)
    Colour border;                 // 1 px outline
    Colour edge1, edge2;           // the two hard "thickness" lines under the face
    float radius = 3.0f;
    float softAlpha = 0.6f;        // blurred drop shadow
    int softBlur = 4, softOffset = 4;
    float midPos = 0.5f;
};

// a raised (or pressed) plate: name plates, keys, the free button
inline void drawRaised (Graphics& g, Rectangle<float> r, const RaisedStyle& s, bool pressed)
{
    const float lift = pressed ? 2.0f : 0.0f;
    const auto face = r.translated (0.0f, lift);

    {   // soft shadow
        juce::Path p;
        p.addRoundedRectangle (face.translated (0.0f, pressed ? 1.0f : 3.0f), s.radius);
        juce::DropShadow ds (Colour::fromFloatRGBA (0.0f, 0.0f, 0.0f, pressed ? s.softAlpha * 0.7f : s.softAlpha),
                             pressed ? juce::jmax (1, s.softBlur / 3) : s.softBlur,
                             { 0, pressed ? 1 : s.softOffset });
        ds.drawForPath (g, p);
    }

    if (! pressed)
    {
        g.setColour (s.edge2);
        g.fillRoundedRectangle (face.translated (0.0f, 3.0f), s.radius);
        g.setColour (s.edge1);
        g.fillRoundedRectangle (face.translated (0.0f, 2.0f), s.radius);
    }
    else
    {
        g.setColour (s.edge2);
        g.fillRoundedRectangle (face.translated (0.0f, 1.0f), s.radius);
    }

    fillV3 (g, face, s.top, s.mid, s.bottom, s.midPos, s.radius);

    if (pressed)    // the face is sunk: shade it from the top
    {
        g.setGradientFill (ColourGradient (rgba (0, 0, 0, 0.30f), face.getX(), face.getY(),
                                           rgba (0, 0, 0, 0.0f), face.getX(), face.getY() + 5.0f, false));
        g.fillRoundedRectangle (face.reduced (1.0f), s.radius);
    }
    else
    {
        g.setColour (juce::Colours::white.withAlpha (0.70f));     // light top edge
        g.drawLine (face.getX() + s.radius * 0.6f + 1.0f, face.getY() + 1.5f,
                    face.getRight() - s.radius * 0.6f - 1.0f, face.getY() + 1.5f, 1.0f);
        g.setColour (juce::Colours::black.withAlpha (0.16f));     // shade along the bottom
        g.fillRect (Rectangle<float> (face.getX() + 1.5f, face.getBottom() - 3.0f, face.getWidth() - 3.0f, 2.0f));
    }

    g.setColour (s.border);
    g.drawRoundedRectangle (face.reduced (0.5f), s.radius, 1.0f);
}

// a window cut into the panel: dark, shaded from the top, with a light lip along the bottom edge
inline void drawRecess (Graphics& g, Rectangle<float> r, float radius, Colour top, Colour bottom, Colour border, bool lip = true)
{
    if (lip)
    {
        g.setColour (juce::Colours::white.withAlpha (0.33f));
        g.drawRoundedRectangle (r.translated (0.0f, 1.0f).reduced (0.5f), radius, 1.0f);
    }
    fillV (g, r, top, bottom, radius);
    g.setGradientFill (ColourGradient (rgba (0, 0, 0, 0.85f), r.getX(), r.getY(),
                                       rgba (0, 0, 0, 0.0f), r.getX(), r.getY() + 6.0f, false));
    g.fillRoundedRectangle (r.reduced (0.5f), radius);
    if (border.getAlpha() > 0)
    {
        g.setColour (border);
        g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f);
    }
}

// ---------------------------------------------------------------- LCD readouts (old-synth segment display)
// Theme (switchable from the panel's right-click menu while testing): 0 = classic green-grey LCD (dark segments on a pale glass), 1 = blue backlit LCD (pale segments on deep blue).
inline int lcdTheme = 0;      // runtime switch while testing: right-click the panel > Readout look

// 4 x 5 pixel capitals for the unit text (HZ, MS, CENTS, DB); each row is a string of 4 characters
inline const char* const* lcdUnitGlyph (juce::juce_wchar c)
{
    static const char* const H[5] = { "X..X", "X..X", "XXXX", "X..X", "X..X" };
    static const char* const Z[5] = { "XXXX", "...X", "..X.", ".X..", "XXXX" };
    static const char* const M[5] = { "X..X", "XXXX", "XXXX", "X..X", "X..X" };
    static const char* const S[5] = { ".XXX", "X...", ".XX.", "...X", "XXX." };
    static const char* const C[5] = { ".XXX", "X...", "X...", "X...", ".XXX" };
    static const char* const E[5] = { "XXXX", "X...", "XXX.", "X...", "XXXX" };
    static const char* const N[5] = { "X..X", "XX.X", "XXXX", "X.XX", "X..X" };
    static const char* const T[5] = { "XXXX", ".XX.", ".XX.", ".XX.", ".XX." };
    static const char* const D[5] = { "XXX.", "X..X", "X..X", "X..X", "XXX." };
    static const char* const B[5] = { "XXX.", "X..X", "XXX.", "X..X", "XXX." };
    static const char* const P[5] = { "XXX.", "X..X", "XXX.", "X...", "X..." };
    switch ((int) c)
    {
        case 'H': return H; case 'Z': return Z; case 'M': return M; case 'S': return S; case 'C': return C;
        case 'E': return E; case 'N': return N; case 'T': return T; case 'D': return D; case 'B': return B;
        case 'P': return P;
        default:  return nullptr;
    }
}

// Segment bits a b c d e f g = 1 2 4 8 16 32 64
inline int lcdSegments (juce::juce_wchar c)
{
    static const int digit[10] = { 0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f };
    if (c >= '0' && c <= '9') return digit[c - '0'];
    if (c == '-') return 0x40;
    return 0;
}

// One 7-segment cell (w x h) with its top-left at (x, y), slanted like an italic LCD.
inline juce::Path lcdCellPath (float x, float y, int segs, float w, float h, float t, float slant)
{
    juce::Path p;
    const float gp = 0.28f;                                   // gap between segment tips
    auto hs = [&] (float x0, float x1, float yc)
    {
        p.startNewSubPath (x0, yc); p.lineTo (x0 + t * 0.5f, yc - t * 0.5f); p.lineTo (x1 - t * 0.5f, yc - t * 0.5f);
        p.lineTo (x1, yc); p.lineTo (x1 - t * 0.5f, yc + t * 0.5f); p.lineTo (x0 + t * 0.5f, yc + t * 0.5f); p.closeSubPath();
    };
    auto vs = [&] (float y0, float y1, float xc)
    {
        p.startNewSubPath (xc, y0); p.lineTo (xc + t * 0.5f, y0 + t * 0.5f); p.lineTo (xc + t * 0.5f, y1 - t * 0.5f);
        p.lineTo (xc, y1); p.lineTo (xc - t * 0.5f, y1 - t * 0.5f); p.lineTo (xc - t * 0.5f, y0 + t * 0.5f); p.closeSubPath();
    };
    const float l = t * 0.5f, r = w - t * 0.5f, top = t * 0.5f, mid = h * 0.5f, bot = h - t * 0.5f;
    const float e = t * 0.5f + gp;
    if (segs & 1)  hs (l + e - t * 0.5f, r - e + t * 0.5f, top);
    if (segs & 2)  vs (top + e, mid - e + gp, r);
    if (segs & 4)  vs (mid + e - gp, bot - e, r);
    if (segs & 8)  hs (l + e - t * 0.5f, r - e + t * 0.5f, bot);
    if (segs & 16) vs (mid + e - gp, bot - e, l);
    if (segs & 32) vs (top + e, mid - e + gp, l);
    if (segs & 64) hs (l + e - t * 0.5f, r - e + t * 0.5f, mid);
    p.applyTransform (juce::AffineTransform (1.0f, -slant, x + slant * h, 0.0f, 1.0f, y));
    return p;
}

// Draws "number [unit]" (e.g. "8000 Hz", "-3.5 dB", "12") in a recessed LCD window. Returns false if the
// text is not a number, so the caller can draw it some other way.
inline bool drawLcd (Graphics& g, Rectangle<float> r, const juce::String& text)
{
    const auto num  = text.trim().upToFirstOccurrenceOf (" ", false, false);
    const auto unit = text.trim().fromFirstOccurrenceOf (" ", false, false).trim().toUpperCase();
    if (num.isEmpty() || num.containsOnly ("0123456789.-") == false) return false;

    const bool blue = (lcdTheme == 1);
    const Colour glassTop = blue ? Colour (0xff0b2f66) : Colour (0xffb9c58c);
    const Colour glassBot = blue ? Colour (0xff07214a) : Colour (0xffa3b077);
    const Colour ink      = blue ? Colour (0xffc9ecff) : Colour (0xff1c2412);
    const Colour ghost    = blue ? Colour (0xff1a4a8c) : Colour (0xff1c2412);
    const float ghostA    = blue ? 0.55f : 0.075f;

    drawRecess (g, r, 3.0f, Colour (0xff050b1d), Colour (0xff0d1a3c), Colour (0xff02050f));
    const auto glass = r.reduced (2.0f);
    fillV (g, glass, glassTop, glassBot, 1.5f);
    g.saveState();
    g.reduceClipRegion (glass.toNearestInt());
    g.setGradientFill (ColourGradient (rgba (0, 0, 0, 0.38f), glass.getX(), glass.getY(),
                                       rgba (0, 0, 0, 0.0f), glass.getX(), glass.getY() + 5.0f, false));
    g.fillRect (glass);                                                         // shadow under the top lip of the bezel

    const float cw = 5.4f, ch = 10.0f, pitch = 8.0f, dotW = 3.4f, t = 1.35f, slant = 0.13f;
    const float unitW = unit.isEmpty() ? 0.0f : (float) unit.length() * 5.0f - 1.0f;
    const float padL = 4.0f, padR = 4.0f;
    const float right = glass.getRight() - padR - (unitW > 0.0f ? unitW + 3.0f : 0.0f);
    const float top = std::floor (glass.getCentreY() - ch * 0.5f + 0.5f);

    // walk the text from the right, collecting cells
    struct Cell { float x; int segs; bool dot; };
    juce::Array<Cell> lit;
    float x = right;
    int nDigits = 0;
    for (int i = num.length() - 1; i >= 0; --i)
    {
        const auto c = num[i];
        if (c == '.') { x -= dotW; lit.add ({ x, 0, true }); }
        else          { x -= pitch; lit.add ({ x, lcdSegments (c), false }); ++nDigits; }
    }
    juce::Path ghosts, inkPath;
    for (float gx = x - pitch; gx >= glass.getX() + padL - 1.0f; gx -= pitch)   // unlit "8"s to the left
        ghosts.addPath (lcdCellPath (gx, top, 0x7f, cw, ch, t, slant));
    for (auto& c : lit)
    {
        if (c.dot) { juce::Path d; d.addRectangle (c.x + 0.6f, top + ch - 1.7f, 1.7f, 1.7f); inkPath.addPath (d); }
        else
        {
            ghosts.addPath (lcdCellPath (c.x, top, 0x7f, cw, ch, t, slant));
            inkPath.addPath (lcdCellPath (c.x, top, c.segs, cw, ch, t, slant));
        }
    }
    // unit in a tiny pixel font, bottom-aligned with the digits
    if (unit.isNotEmpty())
    {
        float ux = std::floor (glass.getRight() - padR - unitW);
        const float uy = std::floor (top + ch - 5.0f);
        for (int i = 0; i < unit.length(); ++i, ux += 5.0f)
            if (auto* gl = lcdUnitGlyph (unit[i]))
                for (int yy = 0; yy < 5; ++yy)
                    for (int xx = 0; xx < 4; ++xx)
                        if (gl[yy][xx] == 'X') inkPath.addRectangle (ux + (float) xx, uy + (float) yy, 1.0f, 1.0f);
    }

    g.setColour (ghost.withAlpha (ghostA));
    g.fillPath (ghosts);
    if (blue)
    {
        g.setColour (ink.withAlpha (0.20f));
        g.strokePath (inkPath, juce::PathStrokeType (2.2f));                    // backlight glow
    }
    else
    {
        g.setColour (ink.withAlpha (0.13f));
        g.fillPath (inkPath, juce::AffineTransform::translation (0.7f, 0.8f)); // segment shadow on the glass
    }
    g.setColour (ink);
    g.fillPath (inkPath);

    g.setGradientFill (ColourGradient (rgba (255, 255, 255, blue ? 0.07f : 0.16f), glass.getX(), glass.getY(),
                                       rgba (255, 255, 255, 0.0f), glass.getX(), glass.getCentreY(), false));
    g.fillRect (glass);                                                         // faint sheen on the glass
    g.restoreState();
    return true;
}

// ---------------------------------------------------------------- name plates (the grid on/off switch)
enum class Plate { Off, On, Locked };

inline void drawNamePlate (Graphics& g, Rectangle<float> r, Plate state, bool pressed)
{
    RaisedStyle s;
    s.radius = 4.0f; s.softAlpha = 0.55f; s.softBlur = 5; s.softOffset = 5; s.midPos = 0.55f;
    s.border = rgba (0, 0, 0, 0.60f);
    switch (state)
    {
        case Plate::On:     // enamel green
            s.top = Colour (0xffbfe7c4); s.mid = Colour (0xff8fcb98); s.bottom = Colour (0xff6fae7a);
            s.edge1 = Colour (0xff2f5a37); s.edge2 = Colour (0xff0b1a0e); break;
        case Plate::Locked: // greyed out
            s.top = Colour (0xff8c8c8c); s.mid = Colour (0xff6e6e6e); s.bottom = Colour (0xff5a5a5a);
            s.edge1 = Colour (0xff303030); s.edge2 = Colour (0xff101010); break;
        case Plate::Off:    // enamel red
        default:
            s.top = Colour (0xfff0b3b0); s.mid = Colour (0xffcf8582); s.bottom = Colour (0xffb96b69);
            s.edge1 = Colour (0xff5d2a2a); s.edge2 = Colour (0xff1a0c0c); break;
    }
    drawRaised (g, r, s, pressed);
}

inline Colour plateTextColour (Plate state)
{
    return state == Plate::On ? Colour (0xff0f2a14) : state == Plate::Locked ? Colour (0xff1c1c1c) : Colour (0xff2a1111);
}

// ---------------------------------------------------------------- step grid
// the dark well the 4x4 keys sit in
inline void drawWell (Graphics& g, Rectangle<float> r)
{
    drawRecess (g, r, 5.0f, Colour (0xff050a1c), Colour (0xff0b1636), rgba (0, 0, 0, 0.0f));
}

enum class Key { Up, Set, Off, Glass };

inline RaisedStyle keyStyle (Key k)
{
    RaisedStyle s;
    s.radius = 3.0f; s.softAlpha = 0.70f; s.softBlur = 4; s.softOffset = 4; s.midPos = 0.45f;
    s.border = Colour (0xff8993a0);
    s.edge1 = Colour (0xff6f7a89); s.edge2 = Colour (0xff1a2230);
    if (k == Key::Set)         // a stored square: pressed in
    {
        s.top = Colour (0xffcfd8e1); s.mid = Colour (0xffdce3ea); s.bottom = Colour (0xffe6ebf0);
    }
    else if (k == Key::Off)    // turned off by the count box: dark, low
    {
        s.top = Colour (0xff6a7482); s.mid = Colour (0xff606a78); s.bottom = Colour (0xff555e6c);
        s.border = Colour (0xff3b4350); s.edge1 = Colour (0xff2a303a); s.edge2 = Colour (0xff11151c);
        s.softAlpha = 0.6f; s.softBlur = 3; s.softOffset = 3;
    }
    else
    {
        s.top = Colour (0xffffffff); s.mid = Colour (0xffe4e9ee); s.bottom = Colour (0xffc3cbd4);
    }
    return s;
}

inline void drawKey (Graphics& g, Rectangle<float> r, Key k)
{
    if (k == Key::Glass)    // beyond the project's meter: a pane of glass, not a key
    {
        g.setColour (rgba (160, 190, 255, 0.10f));
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (rgba (190, 210, 255, 0.25f));
        g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.18f));
        g.drawLine (r.getX() + 2.0f, r.getY() + 1.5f, r.getRight() - 2.0f, r.getY() + 1.5f, 1.0f);
        return;
    }
    if (k == Key::Off)      // sits 1 px low
        drawRaised (g, r.translated (0.0f, 1.0f), keyStyle (k), false);
    else
        drawRaised (g, r, keyStyle (k), k == Key::Set);
}

// the square under the playhead: a yellow glow and wash over the key
inline void drawPlayWash (Graphics& g, Rectangle<float> r, bool pressedKey)
{
    const auto face = pressedKey ? r.translated (0.0f, 2.0f) : r;
    juce::Path p;
    p.addRoundedRectangle (face, 3.0f);
    juce::DropShadow glow (rgba (255, 220, 80, 0.75f), 9, { 0, 0 });
    glow.drawForPath (g, p);
    g.setColour (rgba (255, 226, 90, 0.55f));
    g.fillRoundedRectangle (face, 3.0f);
}

// ---------------------------------------------------------------- the "free" button
inline void drawFree (Graphics& g, Rectangle<float> r, bool on, bool pressed)
{
    RaisedStyle s;
    s.radius = 3.0f; s.softAlpha = 0.6f; s.softBlur = 4; s.softOffset = 4; s.midPos = 0.5f;
    s.border = Colour (0xff0a1633);
    s.edge1 = Colour (0xff14264d); s.edge2 = Colour (0xff050a18);
    s.top = Colour (0xff5d7fc4); s.mid = Colour (0xff4968a6); s.bottom = Colour (0xff33518f);
    if (on)     // lit: pale yellow, sunk, glowing
    {
        s.top = Colour (0xfffff3a6); s.mid = Colour (0xfff2dc78); s.bottom = Colour (0xffe9cb4a);
        juce::Path p;
        p.addRoundedRectangle (r.translated (0.0f, 2.0f), s.radius);
        juce::DropShadow glow (rgba (255, 220, 80, 0.6f), 10, { 0, 0 });
        glow.drawForPath (g, p);
        drawRaised (g, r, s, true);
    }
    else
        drawRaised (g, r, s, pressed);
}
} // namespace look
} // namespace ui
