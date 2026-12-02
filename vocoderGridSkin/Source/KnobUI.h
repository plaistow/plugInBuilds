#pragma once
// Small reusable knob-panel UI: Bi-Phase-style metal case, cyanotype panel, titled sections of rotary knobs,
// every knob bound to a parameter via SliderAttachment. Header-only.

#include <juce_audio_processors/juce_audio_processors.h>
#include <functional>
#include "StepGrid.h"
#include "Skin.h"
#include "Look.h"
#include "HandFont.h"
#include <cmath>
#include <algorithm>
#include <memory>
#include <vector>

namespace ui
{
using APVTS = juce::AudioProcessorValueTreeState;

// The step-count box. Click and type a number, or press and drag up/down to scrub through
// the numbers; the number is applied when the mouse is released.
class CountBox : public juce::Label
{
public:
    std::function<int()> maxFn;                 // largest allowed value (the meter's square count)
    std::function<void (int)> onCommit;         // called with the final number
    std::function<void (int)> onScrub;          // called as the number changes while scrubbing
    std::function<void()> onScrubEnd;           // called when the mouse is released after scrubbing
    int minValue = 1;
    int pixelsPerStep = 8;

    CountBox()
    {
        setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
        getProperties().set ("readout", true);              // drawn by SkinLookAndFeel::drawLabel
        getProperties().set ("dimWhenDisabled", true);
        setFont (look::sysFont (14.0f));
    }

    bool isScrubbing() const { return scrubbing; }

    void mouseDown (const juce::MouseEvent& e) override
    {
        startValue = getText().getIntValue();
        scrubbing = false;
        juce::Label::mouseDown (e);
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (isBeingEdited()) { juce::Label::mouseDrag (e); return; }
        if (!scrubbing)
        {
            if (std::abs (e.getDistanceFromDragStartY()) < 3) return;
            scrubbing = true;
            e.source.enableUnboundedMouseMovement (true);   // keep scrubbing past the screen edge
        }
        const int hi = maxFn ? maxFn() : 16;
        const int steps = (int) std::lround ((double) -e.getDistanceFromDragStartY() / (double) pixelsPerStep);
        const int v = juce::jlimit (minValue, hi, startValue + steps);
        setText (juce::String (v), juce::dontSendNotification);
        if (onScrub) onScrub (v);
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        const bool was = scrubbing;
        scrubbing = false;
        e.source.enableUnboundedMouseMovement (false);
        juce::Label::mouseUp (e);                   // a plain click (no drag) opens the text editor
        if (was && onCommit) onCommit (getText().getIntValue());
        if (was && onScrubEnd) onScrubEnd();
    }

private:
    int startValue = 16;
    bool scrubbing = false;
};

// A knob's name. For a knob with a step grid it is also the grid's on/off switch: a click toggles it
// (red enamel = grid off and hidden, green enamel = grid on). Drawn as a raised plate with hand-written
// lettering. The component is a little bigger than the plate so its shadow has room; only the plate takes clicks.
class NameLabel : public juce::Label
{
public:
    std::function<void()> onClick;
    std::function<void()> onDoubleRightClick;
    look::Plate plate = look::Plate::Off;

    static constexpr int padL = 5, padT = 4, padR = 5, padB = 9;
    static juce::Rectangle<int> forPlate (juce::Rectangle<int> p)
    {
        return { p.getX() - padL, p.getY() - padT, p.getWidth() + padL + padR, p.getHeight() + padT + padB };
    }
    juce::Rectangle<float> plateRect() const
    {
        return { (float) padL, (float) padT, (float) (getWidth() - padL - padR), (float) (getHeight() - padT - padB) };
    }

    bool hitTest (int x, int y) override { return plateRect().contains ((float) x, (float) y); }

    void paint (juce::Graphics& g) override
    {
        const auto r = plateRect();
        look::drawNamePlate (g, r, plate, pressed);
        Hand::drawWithOffset (g, getText(), r.translated (0.0f, pressed ? 2.0f : 0.0f), juce::Justification::centred,
                              15.0f, Hand::Bold, look::plateTextColour (plate), juce::Colours::white.withAlpha (0.5f), 0.0f, 1.0f);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        pressed = isEnabled() && plate != look::Plate::Locked && ! e.mods.isPopupMenu();
        repaint();
        juce::Label::mouseDown (e);
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (onDoubleRightClick && isEnabled() && e.mods.isPopupMenu()) onDoubleRightClick();
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        pressed = false;
        repaint();
        if (onClick && isEnabled() && ! e.mods.isPopupMenu() && ! e.mouseWasDraggedSinceMouseDown()
            && plateRect().contains (e.position))
            onClick();
    }

private:
    bool pressed = false;
};

// The "free" switch: a raised blue plate that sinks and lights pale yellow when free-run is on.
// Like NameLabel, the component is bigger than the plate (room for the shadow) and only the plate takes clicks.
class FreeButton : public juce::Button
{
public:
    FreeButton() : juce::Button ("free")
    {
        setClickingTogglesState (true);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    static constexpr int padL = 4, padT = 3, padR = 4, padB = 9;
    static juce::Rectangle<int> forPlate (juce::Rectangle<int> p)
    {
        return { p.getX() - padL, p.getY() - padT, p.getWidth() + padL + padR, p.getHeight() + padT + padB };
    }
    juce::Rectangle<float> plateRect() const
    {
        return { (float) padL, (float) padT, (float) (getWidth() - padL - padR), (float) (getHeight() - padT - padB) };
    }

    bool hitTest (int x, int y) override { return plateRect().contains ((float) x, (float) y); }

    void paintButton (juce::Graphics& g, bool, bool down) override
    {
        const bool on = getToggleState(), en = isEnabled();
        if (! en) g.beginTransparencyLayer (0.14f);

        const auto r = plateRect();
        look::drawFree (g, r, on, down);
        const bool sunk = on || down;
        Hand::drawWithOffset (g, getButtonText(), r.translated (0.0f, sunk ? 2.0f : 0.0f), juce::Justification::centred,
                              14.0f, Hand::Bold,
                              on ? juce::Colour (0xff3a2d00) : juce::Colour (0xffe9f1fb),
                              on ? juce::Colours::white.withAlpha (0.5f) : juce::Colours::black.withAlpha (0.5f),
                              0.0f, on ? 1.0f : -1.0f);

        if (! en) g.endTransparencyLayer();
    }
};

// Double right-click on a knob puts it back to its default value (as a proper edit gesture,
// so the host and the step grids see it like any other knob move).
class RightDoubleClickReset : public juce::MouseListener
{
public:
    RightDoubleClickReset (juce::Slider& s, juce::RangedAudioParameter* p) : slider (s), param (p) { slider.addMouseListener (this, false); }
    ~RightDoubleClickReset() override { slider.removeMouseListener (this); }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (param == nullptr || !slider.isEnabled() || !e.mods.isPopupMenu()) return;
        param->beginChangeGesture();
        param->setValueNotifyingHost (param->getDefaultValue());
        param->endChangeGesture();
    }

private:
    juce::Slider& slider;
    juce::RangedAudioParameter* param;
};

struct Knob
{
    juce::Slider slider;
    std::unique_ptr<RightDoubleClickReset> resetOnRightDouble;   // after the slider: removed before it is destroyed
    NameLabel label;
    std::unique_ptr<StepGrid> grid;                      // optional step editor
    CountBox countLabel;                                 // active-step count box
    FreeButton freeToggle;                               // "free": free-run instead of following the playhead
    bool gridLocked = false;                             // grid permanently unavailable (unused knob)
    bool gridShown = false;                              // what the editor is currently showing
    std::unique_ptr<APVTS::SliderAttachment> attachment; // destroyed before the slider
};

struct Section
{
    juce::String title;
    std::vector<Knob*> knobs;
    juce::Rectangle<float> rectF;      // border box in editor pixels
};

// ---------------------------------------------------------------------------------------------------
// The art behind the panel. assets/cyanotype_art.jpg is embedded as-is; swap the file and rebuild to change
// the picture. At start-up it is graded like the CSS mock-up (brightness, saturation, hue turn: a little
// lighter and bluer) and given a soft blue tint, so any print comes out in the same cyanotype colours.
// Change these three numbers to retune the blue.
struct ArtGrade { static constexpr float brightness = 1.75f, saturation = 1.30f, hueDegrees = -14.0f; };

inline juce::Image gradeArt (const juce::Image& src)
{
    if (! src.isValid()) return src;
    // Always grade a private deep copy. ImageCache hands out one shared image, and on macOS the decoded jpg is
    // already ARGB, so convertedToFormat() alone returns the SAME pixels: each new editor instance then graded
    // the already-graded art again (brighter, hue turned a further -14 degrees: blue drifting to teal).
    juce::Image img = src.createCopy().convertedToFormat (juce::Image::ARGB);
    juce::Image::BitmapData bd (img, juce::Image::BitmapData::readWrite);

    const float s = ArtGrade::saturation;
    const float th = ArtGrade::hueDegrees * juce::MathConstants<float>::pi / 180.0f, cs = std::cos (th), sn = std::sin (th);
    const float sat[9] = { 0.213f + 0.787f * s, 0.715f - 0.715f * s, 0.072f - 0.072f * s,
                           0.213f - 0.213f * s, 0.715f + 0.285f * s, 0.072f - 0.072f * s,
                           0.213f - 0.213f * s, 0.715f - 0.715f * s, 0.072f + 0.928f * s };
    const float hue[9] = { 0.213f + cs * 0.787f - sn * 0.213f, 0.715f - cs * 0.715f - sn * 0.715f, 0.072f - cs * 0.072f + sn * 0.928f,
                           0.213f - cs * 0.213f + sn * 0.143f, 0.715f + cs * 0.285f + sn * 0.140f, 0.072f - cs * 0.072f - sn * 0.283f,
                           0.213f - cs * 0.213f - sn * 0.787f, 0.715f - cs * 0.715f + sn * 0.715f, 0.072f + cs * 0.928f + sn * 0.072f };
    auto apply = [] (const float* m, float& r, float& g, float& b)
    {
        const float nr = m[0] * r + m[1] * g + m[2] * b;
        const float ng = m[3] * r + m[4] * g + m[5] * b;
        const float nb = m[6] * r + m[7] * g + m[8] * b;
        r = juce::jlimit (0.0f, 1.0f, nr); g = juce::jlimit (0.0f, 1.0f, ng); b = juce::jlimit (0.0f, 1.0f, nb);
    };

    const float W = (float) bd.width, H = (float) bd.height;
    for (int y = 0; y < bd.height; ++y)
        for (int x = 0; x < bd.width; ++x)
        {
            const auto c = bd.getPixelColour (x, y);
            float r = juce::jlimit (0.0f, 1.0f, c.getFloatRed()   * ArtGrade::brightness);
            float g = juce::jlimit (0.0f, 1.0f, c.getFloatGreen() * ArtGrade::brightness);
            float b = juce::jlimit (0.0f, 1.0f, c.getFloatBlue()  * ArtGrade::brightness);
            apply (sat, r, g, b);
            apply (hue, r, g, b);

            // soft blue tint, lighter in the middle, deeper toward the edges (an ellipse centred 40% down)
            const float dx = ((float) x / W - 0.5f) / 0.9f, dy = ((float) y / H - 0.4f) / 0.8f;
            const float t = juce::jmin (1.0f, std::sqrt (dx * dx + dy * dy));
            const float a = 0.06f + (0.30f - 0.06f) * t;
            r += ((30.0f + (5.0f - 30.0f) * t)  / 255.0f - r) * a;
            g += ((100.0f + (28.0f - 100.0f) * t) / 255.0f - g) * a;
            b += ((200.0f + (75.0f - 200.0f) * t) / 255.0f - b) * a;
            bd.setPixelColour (x, y, juce::Colour::fromFloatRGBA (r, g, b, 1.0f));
        }
    return img;
}

class KnobEditorBase : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    KnobEditorBase (juce::AudioProcessor& p, APVTS& a, juce::Colour accentColour,
                    juce::String titleText, juce::String subtitleText)
        : juce::AudioProcessorEditor (p), apvts (a), accent (accentColour),
          title (std::move (titleText)), subtitle (std::move (subtitleText))
    {
        laf.setColour (juce::Slider::rotarySliderFillColourId, accent);
        laf.setColour (juce::Slider::rotarySliderOutlineColourId, juce::Colour (0xff3a4350));
        laf.setColour (juce::Slider::thumbColourId, juce::Colours::white);
        laf.setColour (juce::Slider::textBoxTextColourId, juce::Colour (0xffdde3ea));
        laf.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        laf.setColour (juce::Label::textColourId, juce::Colour (0xffb8c1cc));
        laf.setColour (juce::ToggleButton::textColourId, juce::Colour (0xffb8c1cc));
        laf.setColour (juce::ToggleButton::tickColourId, juce::Colour (0xffffe14d));
        laf.setColour (juce::ToggleButton::tickDisabledColourId, juce::Colour (0xff6b7380));
        setLookAndFeel (&laf);

        chassis = juce::ImageCache::getFromMemory (BinaryData::skin_chassis_jpg,   BinaryData::skin_chassis_jpgSize);
        overlay = juce::ImageCache::getFromMemory (BinaryData::panel_overlay_png,  BinaryData::panel_overlay_pngSize);
        art     = gradeArt (juce::ImageCache::getFromMemory (BinaryData::cyanotype_art_jpg, BinaryData::cyanotype_art_jpgSize));
        startTimerHz (15);
    }

    ~KnobEditorBase() override { stopTimer(); setLookAndFeel (nullptr); }

    void paint (juce::Graphics& g) override
    {
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.fillAll (juce::Colour (0xff101216));

        // metal case, screws, the power lamp and the dark rim of the panel (one picture)
        if (chassis.isValid())
            g.drawImage (chassis, getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit);

        // title and subtitle, written on the metal
        {
            const bool midi = title.endsWithIgnoreCase ("MIDI");
            const juce::String main = midi ? title.dropLastCharacters (4).trim() : title;
            const juce::Colour ink (0xff151a24);
            const float w1 = Hand::width (main, 40.0f, Hand::Medium, 2.0f);
            const juce::Rectangle<float> r1 (30.0f, 11.0f, w1 + 12.0f, 40.0f);
            g.setColour (juce::Colours::black.withAlpha (0.25f));
            Hand::draw (g, main, r1.translated (0.0f, -1.0f), juce::Justification::centredLeft, 40.0f, Hand::Medium, 2.0f);
            Hand::drawWithOffset (g, main, r1, juce::Justification::centredLeft, 40.0f, Hand::Medium, ink,
                                  juce::Colours::white.withAlpha (0.75f), 0.0f, 1.5f, 2.0f);
            if (midi)    // small "MIDI" on the same baseline (its box is 3.4 px lower because it is smaller)
                Hand::drawWithOffset (g, "MIDI", { 30.0f + w1 + 8.0f, 11.0f + 3.4f, 120.0f, 40.0f }, juce::Justification::centredLeft,
                                      26.0f, Hand::Medium, ink.withAlpha (0.85f), juce::Colours::white.withAlpha (0.75f), 0.0f, 1.5f);

            Hand::drawWithOffset (g, subtitle, { 32.0f, 46.0f, 760.0f, 22.0f }, juce::Justification::centredLeft, 12.0f, Hand::Bold,
                                  juce::Colour (0xff2b3340), juce::Colours::white.withAlpha (0.55f), 0.0f, 1.0f);
        }

        // the cyanotype panel (rounded, art fitted to cover it)
        {
            juce::Path clip;
            clip.addRoundedRectangle (panelRect, 18.0f);
            g.saveState();
            g.reduceClipRegion (clip, juce::AffineTransform());
            g.setColour (juce::Colour (0xff0a2250));
            g.fillRect (panelRect);
            if (art.isValid())
            {
                const float sc = juce::jmax (panelRect.getWidth() / (float) art.getWidth(), panelRect.getHeight() / (float) art.getHeight());
                const auto dest = juce::Rectangle<float> ((float) art.getWidth() * sc, (float) art.getHeight() * sc).withCentre (panelRect.getCentre());
                g.drawImage (art, dest, juce::RectanglePlacement::stretchToFit);
            }
            g.restoreState();
        }

        for (auto& row : rows)
            for (auto& s : row)
                paintSection (g, s);

        // scratches, chips and the dark inner edge of the panel. Drawn here, under the child components, so the
        // wear shows only on the painted surface and the metal, never across knobs, grid keys or buttons.
        if (overlay.isValid())
        {
            g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
            g.drawImage (overlay, panelRect, juce::RectanglePlacement::stretchToFit);
        }

        // the two bottom screws sit on top of the blue paint: redraw just the screws from the chassis picture
        if (chassis.isValid())
        {
            const float sx = (float) getWidth() / (float) chassis.getWidth(), sy = (float) getHeight() / (float) chassis.getHeight();
            const float cy = 1281.5f * sy, rr = 15.0f * sx;
            for (const float cxSrc : { 41.0f, (float) chassis.getWidth() - 39.0f })
            {
                const float cx = cxSrc * sx;
                g.setColour (juce::Colours::black.withAlpha (0.35f));                       // soft shadow on the paint
                g.fillEllipse (cx - rr + 0.6f, cy - rr + 1.4f, rr * 2.0f, rr * 2.0f);
                juce::Path c;
                c.addEllipse (cx - rr, cy - rr, rr * 2.0f, rr * 2.0f);
                g.saveState();
                g.reduceClipRegion (c, juce::AffineTransform());
                g.setOpacity (1.0f);                                                        // drawImage uses the current colour's alpha: the shadow above left it at 0.35
                g.drawImage (chassis, getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit);
                g.restoreState();
            }
        }
    }

    // Right-click the panel background to choose the knob style.
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (!e.mods.isPopupMenu()) return;
        juce::PopupMenu m;
        m.addSectionHeader ("Knob style");
        for (int i = 0; i < SkinLookAndFeel::NumStyles; ++i)
            m.addItem (i + 1, SkinLookAndFeel::styleName (i), true, laf.getStyle() == i);
        m.addSeparator();
        m.addSectionHeader ("Readout look (testing)");
        m.addItem (101, "Green-grey LCD", true, look::lcdTheme == 0);
        m.addItem (102, "Blue backlit LCD", true, look::lcdTheme == 1);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (juce::Rectangle<int> (e.getScreenPosition(), e.getScreenPosition()).expanded (1)),
                         [this] (int choice)
                         {
                             if (choice <= 0) return;
                             if (choice >= 101)
                             {
                                 look::lcdTheme = choice - 101;
                                 for (auto& k : knobs) { k->slider.repaint(); k->countLabel.repaint(); }
                                 repaint();
                                 return;
                             }
                             laf.setStyle (choice - 1, true);
                             for (auto& k : knobs) k->slider.repaint();
                             repaint();
                         });
    }

    // Everything sits at fixed pixel positions, measured from the design mock-up. Inside a section each knob
    // gets a unit of about 110 px (grid 104 px, so neighbouring grids are 6 px apart): name plate, knob and readout, then the 4x4 grid, count box and free button.
    void resized() override
    {
        auto rnd = [] (float v) { return (int) std::lround (v); };
        for (auto& row : rows)
            for (auto& s : row)
            {
                const float unitW = (s.rectF.getWidth() - 13.0f) / (float) s.knobs.size();
                float ux = s.rectF.getX() + 6.5f;
                const float uy = s.rectF.getY() + 19.0f;      // below the section title
                for (auto* k : s.knobs)
                {
                    k->label.setBounds (NameLabel::forPlate ({ rnd (ux + (unitW - 94.0f) * 0.5f), rnd (uy + 3.0f), 94, 22 }));
                    k->slider.setBounds (rnd (ux), rnd (uy + 27.0f), rnd (unitW), 84);      // knob 4 px higher than before; the readout stays put (see SkinLookAndFeel::getSliderLayout)
                    if (k->grid)
                    {
                        const int gx = rnd (ux + (unitW - 104.0f) * 0.5f);
                        k->grid->setBounds (gx, rnd (uy + 115.0f), 104, 104);
                        k->countLabel.setBounds (gx, rnd (uy + 227.0f), 27, 20);
                        k->freeToggle.setBounds (FreeButton::forPlate ({ gx + 33, rnd (uy + 227.0f), 46, 19 }));
                    }
                    ux += unitW;
                }
            }
    }

protected:
    void timerCallback() override
    {
        for (auto& k : knobs)
        {
            if (!k->grid) continue;
            const int c = k->grid->getSeq().getCount();
            if (!k->countLabel.isBeingEdited() && !k->countLabel.isScrubbing()
                && k->countLabel.getText().getIntValue() != c)
            {
                k->countLabel.setText (juce::String (c), juce::dontSendNotification);
                k->grid->repaint();
            }
            const bool f = k->grid->getSeq().freeRun.load();
            if (k->freeToggle.getToggleState() != f)
                k->freeToggle.setToggleState (f, juce::dontSendNotification);

            // grid switched on elsewhere (a session being loaded)?
            const bool on = k->grid->getSeq().gridOn.load();
            if (on != k->gridShown) applyGridState (*k, on);
        }
    }

    Knob& addKnob (const juce::String& paramID, const juce::String& text)
    {
        knobs.push_back (std::make_unique<Knob>());
        auto& k = *knobs.back();

        k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        // 270 degree sweep: the knob filmstrips are drawn for exactly this range
        k.slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 19);   // placed by SkinLookAndFeel::getSliderLayout
        addAndMakeVisible (k.slider);
        // The slider made its value box before it had this editor's look-and-feel, so it missed the
        // "readout" mark that createSliderTextBox sets: mark it here so SkinLookAndFeel::drawLabel draws it.
        for (auto* c : k.slider.getChildren())
            if (auto* box = dynamic_cast<juce::Label*> (c))
                box->getProperties().set ("readout", true);

        k.label.setText (text, juce::dontSendNotification);
        k.label.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (k.label);

        k.attachment = std::make_unique<APVTS::SliderAttachment> (apvts, paramID, k.slider);

        if (auto* prm = apvts.getParameter (paramID))
        {
            // a knob with only a few positions (Bands) is drawn with one tick per position
            const int ns = prm->getNumSteps();
            if (ns >= 2 && ns <= 16) k.slider.getProperties().set ("steps", ns);

            // reset to default with a double RIGHT-click (a left double-click does nothing)
            k.slider.setDoubleClickReturnValue (false, 0.0);
            k.resetOnRightDouble = std::make_unique<RightDoubleClickReset> (k.slider, apvts.getParameter (paramID));

            // readout: parameter's own formatting plus its unit (e.g. "80 Hz")
            const juce::String unit = prm->getLabel();
            k.slider.textFromValueFunction = [prm, unit] (double v)
            {
                auto t = prm->getText (prm->convertTo0to1 ((float) v), 0);
                return unit.isNotEmpty() ? t + " " + unit : t;
            };
            k.slider.valueFromTextFunction = [] (const juce::String& t)
            {
                return t.retainCharacters ("0123456789.-").getDoubleValue();
            };
            k.slider.updateText();
        }

        return k;
    }

    // Switch a knob's grid on (grid, count box and "free" button lit, name plate green) or off
    // (all of it nearly invisible, name plate red).
    void applyGridState (Knob& k, bool on)
    {
        k.gridShown = on;
        k.grid->setEnabled (on);
        k.countLabel.setEnabled (on);
        k.freeToggle.setEnabled (on);

        k.label.plate = k.gridLocked ? look::Plate::Locked : (on ? look::Plate::On : look::Plate::Off);
        k.label.setMouseCursor (k.gridLocked ? juce::MouseCursor::NormalCursor : juce::MouseCursor::PointingHandCursor);
        k.label.setTooltip (k.gridLocked ? juce::String() : (on ? "Click to switch this step grid off" : "Click to switch this step grid on"));

        k.label.repaint();
        repaint();
    }

    // Give a knob a 4x4 step grid and an active-step count box beneath it.
    void enableGrid (Knob& k, const juce::String& paramID, steps::StepSeq& seq,
                     std::function<int()> playStep, std::function<int()> meterSteps, std::function<void()> edited)
    {
        k.grid = std::make_unique<StepGrid> (seq, k.slider, paramID, accent, std::move (playStep), meterSteps, edited);
        addAndMakeVisible (*k.grid);

        auto& cl = k.countLabel;
        cl.setText (juce::String (seq.getCount()), juce::dontSendNotification);
        cl.setEditable (true);
        cl.setJustificationType (juce::Justification::centred);
        cl.setColour (juce::Label::textColourId, juce::Colour (0xffe9f1fb));     // used while typing a number
        cl.maxFn = [meterSteps] { return meterSteps ? meterSteps() : steps::kMaxSteps; };
        auto apply = [&k, &seq, edited, meterSteps] (int typed)
        {
            const int hi = meterSteps ? juce::jlimit (1, steps::kMaxSteps, meterSteps()) : steps::kMaxSteps;
            const int v = juce::jlimit (1, hi, typed);
            seq.setCount (v);
            k.countLabel.setText (juce::String (v), juce::dontSendNotification);
            k.grid->repaint();
            if (edited) edited();
        };
        cl.onTextChange = [&k, apply] { apply (k.countLabel.getText().getIntValue()); };   // typed
        cl.onCommit = apply;                                                              // scrubbed
        cl.onScrub = [&k] (int v) { k.grid->setPreviewCount (v); };                       // live grey squares
        cl.onScrubEnd = [&k] { k.grid->setPreviewCount (-1); };
        addAndMakeVisible (cl);

        auto& ft = k.freeToggle;
        ft.setButtonText ("free");
        ft.setToggleState (seq.freeRun.load(), juce::dontSendNotification);
        ft.setTooltip ("Free-run: carry on from the next square when play is pressed, "
                       "instead of following the playhead position");
        ft.onClick = [&k, &seq, edited]
        {
            seq.freeRun.store (k.freeToggle.getToggleState());
            if (edited) edited();
        };
        addAndMakeVisible (ft);

        // double right-click on a GREEN name empties the grid and resets its length and free mode
        k.label.onDoubleRightClick = [&k, &seq, edited, meterSteps]
        {
            if (k.gridLocked || !seq.gridOn.load()) return;     // red name: nothing happens
            seq.clearAll();
            seq.setCount (meterSteps ? juce::jlimit (1, steps::kMaxSteps, meterSteps()) : steps::kMaxSteps);
            seq.freeRun.store (false);
            k.freeToggle.setToggleState (false, juce::dontSendNotification);
            k.countLabel.setText (juce::String (seq.getCount()), juce::dontSendNotification);
            k.grid->repaint();
            if (edited) edited();
        };
        k.label.onClick = [this, &k, &seq, edited]
        {
            if (k.gridLocked) return;
            const bool on = !seq.gridOn.load();
            seq.gridOn.store (on);
            applyGridState (k, on);
            if (edited) edited();
        };

        applyGridState (k, seq.gridOn.load());
    }

    void addSection (int row, const juce::String& sectionTitle, std::vector<Knob*> sectionKnobs)
    {
        if ((int) rows.size() <= row)
            rows.resize ((size_t) row + 1);
        rows[(size_t) row].push_back ({ sectionTitle, std::move (sectionKnobs), {} });
    }

    // Call once, at the end of the derived constructor. Lays the sections out like the design:
    // a 972 x 660 window; rows of sections 271 px high, 10 px apart, each section as wide as its knob count asks.
    void finish()
    {
        constexpr float rowW = 916.0f, gap = 10.0f, rowH = 271.0f, top = 80.0f, left = 28.0f, extra = 13.0f;
        float y = top;
        for (auto& row : rows)
        {
            int total = 0;
            for (auto& s : row) total += (int) s.knobs.size();
            const float freeW = rowW - gap * (float) (row.size() - 1) - extra * (float) row.size();
            float x = left;
            for (auto& s : row)
            {
                const float w = extra + freeW * (float) s.knobs.size() / (float) total;
                s.rectF = { x, y, w, rowH };
                x += w + gap;
            }
            y += rowH + gap;
        }
        setResizable (false, false);
        setSize (972, 660);
    }

private:
    static constexpr float legendH = 19.0f;

    // A section: translucent blue plate with a pale rounded outline; the title cuts into the outline.
    void paintSection (juce::Graphics& g, const Section& s)
    {
        const auto box = s.rectF.withTrimmedTop (legendH * 0.5f);      // the outline starts at the middle of the title
        const float tw = Hand::width (s.title, 19.0f, Hand::Bold, 1.0f);
        const juce::Rectangle<int> gap ((int) (s.rectF.getX() + 18.0f), (int) s.rectF.getY(), (int) std::ceil (tw + 18.0f), (int) legendH + 1);

        look::fillV (g, box, look::rgba (8, 36, 92, 0.20f), look::rgba (8, 36, 92, 0.07f), 15.0f);

        g.saveState();
        g.excludeClipRegion (gap);
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.drawRoundedRectangle (box.expanded (0.5f), 15.5f, 1.0f);
        g.setColour (look::rgba (233, 241, 251, 0.88f));
        g.drawRoundedRectangle (box.reduced (1.25f), 14.0f, 2.5f);
        g.restoreState();

        // title: raised lettering (stepped shadow in deep blue, then a soft dark one)
        const juce::Rectangle<float> r (s.rectF.getX() + 27.0f, s.rectF.getY(), tw + 4.0f, legendH);
        const auto j = juce::Justification::centredLeft;
        g.setColour (look::rgba (0, 0, 10, 0.35f));  Hand::draw (g, s.title, r.translated (3.0f, 4.0f), j, 19.0f, Hand::Bold, 1.0f);
        g.setColour (look::rgba (19, 48, 110, 1.0f)); Hand::draw (g, s.title, r.translated (2.0f, 2.0f), j, 19.0f, Hand::Bold, 1.0f);
        g.setColour (look::rgba (43, 79, 154, 1.0f)); Hand::draw (g, s.title, r.translated (1.0f, 1.0f), j, 19.0f, Hand::Bold, 1.0f);
        g.setColour (look::rgba (255, 255, 255, 0.35f)); Hand::draw (g, s.title, r.translated (0.0f, -1.0f), j, 19.0f, Hand::Bold, 1.0f);
        g.setColour (juce::Colour (0xffe9f1fb));      Hand::draw (g, s.title, r, j, 19.0f, Hand::Bold, 1.0f);
    }

    const juce::Rectangle<float> panelRect { 16.0f, 68.0f, 940.0f, 576.0f };
    juce::Image chassis, overlay, art;

    SkinLookAndFeel laf;                         // declared first: destroyed last
    APVTS& apvts;
    juce::Colour accent;
    juce::String title, subtitle;
    std::vector<std::unique_ptr<Knob>> knobs;
    std::vector<std::vector<Section>> rows;
};
} // namespace ui
