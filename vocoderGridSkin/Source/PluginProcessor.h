#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <vector>
#include "Vocoder.h"
#include "Steps.h"

class VocoderAudioProcessor : public juce::AudioProcessor,
                              private juce::AudioProcessorParameter::Listener
{
public:
    // Every knob has a step grid (index order matters: see processBlock).
    static constexpr int kNumStepped = 16;
    static constexpr const char* kSteppedIDs[kNumStepped] = {
        "bands", "lowfreq", "highfreq", "sharp", "attack", "release",
        "sclevel", "synth", "noise", "pitch", "detune",
        "formant", "sibilance", "width", "dry", "gain" };

    VocoderAudioProcessor();
    ~VocoderAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return JucePlugin_WantsMidiInput != 0; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.5; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // --- step grid access for the editor ---
    steps::StepSeq& getSeq (int i) { return seq[i]; }
    int getPlayStep (int i) const { return playStep[i].load(); }
    int getMeterCount() const { return meterShown.load(); }   // squares the project's meter allows (<= 16)
    void stepsEdited();   // tells the host the plug-in state changed

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    float get (const char* id) const { return apvts.getRawParameterValue (id)->load(); }
    void loadStepsFromState();

    // Knob engagement: a user gesture on a knob (in this editor or in Logic's own controls view)
    void parameterValueChanged (int, float) override {}
    void parameterGestureChanged (int parameterIndex, bool gestureIsStarting) override;

    static constexpr int kChunk = 16;        // control-rate chunk (samples) for steps + glide
    static constexpr float kGlideMs = 1.0f;  // time for a stepped value to settle

    voc::Vocoder vocoder;
    std::vector<float> modBuf, scBuf, outL, outR;
    double sampleRate = 44100.0;

    steps::StepSeq seq[kNumStepped];
    std::atomic<float>* raw[kNumStepped] {};
    std::atomic<int> playStep[kNumStepped];
    float smooth[kNumStepped] {};
    bool smoothInit = false;

    steps::Resolver resolver[kNumStepped];
    steps::Follower follower[kNumStepped];
    std::atomic<int> meterShown { 16 };
    int lastMeter = 16;                       // sixteenths-per-bar the step counts were last matched to
    std::atomic<bool> engaged[kNumStepped];   // knob is being held by the user
    std::atomic<bool> touched[kNumStepped];   // a gesture happened since the audio thread last looked
    int paramIndex[kNumStepped] {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocoderAudioProcessor)
};
