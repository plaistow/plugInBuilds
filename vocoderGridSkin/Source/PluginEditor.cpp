#include "PluginEditor.h"

VocoderEditor::VocoderEditor (VocoderAudioProcessor& p)
    : ui::KnobEditorBase (p, p.apvts, juce::Colour (0xff4fc3f7),
#if JucePlugin_WantsMidiInput
                          "VOCODER GRID SKIN  MIDI",
                          "voice in  >  filter bands  >  carrier: sidechain and/or built-in synth played by MIDI  |  step grids follow the playhead, or free-run")
#else
                          "VOCODER GRID SKIN",
                          "voice in  >  filter bands  >  carrier: sidechain and/or built-in drone synth  |  step grids follow the playhead, or free-run")
#endif
    , proc (p)
{
    auto& bands   = addKnob ("bands",     "Bands");
    auto& low     = addKnob ("lowfreq",   "Low Freq");
    auto& high    = addKnob ("highfreq",  "High Freq");
    auto& sharp   = addKnob ("sharp",     "Sharpness");
    auto& attack  = addKnob ("attack",    "Attack");
    auto& release = addKnob ("release",   "Release");

    auto& sc      = addKnob ("sclevel",   "Sidechain");
    auto& synth   = addKnob ("synth",     "Synth");
    auto& noise   = addKnob ("noise",     "Noise");
    auto& pitch   = addKnob ("pitch",     "Pitch (note)");
    auto& detune  = addKnob ("detune",    "Detune");

    auto& formant = addKnob ("formant",   "Formant");
    auto& sib     = addKnob ("sibilance", "Sibilance");
    auto& width   = addKnob ("width",     "Width");

    auto& dry     = addKnob ("dry",       "Dry Voice");
    auto& gain    = addKnob ("gain",      "Gain");

    // a step grid under every knob. Index order matches VocoderAudioProcessor::kSteppedIDs.
    ui::Knob* stepped[VocoderAudioProcessor::kNumStepped] = {
        &bands, &low, &high, &sharp, &attack, &release,
        &sc, &synth, &noise, &pitch, &detune,
        &formant, &sib, &width, &dry, &gain };
    for (int i = 0; i < VocoderAudioProcessor::kNumStepped; ++i)
        enableGrid (*stepped[i], VocoderAudioProcessor::kSteppedIDs[i], proc.getSeq (i),
                    [this, i] { return proc.getPlayStep (i); },
                    [this] { return proc.getMeterCount(); },
                    [this] { proc.stepsEdited(); });

    addSection (0, "VOICE ANALYSIS", { &bands, &low, &high, &sharp, &attack, &release });
    addSection (0, "OUTPUT",         { &dry, &gain });
    addSection (1, "CARRIER",        { &sc, &synth, &noise, &pitch, &detune });
    addSection (1, "CHARACTER",      { &formant, &sib, &width });

#if JucePlugin_WantsMidiInput
    // In the MIDI version the built-in synth plays your notes, so the drone pitch is unused.
    proc.getSeq (9).gridOn.store (true);           // its grid is unused: show it dimmed, and lock the name switch
    pitch.gridLocked = true;
    applyGridState (pitch, true);
    pitch.slider.setEnabled (false);
    pitch.grid->setEnabled (false);
    pitch.countLabel.setEnabled (false);
    pitch.freeToggle.setEnabled (false);
    pitch.label.setText ("Pitch (MIDI)", juce::dontSendNotification);
#endif

    finish();
}
