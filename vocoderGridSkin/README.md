# vocoderGrid Skin (AU for Logic Pro / Ableton Live)  v0.9

Same vocoder and step grids as vocoderGrid Full v0.4, with image-based knobs (visual prototype).

| Plug-in                | Type               | IDs        |
|------------------------|--------------------|------------|
| vocoderGrid Skin       | Effect (aufx)      | Vcsk / Pers |
| vocoderGrid Skin MIDI  | MIDI effect (aumf) | Vcsm / Pers |

Installs alongside vocoderGrid Full (different IDs).

## Knob styles
Default: black bakelite. Right-click the panel background (anywhere that is not a knob or grid) to pick:
Classic (flat), Black bakelite, Knurled aluminium, Vintage cream. The choice is remembered.

Each style is a knob-body image in `assets/knob_*.png` (320 px), embedded in the plug-in. The pointer and
the scale ticks are drawn in code at the exact angle, so they are crisp and turn smoothly. Knobs with
only a few positions (Bands) get one tick per position and the pointer snaps from mark to mark.
Re-render or tweak the bodies with `python3 tools/render_knobs.py` (needs numpy and Pillow), then rebuild.

## Step grids
- Each knob's name is a switch with a frame around it. Light red = grid off: the grid, count box and
  free toggle are faint and ignored (the knob plays as normal). Click the name: it turns light green and
  the grid becomes available. Click it again to switch the grid off; what you entered is kept for next time.
  Grids start off. Sessions saved before v0.7 switch on any grid that already held work.
- **free** is a bordered button under the grid (lit yellow when on).
- Resets: double right-click a knob to return it to its default (a left double-click does nothing).
  Double right-click a GREEN name to empty that grid and reset its length (to the meter) and free mode.
  Nothing happens on a red name.
- Count box: click and type, or press and drag up/down to scrub. The grey squares follow the number live; it is applied when you let go.
- Squares beyond what the project's meter allows (13-16 in 3/4) show as dim glass and cannot be used.
  Squares you turned off with the count box stay grey and clickable-looking.

## Build
    cd ~/Documents/Claude/audioPlugins/vocoderGridSkin
    cmake -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release -j 8
    auval -v aufx Vcsk Pers
    auval -v aumf Vcsm Pers

## v0.10 – new look (cyanotype / Bi-Phase-inspired case)
- Brushed-metal chassis, outlined sections, worn texture, 3D grid keys and labels. Fluted black knob with brushed silver top is the default style (right-click the panel to change).
- Hand-lettered labels use `assets/HandFontBold.ttf` (small labels) and `HandFontMedium.ttf` (title); readouts and grid numbers use the system UI font.
- Art is swappable: replace `assets/cyanotype_art.jpg` and rebuild. It is graded at runtime in C++ (`ArtGrade` in `KnobUI.h`: brightness 1.75, saturation 1.3, hue −14°, plus an elliptical blue tint).
- Baked graphics: `skin_chassis.jpg`, `panel_overlay.png`, `knob_chrome.png`.
- Verified only in a headless Linux render; check on macOS: system font, hand-font glyph alternates, text alignment.
