#pragma once
// Look-and-feel that draws rotary knobs from a pre-rendered knob BODY image (embedded in the
// plug-in as binary data) plus a pointer and scale ticks drawn as vector graphics at the exact
// angle. That keeps the pointer crisp and perfectly smooth at every position.
//
// Knobs with only a few positions (like Bands) get one tick per position, so the pointer is
// seen snapping from mark to mark.
//
// Styles: 0 = classic flat vector knob (the original look), 1.. = image-based knobs.
// The chosen style is remembered between sessions in a small settings file.

#include <juce_audio_processors/juce_audio_processors.h>
#include "BinaryData.h"
#include "Look.h"

namespace ui
{
class SkinLookAndFeel : public juce::LookAndFeel_V4
{
public:
    enum Style { Classic = 0, Chrome, Bakelite, Metal, Cream, Fluted, NumStyles };

    static const char* styleName (int s)
    {
        static const char* n[] = { "Classic (flat)", "Chrome bezel", "Black bakelite", "Knurled aluminium", "Vintage cream", "Fluted black, silver top (default)" };
        return n[juce::jlimit (0, (int) NumStyles - 1, s)];
    }

    SkinLookAndFeel()
    {
        bodies[Chrome]   = juce::ImageCache::getFromMemory (BinaryData::knob_chrome_png,   BinaryData::knob_chrome_pngSize);
        bodies[Bakelite] = juce::ImageCache::getFromMemory (BinaryData::knob_bakelite_png, BinaryData::knob_bakelite_pngSize);
        bodies[Metal]    = juce::ImageCache::getFromMemory (BinaryData::knob_metal_png,    BinaryData::knob_metal_pngSize);
        bodies[Cream]    = juce::ImageCache::getFromMemory (BinaryData::knob_cream_png,    BinaryData::knob_cream_pngSize);
        bodies[Fluted]   = juce::ImageCache::getFromMemory (BinaryData::knob_fluted_png,   BinaryData::knob_fluted_pngSize);
        setStyle (loadSavedStyle());
    }

    int getStyle() const { return style; }

    void setStyle (int s, bool save = false)
    {
        style = juce::jlimit (0, (int) NumStyles - 1, s);
        if (style != Classic && !bodies[style].isValid()) style = Classic;
        if (save) saveStyle (style);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float pos,
                           float rotaryStart, float rotaryEnd, juce::Slider& slider) override
    {
        if (style == Classic || !bodies[style].isValid())
        {
            juce::LookAndFeel_V4::drawRotarySlider (g, x, y, width, height, pos, rotaryStart, rotaryEnd, slider);
            return;
        }

        if (style == Chrome)
        {
            drawChromeKnob (g, x, y, width, height, pos, rotaryStart, rotaryEnd, slider);
            return;
        }

        const int side = juce::jmin (width, height);
        const auto area = juce::Rectangle<int> (x, y, width, height).withSizeKeepingCentre (side, side).toFloat();
        const auto c = area.getCentre();
        const float half = area.getWidth() * 0.5f;       // the image's half-size = 1.0 in the units below
        const float alpha = slider.isEnabled() ? 1.0f : 0.35f;

        // ---- scale ticks (under the knob)
        const auto spec = pointerSpec();
        const int divs = stepCount (slider);
        const bool stepped = divs >= 2 && divs <= 16;
        const int nTicks = stepped ? divs : 11;
        g.setColour (spec.tick.withMultipliedAlpha (alpha));
        for (int i = 0; i < nTicks; ++i)
        {
            const float a = rotaryStart + (rotaryEnd - rotaryStart) * (float) i / (float) (nTicks - 1);
            const bool major = stepped ? (i == 0 || i == nTicks - 1 || (nTicks % 2 == 1 && i == nTicks / 2))
                                       : (i == 0 || i == 5 || i == 10);
            // the slim fluted knob is smaller, so its scale ring sits closer in
            const bool slim = (style == Fluted);
            const float r0 = slim ? (major ? 0.70f : 0.72f) : (major ? 0.86f : 0.89f), r1 = slim ? 0.83f : 0.97f;
            const float dx = std::sin (a), dy = -std::cos (a);
            g.drawLine (c.x + dx * r0 * half, c.y + dy * r0 * half,
                        c.x + dx * r1 * half, c.y + dy * r1 * half,
                        std::max (1.0f, half * (major ? 0.030f : 0.020f)));
        }

        // ---- knob body
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.setOpacity (alpha);
        g.drawImage (bodies[style], area, juce::RectanglePlacement::stretchToFit);

        // ---- pointer, drawn at the exact angle
        const float a = rotaryStart + pos * (rotaryEnd - rotaryStart);
        const float dx = std::sin (a), dy = -std::cos (a);
        const float w = std::max (1.2f, spec.width * half);
        const juce::Point<float> p0 (c.x + dx * spec.r0 * half, c.y + dy * spec.r0 * half);
        const juce::Point<float> p1 (c.x + dx * spec.r1 * half, c.y + dy * spec.r1 * half);

        if (spec.shadow.getAlpha() > 0)             // a thin shadow/lit edge, offset away from the light
        {
            const float o = spec.edgeOffset * half;
            g.setColour (spec.shadow.withMultipliedAlpha (alpha));
            g.drawLine (juce::Line<float> (p0.translated (o, o), p1.translated (o, o)), w);
        }
        g.setColour (spec.colour.withMultipliedAlpha (alpha));
        g.drawLine (juce::Line<float> (p0, p1), w);
        if (spec.round)
        {
            g.fillEllipse (p0.x - w * 0.5f, p0.y - w * 0.5f, w, w);
            g.fillEllipse (p1.x - w * 0.5f, p1.y - w * 0.5f, w, w);
        }
    }

    // Rotary knobs: a 74 px knob square centred at the top, and the readout window (70 x 19 px) under it.
    // (The slider component is 84 px high; see KnobEditorBase::resized.)
    juce::Slider::SliderLayout getSliderLayout (juce::Slider& s) override
    {
        if (s.isRotary())
        {
            juce::Slider::SliderLayout l;
            const int w = s.getWidth();
            l.sliderBounds  = juce::Rectangle<int> ((w - 74) / 2, 0, 74, 74);
            l.textBoxBounds = juce::Rectangle<int> ((w - 70) / 2, 65, 70, 19);      // same spot as before: the slider starts 4 px higher now
            return l;
        }
        return juce::LookAndFeel_V4::getSliderLayout (s);
    }

    // The knob's value box and the step-count box are recessed windows with system-font numbers.
    juce::Label* createSliderTextBox (juce::Slider& s) override
    {
        auto* l = juce::LookAndFeel_V4::createSliderTextBox (s);
        l->getProperties().set ("readout", true);
        return l;
    }

    void drawLabel (juce::Graphics& g, juce::Label& label) override
    {
        if (! label.getProperties().contains ("readout"))
        {
            juce::LookAndFeel_V4::drawLabel (g, label);
            return;
        }
        const bool dim = label.getProperties().contains ("dimWhenDisabled") && ! label.isEnabled();
        if (dim) g.beginTransparencyLayer (0.14f);

        const auto r = label.getLocalBounds().toFloat().withTrimmedBottom (1.0f);
        if (! label.isBeingEdited() && look::drawLcd (g, r, label.getText()))      // old-synth LCD digits
        {
            if (dim) g.endTransparencyLayer();
            return;
        }
        look::drawRecess (g, r, 3.0f, juce::Colour (0xff050b1d), juce::Colour (0xff0d1a3c), juce::Colour (0xff02050f));
        if (! label.isBeingEdited())
        {
            g.setColour (label.isEnabled() ? juce::Colour (0xffdcecff) : juce::Colour (0xff6f7f99));
            g.setFont (look::sysFont (14.0f));
            g.drawText (label.getText(), r.reduced (4.0f, 0.0f), juce::Justification::centred, false);
        }
        if (dim) g.endTransparencyLayer();
    }

private:
    // Chrome-ringed knob. Sizes follow the 74 px design: ticks from r 29 to 33/36 px, the ringed body
    // 50 px across (it is in the image), a pointer from r 6 to r 25 px. Everything scales with the slider.
    void drawChromeKnob (juce::Graphics& g, int x, int y, int width, int height, float pos,
                         float rotaryStart, float rotaryEnd, juce::Slider& slider)
    {
        const int side = juce::jmin (width, height);
        const auto area = juce::Rectangle<int> (x, y, width, height).withSizeKeepingCentre (side, side).toFloat();
        const auto c = area.getCentre();
        const float u = area.getWidth() / 74.0f;           // one design pixel
        const float alpha = slider.isEnabled() ? 1.0f : 0.35f;

        const int divs = stepCount (slider);
        const bool stepped = divs >= 2 && divs <= 16;
        const int nTicks = stepped ? divs : 11;
        for (int i = 0; i < nTicks; ++i)
        {
            const float a = rotaryStart + (rotaryEnd - rotaryStart) * (float) i / (float) (nTicks - 1);
            const bool major = nTicks <= 12 || i % 5 == 0;
            const float dx = std::sin (a), dy = -std::cos (a);
            const float r0 = 29.0f * u, r1 = (major ? 36.0f : 33.0f) * u;
            g.setColour (look::rgba (0, 0, 10, 0.70f * alpha));                       // shadow line, 1 px low
            g.drawLine (c.x + dx * r0, c.y + dy * r0 + u, c.x + dx * r1, c.y + dy * r1 + u, 2.0f * u);
            g.setColour (juce::Colour (0xffe9f1fb).withMultipliedAlpha (alpha));
            g.drawLine (c.x + dx * r0, c.y + dy * r0, c.x + dx * r1, c.y + dy * r1, 1.5f * u);
        }

        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.setOpacity (alpha);
        g.drawImage (bodies[Chrome], area, juce::RectanglePlacement::stretchToFit);

        const float a = rotaryStart + pos * (rotaryEnd - rotaryStart);
        const float dx = std::sin (a), dy = -std::cos (a);
        const juce::Point<float> p0 (c.x + dx * 6.0f * u,  c.y + dy * 6.0f * u);
        const juce::Point<float> p1 (c.x + dx * 25.0f * u, c.y + dy * 25.0f * u);
        g.setColour (look::rgba (0, 0, 0, 0.45f * alpha));                            // shadow
        g.drawLine (juce::Line<float> (p0.translated (0.0f, 1.2f * u), p1.translated (0.0f, 1.2f * u)), 4.0f * u);
        g.setColour (juce::Colour (0xfff4f7fb).withMultipliedAlpha (alpha));
        g.drawLine (juce::Line<float> (p0, p1), 3.0f * u);
    }

    struct PointerSpec
    {
        juce::Colour colour, shadow, tick;
        float r0, r1, width, edgeOffset;
        bool round;
    };

    PointerSpec pointerSpec() const
    {
        switch (style)
        {
            case Metal:    // engraved notch: dark line with a lit lower edge
                return { juce::Colour (0xd9262a30), juce::Colour (0x59ffffff), juce::Colour (0xffcdd3dc), 0.05f, 0.50f, 0.060f, 0.014f, false };
            case Cream:    // ink line from the brass centre
                return { juce::Colour (0xeb33241a), juce::Colour (0x00000000), juce::Colour (0xffcdc3aa), 0.25f, 0.62f, 0.072f, 0.0f, false };
            case Fluted:   // white line painted on the black fluted skirt
                return { juce::Colour (0xfff5f5f0), juce::Colour (0x73000000), juce::Colour (0xffc8cdd6), 0.40f, 0.585f, 0.080f, 0.014f, true };
            case Bakelite: // painted white line with a faint shadow
            default:
                return { juce::Colour (0xfff0ece0), juce::Colour (0x73000000), juce::Colour (0xffc8cdd6), 0.24f, 0.67f, 0.066f, 0.014f, true };
        }
    }

    // number of positions of a stepped knob (0 if it is continuous); set by the editor from
    // the parameter, see KnobEditorBase::addKnob
    static int stepCount (const juce::Slider& s)
    {
        return (int) s.getProperties().getWithDefault ("steps", 0);
    }

    static juce::File settingsFile()
    {
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                   .getChildFile ("vocoderGridSkin").getChildFile ("knobstyle5.txt");
    }
    static int loadSavedStyle()
    {
        const auto f = settingsFile();
        return f.existsAsFile() ? f.loadFileAsString().trim().getIntValue() : (int) Fluted;
    }
    static void saveStyle (int s)
    {
        const auto f = settingsFile();
        f.getParentDirectory().createDirectory();
        f.replaceWithText (juce::String (s));
    }

    int style = Fluted;
    juce::Image bodies[NumStyles];
};
} // namespace ui
